// Mises à jour : lecture de la dernière version sur GitHub Releases, signature ECDSA P-256, téléchargement.
// Tout ce fichier tourne dans un second processus lancé à la demande : la mémoire réseau ne reste pas dans SublyCount.
#pragma once
#include "system.h"
#include <winhttp.h>
#include <bcrypt.h>
#ifndef UPDATE_HOST
#define UPDATE_HOST L"github.com"
#define UPDATE_PORT 443
#endif
enum UpdateEvent { UpAvailable = 1, UpNone, UpError, UpProgress, UpReady };
struct Release { Str version, sha; i64 size = 0; };

inline bool UpdatesOn() { return sizeof(UPDATE_REPO) > 3 && sizeof(UPDATE_KEY) == 129; }
// 1.41.0 devient 1041000. Renvoie 0 si le texte n'est pas une version.
inline i64 VersionNumber(const Str& s) {
 i64 r = 0; int parts = 0; size_t p = 0; while (p <= s.size()) { size_t e = s.find('.', p); if (e == Str::npos) e = s.size(); if (e == p || e - p > 3) return 0; i64 n = 0; for (size_t i = p; i < e; i++) { if (s[i] < '0' || s[i] > '9') return 0; n = n * 10 + s[i] - '0'; } r = r * 1000 + n; parts++; p = e + 1; } return parts == 3 ? r : 0;
}
inline Str VersionName(i64 n) { return std::to_string(n / 1000000) + "." + std::to_string(n / 1000 % 1000) + "." + std::to_string(n % 1000); }
inline bool FromHex(const Str& s, BYTE* out, size_t n) { if (s.size() != n * 2) return false; for (size_t i = 0; i < s.size(); i++) { char c = s[i]; int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (v < 0) return false; out[i / 2] = (BYTE)(i % 2 ? out[i / 2] | v : v << 4); } return true; }

