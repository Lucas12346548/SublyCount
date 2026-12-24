// À lancer sous Windows : vérifie la recherche des navigateurs dans le registre. Usage : navigateurs.exe Chrome Edge Firefox
#include "../src/system.h"
int wmain(int n, wchar_t** a) {
 InitPaths(); int bad = 0; for (auto& b : Browsers()) printf("%-8s %s\n", b.name, U(FindBrowser(b)).c_str());
 for (int i = 1; i < n; i++) for (auto& b : Browsers()) if (U(a[i]) == b.name && FindBrowser(b).empty()) { printf("ABSENT : %s\n", b.name); bad = 1; }
 for (auto& p : FindProfiles(true)) printf("profil : %s, %s\n", p.browser.c_str(), p.title.c_str());
 for (auto& p : FindProfiles()) if (p.browser == "Firefox") bad = 1;
 if (ProgramIn(L"\"C:\\a b\\x.exe\" --o") != L"C:\\a b\\x.exe" || ProgramIn(L"C:\\a b\\x.exe --o") != L"C:\\a b\\x.exe") bad = 1;
 puts(bad ? "ÉCHEC" : "Navigateurs : tout est bon"); return bad;
}
