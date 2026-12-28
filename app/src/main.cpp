// SublyCount : tes abonnés YouTube en direct. Fenêtre principale, comptes, intégration de YouTube Studio.
#include "version.h"
#include "ui.h"
#include "update.h"
#include "notes.h"
#include <commdlg.h>
#define EXTENSION "2.21.0"
enum View { Counter, Preview, Settings };
enum { WM_LIVE = WM_APP + 1, WM_TRAY, WM_SHOWME, WM_UPDATE, WM_READY, TickTimer = 1, FrameTimer, CloseTimer, TrimTimer, UpdateTimer, StartTimer, WakeTimer, NotesTimer };
enum Id { Slot0 = 1, Slot1, Disconnect, Connect, Install, ShowPreview, ObsLinks, UsefulLinks, Update, OpenSettings, AutoStart, Broadcast, Help, More, Extension, NewVersion, History, LanguageButton, Reopen0 = 40, Reopen1, Follow = 50, Pick0, Ok = 60, Cancel, Alt, Copy0 = 70, Open0 = 80 };

struct Source { HWND host = nullptr, win = nullptr; LONG_PTR style = 0; bool external = false, adopted = false, own = false, detached = false, leaving = false; i64 live = 0, opened = 0, launched = 0, tried = 0, shown = 0, again = 0; int tries = 0; Str browser, profile, error, log, last, lastNote; i64 lastAt = 0; };
struct App {
 HWND h = nullptr; Screen ui; NotesPanel notes; bool notesDue = false; CRITICAL_SECTION lock; Link link; Server server; SourceFilter filter[2]; struct { i64 n = -1, at = 0; } ext[2];
 Source src[2]; DayCount day[2]; Json session; View view = Counter; int slot = 0; bool autoStart = true, casting = false, paused = false, closing = false, serverOk = false, prompting = false, saveSession = false; bool linked = false; int closeStep = 0; i64 started = 0, woke = 0; bool timed[2] = {}; int opening = 0; HANDLE wake = nullptr; Str version; UINT taskbar = 0;
 struct { int state = 0; bool asked = false; i64 found = 0, percent = 0, since = 0; } update; // state : 0 rien, 1 recherche, 2 disponible, 3 à jour, 4 échec, 5 téléchargement
} A;
struct Hold { Hold() { EnterCriticalSection(&A.lock); } ~Hold() { LeaveCriticalSection(&A.lock); } };

static void Log(int i, const Str& t) {
 if (A.src[i].log == t) return; A.src[i].log = t; Wide f = P().data + L"\\journal.txt"; WIN32_FILE_ATTRIBUTE_DATA d; if (GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &d) && d.nFileSizeLow > 60000) DeleteFileW(f.c_str());
 HANDLE x = CreateFileW(f.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr); if (x == INVALID_HANDLE_VALUE) return; SYSTEMTIME s; GetLocalTime(&s); char b[24]; snprintf(b, sizeof b, "%02d/%02d ", s.wDay, s.wMonth); Str line = b + Clock(Now(), true) + " · " + T("account.name", {std::to_string(i + 1)}) + " · " + t + "\r\n"; DWORD n; WriteFile(x, line.data(), (DWORD)line.size(), &n, nullptr); CloseHandle(x);
}
// ---------------------------------------------------------------- réglages
static Json& Saved(int i) { Json& s = A.session["Sources"]; s.type = Json::Array; while (s.a.size() < 2) s.a.push_back(Json::Map()); return s.a[i]; }
static void SaveSession() {
 A.session["AutoStart"] = Json::Flag(A.autoStart); A.session["ObsPaused"] = Json::Flag(A.paused); A.session["Shown"] = Json::Num(A.slot);
 for (int i = 0; i < 2; i++) { Json& j = Saved(i); j["External"] = Json::Flag(A.src[i].external); j["BrowserExecutable"] = Json::Text(A.src[i].browser); j["ChromeProfile"] = Json::Text(A.src[i].profile); j["LastSubscriber"] = Json::Text(A.src[i].last); j["LastSubscriberAt"] = Json::Num(A.src[i].lastAt); j["LastCount"] = Json::Text(A.src[i].external && A.day[i].last >= 0 ? std::to_string(A.day[i].last) : ""); }
 SaveJson(P().data + L"\\session-comptes.json", A.session); A.saveSession = false;
}
static void SaveDay() { Json j = Json::List(); for (auto& d : A.day) j.a.push_back(d.Save()); SaveJson(P().data + L"\\bilan-jour.json", j); }
static void SaveLink() { Json j; { Hold x; if (!A.link.dirty) return; A.link.dirty = false; j = A.link.Save(); } SaveJson(P().data + L"\\extension.json", j); }
static void LoadAll() {
 Json j; if (LoadJson(P().data + L"\\extension.json", j)) A.link.Load(j);
 if (LoadJson(P().data + L"\\bilan-jour.json", j)) for (size_t i = 0; i < 2 && i < j.a.size(); i++) A.day[i].Load(j.a[i]);
 if (LoadJson(P().data + L"\\session-comptes.json", A.session)) { A.notesDue = true; A.autoStart = A.session.GetBool("AutoStart", true); A.paused = A.session.GetBool("ObsPaused"); A.slot = A.session.GetInt("Shown") == 1; for (int i = 0; i < 2; i++) { Json& s = Saved(i); A.src[i].external = s.GetBool("External"); A.src[i].browser = s.GetText("BrowserExecutable"); A.src[i].profile = s.GetText("ChromeProfile"); A.src[i].last = CleanName(s.GetText("LastSubscriber")); A.src[i].lastAt = s.GetInt("LastSubscriberAt"); } }
 else { A.session = Json::Map(); A.session["NotesSeen"] = Json::Text(APP_VERSION); A.saveSession = true; } // première installation : aucune mise à jour à présenter
 for (int i = 0; i < 2; i++) if (A.src[i].external) A.link.token[i] = RandomHex(16);
}
static Str ChannelOf(int i) { Hold x; return A.link.ChannelOf(i); }
static bool Silent() { Hold x; return Now() - A.link.seen > 30000; }
static bool Fresh(int i) { return Now() - A.src[i].live < 15000; }
static bool Late(int i) { return A.src[i].external && !Fresh(i) && Now() - std::max({A.started, A.woke, A.src[i].live, A.src[i].opened}) > 20000; }
static bool Offline() { Hold x; return A.link.offline && Now() - A.link.seen < 30000; }
static bool Expired(int i) { Hold x; return A.src[i].external && A.link.expired[i]; }
static void Publish() { { Hold x; for (int i = 0; i < 2; i++) { A.server.ready[i] = A.src[i].external && A.day[i].last >= 0; A.server.text[i] = A.server.ready[i] ? Grouped(A.day[i].last) : ""; } A.server.live = A.casting && !A.closing; } A.server.Ring(); }

// ---------------------------------------------------------------- notes de version
// NotesSeen, dans les réglages : dernière version présentée. Première installation : rien à présenter, la version est seulement retenue.
static void MarkNotesSeen() { Json& s = A.session["NotesSeen"]; if (NoteNumber(s.s) >= NoteNumber(APP_VERSION)) return; s = Json::Text(APP_VERSION); SaveSession(); }
static void ShowNewNotes() {
 if (!A.notesDue || A.closing || A.prompting || A.view == Preview || A.notes.open || Dialog::Current() || !IsWindowVisible(A.h) || IsIconic(A.h) || !IsWindowEnabled(A.h)) return;
 A.notesDue = false; i64 seen = NoteNumber(A.session.GetText("NotesSeen")), now = NoteNumber(APP_VERSION); if (seen >= now) return;
 auto v = UnseenNotes(ReadNotes(NotesPanel::ReadFile()), seen, now); MarkNotesSeen(); // retenue avant l'affichage : jamais deux fois, même si le logiciel est coupé
 if (v.empty()) return; A.notes.since = seen; Log(0, T("log.notes", {APP_VERSION})); A.notes.Show(v, false);
}