#define LOAD(lib, name) auto name = (decltype(&::name))(void*)GetProcAddress(lib, #name)
class Sha256 {
 HMODULE lib = LoadLibraryExW(L"bcrypt.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE h = nullptr;
public:
 Sha256() { LOAD(lib, BCryptOpenAlgorithmProvider); LOAD(lib, BCryptCreateHash); if (BCryptOpenAlgorithmProvider && !BCryptOpenAlgorithmProvider(&alg, L"SHA256", nullptr, 0)) BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0); }
 bool Add(const void* p, DWORD n) { LOAD(lib, BCryptHashData); return h && !BCryptHashData(h, (PUCHAR)p, n, 0); }
 bool End(BYTE out[32]) { LOAD(lib, BCryptFinishHash); return h && !BCryptFinishHash(h, out, 32, 0); }
};
// clé : X puis Y en hexadécimal. signature : r puis s en hexadécimal.
inline bool VerifySignature(const Str& text, const Str& signature, const Str& key) {
 BYTE sig[64], hash[32]; struct { BCRYPT_ECCKEY_BLOB head; BYTE xy[64]; } blob; blob.head = {BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}; if (!FromHex(signature, sig, 64) || !FromHex(key, blob.xy, 64)) return false;
 Sha256 s; if (!s.Add(text.data(), (DWORD)text.size()) || !s.End(hash)) return false;
 HMODULE lib = LoadLibraryExW(L"bcrypt.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); LOAD(lib, BCryptOpenAlgorithmProvider); LOAD(lib, BCryptImportKeyPair); LOAD(lib, BCryptVerifySignature);
 BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_KEY_HANDLE k = nullptr; if (BCryptOpenAlgorithmProvider(&alg, L"ECDSA_P256", nullptr, 0) || BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, (PUCHAR)&blob, sizeof blob, 0)) return false;
 return !BCryptVerifySignature(k, nullptr, hash, 32, sig, 64, 0);
}
// Fiche publiée avec chaque version : une ligne « nom=valeur » par information. La signature couvre version, taille et SHA-256.
inline Str SignedText(const Release& r) { return "sublycount\n" + r.version + "\n" + std::to_string(r.size) + "\n" + r.sha + "\n"; }
inline bool ReadRelease(const Str& text, const Str& key, Release& r) {
 auto value = [&](const char* name) { Str n = Str(name) + "="; size_t p = text.compare(0, n.size(), n) ? text.find("\n" + n) : 0; if (p == Str::npos) return Str(); p = text.find('=', p) + 1; size_t e = text.find_first_of("\r\n", p); return text.substr(p, e == Str::npos ? e : e - p); };
 r.version = value("version"); r.sha = value("sha256"); Str size = value("size"); BYTE b[32]; if (!VersionNumber(r.version) || !IsDigits(size) || size.size() > 9 || !FromHex(r.sha, b, 32)) return false; r.size = strtoll(size.c_str(), nullptr, 10); return r.size > 0 && VerifySignature(SignedText(r), value("signature"), key);
}
// HTTPS seulement, certificats vérifiés par Windows. take reçoit chaque morceau et renvoie false pour arrêter.
template <class F> bool Fetch(const Str& path, F take) {
 HMODULE lib = LoadLibraryExW(L"winhttp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!lib) return false; LOAD(lib, WinHttpOpen); LOAD(lib, WinHttpSetTimeouts); LOAD(lib, WinHttpConnect); LOAD(lib, WinHttpOpenRequest); LOAD(lib, WinHttpSendRequest); LOAD(lib, WinHttpReceiveResponse); LOAD(lib, WinHttpQueryHeaders); LOAD(lib, WinHttpReadData); LOAD(lib, WinHttpCloseHandle);
 HINTERNET net = WinHttpOpen(L"SublyCount/" TEXT(APP_VERSION), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0); if (!net) net = WinHttpOpen(L"SublyCount/" TEXT(APP_VERSION), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0); if (!net) return false;
 WinHttpSetTimeouts(net, 8000, 8000, 15000, 15000); HINTERNET c = WinHttpConnect(net, UPDATE_HOST, UPDATE_PORT, 0), q = c ? WinHttpOpenRequest(c, L"GET", W(path).c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr; bool ok = false;
 if (q && WinHttpSendRequest(q, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr)) {
  DWORD code = 0, n = sizeof code; WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
  if (code == 200) { static BYTE b[65536]; for (;;) { if (!WinHttpReadData(q, b, sizeof b, &n)) break; if (!n) { ok = true; break; } if (!take(b, n)) break; } }
 }
 if (q) WinHttpCloseHandle(q); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(net); return ok;
}
inline void Tell(int what, i64 value) { if (HWND h = FindWindowW(L"SublyCountMain", nullptr)) PostMessageW(h, WM_APP + 4, what, (LPARAM)value); }
// Point d'entrée du second processus.
inline int UpdateProcess(bool install) {
 if (!UpdatesOn()) return 1; SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); Str repo = "/" UPDATE_REPO "/releases/", text; Release r;
 if (!Fetch(repo + "latest/download/sublycount-update.txt", [&](BYTE* p, DWORD n) { text.append((char*)p, n); return text.size() < 4096; }) || !ReadRelease(text, UPDATE_KEY, r)) { Tell(UpError, install); return 2; }
 i64 version = VersionNumber(r.version); if (version <= VersionNumber(APP_VERSION)) { Tell(UpNone, 0); return 0; } if (!install) { Tell(UpAvailable, version); return 0; }
 Wide folder = P().data + L"\\maj", file = folder + L"\\SublyCountSetup.exe"; MakeFolder(folder);
 HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) { Tell(UpError, 1); return 3; }
 i64 got = 0, shown = -1; bool ok = Fetch(repo + "download/v" + r.version + "/SublyCount-" + r.version + ".exe", [&](BYTE* p, DWORD n) { DWORD w; got += n; if (got > r.size || !WriteFile(f, p, n, &w, nullptr) || w != n) return false; if (got * 100 / r.size != shown) Tell(UpProgress, shown = got * 100 / r.size); return true; }) && got == r.size; CloseHandle(f);
 // Le fichier reste ouvert en lecture seule pendant le contrôle et le lancement : personne ne peut le remplacer entre les deux.
 HANDLE g = ok ? CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr) : INVALID_HANDLE_VALUE; ok = g != INVALID_HANDLE_VALUE;
 if (ok) { Sha256 s; static BYTE b[65536]; DWORD n = 0; while ((ok = ReadFile(g, b, sizeof b, &n, nullptr)) && n) if (!s.Add(b, n)) { ok = false; break; } BYTE have[32], want[32]; ok = ok && s.End(have) && FromHex(r.sha, want, 32) && !memcmp(have, want, 32); }
 if (ok) { STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi; Wide cmd = L"\"" + file + L"\" /UPDATE"; ok = CreateProcessW(file.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &si, &pi); if (ok) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
 if (g != INVALID_HANDLE_VALUE) CloseHandle(g); if (!ok) DeleteFileW(file.c_str()); Tell(ok ? UpReady : UpError, 1); return ok ? 0 : 4;
}
inline bool StartUpdateProcess(bool install) {
 wchar_t me[1024]; DWORD n = GetModuleFileNameW(nullptr, me, 1024); if (!n || n >= 1024) return false; Wide cmd = L"\"" + Wide(me) + (install ? L"\" --maj-installer" : L"\" --maj-verifier"); STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi; if (!CreateProcessW(me, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;
}
