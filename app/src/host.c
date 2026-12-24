// sublycount-host.exe : relais entre l'extension du navigateur et SublyCount.
// Le navigateur le lance et lui parle par stdin/stdout. Il transmet chaque message à 127.0.0.1 avec la clé locale, rien d'autre.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define PORT 18765
#define MAX_IN 4096
#define MAX_OUT 65536
static const char Offline[] = "{\"type\":\"ack\",\"state\":\"app_offline\"}", Rejected[] = "{\"type\":\"ack\",\"state\":\"rejected\"}";
static HANDLE in, out;
static char body[MAX_IN], reply[MAX_OUT + 1];

static BOOL ReadAll(void* p, DWORD n) { char* c = p; while (n) { DWORD r; if (!ReadFile(in, c, n, &r, NULL) || !r) return FALSE; c += r; n -= r; } return TRUE; }
static BOOL WriteAll(const void* p, DWORD n) { const char* c = p; while (n) { DWORD r; if (!WriteFile(out, c, n, &r, NULL) || !r) return FALSE; c += r; n -= r; } return TRUE; }
static CRITICAL_SECTION writing;
static BOOL Answer(const char* text, DWORD n) { EnterCriticalSection(&writing); BOOL ok = WriteAll(&n, 4) && WriteAll(text, n); LeaveCriticalSection(&writing); return ok; }
static BOOL ValidOrigin(char* o) {
 size_t n = strlen(o); if (n && o[n - 1] == '/') o[--n] = 0;
 if (n != 51 || strncmp(o, "chrome-extension://", 19)) return FALSE;
 for (size_t i = 19; i < n; i++) if (o[i] < 'a' || o[i] > 'p') return FALSE;
 return TRUE;
}
static BOOL LoadKey(char key[65]) {
 wchar_t path[MAX_PATH + 40]; DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH); if (!size || size >= MAX_PATH) return FALSE;
 wcscat(path, L"\\sublycount\\liaison-locale.txt");
 HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return FALSE;
 DWORD n = 0; BOOL ok = ReadFile(f, key, 64, &n, NULL) && n == 64; CloseHandle(f); key[64] = 0;
 for (int i = 0; ok && i < 64; i++) if (!((key[i] >= '0' && key[i] <= '9') || (key[i] >= 'a' && key[i] <= 'f'))) ok = FALSE;
 return ok;
}
static BOOL SendAll(SOCKET s, const char* p, int n) { while (n) { int r = send(s, p, n, 0); if (r <= 0) return FALSE; p += r; n -= r; } return TRUE; }
// Renvoie le texte de réponse, terminé par zéro.
static const char* Forward(DWORD length, const char* origin) {
 char key[65], head[512]; if (!LoadKey(key)) return Offline;
 SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (s == INVALID_SOCKET) return Offline;
 DWORD wait = 3000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, 4); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&wait, 4);
 struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
 const char* result = Offline;
 if (!connect(s, (struct sockaddr*)&a, sizeof a)) {
  int n = snprintf(head, sizeof head, "POST /native HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nAuthorization: Bearer %s\r\nX-SublyCount-Origin: %s/\r\nContent-Type: application/json\r\nContent-Length: %lu\r\nConnection: close\r\n\r\n", PORT, key, origin, length);
  if (SendAll(s, head, n) && SendAll(s, body, length)) {
   int got = 0, r; while (got < MAX_OUT && (r = recv(s, reply + got, MAX_OUT - got, 0)) > 0) got += r;
   reply[got] = 0; char* data = strstr(reply, "\r\n\r\n");
   if (data && !strncmp(reply, "HTTP/1.1 200", 12)) { data += 4; result = data[0] == '{' ? data : Rejected; }
   else if (data && !strncmp(reply, "HTTP/1.1 4", 10)) result = Rejected;
  }
 }
 closesocket(s); return result;
}
// L'installateur signale cet événement pour libérer le fichier. Le navigateur relance le relais ensuite.
static DWORD WINAPI WaitStop(void* event) { WaitForSingleObject(event, INFINITE); ExitProcess(0); }
// SublyCount signale son démarrage : l'extension est prévenue tout de suite au lieu d'attendre sa prochaine question.
static DWORD WINAPI WaitStart(void* event) { static const char wake[] = "{\"type\":\"wake\"}"; for (;;) { WaitForSingleObject(event, INFINITE); if (!Answer(wake, sizeof wake - 1)) return 0; Sleep(1500); } }
int main(int count, char** args) {
 if (count < 2 || !ValidOrigin(args[1])) return 2;
 in = GetStdHandle(STD_INPUT_HANDLE); out = GetStdHandle(STD_OUTPUT_HANDLE);
 FreeConsole(); // libère la fenêtre console invisible que Windows crée pour chaque relais
 HANDLE stop = CreateEventW(NULL, TRUE, FALSE, L"Local\\sublycountHostStop"); if (stop) CreateThread(NULL, 65536, WaitStop, stop, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
 InitializeCriticalSection(&writing); HANDLE start = CreateEventW(NULL, TRUE, FALSE, L"Local\\sublycountStarted"); if (start) CreateThread(NULL, 65536, WaitStart, start, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
 WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return 4;
 BOOL trimmed = FALSE;
 for (;;) {
  DWORD n; if (!ReadAll(&n, 4)) return 0;   // le navigateur a fermé la liaison
  if (n < 1 || n > 1024 * 1024) return 3;
  const char* text = Rejected;
  if (n > MAX_IN) { while (n) { DWORD part = n > MAX_IN ? MAX_IN : n; if (!ReadAll(body, part)) return 0; n -= part; } }
  else { if (!ReadAll(body, n)) return 0; text = Forward(n, args[1]); }
  if (!Answer(text, (DWORD)strlen(text))) return 0;
  if (!trimmed) { trimmed = TRUE; SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
 }
}