// ---------------------------------------------------------------- page Studio dans la fenêtre
static bool BrowserWindow(HWND h) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return false; wchar_t b[1024]; DWORD n = 1024; bool ok = QueryFullProcessImageNameW(p, 0, b, &n); CloseHandle(p); if (!ok) return false; Str s = FileStem(b); return s == "brave" || s == "chrome" || s == "msedge" || s == "chromium" || s == "vivaldi" || s == "opera"; }
struct Search { Str token; HWND found; bool all; };
static BOOL CALLBACK FindMarked(HWND h, LPARAM p) {
 Search* s = (Search*)p; wchar_t b[256]; int n = GetWindowTextW(h, b, 256); if (n < 40 || b[0] != '[') return TRUE; Str t = U(Wide(b, n));
 if ((t.compare(0, s->token.size() + 13, "[SUBLYCOUNT:" + s->token + "]") && t.compare(0, s->token.size() + 10, "[WELLOXX:" + s->token + "]")) || !BrowserWindow(h)) return TRUE;
 if (s->all) { PostMessageW(h, WM_CLOSE, 0, 0); return TRUE; } s->found = h; return FALSE;
}
static void Place(int i) { Source& s = A.src[i]; if (!s.adopted || !IsWindow(s.win)) return; RECT r; GetClientRect(s.host, &r); int side = 0, bar = 0; if (s.own) { HDC d = GetDC(s.host); int dpi = GetDeviceCaps(d, LOGPIXELSX); ReleaseDC(s.host, d); side = MulDiv(7, dpi, 96); bar = MulDiv(30, dpi, 96); } MoveWindow(s.win, -side, -bar, r.right + side * 2, r.bottom + bar + side, TRUE); }
static void Release(int i) {
 Source& s = A.src[i]; if (!s.adopted) return; s.adopted = false;
 if (IsWindow(s.win)) { SetParent(s.win, nullptr); SetWindowLongPtrW(s.win, GWL_STYLE, s.style); SetWindowPos(s.win, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE); MoveWindow(s.win, 80 + i * 50, 80 + i * 40, 1100, 760, TRUE); } s.win = nullptr;
}
static Str Attach(int i, HWND w, bool own) {
 Source& s = A.src[i];
 typedef DPI_AWARENESS_CONTEXT(WINAPI * Get)(HWND); typedef BOOL(WINAPI * Same)(DPI_AWARENESS_CONTEXT, DPI_AWARENESS_CONTEXT); HMODULE u = GetModuleHandleW(L"user32.dll"); auto get = (Get)(void*)GetProcAddress(u, "GetWindowDpiAwarenessContext"); auto same = (Same)(void*)GetProcAddress(u, "AreDpiAwarenessContextsEqual");
 if (get && same && !same(get(w), get(s.host))) return "window.dpi";
 s.style = GetWindowLongPtrW(w, GWL_STYLE); ShowWindow(w, SW_SHOWNOACTIVATE); SetWindowLongPtrW(w, GWL_STYLE, (s.style & ~(LONG_PTR)(WS_CAPTION | WS_THICKFRAME | WS_POPUP)) | WS_CHILD); SetParent(w, s.host);
 if (GetParent(w) != s.host) { DWORD e = GetLastError(); SetWindowLongPtrW(w, GWL_STYLE, s.style); return "window.refused " + std::to_string(e); }
 SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE); s.win = w; s.adopted = true; s.own = own; if (!s.launched) s.launched = Now(); /* ouverte par l'extension ou à la main : à rouvrir aussi si le navigateur se ferme */ Place(i); ShowWindow(w, SW_SHOWNA); return "";
}
// Un état gardé en mémoire est un code, « clé valeur » : il change de langue avec le reste. L'extension envoie les siens sous cette forme.
static Str Told(const Str& e) { if (e.compare(0, 6, "stage.") && e.compare(0, 7, "window.")) return e; size_t c = e.find(' '); return T(e.substr(0, c).c_str(), {c == Str::npos ? Str() : e.substr(c + 1)}); }
static Str Stage(int i) {
 Hold x; if (A.link.ChannelOf(i).empty()) return T("stage.noChannel"); if (A.link.client.empty()) return T("extension.missing"); if (A.link.client != EXTENSION) return T("stage.update", {A.link.client}); const Str& e = A.link.embed[i];
 return e.empty() ? T("stage.waiting") : Told(e);
}
static void Adopt(int i) {
 Source& s = A.src[i]; if (!s.external || s.detached || s.leaving) return; if (s.adopted) { if (IsWindow(s.win)) return; s.adopted = false; s.win = nullptr; }
 if (Now() - s.tried < 45) return; s.tried = Now(); Search q; { Hold x; q = {A.link.token[i], nullptr, false}; } if (q.token.empty()) return; EnumWindows(FindMarked, (LPARAM)&q);
 if (!q.found) { Log(i, T("log.notFound", {Stage(i)})); return; }
 Str e = Attach(i, q.found, true); s.error = e; if (e.empty()) { Log(i, T("log.embedded")); InvalidateRect(s.host, nullptr, TRUE); } else { s.detached = true; Log(i, Told(e)); }
}
static bool Open(int i) {
 Source& s = A.src[i]; s.detached = false; s.error.clear(); s.tried = 0;
 if (s.adopted && IsWindow(s.win)) return true;
 Str c = ChannelOf(i); Wide exe = W(s.browser); if (!Exists(exe)) return false; s.opened = s.launched = Now(); Log(i, T("log.browser"));
 return OpenBrowser(exe, s.profile, c.empty() ? "https://studio.youtube.com/" : UrlFor(c));
}

