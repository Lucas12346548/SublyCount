// Fichiers, registre, navigateurs et serveur local.
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include "core.h"
typedef std::wstring Wide;

inline Wide W(const Str& s) { if (s.empty()) return Wide(); int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); Wide r(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n); return r; }
inline Str U(const Wide& s) { if (s.empty()) return Str(); int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0, 0, 0); Str r(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n, 0, 0); return r; }
inline i64 Wall() { FILETIME f; GetSystemTimeAsFileTime(&f); return (((i64)f.dwHighDateTime << 32 | f.dwLowDateTime) - 116444736000000000LL) / 10000; }
// Horloge interne : elle avance toujours, veille comprise, même si Windows change l'heure du PC. Wall donne l'heure affichée.
inline i64 Now() { static const i64 per = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (i64)f.QuadPart; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c); i64 ms = c.QuadPart / per * 1000 + c.QuadPart % per * 1000 / per; static const i64 base = Wall() - ms; return base + ms; }
inline i64 Shown(i64 t) { return t ? t + Wall() - Now() : 0; } // date interne vers heure affichée
inline SYSTEMTIME LocalOf(i64 ms) { i64 v = ms * 10000 + 116444736000000000LL; FILETIME f{(DWORD)v, (DWORD)(v >> 32)}; SYSTEMTIME u, l; FileTimeToSystemTime(&f, &u); SystemTimeToTzSpecificLocalTime(nullptr, &u, &l); return l; }
inline Str Clock(i64 ms, bool seconds) { SYSTEMTIME t = LocalOf(ms); char b[16]; if (seconds) snprintf(b, sizeof b, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond); else snprintf(b, sizeof b, "%02d:%02d", t.wHour, t.wMinute); return b; }
inline Str Today() { SYSTEMTIME t; GetLocalTime(&t); char b[40]; snprintf(b, sizeof b, "%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay); return b; }

// ---------------------------------------------------------------- fichiers
inline bool Exists(const Wide& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline bool IsFolder(const Wide& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
inline void MakeFolder(const Wide& p) { if (p.size() < 4 || IsFolder(p)) return; size_t c = p.find_last_of(L'\\'); if (c != Wide::npos) MakeFolder(p.substr(0, c)); CreateDirectoryW(p.c_str(), nullptr); }
inline bool ReadFileText(const Wide& p, Str& out, DWORD limit = 1 << 20) {
 HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
 LARGE_INTEGER z; bool ok = GetFileSizeEx(f, &z) && z.QuadPart <= limit; DWORD n = 0; if (ok) { out.resize((size_t)z.QuadPart); ok = out.empty() || (ReadFile(f, &out[0], (DWORD)out.size(), &n, nullptr) && n == out.size()); } CloseHandle(f); return ok;
}
// Écrit à côté puis remplace : jamais de fichier à moitié écrit.
inline bool WriteFileText(const Wide& p, const Str& text) {
 Wide tmp = p + L".tmp"; HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
 DWORD n; bool ok = WriteFile(f, text.data(), (DWORD)text.size(), &n, nullptr) && n == text.size(); CloseHandle(f);
 return ok && MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING);
}
inline bool SaveJson(const Wide& p, const Json& j) { return WriteFileText(p, j.ToText()); }
// Fichier abîmé, par exemple après une coupure de courant : la copie du dernier démarrage prend sa place.
inline bool LoadJson(const Wide& p, Json& j) { Str t; return (ReadFileText(p, t) && ParseJson(t, j)) || (ReadFileText(p + L".bak", t) && ParseJson(t, j)); }
inline void Backup(const Wide& p) { Str a, b; Json j; if (ReadFileText(p, a) && ParseJson(a, j) && !(ReadFileText(p + L".bak", b) && a == b)) WriteFileText(p + L".bak", a); }
template <class F> void Each(const Wide& folder, F f) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((folder + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return; do if (wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) f(d); while (FindNextFileW(h, &d)); FindClose(h); }

struct Paths { Wide local, data, old, base; };
inline Paths& P() { static Paths p; return p; }
inline void InitPaths() { wchar_t b[MAX_PATH * 2]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH); P().local.assign(b, n < MAX_PATH ? n : 0); P().data = P().local + L"\\sublycount"; P().old = P().local + L"\\WelloxxDuo"; n = GetModuleFileNameW(nullptr, b, MAX_PATH * 2); Wide e(b, n); P().base = e.substr(0, e.find_last_of(L'\\')); }

// Reprise des réglages de l'ancien nom du logiciel. L'ancien dossier n'est ni modifié ni supprimé.
inline void CopyTree(const Wide& from, const Wide& to, int depth) {
 MakeFolder(to);
 Each(from, [&](const WIN32_FIND_DATAW& d) {
  Wide name = d.cFileName, a = from + L"\\" + name, b = to + L"\\" + name;
  if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) return;
  if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { if (!Exists(b) && CopyFileW(a.c_str(), (b + L".tmp").c_str(), FALSE)) MoveFileExW((b + L".tmp").c_str(), b.c_str(), 0); return; }
  // Le navigateur dédié des anciennes versions n'existe plus ici : ses profils restent dans l'ancien dossier.
  if (depth || name == L"Extension" || name == L"native" || name == L"Profils") return;
  CopyTree(a, b, depth + 1);
 });
}
inline void Migrate() { Wide done = P().data + L"\\reprise-reglages.txt"; if (Exists(done) || !IsFolder(P().old) || Exists(P().data + L"\\session-comptes.json")) return; CopyTree(P().old, P().data, 0); WriteFileText(done, "Réglages repris depuis " + U(P().old) + "\r\n"); }

inline Str RandomHex(int bytes) { static const char* h = "0123456789abcdef"; BYTE b[64]; typedef BOOLEAN(WINAPI * Gen)(PVOID, ULONG); static Gen g = (Gen)(void*)GetProcAddress(LoadLibraryW(L"advapi32.dll"), "SystemFunction036"); if (!g || !g(b, bytes)) ExitProcess(9); Str r; for (int i = 0; i < bytes; i++) { r += h[b[i] >> 4]; r += h[b[i] & 15]; } return r; }
inline Str LocalKey() { Wide f = P().data + L"\\liaison-locale.txt"; Str k; if (ReadFileText(f, k)) { while (!k.empty() && (unsigned char)k.back() <= 32) k.pop_back(); if (HexText(k, 64)) return k; } k = RandomHex(32); WriteFileText(f, k); return k; }

// ---------------------------------------------------------------- extension et relais
inline bool SyncExtension(const Wide& data) {
 Wide from = P().base + L"\\Extension-Chrome-Brave", to = data + L"\\Extension"; if (!IsFolder(from)) return false; MakeFolder(to); bool ok = true;
 Each(from, [&](const WIN32_FIND_DATAW& d) {
  if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return; Wide n = d.cFileName; if (n.size() > 4 && n.substr(n.size() - 4) == L".txt") return;
  Str a, b; if (!ReadFileText(from + L"\\" + n, a)) { ok = false; return; } if (ReadFileText(to + L"\\" + n, b) && a == b) return; if (!CopyFileW((from + L"\\" + n).c_str(), (to + L"\\" + n).c_str(), FALSE)) ok = false;
 }); return ok;
}
inline bool RegisterHost(const char* name) {
 Wide host = P().base + L"\\sublycount-host.exe"; if (!Exists(host)) return false;
 Json j; j["name"] = Json::Text(name); j["description"] = Json::Text("SublyCount, liaison locale avec l'extension"); j["path"] = Json::Text(U(host)); j["type"] = Json::Text("stdio");
 Json& ids = j["allowed_origins"]; ids.type = Json::Array; ids.a.push_back(Json::Text("chrome-extension://pnbfjiolghionpgbbeojblbpdejcbchn/"));
 Str extra; if (ReadFileText(P().data + L"\\extension-ids.txt", extra)) { extra += '\n'; Str line; for (char c : extra) { if ((unsigned char)c > 32) { line += c; continue; } if (ExtensionOrigin("chrome-extension://" + line)) ids.a.push_back(Json::Text("chrome-extension://" + line + "/")); line.clear(); } }
 Wide file = P().data + L"\\native\\" + W(name) + L".json"; MakeFolder(P().data + L"\\native"); if (!SaveJson(file, j)) return false;
 bool ok = true;
 for (auto root : {L"Software\\Google\\Chrome", L"Software\\Chromium", L"Software\\Microsoft\\Edge", L"Software\\BraveSoftware\\Brave-Browser", L"Software\\Vivaldi"}) { // Opera lit la clé de Chrome
  Wide k = Wide(root) + L"\\NativeMessagingHosts\\" + W(name); if (RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), nullptr, REG_SZ, file.c_str(), (DWORD)(file.size() + 1) * 2)) ok = false; }
 return ok;
}

