// Navigateur de test, compilé sous le nom brave.exe : ouvre une fenêtre marquée comme la page Studio. Jamais publié.
#define UNICODE
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DESTROY) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
int WINAPI wWinMain(HINSTANCE i, HINSTANCE a, PWSTR c, int s) {
 (void)a; (void)s; BOOL(WINAPI * dpi)(HANDLE) = (void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"); if (dpi) dpi((HANDLE)-4); // comme un vrai navigateur, sinon l'intégration est refusée
 wchar_t dir[MAX_PATH], path[MAX_PATH + 40], title[200]; GetEnvironmentVariableW(L"SUBLY_ESSAI", dir, MAX_PATH);
 swprintf(path, MAX_PATH + 40, L"%ls\\lancements.txt", dir); FILE* f = _wfopen(path, L"a"); if (f) { fwprintf(f, L"%ls\n", c); fclose(f); }
 if (!wcsstr(c, L"/channel/")) return 0;
 int slot = wcsstr(c, L"UCbbbb") != NULL; char t[80] = {0}; swprintf(path, MAX_PATH + 40, L"%ls\\jeton%d", dir, slot); f = NULL;
 for (int k = 0; k < 400 && !f; k++) { f = _wfopen(path, L"r"); if (!f) Sleep(25); } if (!f) return 1; fgets(t, 64, f); fclose(f);
 swprintf(title, 200, L"[SUBLYCOUNT:%hs] YouTube Studio", t); WNDCLASSW w = {0}; w.lpfnWndProc = P; w.hInstance = i; w.lpszClassName = L"Chrome_WidgetWin_1"; w.hbrBackground = CreateSolidBrush(slot ? RGB(200, 90, 20) : RGB(20, 90, 200)); RegisterClassW(&w);
 if (!CreateWindowExW(0, w.lpszClassName, title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 600, 560, 0, 0, i, 0)) return 2;
 MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) DispatchMessageW(&m); return 0;
}