// ---------------------------------------------------------------- écrans
static Str StateText(int i, COLORREF& c) {
 Source& s = A.src[i]; c = Amber; if (!s.external) { c = Muted; return T("status.off"); } if (Expired(i)) return T("status.expired"); if (Offline()) return T("status.offline"); if (s.again) return T("status.browserBack", {std::to_string(std::max<i64>(1, (s.again - Now() + 999) / 1000))}); if (Fresh(i)) { c = Green; return T(A.casting ? "status.live" : A.paused ? "status.paused" : "status.on"); }
 if (!Late(i)) return T("status.updating"); if (Silent()) return T("status.noExtension"); return T(ChannelOf(i).empty() ? "status.openCounter" : "status.waitPage");
}
static void PlaceHosts(int w, int h) { for (int i = 0; i < 2; i++) { bool on = A.view == Preview && i == A.slot; RECT r; GetWindowRect(A.src[i].host, &r); int cw = on ? w - 56 : 804, ch = on ? h - 162 : 398, x = on ? 28 : w + 200 + i * (cw + 50), y = on ? 82 : 0; POINT p{r.left, r.top}; ScreenToClient(A.h, &p); if (p.x == x && p.y == y && r.right - r.left == cw && r.bottom - r.top == ch) continue; MoveWindow(A.src[i].host, x, y, cw, ch, TRUE); Place(i); } }
static bool Outdated() { Hold x; return Now() - A.link.seen < 30000 && !A.link.client.empty() && A.link.client != EXTENSION && Now() - A.started > 20000; }
static Str SettingState(int i) {
 Source& s = A.src[i]; if (!s.external) return T("settings.notYet"); if (!s.error.empty()) return Told(s.error); if (Expired(i)) return T("settings.expired"); if (Offline()) return T("settings.offline"); if (Fresh(i)) return T(s.adopted ? "settings.fine" : "settings.noPage", {Clock(s.live, true)}); return T(Late(i) ? "settings.pageClosed" : "settings.opening");
}
static Str Seen(i64 at) {
 SYSTEMTIME t = LocalOf(at), n = LocalOf(Now()); if (t.wDay == n.wDay && t.wMonth == n.wMonth && t.wYear == n.wYear) return T("stats.seenToday", {Clock(at, false)});
 char d[8], m[8]; snprintf(d, sizeof d, "%02d", t.wDay % 100); snprintf(m, sizeof m, "%02d", t.wMonth % 100); const Str& all = T("common.months"); size_t a = 0; for (int k = 1; k < t.wMonth; k++) a = all.find(',', a) + 1; return T("stats.seenDay", {d, m, all.substr(a, all.find(',', a) - a)});
}
static Str Subscribers(i64 n) { return T("counter.subscribers", {Grouped(n)}); }
static Str AccountLine(int i, bool shown) { Str k = std::to_string(i + 1); return shown ? T("account.withCount", {k, Subscribers(A.day[i].last)}) : T("account.name", {k}); }
// Langue : « auto » suit Windows, sinon le code choisi à la main. Clé Language des réglages.
static bool AutoLanguage() { return LanguageNamed(A.session.GetText("Language")) < 0; }
static int WindowsLanguage() { return LanguageOfWindows(GetUserDefaultUILanguage()); }
static Str LanguageLine() { const Str& n = T("language.name"); return !AutoLanguage() ? T("language.manual", {n}) : T(WindowsLanguage() < 0 ? "language.default" : "language.following", {n}); }
static bool ApplyLanguage() { int now = AllTexts().now, want = AutoLanguage() ? std::max(0, WindowsLanguage()) : LanguageNamed(A.session.GetText("Language")); if (!AllTexts().list.empty() && now == want) return false; AllTexts().Use(want); return true; }
static void Refresh() {
 if (A.closing) return; RECT rc; GetClientRect(A.h, &rc); int w = rc.right, h = rc.bottom, m = 28, i = A.slot; if (w < 400) return;
 Source& s = A.src[i]; DayCount& d = A.day[i]; bool linked = s.external, live = linked && Fresh(i), has = linked && d.last >= 0, late = Late(i), signin = Expired(i), ask = (!linked || late || signin) && !s.leaving, quiet = Silent();
 std::vector<Item> v; v.reserve(24); Str day = Today(); COLORREF c; Str st = StateText(i, c); int right = w - m - (linked ? 142 : 0), left = right - 200 - m - 16, foot = h - m - 34, top = 82, bottom = foot - 18;
 v.push_back({Logo, Rc(m, 22, 44, 44)}); v.push_back(Txt(m + 56, 18, left - 56, 28, A.view == Settings ? T("menu.settings") : A.view == Preview && has ? Subscribers(d.last) : T("app.title"), 20, Text, Bold)); v.push_back(Txt(m + 56, 46, left - 56, 22, "● " + st, 13, c));
 for (int k = 0; k < 2; k++) v.push_back(Btn(Slot0 + k, right - 200 + k * 104, 24, 96, 36, T("account.name", {std::to_string(k + 1)}), k == i ? (int)Primary : 0)), v.back().size = 13;
 if (linked && !s.leaving) v.push_back(Btn(Disconnect, w - m - 126, 24, 126, 36, T("account.disconnect")));
 if (A.view == Counter) {
  if (has) {
   int cards = bottom - 100, end = cards - (ask ? 74 : 16), gap = 14, cw = (w - m * 2 - gap * 2) / 3; v.push_back({Number, Rc(m, top - 4, w - m * 2, std::max(80, end - top - 30)), "", (int)A.ui.number.to}); v.push_back(Txt(m, end - 32, w - m * 2, 26, s.live ? T(live ? "counter.exactAt" : "counter.exactLast", {Clock(s.live, true)}) : T(linked && !late && !signin ? "counter.knownUpdating" : "counter.known"), 15, Muted, Center));
   i64 x = d.ChangeOn(day), gained = d.day == day ? d.gained : 0; Item a{Stat, Rc(m, cards, cw, 100), T("stats.today") + "\n" + Str(x > 0 ? "+" : x < 0 ? "−" : "") + Grouped(std::llabs(x)) + "\n" + (d.day != day ? T("stats.firstRead") : d.from ? T("stats.since", {Clock(d.from, false)}) : Str())}; a.color = x > 0 ? Green : x < 0 ? Amber : Text; v.push_back(a);
   Item b{Stat, Rc(m + cw + gap, cards, cw, 100), T("stats.gained") + "\n" + Grouped(gained) + "\n" + T("stats.gainedText")}; b.color = gained ? Red : Text; v.push_back(b);
   Str when = s.last.empty() ? (T(s.lastNote == "vide" ? "stats.lastNone" : s.lastNote == "introuvable" ? "stats.lastMissing" : "stats.lastSearch")) : s.lastAt ? Seen(s.lastAt) : T("stats.lastPublic");
   Item l{Stat, Rc(m + (cw + gap) * 2, cards, w - m * 2 - (cw + gap) * 2, 100), T("stats.last") + "\n" + (s.last.empty() ? Str("–") : s.last) + "\n" + when}; l.color = s.last.empty() ? Muted : Text; v.push_back(l);
   if (ask) { int two = quiet ? 90 : 0; v.push_back(Btn(Connect, w / 2 - 150 - two, cards - 62, 300, 48, T(signin ? "account.signInAgain" : "account.reopen"), Primary)); if (quiet) v.push_back(Btn(Install, w / 2 + 76, cards - 56, 180, 36, T("account.installExtension"))); }
  } else {
   int y = (top + bottom) / 2 - 110; v.push_back(Txt(m, y, w - m * 2, 44, T(linked ? "counter.waiting" : "counter.start"), 30, Text, Bold | Center)); v.push_back(Txt(m + 20, y + 52, w - m * 2 - 40, 44, T(linked ? "counter.waitingText" : "counter.startText"), 15, Muted, Center | Wrap));
   if (ask) { v.push_back(Btn(Connect, w / 2 - 160, y + 112, 320, 52, T(signin ? "account.signInAgain" : linked ? "account.reopen" : "account.connectGoogle"), Primary)); if (quiet) v.push_back(Btn(Install, w / 2 - 95, y + 178, 190, 34, T("account.installExtension"))); }
  }
 } else if (A.view == Settings) {
  // Une ligne par réglage : ce que ça fait, puis le bouton ou l'interrupteur.
  int y = top + 2, row = std::min(66, (foot - 8 - y) / 7), bw = 150, up = (row - 8 - 42) / 2; /* sept lignes : plus serrées quand la fenêtre est petite */ auto line = [&](const Str& name, const Str& what, int id, const Str& button, int sw = -1) { v.push_back({Box, Rc(m, y, w - m * 2, row - 8), "", 13, Card}); v.push_back(Txt(m + 18, y + up, w - m * 2 - bw - 60, 22, name, 15, Text, Bold)); v.push_back(Txt(m + 18, y + up + 22, w - m * 2 - bw - 60, 20, what, 13, Muted)); if (sw >= 0) v.push_back({Switch, Rc(w - m - 18 - 52, y + (row - 8 - 28) / 2, 52, 28), "", sw, Text, 0, id}); else if (!button.empty()) v.push_back(Btn(id, w - m - 18 - bw, y + (row - 8 - 34) / 2, bw, 34, button, OnCard)); y += row; };
  line(T("settings.autoOpen"), T("settings.autoOpenText"), AutoStart, "", A.autoStart);
  line(T("settings.obs"), T(A.paused ? "settings.obsOff" : "settings.obsOn"), Broadcast, "", !A.paused);
  for (int k = 0; k < 2; k++) line(AccountLine(k, A.src[k].external && A.day[k].last >= 0), SettingState(k), Reopen0 + k, T(!A.src[k].external ? "common.connect" : A.src[k].adopted ? "settings.viewPage" : "settings.reopenPage"));
  Str ver; { Hold x; ver = A.link.client; } bool ok = !quiet && ver == EXTENSION; line(T("settings.extension"), T(quiet ? "settings.extensionOff" : ok ? "settings.extensionOk" : "settings.extensionOld"), Extension, T(quiet ? "common.install" : ok ? "settings.check" : "settings.updateNow"));
  { int u = A.update.state, at = y; line(T("update.title"), u == 1 ? T("update.searching") : u == 2 ? T("update.available", {VersionName(A.update.found)}) : u == 3 ? T("update.latest", {APP_VERSION}) : u == 4 ? T("update.failed") : u == 5 ? T("update.downloading", {std::to_string(A.update.percent)}) : T("update.version", {APP_VERSION}), NewVersion, !UpdatesOn() || u == 1 || u == 5 ? Str() : T(u == 2 ? "common.install" : "update.search")); v.push_back(Btn(History, w - m - 18 - bw - 10 - 206, at + (row - 8 - 34) / 2, 206, 34, T("notes.history"), OnCard)); }
  { int at = y; line(T("settings.language"), LanguageLine(), LanguageButton, T("language.change")); v.push_back({Flag, Rc(w - m - 18 - bw - 44, at + (row - 8 - 20) / 2, 30, 20), "", AllTexts().now}); }
  v.push_back(Btn(Help, m + 160 + 120, foot, 100, 34, T("menu.help"))); v.push_back(Btn(More, m + 390, foot, 130, 34, T("menu.troubleshoot")));
 }
 v.push_back(Btn(ShowPreview, m, foot, 150, 34, T(A.view == Preview ? "menu.previewClose" : "menu.preview"))); v.push_back(Btn(ObsLinks, m + 160, foot, 110, 34, T("menu.obs"))); if (A.view != Settings) { v.push_back(Btn(UsefulLinks, m + 280, foot, 110, 34, T("menu.useful"))); if (Outdated()) { v.push_back(Btn(Update, m + 400, foot, 226, 34, T("settings.updateExtension"), Primary)); v.back().size = 14; } else if (A.update.state == 2 || A.update.state == 5) { v.push_back(Btn(NewVersion, m + 400, foot, 226, 34, A.update.state == 5 ? T("update.downloadingShort", {std::to_string(A.update.percent)}) : T("update.installThis", {VersionName(A.update.found)}), Primary)); v.back().size = 14; } }
 v.push_back(Btn(OpenSettings, w - m - 170, foot, 170, 34, T(A.view == Settings ? "menu.back" : "menu.settings")));
 PlaceHosts(w, h); A.ui.Put(v); if (A.notes.open && (w != A.notes.cw || h != A.notes.ch)) A.notes.Layout(); if (Dialog::Current() && Dialog::Current()->refresh) Dialog::Current()->refresh();
}
static void SetView(View v) { bool left = A.view == Preview && v != Preview; A.view = v; Refresh(); if (left) SetTimer(A.h, TrimTimer, 1500, nullptr); } // aperçu fermé : la mémoire est rendue à Windows