// ---------------------------------------------------------------- navigateurs
struct Profile { Str browser; Wide exe; Str folder, title; };
inline Str FileStem(const Wide& p) { size_t a = p.find_last_of(L"\\/"); Wide n = a == Wide::npos ? p : p.substr(a + 1); size_t d = n.find_last_of(L'.'); if (d != Wide::npos) n.resize(d); for (auto& c : n) if (c >= 'A' && c <= 'Z') c += 32; return U(n); }
inline bool ProfileName(const Str& s) { if (s.empty() || s.size() > 100 || !isalnum((unsigned char)s[0])) return false; for (unsigned char c : s) if (!isalnum(c) && !strchr(" _.-", c)) return false; return true; }
inline void ReadProfiles(const char* label, const Wide& exe, const Wide& root, std::vector<Profile>& out) {
 if (!IsFolder(root)) return; size_t before = out.size();
 // « Local State » peut peser plusieurs Mo : projeté en lecture, seule la liste des noms de profils est analysée.
 HANDLE f = CreateFileW((root + L"\\Local State").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
 if (f != INVALID_HANDLE_VALUE) {
  LARGE_INTEGER z; HANDLE m = GetFileSizeEx(f, &z) && z.QuadPart > 0 && z.QuadPart < (64 << 20) ? CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr) : nullptr;
  const char* t = m ? (const char*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : nullptr;
  if (t) {
   const char *end = t + z.QuadPart, *key = "\"info_cache\"", *q = std::search(t, end, key, key + 12);
   if (q != end) { q += 12; while (q < end && (*q == ' ' || *q == ':')) q++; Json j; JsonReader r{q, end}; if (r.Value(j)) for (auto& e : j.o) if (ProfileName(e.first) && IsFolder(root + L"\\" + W(e.first))) { Str n = e.second.GetText("name"); out.push_back({label, exe, e.first, n.empty() ? e.first : n}); } }
   UnmapViewOfFile(t);
  }
  if (m) CloseHandle(m);
  CloseHandle(f);
 }
 if (out.size() == before && IsFolder(root + L"\\Default")) out.push_back({label, exe, "Default", "Profil principal"});
}
struct Browser { const char *name, *key; const wchar_t *exe, *path, *root; bool roaming; };
// key : mot présent dans le nom de la clé du registre où Windows liste les navigateurs installés.
inline const std::vector<Browser>& Browsers() {
 static const std::vector<Browser> list = {{"Brave", "brave", L"brave.exe", L"BraveSoftware\\Brave-Browser\\Application\\brave.exe", L"BraveSoftware\\Brave-Browser\\User Data", false}, {"Chrome", "google chrome", L"chrome.exe", L"Google\\Chrome\\Application\\chrome.exe", L"Google\\Chrome\\User Data", false}, {"Edge", "microsoft edge", L"msedge.exe", L"Microsoft\\Edge\\Application\\msedge.exe", L"Microsoft\\Edge\\User Data", false},
  {"Opera", "opera", L"opera.exe", L"Programs\\Opera\\opera.exe", L"Opera Software\\Opera Stable", true}, {"Vivaldi", "vivaldi", L"vivaldi.exe", L"Vivaldi\\Application\\vivaldi.exe", L"Vivaldi\\User Data", false}, {"Firefox", "firefox", L"firefox.exe", L"Mozilla Firefox\\firefox.exe", L"", false}};
 return list;
}
// Premier programme d'une commande : "C:\x\brave.exe" --option, ou C:\x\brave.exe.
inline Wide ProgramIn(Wide c) { if (!c.empty() && c[0] == '"') { size_t e = c.find(L'"', 1); return e == Wide::npos ? Wide() : c.substr(1, e - 1); } size_t e = c.find(L".exe"); return e == Wide::npos ? c : c.substr(0, e + 4); }
inline Wide RegText(HKEY hive, const Wide& key) { wchar_t v[1024]; DWORD n = sizeof v; return RegGetValueW(hive, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, v, &n) ? Wide() : Wide(v); }
// Le registre d'abord, les dossiers habituels ensuite.
inline Wide FindBrowser(const Browser& b) {
 for (HKEY hive : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) for (auto base : {L"SOFTWARE\\Clients\\StartMenuInternet", L"SOFTWARE\\WOW6432Node\\Clients\\StartMenuInternet"}) {
  HKEY k; if (RegOpenKeyExW(hive, base, 0, KEY_READ, &k)) continue; Wide found; wchar_t name[256];
  for (DWORD i = 0; found.empty(); i++) { DWORD n = 256; if (RegEnumKeyExW(k, i, name, &n, nullptr, nullptr, nullptr, nullptr)) break; Str low = U(name); for (auto& c : low) if (c >= 'A' && c <= 'Z') c += 32; if (low.find(b.key) == Str::npos) continue; Wide p = ProgramIn(RegText(hive, Wide(base) + L"\\" + name + L"\\shell\\open\\command")); if (Exists(p)) found = p; }
  RegCloseKey(k); if (!found.empty()) return found;
 }
 for (HKEY hive : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) { Wide p = ProgramIn(RegText(hive, Wide(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + b.exe)); if (!p.empty() && Exists(p)) return p; }
 wchar_t v[MAX_PATH]; for (auto var : {L"ProgramFiles", L"ProgramFiles(x86)", L"LOCALAPPDATA"}) { DWORD n = GetEnvironmentVariableW(var, v, MAX_PATH); if (n && n < MAX_PATH && Exists(Wide(v) + L"\\" + b.path)) return Wide(v) + L"\\" + b.path; }
 return L"";
}
// Firefox n'est donné que sur demande : l'extension n'existe pas pour lui.
inline std::vector<Profile> FindProfiles(bool all = false) {
 std::vector<Profile> out; wchar_t v[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"APPDATA", v, MAX_PATH); Wide roaming(v, n < MAX_PATH ? n : 0);
 for (auto& b : Browsers()) {
  if (!*b.root && !all) continue;
  Wide exe = FindBrowser(b); if (exe.empty()) continue; if (!*b.root) { out.push_back({b.name, exe, "", "pas compatible"}); continue; }
  size_t before = out.size(); Wide root = (b.roaming ? roaming : P().local) + L"\\" + b.root; ReadProfiles(b.name, exe, root, out);
  if (out.size() == before && b.roaming && IsFolder(root)) out.push_back({b.name, exe, "", "Profil principal"}); // Opera range parfois son profil sans sous-dossier
 }
 return out;
}
// Page seule, sans onglet, dans le profil habituel.
inline bool OpenBrowser(const Wide& exe, const Str& profile, const Str& url) {
 Str args = "\"" + U(exe) + "\""; if (ProfileName(profile)) args += " --profile-directory=\"" + profile + "\""; Str stem = FileStem(exe); args += " --disable-backgrounding-occluded-windows --disable-renderer-backgrounding " + Str(stem == "opera" || stem == "launcher" ? "\"" : "--app=\"") + url + "\""; // Opera n'a pas de page seule : l'extension la crée
 Wide line = W(args); STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi; if (!CreateProcessW(exe.c_str(), &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;
}

// ---------------------------------------------------------------- serveur local, un seul fil, connexions non bloquantes
struct Server {
 enum { Port = 18765, Slots = 40, Streams = 24 };
 struct Conn { SOCKET s = INVALID_SOCKET; Str in; i64 until = 0; bool stream = false; Str sent; }; // stream : source OBS à l'écoute, sent : dernier état écrit
 Str key; CRITICAL_SECTION* lock; Link* link; std::function<void(int, i64, bool)> store;
 Str text[2]; bool ready[2] = {}, live = false; SOCKET listener = INVALID_SOCKET, bell = INVALID_SOCKET; sockaddr_in bellAt{}; Conn c[Slots];
 bool Start() {
  WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return false;
  listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); int one = 1; setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char*)&one, 4);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(Port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  // Relancé juste après sa fermeture : le port de l'autre peut rester pris un court instant. Il est redemandé pendant 1,5 seconde.
  bool taken = bind(listener, (sockaddr*)&a, sizeof a); for (int k = 0; taken && k < 60; k++) { int e = WSAGetLastError(); if (e != WSAEADDRINUSE && e != WSAEACCES) break; Sleep(25); taken = bind(listener, (sockaddr*)&a, sizeof a); }
  if (taken || ::listen(listener, 16)) { closesocket(listener); return false; }
  u_long nb = 1; ioctlsocket(listener, FIONBIO, &nb);
  // La sonnette : un octet envoyé à soi-même réveille le fil du serveur quand un nombre change. Aucune attente active.
  bell = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); bellAt = a; bellAt.sin_port = 0; int z = sizeof bellAt; if (bind(bell, (sockaddr*)&bellAt, sizeof bellAt) || getsockname(bell, (sockaddr*)&bellAt, &z)) { closesocket(bell); closesocket(listener); return false; } ioctlsocket(bell, FIONBIO, &nb);
  HANDLE t = CreateThread(nullptr, 64 << 10, [](void* p) -> DWORD { ((Server*)p)->Loop(); return 0; }, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (t) CloseHandle(t); return t != nullptr;
 }
 void Ring() { if (bell != INVALID_SOCKET) sendto(bell, "!", 1, 0, (sockaddr*)&bellAt, sizeof bellAt); }
 Str State() { EnterCriticalSection(lock); Str t = "{\"version\":\"" + link->appVersion + "\",\"live\":" + Str(live ? "true" : "false") + ",\"ready\":[" + (ready[0] ? "true," : "false,") + (ready[1] ? "true" : "false") + "],\"text\":[\"" + text[0] + "\",\"" + text[1] + "\"]}"; LeaveCriticalSection(lock); return t; }
 // N'écrit que si l'état a changé depuis la dernière fois.
 void Push(Conn& k, const Str& now) { if (k.sent == now) return; Str m = "data: " + now + "\n\n"; if (send(k.s, m.data(), (int)m.size(), 0) == (int)m.size()) k.sent = now; else Close(k); }
 void Close(Conn& k) { closesocket(k.s); k = Conn(); }
 void Loop() {
  for (;;) {
   fd_set r; FD_ZERO(&r); FD_SET(listener, &r); FD_SET(bell, &r); bool any = false; for (auto& k : c) if (k.s != INVALID_SOCKET) { FD_SET(k.s, &r); any |= !k.stream; }
   timeval t{1, 0}; if (select(0, &r, nullptr, nullptr, any ? &t : nullptr) == SOCKET_ERROR) { Sleep(200); continue; }
   if (FD_ISSET(listener, &r)) { SOCKET s = accept(listener, nullptr, nullptr); if (s != INVALID_SOCKET) { Conn* free = nullptr; for (auto& k : c) if (k.s == INVALID_SOCKET) free = &k; if (!free) closesocket(s); else { u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); free->s = s; free->until = Now() + 3000; } } }
   i64 now = Now(); if (FD_ISSET(bell, &r)) { char b[64]; while (recv(bell, b, sizeof b, 0) > 0) {} Str s = State(); for (auto& k : c) if (k.s != INVALID_SOCKET && k.stream) Push(k, s); }
   for (auto& k : c) {
    if (k.s == INVALID_SOCKET) continue;
    if (FD_ISSET(k.s, &r)) {
     char b[2048]; int n = recv(k.s, b, sizeof b, 0);
     if (n <= 0) { if (n == 0 || WSAGetLastError() != WSAEWOULDBLOCK) Close(k); continue; }
     if (k.stream) continue;
     k.in.append(b, n); Str answer; if (!k.in.compare(0, 12, "GET /events ") && k.in.find("\r\n\r\n") != Str::npos) {
      int streams = 0; for (auto& o : c) streams += o.stream; if (streams >= Streams || Header(k.in, "Host") != "127.0.0.1:18765") { Str no = Reply("403 Forbidden", "text/plain", ""); send(k.s, no.data(), (int)no.size(), 0); shutdown(k.s, SD_SEND); Close(k); continue; }
      Str yes = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: keep-alive\r\n\r\nretry: 1000\n\n"; send(k.s, yes.data(), (int)yes.size(), 0); k.in.clear(); k.in.shrink_to_fit(); k.stream = true; Push(k, State()); continue;
     }
     if (Handle(k.in, answer)) { send(k.s, answer.data(), (int)answer.size(), 0); shutdown(k.s, SD_SEND); Close(k); continue; }
    }
    if (!k.stream && (now > k.until || k.in.size() > 14000)) Close(k);
   }
  }
 }
 static Str Header(const Str& head, const char* name) {
  Str want = Str("\r\n") + name + ":"; for (size_t i = 0; i + want.size() <= head.size(); i++) if (!_strnicmp(head.data() + i, want.data(), want.size())) { size_t a = i + want.size(), e = head.find("\r\n", a); while (a < e && head[a] == ' ') a++; Str v = head.substr(a, e - a); while (!v.empty() && v.back() == ' ') v.pop_back(); return v; } return "";
 }
 static Str Reply(const char* status, const char* type, const Str& body, const Str& extra = "") { return Str("HTTP/1.1 ") + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n" + extra + "\r\n" + body; }
 // Faux tant que la requête n'est pas complète.
 bool Handle(const Str& in, Str& out) {
  size_t e = in.find("\r\n\r\n"); if (e == Str::npos) return false;
  Str head = in.substr(0, e + 2); size_t a = head.find(' '), b = a == Str::npos ? a : head.find(' ', a + 1); if (b == Str::npos) { out = Reply("400 Bad Request", "text/plain", ""); return true; }
  Str method = head.substr(0, a), path = head.substr(a + 1, b - a - 1); size_t q = path.find('?'); if (q != Str::npos) path.resize(q);
  if (Header(head, "Host") != "127.0.0.1:18765") { out = Reply("403 Forbidden", "text/plain", ""); return true; }
  Str origin = Header(head, "Origin"), cors;
  if (method == "POST" || method == "OPTIONS") {
   bool ext = ExtensionOrigin(origin), native = path == "/native"; if (ext) cors = "Access-Control-Allow-Origin: " + origin + "\r\n";
   if (method == "OPTIONS") { out = ext && (path == "/ingest" || path == "/bridge") ? Reply("204 No Content", "text/plain", "", cors + "Access-Control-Allow-Methods: POST\r\nAccess-Control-Allow-Headers: Authorization, Content-Type\r\n") : Reply("403 Forbidden", "text/plain", ""); return true; }
   if (!native && path != "/ingest" && path != "/bridge") { out = Reply("404 Not Found", "text/plain", ""); return true; }
   Str auth = Header(head, "Authorization"), from = Header(head, "X-SublyCount-Origin");
   // Une page web ne peut pas utiliser /native : elle envoie toujours Origin.
   if ((native && !origin.empty()) || (!native && !origin.empty() && !ext) || (native && !ExtensionOrigin(from))) { out = Reply("403 Forbidden", "text/plain", ""); return true; }
   if (auth.compare(0, 7, "Bearer ") || !SameSecret(key, auth.substr(7))) { out = Reply("401 Unauthorized", "text/plain", "", cors); return true; }
   int n = atoi(Header(head, "Content-Length").c_str()); if (n < 1 || n > 4096 || !Header(head, "Transfer-Encoding").empty()) { out = Reply("400 Bad Request", "text/plain", "", cors); return true; }
   if (in.size() < e + 4 + n) return false;
   Str body = in.substr(e + 4, n), answer;
   EnterCriticalSection(lock);
   if (path == "/ingest") {
    // Liaison manuelle : l'emplacement choisi dans l'extension est respecté s'il est libre.
    Json m; i64 slot = -1; Str id, url, count; bool ok = ParseJson(body, m); if (ok) { slot = m.GetInt("slot", -1); id = m.GetText("channel"); url = m.GetText("url"); count = m.GetText("count"); }
    if (!ok || slot < 0 || slot > 1 || !IsDigits(count) || (!id.empty() && (!ValidChannel(id) || !StudioUrl(url) || url.find("/channel/" + id + "/") == Str::npos))) out = Reply("400 Bad Request", "text/plain", "", cors);
    else if (id.empty()) { store((int)slot, strtoll(count.c_str(), nullptr, 10), false); answer = "{\"ok\":true}"; }
    else { if (link->ChannelOf((int)slot).empty() && link->SlotOf(id) < 0 && !link->IsIgnored(id)) link->Assign(id, (int)slot, url); m["type"] = Json::Text("count"); answer = link->Process(m.ToText(), Now(), store); }
   } else answer = link->Process(body, Now(), path == "/bridge" ? [](int, i64, bool) {} : store);
   LeaveCriticalSection(lock);
   if (out.empty()) out = Reply("200 OK", "application/json", answer, cors);
   return true;
  }
  if (method != "GET") { out = Reply("405 Method Not Allowed", "text/plain", ""); return true; }
  if (path == "/state") { out = Reply("200 OK", "application/json", State()); return true; }
  for (auto p : {"/overlay", "/scene", "/duo", "/short", "/1", "/2"}) if (path == p) { out = Reply("200 OK", "text/html; charset=utf-8", OverlayPage(path.substr(1), link->appVersion)); return true; }
  out = Reply("404 Not Found", "text/plain", ""); return true;
 }
};