// ---------------------------------------------------------------- comptes
static void Link1(int i, const Str& channel, const Str& url) { Source& s = A.src[i]; s.external = true; s.detached = false; s.error.clear(); s.live = 0; s.last.clear(); s.lastNote.clear(); s.lastAt = 0; { Hold x; if (!channel.empty()) A.link.Assign(channel, i, url); else A.link.Forget(i); A.link.token[i] = RandomHex(16); A.link.embed[i].clear(); A.link.expired[i] = false; A.filter[i].Reset(); A.ext[i] = {}; } s.tries = 0; s.again = 0; A.started = Now(); SaveLink(); SaveSession(); Publish(); }
static void ConnectDialog(int i) {
 std::vector<Profile> list = FindProfiles(true); if (list.empty()) { Say(A.h, T("connect.noBrowser")); return; }
 Dialog d; d.Create(A.h, T("connect.title", {std::to_string(i + 1)}), 560, 330); std::vector<Item> v = {Txt(28, 24, 504, 24, T("connect.browser")), Txt(28, 108, 504, 24, T("connect.channel")), Txt(28, 172, 504, 56, T("connect.channelText"), 13, Muted, Wrap), Btn(Ok, 28, 246, 200, 50, T("common.connect"), Primary), Btn(Cancel, 242, 253, 120, 36, T("common.cancel"))}; d.Put(v);
 HWND box = d.List(28, 52, 504); int pick = 0; for (size_t k = 0; k < list.size(); k++) { SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)W(list[k].browser + " · " + list[k].title).c_str()); if (U(list[k].exe) == A.src[i].browser && list[k].folder == A.src[i].profile) pick = (int)k; } SendMessageW(box, CB_SETCURSEL, pick, 0);
 Str known = ChannelOf(i); d.Edit(28, 136, 504, known, false); Str channel;
 d.click = [&](int id) { if (id == Cancel) { d.done = true; return; } Str t = d.TextOf(1); while (!t.empty() && t.back() == ' ') t.pop_back(); channel = ChannelIn(t); if (!t.empty() && channel.empty()) { Say(d.h, T("connect.badId"), MB_ICONINFORMATION, T("connect.badIdTitle")); return; } pick = (int)SendMessageW(box, CB_GETCURSEL, 0, 0); if (pick >= 0 && list[pick].browser == "Firefox") { Say(d.h, T("connect.firefox"), MB_ICONINFORMATION, T("connect.firefoxTitle")); return; } d.result = 1; d.done = true; };
 if (!d.Run(Ok) || pick < 0) return; A.src[i].browser = U(list[pick].exe); A.src[i].profile = list[pick].folder; Link1(i, channel, channel.empty() ? "" : UrlFor(channel)); if (!Open(i)) Say(A.h, T("connect.openFailed"), MB_ICONWARNING); Refresh();
}
static void ConnectOrOpen(int i) { A.src[i].tries = 0; A.src[i].again = 0; if (Expired(i) && A.src[i].adopted && IsWindow(A.src[i].win)) { A.slot = i; A.ui.number.Show(A.day[i].last); SetView(Preview); return; } if (!A.src[i].external) { A.slot = i; ConnectDialog(i); return; } if (!Open(i)) { Say(A.h, T("connect.browserLost")); ConnectDialog(i); } Refresh(); }
static HWND leavingWindow[2];
static void DisconnectAccount(int i) {
 Source& s = A.src[i]; if (s.leaving || Say(A.h, T("account.disconnectAsk", {std::to_string(i + 1)}), MB_YESNO | MB_ICONQUESTION, T("account.disconnect")) != IDYES) return;
 { Hold x; Str c = A.link.ChannelOf(i); A.link.token[i].clear(); A.link.embed[i].clear(); A.link.Forget(i); if (!c.empty() && A.link.SlotOf(c) < 0) A.link.Ignore(c, false); A.filter[i].Reset(); A.ext[i] = {}; }
 leavingWindow[i] = s.adopted && s.own ? s.win : nullptr; s.external = false; s.detached = true; s.leaving = true; s.live = 0; s.opened = Now(); s.browser.clear(); s.profile.clear(); s.last.clear(); s.lastNote.clear(); s.lastAt = 0; Saved(i) = Json::Map(); A.day[i] = DayCount(); if (i == A.slot) A.ui.number.Show(-1); if (A.view == Preview) A.view = Counter; SaveLink(); SaveDay(); SaveSession(); Publish(); Refresh();
}
static void AskChannel() {
 Link::Pending p; { Hold x; bool any = false; for (auto& q : A.link.pending) if (!q.prompted) { q.prompted = true; p = q; any = true; break; } if (!any) return; } A.prompting = true; ShowWindow(A.h, IsIconic(A.h) ? SW_RESTORE : SW_SHOW);
 Dialog d; d.Create(A.h, T("channel.title"), 560, 220); Str found = IsDigits(p.count) ? T("channel.foundCount", {Subscribers(strtoll(p.count.c_str(), nullptr, 10))}) : T("channel.found"); std::vector<Item> v = {Txt(28, 24, 504, 28, found, 16, Text, Bold), Txt(28, 60, 504, 50, T("channel.text"), 13, Muted, Wrap), Btn(Ok, 28, 136, 150, 48, T("account.name", {"1"}), Primary), Btn(Alt, 192, 136, 150, 48, T("account.name", {"2"}), Primary), Btn(Cancel, 356, 142, 176, 36, T("channel.ignore"))}; d.Put(v); d.click = [&](int id) { d.result = id; d.done = true; }; int r = d.Run();
 if (r == Ok || r == Alt) { int i = r == Alt; if (A.src[i].adopted) Release(i); if (A.src[i].browser.empty()) { auto l = FindProfiles(); if (!l.empty()) { A.src[i].browser = U(l[0].exe); A.src[i].profile = l[0].folder; } } Link1(i, p.id, p.url); A.slot = i; A.ui.number.Show(A.day[i].last); } else { Hold x; A.link.Ignore(p.id, r == Cancel); } SaveLink(); A.prompting = false; Refresh();
}

// ---------------------------------------------------------------- fenêtres secondaires
static void ExtensionDialog() {
 Dialog d; d.Create(A.h, T("settings.extension"), 640, 392); Wide folder = P().data + L"\\Extension";
 d.refresh = [&] { Str ver; bool on; { Hold x; ver = A.link.client; on = Now() - A.link.seen < 20000; } bool ok = on && ver == EXTENSION; std::vector<Item> v = {Txt(28, 20, 584, 28, ok ? T("extension.ready") : on ? T("extension.old", {ver, EXTENSION}) : T("extension.missing"), 18, ok ? Green : Amber, Bold), Txt(28, 58, 584, 190, T("extension.guide"), 14, Text, Wrap), Btn(Ok, 28, 262, 286, 48, T("extension.openPage"), Primary), Btn(Copy0, 326, 262, 286, 48, T(d.result == 7 ? "extension.pathCopied" : "extension.copyPath"), Primary), Btn(Alt, 28, 330, 180, 34, T("extension.openFolder")), Btn(Cancel, 492, 330, 120, 34, T("common.close"))}; d.Put(v); };
 d.click = [&](int id) {
  if (id == Cancel) d.done = true; else if (id == Copy0) { if (CopyText(d.h, U(folder))) d.result = 7; d.refresh(); } else if (id == Alt) OpenLink(d.h, folder);
  else { Source* s = nullptr; for (auto& x : A.src) if (!x.browser.empty()) { s = &x; break; } Wide exe; Str prof; if (s) { exe = W(s->browser); prof = s->profile; } else { auto l = FindProfiles(); if (!l.empty()) { exe = l[0].exe; prof = l[0].folder; } } if (exe.empty()) return; Str n = FileStem(exe), scheme = n == "brave" ? "brave" : n == "msedge" ? "edge" : n == "vivaldi" ? "vivaldi" : n == "opera" || n == "launcher" ? "opera" : "chrome"; Wide a = W((ProfileName(prof) ? "--profile-directory=\"" + prof + "\" " : Str()) + scheme + "://extensions"); ShellExecuteW(d.h, L"open", exe.c_str(), a.c_str(), nullptr, SW_SHOWNORMAL); }
 }; d.Run();
}
static bool LoadPicture(Dialog& d, const Wide& file, int w, int h) {
 // GDI+ n'est chargé que pour cet aperçu, puis libéré.
 HMODULE g = LoadLibraryW(L"gdiplus.dll"); if (!g) return false; struct In { UINT32 v; void* cb; BOOL a, b; } in{1, nullptr, FALSE, FALSE}; ULONG_PTR tok = 0; void *img = nullptr, *gr = nullptr; bool ok = false;
#define F(name, ...) auto name = (int(WINAPI*)(__VA_ARGS__))(void*)GetProcAddress(g, #name)
 F(GdiplusStartup, ULONG_PTR*, In*, void*); F(GdipLoadImageFromFile, LPCWSTR, void**); F(GdipCreateBitmapFromScan0, int, int, int, int, BYTE*, void**); F(GdipGetImageGraphicsContext, void*, void**); F(GdipSetInterpolationMode, void*, int); F(GdipDrawImageRectI, void*, void*, int, int, int, int); F(GdipDeleteGraphics, void*); F(GdipDisposeImage, void*); auto stop = (void(WINAPI*)(ULONG_PTR))(void*)GetProcAddress(g, "GdiplusShutdown");
#undef F
 if (GdiplusStartup && !GdiplusStartup(&tok, &in, nullptr)) { d.picture.assign(w * h * 4, 0); void* bmp = nullptr; if (!GdipLoadImageFromFile(file.c_str(), &img)) { if (!GdipCreateBitmapFromScan0(w, h, w * 4, 0x26200A, d.picture.data(), &bmp)) { if (!GdipGetImageGraphicsContext(bmp, &gr)) { GdipSetInterpolationMode(gr, 7); ok = !GdipDrawImageRectI(gr, img, 0, 0, w, h); GdipDeleteGraphics(gr); } GdipDisposeImage(bmp); } GdipDisposeImage(img); } stop(tok); } FreeLibrary(g); d.pw = w; d.ph = h; return ok;
}
static void SavePicture(Dialog& d, const Wide& from) {
 wchar_t f[1024], start[MAX_PATH] = L""; DWORD n = sizeof start; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders", L"My Pictures", RRF_RT_REG_SZ, nullptr, start, &n)) start[0] = 0;
 OPENFILENAMEW o{sizeof o}; o.hwndOwner = d.h; wcscpy(f, W(T("links.fileName")).c_str()); Wide kind = W(T("links.saveFilter")) + Wide(L"\0*.png\0", 7), ask = W(T("links.saveTitle")); o.lpstrFilter = kind.c_str(); o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrInitialDir = start[0] ? start : nullptr; o.lpstrTitle = ask.c_str(); o.lpstrDefExt = L"png"; o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
 if (!GetSaveFileNameW(&o)) return; if (_wcsicmp(f, from.c_str()) && !CopyFileW(from.c_str(), f, FALSE)) { Say(d.h, T("links.saveRefused"), MB_ICONWARNING, T("links.saveRefusedTitle")); return; } d.result = 9; d.refresh();
}
static void LinksDialog() {
 if (!A.serverOk) { Say(A.h, T("links.noServer"), MB_ICONWARNING, T("menu.obs")); return; }
 Dialog d; Wide img = P().data + L"\\Images\\compteur-abonnes.png"; if (!Exists(img)) img = P().base + L"\\Images\\compteur-abonnes.png"; bool pic = LoadPicture(d, img, 272, 100); d.Create(A.h, T("menu.obs"), 600, pic ? 400 : 246); Str url[2] = {"http://127.0.0.1:18765/1", "http://127.0.0.1:18765/2"}; bool copied[2] = {};
 d.refresh = [&] { std::vector<Item> v = {Txt(28, 20, 544, 42, T("links.text"), 13, Muted, Wrap)}; for (int i = 0; i < 2; i++) { v.push_back(Txt(28, 74 + i * 78, 400, 24, AccountLine(i, A.day[i].last >= 0), 16, Text, Bold)); v.push_back(Btn(Copy0 + i, 468, 102 + i * 78, 104, 34, T(copied[i] ? "common.copied" : "common.copy"), Primary)); } if (pic) { v.push_back(Txt(28, 240, 300, 24, T("links.picture"), 16, Text, Bold)); v.push_back({Picture, Rc(28, 272, 272, 100)}); v.push_back(Btn(Ok, 324, 300, 200, 44, T(d.result == 9 ? "links.pictureSaved" : "links.savePicture"), Primary)); } d.Put(v); };
 for (int i = 0; i < 2; i++) d.Edit(28, 106 + i * 78, 430, url[i], true); d.click = [&](int id) { if (id == Ok) SavePicture(d, img); else if (CopyText(d.h, url[id - Copy0])) { copied[id - Copy0] = true; d.refresh(); } }; d.Run();
}
static void UsefulDialog() {
 Dialog d; d.Create(A.h, T("menu.useful"), 600, 244); const char *name[] = {"useful.frame", "useful.gamepad"}, *url[] = {"https://theowoo.github.io/agbg/", "https://gamepadviewer.com/"}; bool copied[2] = {};
 d.refresh = [&] { std::vector<Item> v = {Txt(28, 20, 544, 42, T("useful.text"), 13, Muted, Wrap)}; for (int i = 0; i < 2; i++) { v.push_back(Txt(28, 74 + i * 78, 400, 24, T(name[i]), 16, Text, Bold)); v.push_back(Btn(Copy0 + i, 358, 102 + i * 78, 104, 34, T(copied[i] ? "common.copied" : "common.copy"))); v.push_back(Btn(Open0 + i, 468, 102 + i * 78, 104, 34, T("common.open"), Primary)); } d.Put(v); };
 for (int i = 0; i < 2; i++) d.Edit(28, 106 + i * 78, 320, url[i], true); d.click = [&](int id) { if (id >= Open0) OpenLink(d.h, W(url[id - Open0])); else if (CopyText(d.h, url[id - Copy0])) { copied[id - Copy0] = true; d.refresh(); } }; d.Run();
}
struct Found { std::vector<HWND> h; std::vector<Wide> t; };
static BOOL CALLBACK ListWindows(HWND h, LPARAM p) { if (!IsWindowVisible(h)) return TRUE; wchar_t b[256]; int n = GetWindowTextW(h, b, 256); if (n && BrowserWindow(h)) { ((Found*)p)->h.push_back(h); ((Found*)p)->t.push_back(b); } return TRUE; }
static void PickWindow(int i) {
 Found f; EnumWindows(ListWindows, (LPARAM)&f); if (f.h.empty()) { Say(A.h, T("window.none")); return; }
 Dialog d; d.Create(A.h, T("window.title", {std::to_string(i + 1)}), 560, 210); std::vector<Item> v = {Txt(28, 20, 504, 44, T("window.text"), 13, Muted, Wrap), Btn(Ok, 28, 134, 200, 48, T("window.show"), Primary), Btn(Cancel, 242, 140, 120, 36, T("common.cancel"))}; d.Put(v); HWND box = d.List(28, 80, 504); for (auto& t : f.t) SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)t.c_str()); SendMessageW(box, CB_SETCURSEL, 0, 0); int pick = -1; d.click = [&](int id) { if (id == Ok) { pick = (int)SendMessageW(box, CB_GETCURSEL, 0, 0); d.result = 1; } d.done = true; };
 if (!d.Run(Ok) || pick < 0 || !IsWindow(f.h[pick])) return; HWND old = A.src[i].adopted && A.src[i].own ? A.src[i].win : nullptr; Release(i); if (IsWindow(old)) ShowWindowAsync(old, SW_SHOWMINNOACTIVE); /* l'ancienne page ne se pose pas sur le logiciel */ Str e = Attach(i, f.h[pick], false); A.src[i].error = e; if (e.empty()) { A.src[i].detached = false; A.slot = i; SetView(Preview); } else { Log(i, Told(e)); Say(A.h, Told(e), MB_ICONWARNING); }
}
static void Troubleshoot() {
 HMENU m = CreatePopupMenu(); for (int i = 0; i < 2; i++) AppendMenuW(m, A.src[i].external ? 0 : MF_GRAYED, 1 + i, W(T("trouble.pickPage", {std::to_string(i + 1)})).c_str()); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, 0, 3, W(T("trouble.ignored")).c_str()); AppendMenuW(m, 0, 4, W(T("trouble.copyKey")).c_str()); AppendMenuW(m, 0, 5, W(T("trouble.journal")).c_str());
 POINT p{418, 0}; RECT r; GetClientRect(A.h, &r); p.y = r.bottom - 66; ClientToScreen(A.h, &p); int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN, p.x, p.y, 0, A.h, nullptr); DestroyMenu(m);
 if (id == 1 || id == 2) PickWindow(id - 1); else if (id == 3) { { Hold x; A.link.ignored.clear(); A.link.sessionIgnored.clear(); A.link.dirty = true; } SaveLink(); Say(A.h, T("trouble.ignoredDone")); } else if (id == 4) CopyText(A.h, A.server.key); else if (id == 5) OpenLink(A.h, P().data + L"\\journal.txt");
}

// ---------------------------------------------------------------- vie du logiciel
static void Restore() { ShowWindow(A.h, IsIconic(A.h) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(A.h); }
static void TogglePause() { A.paused = !A.paused; A.casting = false; A.saveSession = true; if (!A.paused) for (int i = 0; i < 2; i++) if (A.src[i].external && Fresh(i)) A.casting = true; Publish(); Refresh(); }
static void Tray(DWORD what) { NOTIFYICONDATAW n{sizeof n}; n.hWnd = A.h; n.uID = 1; if (what != NIM_DELETE) { n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; n.uCallbackMessage = WM_TRAY; n.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED); wcsncpy(n.szTip, W(T("app.title") + " · " + T("app.tagline")).c_str(), 127); } Shell_NotifyIconW(what, &n); }
static void TrayMenu() { HMENU m = CreatePopupMenu(); AppendMenuW(m, 0, 1, W(T("tray.open")).c_str()); AppendMenuW(m, 0, 2, W(T(A.paused ? "settings.obs" : "tray.pause")).c_str()); AppendMenuW(m, 0, 3, W(T("tray.quit")).c_str()); SetMenuDefaultItem(m, 1, FALSE); POINT p; GetCursorPos(&p); SetForegroundWindow(A.h); int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, A.h, nullptr); PostMessageW(A.h, WM_NULL, 0, 0); DestroyMenu(m); if (id == 1) Restore(); else if (id == 2) TogglePause(); else if (id == 3) PostMessageW(A.h, WM_CLOSE, 0, 0); }
static void ReadLive() {
 if (A.closing) return; bool changed = false;
 for (int i = 0; i < 2; i++) {
  Link::Recent r; { Hold x; r = A.link.recent[i]; } Source& s = A.src[i];
  if (s.external && !r.note.empty()) { s.lastNote = r.note; if (!r.name.empty() && (r.name != s.last || r.at != s.lastAt)) { s.last = r.name; s.lastAt = r.at; A.saveSession = true; } else if (r.name.empty() && r.note == "introuvable") Log(i, T("log.noRecent")); }
  i64 n, at; Str ch, note; { Hold x; n = A.ext[i].n; at = A.ext[i].at; ch = A.link.ChannelOf(i); note = A.link.embed[i]; } if (!A.src[i].external || n < 0 || at <= A.src[i].shown) continue;
  if (!A.timed[i]) { A.timed[i] = true; i64 ms = at - A.started; Log(i, T("log.first", {std::to_string(ms / 1000) + (AllTexts().group == "," ? "." : ",") + std::to_string(ms / 100 % 10)})); }
  A.src[i].shown = A.src[i].live = at; A.src[i].tries = 0; A.src[i].again = 0; i64 before = A.day[i].last; bool same = A.day[i].channel == ch; if (!note.compare(0, 7, "digits|")) { std::vector<Str> p; for (size_t a = 7, e; a <= note.size(); a = e + 1) { e = std::min(note.find('|', a), note.size()); p.push_back(note.substr(a, e - a)); } Log(i, T("log.digits", p)); }
  if (A.day[i].Feed(ch, n, Now(), Today())) { changed = true; Log(i, T("log.number", {std::to_string(before), std::to_string(n)})); if (i == A.slot) { if (same && before >= 0 && A.view == Counter && IsWindowVisible(A.h) && !IsIconic(A.h)) { A.ui.number.Animate(n); SetTimer(A.h, FrameTimer, 15, nullptr); } else A.ui.number.Show(n); } }
  if (!A.casting && !A.paused) { A.casting = true; changed = true; }
 }
 if (changed) { SaveDay(); A.saveSession = true; Publish(); } Refresh();
}
// Un navigateur ouvert a une fenêtre de messages cachée. Elle existe quelques centaines de millisecondes après son lancement.
static bool BrowserReady(const Str& exe) {
 Wide want = W(exe); for (HWND h = nullptr; (h = FindWindowExW(HWND_MESSAGE, h, L"Chrome_MessageWindow", nullptr));) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) continue; wchar_t b[1024]; DWORD n = 1024; bool same = QueryFullProcessImageNameW(p, 0, b, &n) && !_wcsicmp(b, want.c_str()); CloseHandle(p); if (same) return true; } return false;
}
// Démarrage. Navigateur fermé : il est lancé tout de suite avec la première page, l'extension ouvre l'autre.
// Navigateur ouvert, relais actif : l'extension prépare les pages. Sans relais, elle dort : le logiciel ouvre la première page, ce qui la réveille. Si elle ne répond pas, le logiciel les ouvre lui-même.
static void OpenPages() {
 i64 now = Now(), age = now - A.started, seen; Str ready[2]; { Hold x; seen = A.link.seen; ready[0] = A.link.embed[0]; ready[1] = A.link.embed[1]; } bool left = false; const Source* first = nullptr;
 for (int i = 0; i < 2; i++) {
  Source& s = A.src[i]; if (!s.external) continue; if (s.adopted || s.launched || s.detached) { if (s.launched) first = &s; continue; }
  bool go; if (first && first->browser == s.browser && first->profile == s.profile) go = now - first->launched > (ready[i].empty() ? 6000 : 12000); else if (first) go = now - first->launched > 3000 || BrowserReady(s.browser); else go = !BrowserReady(s.browser) || !A.linked || age > (seen ? 5000 : 2500);
  if (go) { s.launched = now; Open(i); first = &s; } else left = true;
 }
 if (!left) A.opening = 0;
}
// Navigateur fermé ou planté pendant que le logiciel tourne : rouvert après 5, 15, 45, 120 puis 300 s. Ensuite, seul le bouton le rouvre.
static void Revive() {
 if (A.opening || !A.autoStart) return; i64 now = Now(), seen; { Hold x; seen = A.link.seen; } static const int wait[] = {5, 15, 45, 120, 300}; const Source* first = nullptr;
 for (auto& s : A.src) {
  if (!s.external || s.adopted || s.detached || s.leaving || !s.launched) continue; // jamais ouvert ici : rien à rouvrir
  if (now - seen < 4000 || BrowserReady(s.browser)) { s.again = 0; continue; }      // l'extension s'en charge
  if (first && first->browser == s.browser && first->profile == s.profile) continue;  // le même navigateur ramène les deux pages
  first = &s; if (!s.again) { if (s.tries < 5) s.again = now + wait[s.tries] * 1000; continue; } if (now < s.again) continue;
  s.again = 0; s.tries++; Log((int)(&s - A.src), T("log.reopen", {std::to_string(s.tries)})); Open((int)(&s - A.src)); s.launched = now;
 }
}
static void Tick() {
 if (A.closing) return; i64 now = Now(); for (int i = 0; i < 2; i++) { Adopt(i); Source& s = A.src[i]; if (s.leaving && now - s.opened > 1500) { HWND w = leavingWindow[i]; if (s.adopted) Release(i); if (IsWindow(w)) PostMessageW(w, WM_CLOSE, 0, 0); leavingWindow[i] = nullptr; s.leaving = false; s.detached = false; s.opened = 0; } }
 if (A.opening) OpenPages(); else Revive();
 Str v; { Hold x; v = A.link.client; } if (!v.empty() && v != A.version) { A.version = v; Log(0, T("log.extension", {v})); }
 static bool told = false; if (!told) { Hold x; told = A.link.stuck; if (told) Log(0, T("log.stuck")); }
 SaveLink(); if (A.saveSession) SaveSession(); bool wait; { Hold x; wait = std::any_of(A.link.pending.begin(), A.link.pending.end(), [](auto& p) { return !p.prompted; }); } ShowNewNotes(); if (wait && !A.prompting && !A.notes.open && !Dialog::Current() && !A.opening) AskChannel(); ReadLive();
}
// La recherche et le téléchargement tournent dans un second processus. Rien ne s'installe sans un oui.
static void LookForUpdate() { if (!UpdatesOn() || ((A.update.state == 1 || A.update.state == 5) && Now() - A.update.since < 120000)) return; A.update.since = Now(); A.update.state = StartUpdateProcess(false) ? 1 : 4; Refresh(); }
static void UpdateClick() {
 A.update.asked = true; if (A.update.state != 2) { LookForUpdate(); return; }
 if (Say(A.h, T("update.ask", {VersionName(A.update.found)}), MB_YESNO | MB_ICONQUESTION, T("update.one")) != IDYES || A.closing) return;
 A.update.since = Now(); A.update.percent = 0; A.update.state = StartUpdateProcess(true) ? 5 : 4; Refresh();
}
// Changement immédiat : textes, nombres, OBS, icône près de l'horloge et fenêtre ouverte. Les nombres lus ne changent pas.
static void LanguageChanged() {
 if (!ApplyLanguage()) return; Log(0, T("log.language", {T("language.name")})); Tray(NIM_MODIFY); Publish(); A.notes.Reload(); InvalidateRect(A.h, nullptr, FALSE); for (auto& s : A.src) InvalidateRect(s.host, nullptr, TRUE); Refresh();
}
static void ChangeLanguage(const Str& code) { A.session["Language"] = Json::Text(LanguageNamed(code) < 0 ? "auto" : code); SaveSession(); LanguageChanged(); Refresh(); }
static void LanguageDialog() {
 std::vector<Str> name; for (size_t i = 0; i < Languages().size(); i++) { auto l = Texts::Parse(ResourceText(10 + (int)i)); auto* n = Texts::Find(l, "language.name"); name.push_back(n ? *n : Str(Languages()[i].code)); }
 Dialog d; d.Create(A.h, T("settings.language"), 520, 312);
 d.refresh = [&] {
  SetWindowTextW(d.h, W(T("settings.language")).c_str()); bool follow = AutoLanguage(); int win = WindowsLanguage(); std::vector<Item> v = {{Box, Rc(28, 24, 464, 70), "", 13, Card}, Txt(46, 36, 364, 24, T("language.auto"), 15, Text, Bold)};
  v.push_back(Txt(46, 60, 364, 22, win < 0 ? T("language.windowsOther") : T("language.windows", {name[win]}), 13, Muted)); v.push_back({Switch, Rc(422, 45, 52, 28), "", follow, Text, 0, Follow}); v.push_back(Txt(28, 112, 464, 24, T("language.pick"), 15, Text, Bold));
  for (int i = 0; i < (int)Languages().size(); i++) { int x = 28 + i % 3 * 158, y = 144 + i / 3 * 60; v.push_back(Btn(Pick0 + i, x, y, 148, 48, "        " + name[i], i == AllTexts().now ? (int)Primary : 0)); v.back().size = 15; v.push_back({Flag, Rc(x + 20, y + 14, 30, 20), "", i}); }
  v.push_back(Txt(28, 208, 464, 24, T("language.note"), 13, Muted)); v.push_back(Btn(Ok, 372, 254, 120, 36, T("common.close"))); d.Put(v);
 };
 d.click = [&](int id) { if (id == Ok) d.done = true; else { ChangeLanguage(id == Follow ? AutoLanguage() ? Languages()[AllTexts().now].code : "auto" : Languages()[id - Pick0].code); d.refresh(); } }; d.Run(Ok);
}
static void BeginClose();
static void OnUpdate(int what, i64 value) {
 if (A.closing) return; if (what == UpAvailable && value > VersionNumber(APP_VERSION)) { A.update.found = value; A.update.state = 2; } else if (what == UpNone) A.update.state = 3; else if (what == UpProgress && A.update.state == 5) { A.update.percent = value; A.update.since = Now(); }
 else if (what == UpError) { bool wanted = value == 1; A.update.state = wanted ? 2 : A.update.asked ? 4 : 0; if (wanted) Say(A.h, T("update.error"), MB_ICONWARNING, T("update.one")); } else if (what == UpReady && A.update.state == 5) { BeginClose(); return; } Refresh();
}
static void Click(int id) {
 switch (id) {
  case Slot0: case Slot1: A.slot = id - Slot0; if (A.view == Settings) A.view = Counter; A.ui.number.Show(A.day[A.slot].last); A.saveSession = true; Refresh(); break;
  case Disconnect: DisconnectAccount(A.slot); break; case Connect: ConnectOrOpen(A.slot); break; case Install: case Update: case Extension: ExtensionDialog(); break;
  case ShowPreview: SetView(A.view == Preview ? Counter : Preview); break; case OpenSettings: SetView(A.view == Settings ? Counter : Settings); break; case ObsLinks: LinksDialog(); break; case UsefulLinks: UsefulDialog(); break;
  case NewVersion: UpdateClick(); break; case History: A.notes.Show(ReadNotes(NotesPanel::ReadFile()), true); break; case LanguageButton: LanguageDialog(); break; case AutoStart: A.autoStart = !A.autoStart; SaveSession(); Refresh(); break; case Broadcast: TogglePause(); break; case Help: OpenLink(A.h, P().base + L"\\" + W(T("help.file"))); break; case More: Troubleshoot(); break; case Reopen0: case Reopen1: { int i = id - Reopen0; if (A.src[i].external && A.src[i].adopted) { A.slot = i; A.ui.number.Show(A.day[i].last); SetView(Preview); } else ConnectOrOpen(i); break; }
 }
}
// Les fenêtres Studio se ferment, l'extension apprend l'arrêt et n'en rouvre pas.
static void CloseMarked() { for (int i = 0; i < 2; i++) { Search q{A.link.token[i], nullptr, true}; if (!q.token.empty()) EnumWindows(FindMarked, (LPARAM)&q); } }
static void BeginClose() { if (A.closing) return; A.closing = true; SetPropW(A.h, L"SublyCountFerme", (HANDLE)1); if (Dialog::Current()) Dialog::Current()->done = true; KillTimer(A.h, TickTimer); SaveSession(); SaveDay(); { Hold x; A.link.closing = true; A.server.live = false; } SaveLink(); Tray(NIM_DELETE); ShowWindow(A.h, SW_HIDE); for (int i = 0; i < 2; i++) { HWND w = A.src[i].win; if (A.src[i].adopted) { bool own = A.src[i].own; Release(i); if (own) PostMessageW(w, WM_CLOSE, 0, 0); } } CloseMarked(); SetTimer(A.h, CloseTimer, 1200, nullptr); }
// Relais remplacé pendant une mise à jour alors que le navigateur s'en servait encore.
static void DropReplacedFiles() { Wide d = P().base + L"\\.sublycount-corbeille"; if (!IsFolder(d)) return; Each(d, [&](const WIN32_FIND_DATAW& f) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((d + L"\\" + f.cFileName).c_str()); }); RemoveDirectoryW(d.c_str()); }
static LRESULT CALLBACK HostProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); HBRUSH b = CreateSolidBrush(Card); FillRect(d, &p.rcPaint, b); DeleteObject(b); int i = (int)GetWindowLongPtrW(h, GWLP_USERDATA); RECT r; GetClientRect(h, &r); SetBkMode(d, TRANSPARENT); SetTextColor(d, Muted); SelectObject(d, AllFonts().Get(16, false)); DrawTextW(d, W(T(A.src[i].external ? "window.soon" : "window.connectFirst")).c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); EndPaint(h, &p); return 0; } if (m == WM_ERASEBKGND) return 1; return DefWindowProcW(h, m, w, l); }
// Les relais s'arrêtent avec le logiciel. Le navigateur les relance au prochain démarrage.
static void StopRelays() { if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\sublycountHostStop")) { SetEvent(e); CloseHandle(e); } }
// Hors de la fenêtre : dossier de l'extension, registre, restes d'une mise à jour. Le navigateur n'est lancé qu'après.
static DWORD WINAPI Prepare(void*) {
 SyncExtension(P().data); bool ok = RegisterHost("com.sublycount.app"); if (IsFolder(P().old)) { if (IsFolder(P().old + L"\\Extension")) SyncExtension(P().old); RegisterHost("com.welloxx.duo"); } // une extension installée sous l'ancien nom continue de marcher
 PostMessageW(A.h, WM_READY, ok, 0); DropReplacedFiles(); DeleteFileW((P().data + L"\\maj\\SublyCountSetup.exe").c_str()); // installateur de la mise à jour précédente
 return 0;
}
static void Ready(bool ok) {
 if (A.closing) return; if (!ok) Log(0, T("log.noLink"));
 if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, L"Local\\sublycountHostStop")) { A.linked = true; CloseHandle(e); } // un relais tourne : l'extension répondra tout de suite
 if (HANDLE e = CreateEventW(nullptr, TRUE, FALSE, L"Local\\sublycountStarted")) { SetEvent(e); SetTimer(A.h, WakeTimer, 1000, nullptr); A.wake = e; }
 if (A.autoStart) { A.opening = 1; OpenPages(); SetTimer(A.h, StartTimer, 50, nullptr); }
}
static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
 if (A.taskbar && m == A.taskbar && !A.closing) { Tray(NIM_ADD); return 0; }
 switch (m) {
  case WM_GETMINMAXINFO: { RECT r{0, 0, 860, 560}; AdjustWindowRectEx(&r, WS_OVERLAPPEDWINDOW, FALSE, 0); ((MINMAXINFO*)l)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top}; return 0; }
  case WM_SIZE: if (w == SIZE_MINIMIZED) { KillTimer(h, FrameTimer); A.ui.number.Show(A.day[A.slot].last); SetTimer(h, TickTimer, 2000, nullptr); SetTimer(h, TrimTimer, 1500, nullptr); } else if (A.src[1].host) { if (A.server.lock) SetTimer(h, TickTimer, 1000, nullptr); InvalidateRect(h, nullptr, FALSE); Refresh(); } return 0;
  case WM_TIMER: if (w == TickTimer) Tick(); else if (w == StartTimer) { // vingt regards par seconde pendant l'ouverture, puis plus rien
    bool wait = false; if (!A.closing) { if (A.opening) OpenPages(); for (int i = 0; i < 2; i++) { Adopt(i); wait |= A.src[i].external && !A.src[i].adopted; } } if (!wait || Now() - A.started > 45000) KillTimer(h, StartTimer); } else if (w == FrameTimer) { bool moving = A.ui.number.Moving(); A.ui.RedrawNumber(); if (!A.ui.number.Active()) KillTimer(h, FrameTimer); else if (!moving) SetTimer(h, FrameTimer, 40, nullptr); } /* chiffres arrêtés : le halo s'efface à 25 images par seconde */ else if (w == NotesTimer) A.notes.Frame(); else if (w == WakeTimer) { KillTimer(h, WakeTimer); ResetEvent(A.wake); CloseHandle(A.wake); A.wake = nullptr; } else if (w == TrimTimer) { KillTimer(h, TrimTimer); TrimMemory(); } else if (w == UpdateTimer) { KillTimer(h, UpdateTimer); LookForUpdate(); } else if (w == CloseTimer) { CloseMarked(); if (++A.closeStep >= 2) { StopRelays(); DestroyWindow(h); } } return 0;
  case WM_POWERBROADCAST: if (w == PBT_APMRESUMEAUTOMATIC && !A.closing) { A.woke = Now(); for (auto& s : A.src) { s.tries = 0; s.again = 0; } Log(0, T("log.woke")); Refresh(); } return TRUE;
  case WM_READY: Ready(w); return 0; case WM_LIVE: ReadLive(); return 0; case WM_UPDATE: OnUpdate((int)w, l); return 0; case WM_SHOWME: if (!A.closing) Restore(); return 0;
  case WM_TRAY: if (LOWORD(l) == WM_LBUTTONDBLCLK) Restore(); else if (LOWORD(l) == WM_RBUTTONUP) TrayMenu(); return 0;
  case WM_SETTINGCHANGE: if (!A.closing) LanguageChanged(); break; // langue de Windows changée pendant que le logiciel tourne
  case WM_CLOSE: BeginClose(); return 0; case WM_ENDSESSION: if (w && !A.closing) { SaveSession(); SaveDay(); } return 0; case WM_DESTROY: PostQuitMessage(0); return 0;
 }
 if (A.ui.h && A.ui.Handle(m, w, l)) return m == WM_ERASEBKGND ? 1 : 0; return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR line, int show) {
 if (!wcsncmp(line, L"--maj-", 6)) { InitPaths(); return P().local.empty() ? 1 : UpdateProcess(!wcscmp(line, L"--maj-installer")); }
 InitPaths(); LoadJson(P().data + L"\\session-comptes.json", A.session); AllTexts().read = [](int i) { return ResourceText(10 + i); }; ApplyLanguage(); // la langue d'abord : les messages qui suivent en dépendent
 HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\sublycountMain"); bool other = GetLastError() == ERROR_ALREADY_EXISTS;
 if (other) { HWND o = FindWindowW(L"SublyCountMain", nullptr); if (!o || GetPropW(o, L"SublyCountFerme")) { DWORD r = WaitForSingleObject(one, 8000); other = r != WAIT_OBJECT_0 && r != WAIT_ABANDONED; } } // relancé pendant sa fermeture : il attend la fin de l'autre
 if (other) { HWND o = FindWindowW(L"SublyCountMain", nullptr); if (o) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(o, WM_SHOWME, 0, 0); } else Say(nullptr, T("error.already")); return 0; }
 if (HANDLE o = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\WelloxxDuoMain")) { CloseHandle(o); Say(nullptr, T("error.oldApp")); return 0; }
 if (P().local.empty()) return 1; Migrate(); MakeFolder(P().data); InitializeCriticalSectionAndSpinCount(&A.lock, 100); A.started = Now(); A.link.appVersion = APP_VERSION; A.link.extVersion = EXTENSION; LoadAll(); ApplyLanguage();
 WNDCLASSW c{}; c.hInstance = inst; c.lpfnWndProc = MainProc; c.lpszClassName = L"SublyCountMain"; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&c); c.lpfnWndProc = HostProc; c.lpszClassName = L"SublyCountHost"; c.hIcon = nullptr; c.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&c);
 RECT r{0, 0, 860, 560}, a; AdjustWindowRectEx(&r, WS_OVERLAPPEDWINDOW, FALSE, 0); SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0); int w = r.right - r.left, h = r.bottom - r.top;
 A.h = CreateWindowExW(0, L"SublyCountMain", L"SublyCount " TEXT(APP_VERSION), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, a.left + (a.right - a.left - w) / 2, a.top + std::max<int>(0, (a.bottom - a.top - h) / 2), w, h, nullptr, nullptr, inst, nullptr); if (!A.h) return 1; DarkTitle(A.h);
 HRSRC res = FindResourceW(inst, MAKEINTRESOURCEW(2), (LPCWSTR)RT_RCDATA); A.ui.logo = (const BYTE*)LockResource(LoadResource(inst, res)); A.ui.logoSize = 44; A.ui.icons = (const BYTE*)LockResource(LoadResource(inst, FindResourceW(inst, MAKEINTRESOURCEW(4), (LPCWSTR)RT_RCDATA))); A.ui.h = A.h; A.ui.click = [](int id) { if (A.ui.modal) A.notes.Click(id); else Click(id); }; A.notes.ui = &A.ui; A.notes.timer = NotesTimer; A.notes.current = APP_VERSION; A.ui.over = [](Canvas& c) { A.notes.Paint(c); }; A.ui.first = [](UINT m, WPARAM w, LPARAM l) { return A.notes.Message(m, w, l); }; A.ui.number.Show(A.day[A.slot].last);
 for (int i = 0; i < 2; i++) { A.src[i].host = CreateWindowExW(0, L"SublyCountHost", nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 3000, 0, 804, 398, A.h, nullptr, inst, nullptr); SetWindowLongPtrW(A.src[i].host, GWLP_USERDATA, i); }
 // Le port d'abord, en quelques millisecondes : une demande arrivée avant lui attendrait une demi-seconde sous Windows.
 A.server.lock = &A.lock; A.server.link = &A.link; A.server.key = LocalKey(); A.server.store = [](int i, i64 n, bool hidden) { i64 t = Now(); if (!A.filter[i].Accept(n, hidden, t)) return; bool news = A.ext[i].n != n; A.ext[i].n = n; A.ext[i].at = t; if (news) PostMessageW(A.h, WM_LIVE, 0, 0); }; A.serverOk = A.server.Start(); Publish();
 Refresh(); ShowWindow(A.h, show); UpdateWindow(A.h); // la fenêtre tout de suite, avec le dernier nombre connu
 Log(0, T("log.started", {std::to_string(Now() - A.started)}));
 if (HANDLE t = CreateThread(nullptr, 0, Prepare, nullptr, 0, nullptr)) CloseHandle(t); else Prepare(nullptr);
 A.taskbar = RegisterWindowMessageW(L"TaskbarCreated"); Tray(NIM_ADD); SetTimer(A.h, TickTimer, 1000, nullptr); SetTimer(A.h, TrimTimer, 4000, nullptr); if (UpdatesOn()) SetTimer(A.h, UpdateTimer, 10000, nullptr);
 if (!A.serverOk) Say(A.h, T("error.port"), MB_ICONWARNING);
 MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } CloseHandle(one); ExitProcess(0);
}
