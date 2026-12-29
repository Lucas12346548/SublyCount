// SublyCount : tes abonnés YouTube en direct. Fenêtre principale, comptes, intégration de YouTube Studio.
#include "version.h"
#include "ui.h"
#include "update.h"
#include "notes.h"
#include <commdlg.h>
#define EXTENSION "2.22.0"
enum { MinW = 380, MinH = 400, FullW = 860, FullH = 560, EaseW = 1180, EaseH = 720, TallW = 620, TallH = 1000 }; // tailles de la fenêtre, en unités : la plus petite, celle du premier lancement, celles où tout commence à grandir, en largeur puis en hauteur
enum View { Counter, Preview, Settings };
enum { WM_LIVE = WM_APP + 1, WM_TRAY, WM_SHOWME, WM_UPDATE, WM_READY, TickTimer = 1, FrameTimer, CloseTimer, TrimTimer, UpdateTimer, StartTimer, WakeTimer, NotesTimer };
enum Id { Slot0 = 1, Slot1, Disconnect, Connect, Install, ShowPreview, ObsLinks, UsefulLinks, Update, OpenSettings, AutoStart, Broadcast, Help, More, Extension, NewVersion, History, Reopen0 = 40, Reopen1, Ok = 60, Cancel, Alt, Copy0 = 70, Open0 = 80, Pick0 = 100 };

struct Source { HWND host = nullptr, win = nullptr; LONG_PTR style = 0; bool external = false, adopted = false, own = false, detached = false, leaving = false; i64 live = 0, opened = 0, launched = 0, tried = 0, shown = 0, again = 0; int tries = 0; Str browser, profile, error, log, last, lastNote; i64 lastDay = 0, gainAt = 0, gain = 0, lastAt = 0; };
struct App {
 HWND h = nullptr; Screen ui; NotesPanel notes; bool notesDue = false; CRITICAL_SECTION lock; Link link; Server server; SourceFilter filter[2]; struct { i64 n = -1, at = 0; } ext[2];
 Source src[2]; DayCount day[2]; Json session; View view = Counter; int slot = 0; bool autoStart = true, paused = false, closing = false, serverOk = false, prompting = false, saveSession = false; bool linked = false; int closeStep = 0; i64 started = 0, woke = 0; bool timed[2] = {}; bool opening = false; i64 hurry = 0; HANDLE wake = nullptr; Str version; UINT taskbar = 0;
 struct { int state = 0; bool asked = false; i64 found = 0, percent = 0, since = 0; } update; // state : 0 rien, 1 recherche, 2 disponible, 3 à jour, 4 échec, 5 téléchargement
} A;
struct Hold { Hold() { EnterCriticalSection(&A.lock); } ~Hold() { LeaveCriticalSection(&A.lock); } };

static void Log(int i, const Str& t) {
 if (A.src[i].log == t) return; A.src[i].log = t; Wide f = P().data + L"\\journal.txt"; WIN32_FILE_ATTRIBUTE_DATA d; if (GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &d) && d.nFileSizeLow > 60000) DeleteFileW(f.c_str());
 HANDLE x = CreateFileW(f.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr); if (x == INVALID_HANDLE_VALUE) return; SYSTEMTIME s; GetLocalTime(&s); char b[24]; snprintf(b, sizeof b, "%02d/%02d ", s.wDay, s.wMonth); Str line = b + Clock(Wall(), true) + " · Compte " + std::to_string(i + 1) + " · " + t + "\r\n"; DWORD n; WriteFile(x, line.data(), (DWORD)line.size(), &n, nullptr); CloseHandle(x);
}
// ---------------------------------------------------------------- réglages
static Json& Saved(int i) { Json& s = A.session["Sources"]; s.type = Json::Array; while (s.a.size() < 2) s.a.push_back(Json::Map()); return s.a[i]; }
static void SaveSession() {
 A.session["AutoStart"] = Json::Flag(A.autoStart); A.session["ObsPaused"] = Json::Flag(A.paused); A.session["Shown"] = Json::Num(A.slot);
 for (int i = 0; i < 2; i++) { Json& j = Saved(i); j["External"] = Json::Flag(A.src[i].external); j["BrowserExecutable"] = Json::Text(A.src[i].browser); j["ChromeProfile"] = Json::Text(A.src[i].profile); j["LastSubscriber"] = Json::Text(A.src[i].last); j["LastSubscriberAt"] = Json::Num(A.src[i].lastAt); j["LastSubscriberDay"] = Json::Num(A.src[i].lastDay); j["LastGainAt"] = Json::Num(A.src[i].gainAt); j["LastGain"] = Json::Num(A.src[i].gain); j["LastCount"] = Json::Text(A.src[i].external && A.day[i].last >= 0 ? std::to_string(A.day[i].last) : ""); }
 SaveJson(P().data + L"\\session-comptes.json", A.session); A.saveSession = false;
}
static void SaveDay() { Json j = Json::List(); for (auto& d : A.day) j.a.push_back(d.Save()); SaveJson(P().data + L"\\bilan-jour.json", j); }
static void SaveLink() { Json j; { Hold x; if (!A.link.dirty) return; A.link.dirty = false; j = A.link.Save(); } SaveJson(P().data + L"\\extension.json", j); }
static void LoadAll() {
 Json j; if (LoadJson(P().data + L"\\extension.json", j)) A.link.Load(j);
 if (LoadJson(P().data + L"\\bilan-jour.json", j)) for (size_t i = 0; i < 2 && i < j.a.size(); i++) A.day[i].Load(j.a[i]);
 if (LoadJson(P().data + L"\\session-comptes.json", A.session)) { A.notesDue = true; A.autoStart = A.session.GetBool("AutoStart", true); A.paused = A.session.GetBool("ObsPaused"); A.slot = A.session.GetInt("Shown") == 1; for (int i = 0; i < 2; i++) { Json& s = Saved(i); A.src[i].external = s.GetBool("External"); A.src[i].browser = s.GetText("BrowserExecutable"); A.src[i].profile = s.GetText("ChromeProfile"); A.src[i].last = CleanName(s.GetText("LastSubscriber")); A.src[i].lastAt = s.GetInt("LastSubscriberAt"); A.src[i].lastDay = s.GetInt("LastSubscriberDay"); A.src[i].gainAt = s.GetInt("LastGainAt"); A.src[i].gain = s.GetInt("LastGain"); } }
 else { A.session = Json::Map(); A.session["NotesSeen"] = Json::Text(APP_VERSION); A.saveSession = true; } // première installation : aucune mise à jour à présenter
 for (int i = 0; i < 2; i++) if (A.src[i].external) A.link.token[i] = RandomHex(16);
}
static Str ChannelOf(int i) { Hold x; return A.link.ChannelOf(i); }
static bool Silent() { Hold x; return Now() - A.link.seen > 30000; }
static bool Fresh(int i) { return Now() - A.src[i].live < 15000; }
static bool Late(int i) { return A.src[i].external && !Fresh(i) && Now() - std::max({A.started, A.woke, A.src[i].live, A.src[i].opened}) > 20000; }
static bool Offline() { Hold x; return A.link.offline && Now() - A.link.seen < 30000; }
static bool Expired(int i) { Hold x; return A.src[i].external && A.link.expired[i]; }
static void Publish() { { Hold x; for (int i = 0; i < 2; i++) { A.server.ready[i] = A.src[i].external && A.day[i].last >= 0; A.server.text[i] = A.server.ready[i] ? Grouped(A.day[i].last) : ""; } A.server.live = !A.paused && !A.closing; } A.server.Ring(); }

// ---------------------------------------------------------------- notes de version
// NotesSeen, dans les réglages : dernière version présentée. Première installation : rien à présenter, la version est seulement retenue.
static void MarkNotesSeen() { Json& s = A.session["NotesSeen"]; if (NoteNumber(s.s) >= NoteNumber(APP_VERSION)) return; s = Json::Text(APP_VERSION); SaveSession(); }
static void ShowNewNotes() {
 if (!A.notesDue || A.closing || A.prompting || A.view == Preview || A.notes.open || Dialog::Current() || !IsWindowVisible(A.h) || IsIconic(A.h) || !IsWindowEnabled(A.h)) return;
 A.notesDue = false; i64 seen = NoteNumber(A.session.GetText("NotesSeen")), now = NoteNumber(APP_VERSION); if (seen >= now) return;
 auto v = UnseenNotes(ReadNotes(NotesPanel::ReadFile()), seen, now); MarkNotesSeen(); // retenue avant l'affichage : jamais deux fois, même si le logiciel est coupé
 if (v.empty()) return; A.notes.since = seen; Log(0, "Notes de la version " APP_VERSION " affichées"); A.notes.Show(v, false);
}

// ---------------------------------------------------------------- page Studio dans la fenêtre
static bool BrowserWindow(HWND h) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return false; wchar_t b[1024]; DWORD n = 1024; bool ok = QueryFullProcessImageNameW(p, 0, b, &n); CloseHandle(p); if (!ok) return false; Str s = FileStem(b); return s == "brave" || s == "chrome" || s == "msedge" || s == "chromium" || s == "vivaldi" || s == "opera"; }
struct Search { Str token; HWND found; bool all; };
static BOOL CALLBACK FindMarked(HWND h, LPARAM p) {
 Search* s = (Search*)p; wchar_t b[256]; int n = GetWindowTextW(h, b, 256); if (n < 40 || b[0] != '[') return TRUE; Str t = U(Wide(b, n));
 if (t.compare(0, s->token.size() + 13, "[SUBLYCOUNT:" + s->token + "]") || !BrowserWindow(h)) return TRUE;
 if (s->all) { PostMessageW(h, WM_CLOSE, 0, 0); return TRUE; } s->found = h; return FALSE;
}
static void Place(int i) { Source& s = A.src[i]; if (!s.adopted || !IsWindow(s.win)) return; RECT r; GetClientRect(s.host, &r); int side = 0, bar = 0; if (s.own) { int dpi = Dpi(s.host); side = MulDiv(7, dpi, 96); bar = MulDiv(30, dpi, 96); } MoveWindow(s.win, -side, -bar, r.right + side * 2, r.bottom + bar + side, TRUE); }
static void Release(int i) {
 Source& s = A.src[i]; if (!s.adopted) return; s.adopted = false;
 if (IsWindow(s.win)) { SetParent(s.win, nullptr); SetWindowLongPtrW(s.win, GWL_STYLE, s.style); SetWindowPos(s.win, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE); MoveWindow(s.win, 80 + i * 50, 80 + i * 40, 1100, 760, TRUE); } s.win = nullptr;
}
static Str Attach(int i, HWND w, bool own) {
 Source& s = A.src[i];
 typedef DPI_AWARENESS_CONTEXT(WINAPI * Get)(HWND); typedef BOOL(WINAPI * Same)(DPI_AWARENESS_CONTEXT, DPI_AWARENESS_CONTEXT); HMODULE u = GetModuleHandleW(L"user32.dll"); auto get = (Get)(void*)GetProcAddress(u, "GetWindowDpiAwarenessContext"); auto same = (Same)(void*)GetProcAddress(u, "AreDpiAwarenessContextsEqual");
 if (get && same && !same(get(w), get(s.host))) return "Réglage d'affichage (DPI) du navigateur incompatible";
 s.style = GetWindowLongPtrW(w, GWL_STYLE); ShowWindow(w, SW_SHOWNOACTIVATE); SetWindowLongPtrW(w, GWL_STYLE, (s.style & ~(LONG_PTR)(WS_CAPTION | WS_THICKFRAME | WS_POPUP)) | WS_CHILD); SetParent(w, s.host);
 if (GetParent(w) != s.host) { DWORD e = GetLastError(); SetWindowLongPtrW(w, GWL_STYLE, s.style); return "Windows refuse l'intégration (code " + std::to_string(e) + ")"; }
 SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE); s.win = w; s.adopted = true; s.own = own; if (!s.launched) s.launched = Now(); /* ouverte par l'extension ou à la main : à rouvrir aussi si le navigateur se ferme */ Place(i); ShowWindow(w, SW_SHOWNA); return "";
}
static Str Stage(int i) {
 Hold x; if (A.link.ChannelOf(i).empty()) return "Chaîne pas encore choisie"; if (A.link.client.empty()) return "Extension pas encore connectée"; if (A.link.client != EXTENSION) return "Extension " + A.link.client + " à mettre à jour"; return A.link.embed[i].empty() ? "En attente de la page Studio" : A.link.embed[i];
}
static void Adopt(int i) {
 Source& s = A.src[i]; if (!s.external || s.detached || s.leaving) return; if (s.adopted) { if (IsWindow(s.win)) return; s.adopted = false; s.win = nullptr; }
 if (Now() - s.tried < 45) return; s.tried = Now(); Search q; { Hold x; q = {A.link.token[i], nullptr, false}; } if (q.token.empty()) return; EnumWindows(FindMarked, (LPARAM)&q);
 if (!q.found) { Log(i, "Page Studio non trouvée · " + Stage(i)); return; }
 Str e = Attach(i, q.found, true); s.error = e; if (e.empty()) { Log(i, "Page Studio intégrée"); InvalidateRect(s.host, nullptr, TRUE); } else { s.detached = true; Log(i, e); }
}
static bool Open(int i) {
 Source& s = A.src[i]; s.detached = false; s.error.clear(); s.tried = 0;
 if (s.adopted && IsWindow(s.win)) return true;
 Str c = ChannelOf(i); Wide exe = W(s.browser); if (!Exists(exe)) return false; s.opened = s.launched = A.hurry = Now(); SetTimer(A.h, StartTimer, 50, nullptr); Log(i, "Navigateur lancé pour la page Studio");
 return OpenBrowser(exe, s.profile, c.empty() ? "https://studio.youtube.com/" : UrlFor(c));
}

// ---------------------------------------------------------------- écrans
static Str StateText(int i, COLORREF& c) {
 Source& s = A.src[i]; c = Amber; if (!s.external) { c = Muted; return "Non connecté"; } if (Expired(i)) return "Session Google expirée · reconnecte-toi dans l'aperçu"; if (Offline()) return "Internet coupé · reprise automatique"; if (s.again) return "Navigateur fermé · réouverture dans " + std::to_string(std::max<i64>(1, (s.again - Now() + 999) / 1000)) + " s"; if (Fresh(i)) { c = Green; return A.paused ? "Connecté · OBS en pause" : "Connecté · diffusé dans OBS"; }
 if (!Late(i)) return "Mise à jour en cours…"; if (Silent()) return "Navigateur fermé ou extension absente"; return ChannelOf(i).empty() ? "Ouvre le compteur d'abonnés dans YouTube Studio" : "En attente de la page du compteur…";
}
// La page Studio prend la place libre. Cachée, elle attend loin à droite : agrandir la fenêtre ne la déplace plus.
static void PlaceHosts(const RECT& room) { RECT d = Scale(room, A.ui.z); for (int i = 0; i < 2; i++) { bool on = A.view == Preview && i == A.slot; RECT r; GetWindowRect(A.src[i].host, &r); int cw = on ? d.right - d.left : 804, ch = on ? d.bottom - d.top : 398, x = on ? d.left : 12000 + i * 900, y = on ? d.top : 0; POINT p{r.left, r.top}; ScreenToClient(A.h, &p); if (p.x == x && p.y == y && r.right - r.left == cw && r.bottom - r.top == ch) continue; MoveWindow(A.src[i].host, x, y, cw, ch, TRUE); Place(i); } }
// Échelle : celle de Windows, puis plus grande dès que la fenêtre a de la place, ou plus petite si l'écran n'en a pas assez. Pas de 5 % : le texte ne tremble pas pendant l'agrandissement.
static void FitZoom() {
 RECT rc; GetClientRect(A.h, &rc); if (rc.right < 60 || rc.bottom < 60) return; float dpi = Dpi(A.h) / 96.f, w = (float)rc.right, h = (float)rc.bottom, z = std::min(std::max({dpi, std::min(w / EaseW, h / EaseH), std::min(w / TallW, h / TallH)}), std::min(w / MinW, h / MinH)); z = std::max(.4f, std::floor(z * 20 + .01f) / 20);
 if (z == A.ui.z) return; A.ui.z = Dialog::Zoom() = z; if (!Dialog::Current()) AllFonts().Clear(); InvalidateRect(A.h, nullptr, FALSE); if (A.notes.open) A.notes.Layout();
}
static bool Outdated() { Hold x; return Now() - A.link.seen < 30000 && !A.link.client.empty() && A.link.client != EXTENSION && Now() - A.started > 20000; }
static Str SettingState(int i) {
 Source& s = A.src[i]; if (!s.external) return "Pas encore connecté."; if (!s.error.empty()) return s.error; if (Expired(i)) return "Session Google expirée. Ouvre la page pour te reconnecter."; if (Offline()) return "Internet coupé. La lecture reprend toute seule."; if (Fresh(i)) return (s.adopted ? "Tout va bien. Dernière lecture à " : "Nombre reçu, page pas encore affichée. Lecture à ") + Clock(Shown(s.live), true) + "."; return Late(i) ? "La page YouTube Studio n'est pas ouverte." : "Ouverture en cours…";
}
static Str Moment(i64 at) { SYSTEMTIME t = LocalOf(at), n = LocalOf(Wall()); char b[24]; snprintf(b, sizeof b, "le %02d/%02d", t.wDay, t.wMonth); return t.wDay == n.wDay && t.wMonth == n.wMonth && t.wYear == n.wYear ? "à " + Clock(at, false) : b; }
static bool OnDay(i64 at, const Str& day) { SYSTEMTIME t = LocalOf(at); char b[16]; snprintf(b, sizeof b, "%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay); return day == b; }
static void Refresh() {
 if (A.closing || IsIconic(A.h)) return; FitZoom(); const SIZE size = A.ui.Room(); if (size.cx < 200 || size.cy < 200) return;
 // slim : Déconnecter devient une croix. tiny : boutons du bas sur deux colonnes. under : l'état passe sous le titre.
 const int w = size.cx, h = size.cy, m = w < 620 ? 16 : 28, i = A.slot; const bool slim = w < 780, tiny = w < 560;
 Source& s = A.src[i]; DayCount& d = A.day[i]; bool linked = s.external, live = linked && Fresh(i), has = linked && d.last >= 0, late = Late(i), signin = Expired(i), ask = (!linked || late || signin) && !s.leaving, quiet = Silent();
 std::vector<Item> v; v.reserve(32); Str day = Today(); COLORREF c; Str st = StateText(i, c); const bool out = linked && !s.leaving;
 const int each = tiny ? 46 : 97, pair = each * 2 + 6, right = w - m - (linked ? slim ? 48 : 142 : 0), left = right - pair - m - 16; const bool under = left - 56 < 290; const int top = under ? 96 : 82;
 // Boutons du bas : sur une ligne si la place suffit, sinon en grille.
 struct Foot { int id; Str text; int width; unsigned look; }; std::vector<Foot> low = {{ShowPreview, A.view == Preview ? "Fermer l'aperçu" : "Aperçu Studio", 150, 0}, {ObsLinks, "Liens OBS", 110, 0}};
 if (A.view == Settings) { low.push_back({Help, "Aide", 100, 0}); low.push_back({More, "Dépannage", 130, 0}); }
 else { low.push_back({UsefulLinks, "Liens utiles", 110, 0}); if (Outdated()) low.push_back({Update, tiny ? "Mise à jour extension" : "Mettre à jour l'extension", 226, Primary}); else if (A.update.state == 2 || A.update.state == 5) low.push_back({NewVersion, A.update.state == 5 ? "Téléchargement " + std::to_string(A.update.percent) + " %" : "Installer la " + VersionName(A.update.found), 226, Primary}); }
 low.push_back({OpenSettings, A.view == Settings ? "Retour au compteur" : "Réglages", 170, 0});
 const int count = (int)low.size(); int sum = m * 2 + (count - 1) * 10; for (auto& f : low) sum += f.width; const bool line1 = sum <= w + 4; const int per = line1 ? count : tiny ? 2 : count > 4 ? 3 : count, lines = (count + per - 1) / per, foot = h - m - lines * 34 - (lines - 1) * 8, bottom = foot - (tiny ? 12 : 18);
 v.push_back({Logo, Rc(m, 22, 44, 44)}); v.push_back(Txt(m + 56, under ? 22 : 18, left - 56, under ? 44 : 28, A.view == Settings ? "Réglages" : A.view == Preview && has ? Grouped(d.last) + " abonnés" : "SublyCount", tiny ? 18 : 20, Text, Bold)); v.push_back(under ? Txt(m, 70, w - m * 2, 22, "● " + st, 13, c) : Txt(m + 56, 46, left - 56, 22, "● " + st, 13, c));
 v.push_back({Box, Rc(right - pair, 22, pair, 40), "", 14, Gray}); for (int k = 0; k < 2; k++) v.push_back(Btn(Slot0 + k, right - pair + 3 + k * each, 25, each, 34, (tiny ? "" : "Compte ") + std::to_string(k + 1), k == i ? (int)Primary : 0)); // les deux comptes dans un même bloc
 if (out) { if (slim) v.push_back({Cross, Rc(w - m - 40, 22, 40, 40), "", 0, Text, 0, Disconnect}); else v.push_back(Btn(Disconnect, w - m - 126, 22, 126, 40, "Déconnecter")); }
 A.ui.tall = 0;
 if (A.view == Counter) {
  if (has) {
   // Trois cases côte à côte, trois lignes dans une fenêtre étroite, moins si la hauteur manque. Le nombre garde toujours sa place.
   const int room = bottom - top, wide = std::min(w - m * 2, 1700), x0 = (w - wide) / 2, gap = 14; const bool three = wide >= 640, stack = quiet && w < 600, both = quiet && room >= (stack ? 230 : 0); const int askH = ask ? stack && both ? 112 : 74 : 16;
   const int rows = three ? room - 100 - askH >= 100 : std::max(0, std::min(3, (room - askH - 116) / 52)), cards = bottom - (three ? rows * 100 : std::max(0, rows * 52 - 8)), end = cards - askH, cw = three ? (wide - gap * 2) / 3 : wide;
   auto stat = [&](int at, int row, const Str& t, COLORREF tint) { if (row >= rows * (three ? 3 : 1)) return; Item a{Stat, three ? Rc(x0 + at * (cw + gap), cards, at == 2 ? wide - 2 * (cw + gap) : cw, 100) : Rc(x0, cards + row * 52, cw, 44), t}; a.color = tint; v.push_back(a); };
   const int most = std::max(60, end - top - 30), big = std::min(most, std::max(60, (w - m * 2) * 42 / 100)), off = (most - big) / 2; // en hauteur, le nombre et son texte restent ensemble
   v.push_back({Number, Rc(m, top - 4 + off, w - m * 2, big), "", (int)A.ui.number.to}); const Str hour = Clock(Shown(s.live), true);
   v.push_back(Txt(m, end - 32 - off, w - m * 2, 26, tiny ? Str("abonnés · ") + (s.live ? "lu à " + hour : "dernier nombre connu") : Str("abonnés · ") + (s.live ? "total exact de YouTube Studio" + Str(live ? " · lu à " : " · dernière lecture à ") + hour : linked && !late && !signin ? "dernier nombre connu · mise à jour en cours…" : "dernier nombre connu"), 15, Muted, Center));
   i64 x = d.ChangeOn(day), gained = d.day == day ? d.gained : 0; stat(0, 1, "Évolution du jour\n" + Str(x > 0 ? "+" : x < 0 ? "−" : "") + Grouped(std::llabs(x)) + "\n" + (d.day != day ? Str("en attente de la première lecture") : d.from ? "depuis " + Clock(d.from, false) : ""), x > 0 ? Green : x < 0 ? Amber : Text);
   stat(1, 2, "Nouveaux abonnés du jour\n" + Grouped(gained) + "\ndétectés en direct", gained ? Red : Text);
   Str when = s.last.empty() ? (s.lastNote == "vide" ? "aucun abonné public récent" : s.lastNote == "introuvable" ? "liste introuvable dans YouTube Studio" : "recherche dans YouTube Studio…") : s.lastAt && OnDay(s.lastAt, day) ? "repéré " + Moment(s.lastAt) : s.lastDay ? OnDay(s.lastDay, day) ? Str("abonné aujourd'hui") : "abonné " + Moment(s.lastDay) : s.lastAt ? "repéré " + Moment(s.lastAt) : "abonnements publics seulement";
   bool unnamed = s.gainAt > s.lastAt && OnDay(s.gainAt, day); if (unnamed) when = "+" + Grouped(s.gain) + " " + Moment(s.gainAt) + (Wall() - s.gainAt < 180000 ? ", nom en recherche…" : ", nom non public"); /* le compteur a monté après ce nom */
   stat(2, 0, "Dernier abonné\n" + (unnamed ? Str(s.gain > 1 ? "Nouveaux abonnés" : "Nouvel abonné") : s.last.empty() ? Str("–") : s.last) + "\n" + when, unnamed || !s.last.empty() ? Text : Muted);
   if (ask) {
    const Str text = signin ? "Me reconnecter à Google" : "Rouvrir YouTube Studio"; const int bw = std::min(300, w - m * 2), two = both && !stack ? 90 : 0; // sans place pour deux boutons, l'extension reste dans les réglages
    v.push_back(Btn(Connect, w / 2 - bw / 2 - two, end + (stack && both ? 6 : 12), bw, 48, text, Primary)); if (both) v.push_back(stack ? Btn(Install, w / 2 - 95, end + 62, 190, 36, "Installer l'extension") : Btn(Install, w / 2 + 76, end + 18, 180, 36, "Installer l'extension"));
   }
  } else {
   const bool small = tiny || bottom - top < 300; const int bw = std::min(320, w - m * 2), need = small ? 178 : 220, y = small ? std::max(top, (top + bottom - need) / 2) : (top + bottom) / 2 - 110, a = small ? 34 : 52, b = small ? 90 : 112, e = small ? 142 : 178;
   v.push_back(Txt(m, y, w - m * 2, small ? 30 : 44, linked ? "En attente du compteur" : "Connecte ta chaîne YouTube", small ? 22 : 30, Text, Bold | Center)); v.push_back(Txt(small ? m : m + 20, y + a, w - m * 2 - (small ? 0 : 40), small ? 50 : 44, linked ? "Le nombre s'affiche dès que ta page Studio est ouverte." : tiny ? "Le logiciel utilise ton navigateur, là où tu es déjà connecté." : "Le logiciel utilise ton navigateur, là où tu es déjà connecté. Aucun mot de passe demandé.", small ? 14 : 15, Muted, Center | Wrap));
   if (ask) { v.push_back(Btn(Connect, w / 2 - bw / 2, y + b, bw, small ? 44 : 52, signin ? "Me reconnecter à Google" : linked ? "Rouvrir YouTube Studio" : "Connecter mon compte Google", Primary)); if (quiet) v.push_back(Btn(Install, w / 2 - 95, y + e, 190, 34, "Installer l'extension")); }
  }
 } else if (A.view == Settings) {
  // Une ligne par réglage : ce que ça fait, puis le bouton ou l'interrupteur.
  // Un texte trop long passe à la ligne et agrandit sa case. La liste défile quand la hauteur manque.
  const int wide = std::min(w - m * 2, 1700), x0 = (w - wide) / 2, bw = wide < 640 ? 132 : 150, side = wide < 640 ? 14 : 18, tw = wide - bw - (wide < 640 ? side * 2 + 12 : 60); int y = top + 2 - A.ui.scroll;
  auto line = [&](const Str& name, const Str& what, int id, const Str& button, int sw = -1) {
   const int tn = wide < 640 ? button.empty() && sw < 0 ? wide - side * 2 : sw >= 0 ? wide - 52 - side * 2 - 12 : tw : tw, hn = std::max(22, A.ui.Tall(name, tn, 15, true)), hw = std::max(20, A.ui.Tall(what, tn, 13, false)), box = hn + hw + 16; const unsigned wn = hn > 26 ? Wrap : 0, ww = hw > 24 ? Wrap : 0;
   v.push_back({Box, Rc(x0, y, wide, box), "", 13, Card, Body}); v.push_back(Txt(x0 + side, y + 8, tn, hn, name, 15, Text, Bold | Body | wn)); v.push_back(Txt(x0 + side, y + 8 + hn, tn, hw, what, 13, Muted, Body | ww));
   if (sw >= 0) v.push_back({Switch, Rc(x0 + wide - side - 52, y + (box - 28) / 2, 52, 28), "", sw, Text, Body, id}); else if (!button.empty()) v.push_back(Btn(id, x0 + wide - side - bw, y + (box - 34) / 2, bw, 34, button, OnCard | Body)); y += box + 8;
  };
  line("Ouvrir mes pages au démarrage", "YouTube Studio s'ouvre tout seul quand tu lances SublyCount.", AutoStart, "", A.autoStart);
  line("Afficher les nombres dans OBS", A.paused ? "En pause : OBS et Streamlabs n'affichent rien." : "OBS et Streamlabs reçoivent tes nombres en direct.", Broadcast, "", !A.paused);
  for (int k = 0; k < 2; k++) line("Compte " + std::to_string(k + 1) + (A.src[k].external && A.day[k].last >= 0 ? " · " + Grouped(A.day[k].last) + " abonnés" : ""), SettingState(k), Reopen0 + k, !A.src[k].external ? "Connecter" : A.src[k].adopted ? "Voir la page" : "Rouvrir la page");
  Str ver; { Hold x; ver = A.link.client; } bool ok = !quiet && ver == EXTENSION; line("Extension du navigateur", quiet ? "Pas connectée. Elle lit le nombre dans YouTube Studio." : ok ? "Connectée, à jour." : "Connectée, mais une mise à jour est disponible.", Extension, quiet ? "Installer" : ok ? "Vérifier" : "Mettre à jour");
  { int u = A.update.state, at = y; line("Mises à jour", u == 1 ? "Recherche en cours…" : u == 2 ? "La version " + VersionName(A.update.found) + " est disponible." : u == 3 ? "Tu as la dernière version, la " APP_VERSION "." : u == 4 ? "Vérification impossible. Regarde ta connexion Internet." : u == 5 ? "Téléchargement : " + std::to_string(A.update.percent) + " %" : Str("Version " APP_VERSION "."), NewVersion, !UpdatesOn() || u == 1 || u == 5 ? "" : u == 2 ? "Installer" : "Rechercher"); if (wide >= 760) v.push_back(Btn(History, x0 + wide - side - bw - 10 - 222, at + 12, 222, 34, "Historique des mises à jour", OnCard | Body)); else line("Historique", "Les nouveautés, version par version.", History, "Ouvrir"); }
  A.ui.body = {0, top, w, bottom + 6}; A.ui.tall = y - 8 + 2 + A.ui.scroll - top; if (A.ui.scroll > A.ui.MaxScroll()) { A.ui.scroll = A.ui.MaxScroll(); Refresh(); return; }
 }
 for (int k = 0, x = m; k < count; k++) { auto& f = low[k]; if (line1) { v.push_back(Btn(f.id, k == count - 1 ? w - m - f.width : x, foot, f.width, 34, f.text, f.look)); x += f.width + 10; continue; } int row = k / per, in = std::min(per, count - row * per), bw = (w - m * 2 - (in - 1) * 8) / in; v.push_back(Btn(f.id, m + k % per * (bw + 8), foot + row * 42, bw, 34, f.text, f.look)); }
 PlaceHosts({m, top, w - m, bottom}); A.ui.Put(v); if (A.notes.open && (w != A.notes.cw || h != A.notes.ch)) A.notes.Layout(); if (Dialog::Current() && Dialog::Current()->refresh) Dialog::Current()->refresh();
}
static void SetView(View v) { bool left = A.view == Preview && v != Preview; A.view = v; A.ui.scroll = 0; Refresh(); if (left) SetTimer(A.h, TrimTimer, 1500, nullptr); } // aperçu fermé : la mémoire est rendue à Windows

// ---------------------------------------------------------------- comptes
static void Link1(int i, const Str& channel, const Str& url) { Source& s = A.src[i]; if (!channel.empty() && A.day[i].channel != channel) { A.day[i] = DayCount(); if (i == A.slot) A.ui.number.Show(-1); SaveDay(); } /* autre chaîne : son nombre n'est pas encore connu */ s.external = true; s.detached = false; s.error.clear(); s.live = 0; s.last.clear(); s.lastNote.clear(); s.lastAt = s.lastDay = s.gainAt = s.gain = 0; { Hold x; if (!channel.empty()) A.link.Assign(channel, i, url); else A.link.Forget(i); A.link.token[i] = RandomHex(16); A.link.embed[i].clear(); A.link.expired[i] = false; A.filter[i].Reset(); A.ext[i] = {}; } s.tries = 0; s.again = 0; A.started = Now(); SaveLink(); SaveSession(); Publish(); }
// Le navigateur du compte lié, sinon le premier trouvé. Rend l'adresse de sa page des extensions.
static Str ExtensionsPage(Wide& exe, Str& prof) {
 exe.clear(); for (auto& x : A.src) if (!x.browser.empty()) { exe = W(x.browser); prof = x.profile; break; }
 if (exe.empty()) { auto l = FindProfiles(); if (!l.empty()) { exe = l[0].exe; prof = l[0].folder; } }
 Str n = FileStem(exe); return Str(exe.empty() ? "brave" : n == "brave" ? "brave" : n == "msedge" ? "edge" : n == "vivaldi" ? "vivaldi" : n == "opera" || n == "launcher" ? "opera" : "chrome") + "://extensions";
}
// Flèche de souris, bords lissés : seize essais par point.
static void Pointer(Canvas& c, int x, int y) {
 static BYTE m[72 * 72]; static bool made = false;
 if (!made) { made = true; const float p[][2] = {{1, 1}, {1, 18}, {5, 14.4f}, {7.6f, 20.6f}, {10.6f, 19.3f}, {8, 13.3f}, {13.4f, 13.3f}}; for (int Y = 0; Y < 72; Y++) for (int X = 0; X < 72; X++) { int n = 0; for (int k = 0; k < 16; k++) { float px = (X + (k % 4 + .5f) / 4) / 3, py = (Y + (k / 4 + .5f) / 4) / 3; bool in = false; for (int a = 0, b = 6; a < 7; b = a++) if ((p[a][1] > py) != (p[b][1] > py) && px < (p[b][0] - p[a][0]) * (py - p[a][1]) / (p[b][1] - p[a][1]) + p[a][0]) in = !in; n += in; } m[Y * 72 + X] = (BYTE)(n * 255 / 16); } }
 for (int k = 0; k < 9; k++) if (k != 4) c.Mask(m, 72, 24, x + k % 3 - 1, y + k / 3 - 1, RGB(0, 0, 0)); c.Mask(m, 72, 24, x, y, RGB(255, 255, 255));
}
// Dessin d'une étape : ce que l'utilisateur doit voir à l'écran, avec l'endroit à utiliser entouré en rouge.
static void DrawStep(Canvas& c, const Item& t) {
 const COLORREF frame = RGB(58, 58, 58), page = RGB(38, 38, 38), bar = RGB(50, 50, 50), faint = RGB(74, 74, 74); int x = t.r.left, y = t.r.top, w = t.r.right - x, h = t.r.bottom - y; const UINT mid = DT_CENTER | DT_VCENTER | DT_SINGLELINE, left = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
 auto ring = [&](RECT r, float radius) { RECT o = r; InflateRect(&o, 4, 4); c.Round(o, radius + 4, Red); InflateRect(&o, -2, -2); c.Round(o, radius + 2, page); };
 c.Round(t.r, 14, frame); c.Round(Rc(x + 1, y + 1, w - 2, h - 2), 13, page); c.Round(Rc(x + 1, y + 1, w - 2, 30), 13, bar); c.Fill(Rc(x + 1, y + 18, w - 2, 14), bar);
 if (t.size != 3 && t.size != 6) { for (int k = 0; k < 3; k++) c.Round(Rc(x + 11 + k * 11, y + 13, 7, 7), 3.5f, faint); if (t.size == 5) { c.Round(Rc(x + 52, y + 8, 84, 24), 7, page); c.Round(Rc(x + 62, y + 17, 44, 6), 3, faint); } else c.Round(Rc(x + 50, y + 7, w - 62, 19), 9.5f, page); c.Write(t.text, Rc(x + 60, y + 7, w - 82, 19), 11, false, Muted, left); }
 if (t.size == 1) {
  c.Round(Rc(x + 14, y + 51, 22, 7), 3.5f, faint); RECT s = Rc(x + w - 44, y + 46, 30, 16); RECT zone = Rc(x + w - 165, y + 43, 155, 22); ring(zone, 11); c.Write("Mode développeur", Rc(x + w - 159, y + 43, 114, 22), 11, false, Text, left); c.Round(s, 8, RGB(230, 0, 46)); c.Round(Rc(s.right - 14, s.top + 2, 12, 12), 6, RGB(255, 255, 255));
  for (int k = 0; k < 2; k++) { int X = x + 14 + k * ((w - 36) / 2 + 8), W0 = (w - 36) / 2; c.Round(Rc(X, y + 82, W0, 34), 8, bar); c.Round(Rc(X + 8, y + 90, 18, 18), 5, faint); c.Round(Rc(X + 32, y + 92, W0 - 44, 5), 2.5f, faint); c.Round(Rc(X + 32, y + 102, W0 - 60, 5), 2.5f, frame); }
  Pointer(c, x + w - 26, y + 58);
 } else if (t.size == 2) {
  RECT b = Rc(x + 9, y + 44, w - 18, 26); ring(b, 13); c.Round(b, 13, faint); c.Write("Charger l'extension non empaquetée", b, 10, false, Text, mid);
  for (int k = 0; k < 2; k++) { int W0 = (w - 36) / 2; RECT o = Rc(x + 14 + k * (W0 + 8), y + 84, W0, 22); c.Round(o, 11, bar); c.Round(Rc(o.left + 16, y + 92, W0 - 32, 6), 3, faint); }
  Pointer(c, x + w - 50, y + 65);
 } else if (t.size == 3) {
  RECT p = Rc(x + 14, y + 40, w - 28, 24); c.Write("Sélectionne le dossier", Rc(x + 14, y + 1, w - 40, 30), 11, true, Text, left); ring(p, 8); c.Round(p, 8, RGB(24, 24, 24)); c.Write(t.text, Rc(p.left + 9, p.top, w - 46, 24), 11, false, Text, left);
  c.Round(Rc(x + 16, y + 80, 14, 8), 3, Amber); c.Round(Rc(x + 16, y + 83, 28, 19), 4, Amber); c.Write("Extension", Rc(x + 16, y + 102, 60, 16), 11, false, Muted, left);
  RECT b = Rc(x + w - 136, y + 87, 122, 24); ring(b, 12); c.Round(b, 12, faint); c.Write("Sélectionner un dossier", b, 10, true, Text, mid); Pointer(c, x + w - 34, y + 105);
 } else if (t.size == 4) { // YouTube Studio ouvert
  c.Round(Rc(x + 14, y + 42, 26, 18), 5, Red); for (int k = 0; k < 3; k++) for (int q = -k; q <= k; q++) c.Fill(Rc(x + 30 - k * 2, y + 51 + q, 2, 1), RGB(255, 255, 255)); c.Write("Studio", Rc(x + 46, y + 41, 80, 20), 12, true, Text, left); c.Round(Rc(x + w - 34, y + 41, 20, 20), 10, faint);
  for (int k = 0; k < 4; k++) c.Round(Rc(x + 14, y + 74 + k * 12, 34, 5), 2.5f, faint); for (int k = 0; k < 2; k++) { int W0 = (w - 78) / 2, X = x + 60 + k * (W0 + 6); c.Round(Rc(X, y + 72, W0, 44), 8, bar); c.Round(Rc(X + 8, y + 82, W0 - 30, 5), 2.5f, faint); c.Round(Rc(X + 8, y + 96, W0 - 16, 8), 4, faint); }
 } else if (t.size == 5) { // l'adresse sélectionnée, puis Ctrl + C
  RECT r = Rc(x + 12, y + 40, w - 24, 26); ring(r, 13); c.Round(r, 13, RGB(24, 24, 24)); c.Fill(Rc(x + 22, y + 45, w - 46, 16), RGB(40, 84, 150)); c.Write("…youtube.com/channel/UC…", Rc(x + 25, y + 40, w - 50, 26), 11, false, Text, left); Pointer(c, x + w - 50, y + 56);
  const char* key[] = {"Ctrl", "C"}; int X = x + w / 2 - 48; for (int k = 0; k < 2; k++) { int W0 = k ? 32 : 46; c.Round(Rc(X, y + 88, W0, 28), 7, faint); c.Round(Rc(X + 1, y + 88, W0 - 2, 25), 6, bar); c.Write(key[k], Rc(X, y + 88, W0, 25), 12, true, Text, mid); X += W0; if (!k) { c.Write("+", Rc(X, y + 88, 18, 25), 13, true, Muted, mid); X += 18; } }
 } else if (t.size == 6) { // la fenêtre du logiciel, bouton Coller
  c.Write("SublyCount", Rc(x + 14, y + 1, w - 40, 30), 11, true, Text, left); c.Round(Rc(x + 14, y + 50, w - 28, 32), 9, RGB(24, 24, 24)); c.Write("studio.youtube…", Rc(x + 24, y + 50, w - 112, 32), 11, false, Muted, left); RECT r = Rc(x + w - 80, y + 54, 62, 24); ring(r, 7); c.Round(r, 7, faint); c.Write("Coller", r, 11, true, Text, mid); Pointer(c, x + w - 38, y + 68);
  c.Round(Rc(x + w - 94, y + 96, 80, 20), 6, RGB(230, 0, 46)); c.Write("Connecter", Rc(x + w - 94, y + 96, 80, 20), 10, true, Text, mid);
 }
}
// Une étape : son dessin, son numéro, son titre, son texte et son bouton.
struct Step { const char *title, *text; Str art, button; int id; unsigned look; };
static void PutSteps(std::vector<Item>& v, const Step (&step)[3], int art) {
 const int w = 236; for (int i = 0; i < 3; i++) {
  int x = 24 + i * (w + 12), y = 86; v.push_back({Box, Rc(x, y, w, 324), "", 18, Card}); v.push_back({Sketch, Rc(x + 12, y + 12, w - 24, 128), step[i].art, art + i});
  v.push_back({Box, Rc(x + 14, y + 154, 26, 26), "", 14, RGB(230, 0, 46)}); v.push_back(Txt(x + 14, y + 154, 26, 26, std::to_string(i + 1), 14, RGB(255, 255, 255), Bold | Center)); v.push_back(Txt(x + 50, y + 154, w - 60, 26, step[i].title, 16, Text, Bold));
  v.push_back(Txt(x + 16, y + 188, w - 30, 76, step[i].text, 13, Muted, Wrap)); if (step[i].id) v.push_back(Btn(step[i].id, x + 12, y + 272, w - 24, 40, step[i].button, step[i].look));
 }
}
static void OpenTab(HWND h, const Wide& exe, const Str& prof, const Str& url) { Wide a = W((ProfileName(prof) ? "--profile-directory=\"" + prof + "\" " : Str()) + url); if ((INT_PTR)ShellExecuteW(h, L"open", exe.c_str(), a.c_str(), nullptr, SW_SHOWNORMAL) <= 32) MessageBoxW(h, L"Le navigateur n'a pas pu s'ouvrir.", L"SublyCount", MB_ICONWARNING); }
// Comment trouver le lien YouTube Studio. Vrai si l'utilisateur veut le coller.
static bool LinkHelpDialog(HWND owner, const Wide& exe, const Str& prof) {
 Dialog d; d.Create(owner, "Comment faire", 780, 488); d.sketch = DrawStep;
 const Step step[3] = {{"Ouvre la page", "Clique sur le bouton. YouTube Studio s'ouvre dans le navigateur choisi. Attends la fin du chargement.", "studio.youtube.com", "Ouvrir YouTube Studio", Alt, Primary},
  {"Copie l'adresse", "Clique sur l'adresse, tout en haut. Appuie sur Ctrl et C en même temps. Elle contient channel/UC.", "", "", 0, 0}, {"Colle le lien", "Reviens dans le logiciel et clique sur Coller. Il ne reste plus qu'à cliquer sur Connecter.", "", "Coller le lien", Ok, Primary}};
 std::vector<Item> v = {{Logo, Rc(28, 22, 44, 44)}, Txt(86, 18, 660, 28, "Trouve ton lien YouTube Studio", 20, Text, Bold), Txt(86, 46, 660, 22, "C'est l'adresse de ta page YouTube Studio. Trois étapes.", 13, Muted)}; PutSteps(v, step, 4);
 v.push_back(Txt(28, 424, 590, 44, "Le lien est facultatif. Sans lui, le logiciel ouvre YouTube Studio et reconnaît ta chaîne tout seul.", 13, Muted, Wrap)); v.push_back(Btn(Cancel, 636, 428, 120, 36, "Fermer")); d.Put(v);
 d.click = [&](int id) { if (id == Alt) OpenTab(d.h, exe, prof, "https://studio.youtube.com/"); else { d.result = id == Ok; d.done = true; } }; return d.Run();
}
static void ConnectDialog(int i) {
 std::vector<Profile> list = FindProfiles(true); if (list.empty()) { MessageBoxW(A.h, L"Aucun navigateur compatible trouvé sur ce PC. Installe Brave, Chrome, Edge, Opera ou Vivaldi, ouvre-le une fois, puis réessaie.", L"SublyCount", MB_ICONINFORMATION); return; }
 // Six navigateurs par page, en deux colonnes. Au-delà, un bouton montre les suivants.
 const int n = (int)list.size(), per = 6; int pick = 0, page = 0; for (int k = 0; k < n; k++) if (U(list[k].exe) == A.src[i].browser && list[k].folder == A.src[i].profile) pick = k; page = pick / per;
 const int rows = (std::min(n, per) + 1) / 2, low = 152 + rows * 64;
 Dialog d; d.Create(A.h, "Connecter le compte " + std::to_string(i + 1), 600, low + 226); Str channel; const int px = Px(28, d.z); std::vector<HICON> icons(n); for (int k = 0; k < n; k++) if (PrivateExtractIconsW(list[k].exe.c_str(), 0, px, px, &icons[k], nullptr, 1, 0) != 1) icons[k] = nullptr;
 d.sketch = [&](Canvas& c, const Item& t) { // un navigateur : son icône, son nom, son profil
  int k = t.id - Pick0, x = t.r.left, y = t.r.top, w = t.r.right - x; if (k < 0 || k >= n) return; bool on = t.size, over = d.hot == t.id; COLORREF edge = d.keys && d.focus == t.id ? (COLORREF)Text : on ? RGB(230, 0, 46) : over ? RGB(74, 74, 74) : (COLORREF)Gray;
  c.Round(t.r, 14, edge); c.Round(Rc(x + 2, y + 2, w - 4, 52), 12, on ? RGB(52, 30, 35) : over ? RGB(52, 52, 52) : (COLORREF)Gray);
  if (icons[k]) c.Icon(icons[k], x + 14, y + 14, 28); else { c.Round(Rc(x + 14, y + 14, 28, 28), 8, RGB(74, 74, 74)); c.Write(list[k].browser.substr(0, 1), Rc(x + 14, y + 14, 28, 28), 14, true, Text, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
  const UINT one = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS; c.Write(list[k].browser, Rc(x + 54, y + 9, w - 94, 20), 15, true, Text, one); c.Write(list[k].title, Rc(x + 54, y + 29, w - 94, 18), 12, false, Muted, one);
  RECT dot = Rc(x + w - 32, y + 19, 18, 18); c.Round(dot, 9, on ? RGB(230, 0, 46) : RGB(96, 96, 96)); InflateRect(&dot, on ? -5 : -2, on ? -5 : -2); c.Round(dot, on ? 4.f : 7.f, on ? RGB(255, 255, 255) : over ? RGB(52, 52, 52) : (COLORREF)Gray);
 };
 d.refresh = [&] {
  auto badge = [](std::vector<Item>& v, int y, int k, const char* title) { v.push_back({Box, Rc(40, y, 26, 26), "", 14, RGB(230, 0, 46)}); v.push_back(Txt(40, y, 26, 26, std::to_string(k), 14, RGB(255, 255, 255), Bold | Center)); v.push_back(Txt(76, y, 300, 26, title, 16, Text, Bold)); };
  std::vector<Item> v = {{Logo, Rc(28, 22, 44, 44)}, Txt(86, 18, 480, 28, "Connecte le compte " + std::to_string(i + 1), 20, Text, Bold), Txt(86, 46, 480, 22, "Deux étapes. Le logiciel ne te demande jamais ton mot de passe.", 13, Muted), {Box, Rc(24, 86, 552, rows * 64 + 58), "", 18, Card}};
  badge(v, 98, 1, "Où es-tu connecté à YouTube ?"); if (n > per) v.push_back(Btn(Alt, 440, 95, 120, 32, "Voir la suite", OnCard));
  for (int k = page * per; k < std::min(n, (page + 1) * per); k++) { int at = k - page * per; v.push_back({Sketch, Rc(40 + at % 2 * 264, 134 + at / 2 * 64, 256, 56), list[k].title, k == pick, Text, 0, Pick0 + k}); }
  v.push_back({Box, Rc(24, low + 4, 552, 150), "", 18, Card}); badge(v, low + 16, 2, "Lien YouTube Studio"); v.push_back({Box, Rc(256, low + 17, 88, 24), "", 14, Gray}); v.push_back(Txt(256, low + 17, 88, 24, "facultatif", 12, Muted, Center));
  v.push_back({Box, Rc(40, low + 52, 520, 40), "", 14, Gray}); v.push_back(Btn(Copy0, 462, low + 55, 95, 34, "Coller", OnCard)); v.push_back(Txt(40, low + 102, 350, 42, "C'est l'adresse de ta page YouTube Studio.\nTu peux aussi laisser vide.", 13, Muted, Wrap)); v.push_back(Btn(Help, 414, low + 104, 146, 36, "Comment faire ?", OnCard));
  v.push_back(Btn(Cancel, 248, low + 168, 130, 42, "Annuler")); v.push_back(Btn(Ok, 388, low + 168, 188, 42, "Connecter", Primary)); d.Put(v);
 };
 d.Edit(54, low + 63, 396, ChannelOf(i), false, true);
 d.click = [&](int id) {
  if (id == Cancel) { d.done = true; return; } if (id >= Pick0) { pick = id - Pick0; d.refresh(); return; } if (id == Alt) { page = (page + 1) * per < n ? page + 1 : 0; d.refresh(); return; }
  if (id == Help) { if (!LinkHelpDialog(d.h, list[pick].exe, list[pick].folder)) return; id = Copy0; }
  if (id == Copy0) { SendMessageW(d.fields[0], EM_SETSEL, 0, -1); SendMessageW(d.fields[0], WM_PASTE, 0, 0); SetFocus(d.fields[0]); return; }
  Str t = d.TextOf(0); while (!t.empty() && t.back() == ' ') t.pop_back(); channel = ChannelIn(t); if (!t.empty() && channel.empty()) { MessageBoxW(d.h, L"Identifiant non reconnu. Il commence par UC et contient 24 caractères.", L"Chaîne", MB_ICONINFORMATION); return; }
  if (list[pick].browser == "Firefox") { MessageBoxW(d.h, L"Firefox ne marche pas avec SublyCount : l'extension qui lit le nombre n'existe pas pour lui. Choisis Brave, Chrome, Edge, Opera ou Vivaldi.", L"Navigateur non compatible", MB_ICONINFORMATION); return; } d.result = 1; d.done = true;
 };
 int answer = d.Run(Ok); for (HICON k : icons) if (k) DestroyIcon(k);
 if (!answer) return; A.src[i].browser = U(list[pick].exe); A.src[i].profile = list[pick].folder; Link1(i, channel, channel.empty() ? "" : UrlFor(channel)); if (!Open(i)) MessageBoxW(A.h, L"Le navigateur n'a pas pu s'ouvrir.", L"SublyCount", MB_ICONWARNING); Refresh();
}
static void ConnectOrOpen(int i) { A.src[i].tries = 0; A.src[i].again = 0; if (Expired(i) && A.src[i].adopted && IsWindow(A.src[i].win)) { A.slot = i; A.ui.number.Show(A.day[i].last); SetView(Preview); return; } if (!A.src[i].external) { A.slot = i; ConnectDialog(i); return; } if (!Open(i)) { MessageBoxW(A.h, L"Navigateur introuvable. Choisis-le à nouveau.", L"SublyCount", MB_ICONINFORMATION); ConnectDialog(i); } Refresh(); }
static HWND leavingWindow[2];
static void DisconnectAccount(int i) {
 Source& s = A.src[i]; if (s.leaving || MessageBoxW(A.h, W("Déconnecter le compte " + std::to_string(i + 1) + " du logiciel ? Tu restes connecté à YouTube dans ton navigateur.").c_str(), L"Déconnecter", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
 { Hold x; Str c = A.link.ChannelOf(i); A.link.token[i].clear(); A.link.embed[i].clear(); A.link.Forget(i); if (!c.empty() && A.link.SlotOf(c) < 0) A.link.Ignore(c, false); A.filter[i].Reset(); A.ext[i] = {}; }
 leavingWindow[i] = s.adopted && s.own ? s.win : nullptr; s.external = false; s.detached = true; s.leaving = true; s.live = 0; s.opened = Now(); s.browser.clear(); s.profile.clear(); s.last.clear(); s.lastNote.clear(); s.lastAt = s.lastDay = s.gainAt = s.gain = 0; Saved(i) = Json::Map(); A.day[i] = DayCount(); if (i == A.slot) A.ui.number.Show(-1); if (A.view == Preview) A.view = Counter; SaveLink(); SaveDay(); SaveSession(); Publish(); Refresh();
}
static void AskChannel() {
 Link::Pending p; { Hold x; bool any = false; for (auto& q : A.link.pending) if (!q.prompted) { q.prompted = true; p = q; any = true; break; } if (!any) return; } A.prompting = true; ShowWindow(A.h, IsIconic(A.h) ? SW_RESTORE : SW_SHOW);
 Dialog d; d.Create(A.h, "Chaîne détectée", 560, 220); Str n = IsDigits(p.count) ? " (" + Grouped(strtoll(p.count.c_str(), nullptr, 10)) + " abonnés)" : ""; std::vector<Item> v = {Txt(28, 24, 504, 28, "Une chaîne est ouverte dans YouTube Studio" + n, 16, Text, Bold), Txt(28, 60, 504, 50, "Sur quel compte veux-tu l'afficher ? Le choix est retenu. Si ce compte a déjà une chaîne, elle est remplacée.", 13, Muted, Wrap), Btn(Ok, 28, 136, 150, 48, "Compte 1", Primary), Btn(Alt, 192, 136, 150, 48, "Compte 2", Primary), Btn(Cancel, 356, 142, 176, 36, "Ignorer cette chaîne")}; d.Put(v); d.click = [&](int id) { d.result = id; d.done = true; }; int r = d.Run();
 if (r == Ok || r == Alt) { int i = r == Alt; if (A.src[i].adopted) Release(i); if (A.src[i].browser.empty()) { auto l = FindProfiles(); if (!l.empty()) { A.src[i].browser = U(l[0].exe); A.src[i].profile = l[0].folder; } } Link1(i, p.id, p.url); A.slot = i; A.ui.number.Show(A.day[i].last); } else { Hold x; A.link.Ignore(p.id, r == Cancel); } SaveLink(); A.prompting = false; Refresh();
}

// ---------------------------------------------------------------- fenêtres secondaires
static void ExtensionDialog() {
 Dialog d; d.Create(A.h, "Extension du navigateur", 780, 488); Wide folder = P().data + L"\\Extension", exe; Str prof, page = ExtensionsPage(exe, prof); d.sketch = DrawStep;
 d.refresh = [&] {
  Str ver; bool on; { Hold x; ver = A.link.client; on = Now() - A.link.seen < 20000; } bool ok = on && ver == EXTENSION; const unsigned main = ok ? OnCard : Primary;
  std::vector<Item> v = {{Logo, Rc(28, 22, 44, 44)}, Txt(86, 18, 660, 28, ok ? "L'extension est prête" : "Ajoute l'extension à ton navigateur", 20, Text, Bold), Txt(86, 46, 660, 22, ok ? "● Connectée et à jour. Tu n'as rien à faire." : on ? "● Version " + ver + " connectée, version " EXTENSION " attendue. Supprime l'ancienne, puis suis les trois étapes." : "● Pas encore connectée. Trois étapes, une seule fois.", 13, ok ? Green : Amber)};
  const Step step[3] = {
   {"Mode développeur", "Ouvre la page des extensions. Active l'interrupteur en haut à droite. Si une ancienne version est là, supprime-la.", page, "Ouvrir la page", Ok, main},
   {"Charge l'extension", "Copie le chemin du dossier ici. Puis clique sur ce bouton dans le navigateur.", page, d.result == 7 ? "Chemin copié" : "Copier le chemin", Copy0, main},
   {"Choisis le dossier", "Colle le chemin dans la barre du haut avec Ctrl + V. Appuie sur Entrée, puis sur Sélectionner un dossier.", "…\\sublycount\\Extension", "Ouvrir le dossier", Alt, OnCard}};
  PutSteps(v, step, 1);
  v.push_back(Txt(28, 424, 590, 44, "Elle se met ensuite à jour toute seule. Elle lit seulement le nombre d'abonnés et le dernier abonné dans YouTube Studio, jamais ton mot de passe.", 13, Muted, Wrap)); v.push_back(Btn(Cancel, 636, 428, 120, 36, "Fermer")); d.Put(v);
 };
 d.click = [&](int id) {
  if (id == Cancel) d.done = true; else if (id == Copy0) { if (CopyText(d.h, U(folder))) d.result = 7; d.refresh(); } else if (id == Alt) OpenLink(d.h, folder);
  else { page = ExtensionsPage(exe, prof); if (exe.empty()) { MessageBoxW(d.h, L"Aucun navigateur compatible trouvé. Installe Brave, Chrome, Edge, Opera ou Vivaldi, ouvre-le une fois, puis réessaie.", L"Extension du navigateur", MB_ICONINFORMATION); return; } OpenTab(d.h, exe, prof, page); }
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
 wchar_t f[1024] = L"compteur-abonnes.png", start[MAX_PATH] = L""; DWORD n = sizeof start; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders", L"My Pictures", RRF_RT_REG_SZ, nullptr, start, &n)) start[0] = 0;
 OPENFILENAMEW o{sizeof o}; o.hwndOwner = d.h; o.lpstrFilter = L"Image PNG\0*.png\0"; o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrInitialDir = start[0] ? start : nullptr; o.lpstrTitle = L"Où enregistrer l'image ?"; o.lpstrDefExt = L"png"; o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
 if (!GetSaveFileNameW(&o)) return; if (_wcsicmp(f, from.c_str()) && !CopyFileW(from.c_str(), f, FALSE)) { MessageBoxW(d.h, L"Windows refuse l'écriture dans ce dossier. Choisis-en un autre.", L"Image", MB_ICONWARNING); return; } d.result = 9; d.refresh();
}
static void LinksDialog() {
 if (!A.serverOk) { MessageBoxW(A.h, L"Le serveur local n'a pas pu démarrer. Ferme l'autre logiciel qui utilise le port 18765, puis relance SublyCount.", L"Liens OBS", MB_ICONWARNING); return; }
 Dialog d; Wide img = P().data + L"\\Images\\compteur-abonnes.png"; if (!Exists(img)) img = P().base + L"\\Images\\compteur-abonnes.png"; bool pic = Exists(img); d.Create(A.h, "Liens OBS", 600, pic ? 460 : 320); if (pic) LoadPicture(d, img, Px(272, d.z), Px(100, d.z));
 Str url[2] = {"http://127.0.0.1:18765/1", "http://127.0.0.1:18765/2"}; int copied = -1; ULONGLONG since = 0;
 d.refresh = [&] {
  if (GetTickCount64() - since > 2500) copied = -1; // « Copié » s'efface tout seul
  std::vector<Item> v = {Txt(28, 16, 544, 24, "Dans OBS ou Streamlabs, ajoute une source Navigateur et colle ton lien.", 14)}; int x = 28;
  auto pill = [&](int left, int y, int w, const Str& t) { v.push_back({Box, Rc(left, y, w, 26), "", 14, Gray}); v.push_back(Txt(left, y, w, 26, t, 13, Muted, Center)); };
  for (auto& p : {std::make_pair("Largeur 500", 96), std::make_pair("Hauteur 150", 98), std::make_pair("Fond transparent", 126)}) { pill(x, 46, p.second, p.first); x += p.second + 8; }
  for (int i = 0; i < 2; i++) {
   int y = 88 + i * 110; v.push_back({Box, Rc(24, y, 552, 98), "", 18, Card}); v.push_back(Txt(44, y + 12, 200, 26, "Compte " + std::to_string(i + 1), 16, Text, Bold)); if (A.day[i].last >= 0) pill(414, y + 12, 146, Grouped(A.day[i].last) + " abonnés");
   v.push_back({Box, Rc(40, y + 46, 520, 40), "", 14, Gray}); v.push_back(Btn(Copy0 + i, 452, y + 49, 105, 34, copied == i ? "Copié" : "Copier", copied == i ? OnCard : Primary));
  }
  if (pic) { v.push_back({Box, Rc(24, 308, 552, 128), "", 18, Card}); v.push_back({Picture, Rc(38, 322, 272, 100)}); v.push_back(Txt(332, 322, 230, 24, "Image du compteur", 16, Text, Bold)); v.push_back(Txt(332, 346, 230, 22, "À placer derrière ton nombre.", 13, Muted)); v.push_back(Btn(Ok, 330, 380, 200, 40, d.result == 9 ? "Image enregistrée" : "Enregistrer l'image", Primary)); }
  d.Put(v);
 };
 for (int i = 0; i < 2; i++) d.Edit(58, 88 + i * 110 + 57, 380, url[i], true, true);
 d.click = [&](int id) { if (id == Ok) SavePicture(d, img); else if (CopyText(d.h, url[id - Copy0])) { copied = id - Copy0; since = GetTickCount64(); d.refresh(); } }; d.Run();
}
static void UsefulDialog() {
 Dialog d; d.Create(A.h, "Liens utiles", 600, 244); const char *name[] = {"Cadre animé", "Manette"}, *url[] = {"https://theowoo.github.io/agbg/", "https://gamepadviewer.com/"}; bool copied[2] = {};
 d.refresh = [&] { std::vector<Item> v = {Txt(28, 20, 544, 42, "Ouvrir affiche le site dans ton navigateur. Règle ton rendu, puis colle l'adresse obtenue dans une source Navigateur d'OBS.", 13, Muted, Wrap)}; for (int i = 0; i < 2; i++) { v.push_back(Txt(28, 74 + i * 78, 400, 24, name[i], 16, Text, Bold)); v.push_back(Btn(Copy0 + i, 358, 102 + i * 78, 104, 34, copied[i] ? "Copié" : "Copier")); v.push_back(Btn(Open0 + i, 468, 102 + i * 78, 104, 34, "Ouvrir", Primary)); } d.Put(v); };
 for (int i = 0; i < 2; i++) d.Edit(28, 106 + i * 78, 320, url[i], true); d.click = [&](int id) { if (id >= Open0) OpenLink(d.h, W(url[id - Open0])); else if (CopyText(d.h, url[id - Copy0])) { copied[id - Copy0] = true; d.refresh(); } }; d.Run();
}
struct Found { std::vector<HWND> h; std::vector<Wide> t; };
static BOOL CALLBACK ListWindows(HWND h, LPARAM p) { if (!IsWindowVisible(h)) return TRUE; wchar_t b[256]; int n = GetWindowTextW(h, b, 256); if (n && BrowserWindow(h)) { ((Found*)p)->h.push_back(h); ((Found*)p)->t.push_back(b); } return TRUE; }
static void PickWindow(int i) {
 Found f; EnumWindows(ListWindows, (LPARAM)&f); if (f.h.empty()) { MessageBoxW(A.h, L"Aucune fenêtre de navigateur ouverte. Mets l'onglet YouTube Studio dans sa propre fenêtre, puis réessaie.", L"SublyCount", MB_ICONINFORMATION); return; }
 Dialog d; d.Create(A.h, "Choisir la page du compte " + std::to_string(i + 1), 560, 210); std::vector<Item> v = {Txt(28, 20, 504, 44, "Mets l'onglet YouTube Studio seul dans une fenêtre, puis choisis-la ici. Toute la fenêtre choisie entre dans SublyCount.", 13, Muted, Wrap), Btn(Ok, 28, 134, 200, 48, "Afficher ici", Primary), Btn(Cancel, 242, 140, 120, 36, "Annuler")}; d.Put(v); HWND box = d.List(28, 80, 504); for (auto& t : f.t) SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)t.c_str()); SendMessageW(box, CB_SETCURSEL, 0, 0); int pick = -1; d.click = [&](int id) { if (id == Ok) { pick = (int)SendMessageW(box, CB_GETCURSEL, 0, 0); d.result = 1; } d.done = true; };
 if (!d.Run(Ok) || pick < 0 || !IsWindow(f.h[pick])) return; HWND old = A.src[i].adopted && A.src[i].own ? A.src[i].win : nullptr; Release(i); if (IsWindow(old)) ShowWindowAsync(old, SW_SHOWMINNOACTIVE); /* l'ancienne page ne se pose pas sur le logiciel */ Str e = Attach(i, f.h[pick], false); A.src[i].error = e; if (e.empty()) { A.src[i].detached = false; A.slot = i; SetView(Preview); } else { Log(i, e); MessageBoxW(A.h, W(e).c_str(), L"SublyCount", MB_ICONWARNING); }
}
static void Troubleshoot() {
 HMENU m = CreatePopupMenu(); for (int i = 0; i < 2; i++) AppendMenuW(m, A.src[i].external ? 0 : MF_GRAYED, 1 + i, W("Compte " + std::to_string(i + 1) + " : choisir la page à la main").c_str()); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, 0, 3, L"Proposer à nouveau les chaînes ignorées"); AppendMenuW(m, 0, 4, L"Copier la clé de liaison manuelle"); AppendMenuW(m, 0, 5, L"Ouvrir le journal");
 POINT p{0, 0}; for (auto& t : A.ui.items) if (t.id == More) { RECT r = Scale(t.r, A.ui.z); p = {r.left, r.top - 4}; } ClientToScreen(A.h, &p); int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN, p.x, p.y, 0, A.h, nullptr); DestroyMenu(m);
 if (id == 1 || id == 2) PickWindow(id - 1); else if (id == 3) { { Hold x; A.link.ignored.clear(); A.link.sessionIgnored.clear(); A.link.dirty = true; } SaveLink(); MessageBoxW(A.h, L"Les chaînes ignorées seront proposées à la prochaine ouverture de leur page.", L"SublyCount", MB_ICONINFORMATION); } else if (id == 4) CopyText(A.h, A.server.key); else if (id == 5) OpenLink(A.h, P().data + L"\\journal.txt");
}

// ---------------------------------------------------------------- vie du logiciel
static void Restore() { ShowWindow(A.h, IsIconic(A.h) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(A.h); }
static void TogglePause() { A.paused = !A.paused; A.saveSession = true; Publish(); Refresh(); }
static void Tray(DWORD what) { NOTIFYICONDATAW n{sizeof n}; n.hWnd = A.h; n.uID = 1; if (what == NIM_ADD) { n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; n.uCallbackMessage = WM_TRAY; n.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED); wcscpy(n.szTip, L"SublyCount · Tes abonnés en direct"); } Shell_NotifyIconW(what, &n); }
static void TrayMenu() { HMENU m = CreatePopupMenu(); AppendMenuW(m, 0, 1, L"Ouvrir SublyCount"); AppendMenuW(m, 0, 2, A.paused ? L"Afficher les nombres dans OBS" : L"Mettre OBS en pause"); AppendMenuW(m, 0, 3, L"Quitter"); SetMenuDefaultItem(m, 1, FALSE); POINT p; GetCursorPos(&p); SetForegroundWindow(A.h); int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, A.h, nullptr); PostMessageW(A.h, WM_NULL, 0, 0); DestroyMenu(m); if (id == 1) Restore(); else if (id == 2) TogglePause(); else if (id == 3) PostMessageW(A.h, WM_CLOSE, 0, 0); }
static void ReadLive() {
 if (A.closing) return; bool changed = false;
 for (int i = 0; i < 2; i++) {
  Link::Recent r; { Hold x; r = A.link.recent[i]; } Source& s = A.src[i];
  if (s.external && !r.note.empty()) { if (r.note != s.lastNote && (r.note == "liste" || r.note == "carte")) Log(i, r.note == "liste" ? "Dernier abonné : lu dans la liste complète, avec les dates" : "Dernier abonné : lu dans la carte, liste complète non trouvée"); s.lastNote = r.note; if (!r.name.empty() && (r.name != s.last || r.at != s.lastAt || r.day != s.lastDay)) { s.last = r.name; s.lastAt = r.at; s.lastDay = r.day; A.saveSession = true; } else if (r.name.empty() && r.note == "introuvable") Log(i, "Abonnés récents introuvables dans YouTube Studio"); }
  i64 n, at; Str ch, note; { Hold x; n = A.ext[i].n; at = A.ext[i].at; ch = A.link.ChannelOf(i); note = A.link.embed[i]; } if (!A.src[i].external || n < 0 || at <= A.src[i].shown) continue;
  if (!A.timed[i]) { A.timed[i] = true; char b[48]; i64 ms = at - A.started; snprintf(b, sizeof b, "Premier nombre reçu en %d,%d s", (int)(ms / 1000), (int)(ms / 100 % 10)); Log(i, b); }
  A.src[i].shown = A.src[i].live = at; A.src[i].tries = 0; A.src[i].again = 0; i64 before = A.day[i].last; bool same = A.day[i].channel == ch; if (!note.compare(0, 9, "Chiffres ")) Log(i, note);
  if (A.day[i].Feed(ch, n, Wall(), Today())) { changed = true; if (!same) { A.src[i].last.clear(); A.src[i].lastAt = A.src[i].lastDay = A.src[i].gainAt = 0; } else if (before >= 0 && n > before) { A.src[i].gainAt = Wall(); A.src[i].gain = n - before; } Log(i, "Nombre " + std::to_string(before) + " devient " + std::to_string(n)); if (i == A.slot) { if (same && before >= 0 && A.view == Counter && IsWindowVisible(A.h) && !IsIconic(A.h)) { A.ui.number.Animate(n); SetTimer(A.h, FrameTimer, 15, nullptr); } else A.ui.number.Show(n); } }
 }
 { Str day = Today(); Hold x; for (int i = 0; i < 2; i++) A.link.today[i] = A.day[i].ChangeOn(day); }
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
 if (!left) A.opening = false;
}
// Navigateur fermé ou planté pendant que le logiciel tourne : rouvert après 5, 15, 45, 120 puis 300 s. Ensuite, seul le bouton le rouvre.
static void Revive() {
 if (A.opening || !A.autoStart) return; i64 now = Now(), seen; { Hold x; seen = A.link.seen; } static const int wait[] = {5, 15, 45, 120, 300}; const Source* first = nullptr;
 for (auto& s : A.src) {
  if (!s.external || s.adopted || s.detached || s.leaving || !s.launched) continue; // jamais ouvert ici : rien à rouvrir
  if (now - seen < 4000 || BrowserReady(s.browser)) { s.again = 0; continue; }      // l'extension s'en charge
  if (first && first->browser == s.browser && first->profile == s.profile) continue;  // le même navigateur ramène les deux pages
  first = &s; if (!s.again) { if (s.tries < 5) s.again = now + wait[s.tries] * 1000; continue; } if (now < s.again) continue;
  s.again = 0; s.tries++; Log((int)(&s - A.src), "Navigateur fermé, réouverture " + std::to_string(s.tries) + " sur 5"); Open((int)(&s - A.src)); s.launched = now;
 }
}
static void Tick() {
 if (A.closing) return; i64 now = Now(); for (int i = 0; i < 2; i++) { Adopt(i); Source& s = A.src[i]; if (s.leaving && now - s.opened > 1500) { HWND w = leavingWindow[i]; if (s.adopted) Release(i); if (IsWindow(w)) PostMessageW(w, WM_CLOSE, 0, 0); leavingWindow[i] = nullptr; s.leaving = false; s.detached = false; s.opened = 0; } }
 if (A.opening) OpenPages(); else Revive();
 Str v; { Hold x; v = A.link.client; } if (!v.empty() && v != A.version) { A.version = v; Log(0, "Extension " + v); }
 static bool told = false; if (!told) { Hold x; told = A.link.stuck; if (told) Log(0, "Aucun nombre reçu, relance de l'extension demandée"); }
 SaveLink(); if (A.saveSession) SaveSession(); bool wait; { Hold x; wait = std::any_of(A.link.pending.begin(), A.link.pending.end(), [](auto& p) { return !p.prompted; }); } ShowNewNotes(); if (wait && !A.prompting && !A.notes.open && !Dialog::Current() && !A.opening && IsWindowEnabled(A.h)) AskChannel(); ReadLive();
}
// La recherche et le téléchargement tournent dans un second processus. Rien ne s'installe sans un oui.
static void LookForUpdate() { if (!UpdatesOn() || ((A.update.state == 1 || A.update.state == 5) && Now() - A.update.since < 120000)) return; A.update.since = Now(); A.update.state = StartUpdateProcess(false) ? 1 : 4; Refresh(); }
static void UpdateClick() {
 A.update.asked = true; if (A.update.state != 2) { LookForUpdate(); return; }
 if (MessageBoxW(A.h, W("Installer SublyCount " + VersionName(A.update.found) + " ? Le logiciel télécharge la mise à jour, vérifie sa signature, se ferme puis se relance. Tes réglages sont gardés.").c_str(), L"Mise à jour", MB_YESNO | MB_ICONQUESTION) != IDYES || A.closing) return;
 A.update.since = Now(); A.update.percent = 0; A.update.state = StartUpdateProcess(true) ? 5 : 4; Refresh();
}
static void BeginClose();
static void OnUpdate(int what, i64 value) {
 if (A.closing) return; if (what == UpAvailable && value > VersionNumber(APP_VERSION)) { A.update.found = value; A.update.state = 2; } else if (what == UpNone) A.update.state = 3; else if (what == UpProgress && A.update.state == 5) { A.update.percent = value; A.update.since = Now(); }
 else if (what == UpError) { bool wanted = value == 1; A.update.state = wanted ? 2 : A.update.asked ? 4 : 0; if (wanted) MessageBoxW(A.h, L"La mise à jour n'a pas pu être téléchargée ou vérifiée. Rien n'a été installé. Réessaie plus tard.", L"Mise à jour", MB_ICONWARNING); } else if (what == UpReady && A.update.state == 5) { BeginClose(); return; } Refresh();
}
static void Click(int id) {
 switch (id) {
  case Slot0: case Slot1: A.slot = id - Slot0; if (A.view == Settings) { A.view = Counter; A.ui.scroll = 0; } A.ui.number.Show(A.day[A.slot].last); A.saveSession = true; Refresh(); break;
  case Disconnect: DisconnectAccount(A.slot); break; case Connect: ConnectOrOpen(A.slot); break; case Install: case Update: case Extension: ExtensionDialog(); break;
  case ShowPreview: SetView(A.view == Preview ? Counter : Preview); break; case OpenSettings: SetView(A.view == Settings ? Counter : Settings); break; case ObsLinks: LinksDialog(); break; case UsefulLinks: UsefulDialog(); break;
  case NewVersion: UpdateClick(); break; case History: A.notes.Show(ReadNotes(NotesPanel::ReadFile()), true); break; case AutoStart: A.autoStart = !A.autoStart; SaveSession(); Refresh(); break; case Broadcast: TogglePause(); break; case Help: OpenLink(A.h, P().base + L"\\LIRE-MOI.html"); break; case More: Troubleshoot(); break; case Reopen0: case Reopen1: { int i = id - Reopen0; if (A.src[i].external && A.src[i].adopted) { A.slot = i; A.ui.number.Show(A.day[i].last); SetView(Preview); } else ConnectOrOpen(i); break; }
 }
}
// Les fenêtres Studio se ferment, l'extension apprend l'arrêt et n'en rouvre pas.
static void CloseMarked() { for (int i = 0; i < 2; i++) { Search q{A.link.token[i], nullptr, true}; if (!q.token.empty()) EnumWindows(FindMarked, (LPARAM)&q); } }
static void BeginClose() { if (A.closing) return; A.closing = true; SetPropW(A.h, L"SublyCountFerme", (HANDLE)1); if (Dialog::Current()) Dialog::Current()->done = true; KillTimer(A.h, TickTimer); SaveSession(); SaveDay(); { Hold x; A.link.closing = true; A.server.live = false; } SaveLink(); Tray(NIM_DELETE); ShowWindow(A.h, SW_HIDE); for (int i = 0; i < 2; i++) { HWND w = A.src[i].win; if (A.src[i].adopted) { bool own = A.src[i].own; Release(i); if (own) PostMessageW(w, WM_CLOSE, 0, 0); } } CloseMarked(); SetTimer(A.h, CloseTimer, 1200, nullptr); }
// Relais remplacé pendant une mise à jour alors que le navigateur s'en servait encore.
static void DropReplacedFiles() { Wide d = P().base + L"\\.sublycount-corbeille"; if (!IsFolder(d)) return; Each(d, [&](const WIN32_FIND_DATAW& f) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((d + L"\\" + f.cFileName).c_str()); }); RemoveDirectoryW(d.c_str()); }
static LRESULT CALLBACK HostProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); HBRUSH b = CreateSolidBrush(Card); FillRect(d, &p.rcPaint, b); DeleteObject(b); int i = (int)GetWindowLongPtrW(h, GWLP_USERDATA); RECT r; GetClientRect(h, &r); SetBkMode(d, TRANSPARENT); SetTextColor(d, Muted); SelectObject(d, AllFonts().Get(FontPx(16, A.ui.z), false)); const wchar_t* t = A.src[i].external ? L"La page YouTube Studio arrive ici dans quelques secondes." : L"Connecte ce compte pour voir sa page YouTube Studio ici."; RECT q = r; DrawTextW(d, t, -1, &q, DT_CENTER | DT_WORDBREAK | DT_CALCRECT); r.top = std::max<int>(0, (r.bottom - q.bottom) / 2); DrawTextW(d, t, -1, &r, DT_CENTER | DT_WORDBREAK); EndPaint(h, &p); return 0; } if (m == WM_ERASEBKGND) return 1; return DefWindowProcW(h, m, w, l); }
// Les relais s'arrêtent avec le logiciel. Le navigateur les relance au prochain démarrage.
static void StopRelays() { if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\sublycountHostStop")) { SetEvent(e); CloseHandle(e); } }
// Hors de la fenêtre : dossier de l'extension, registre, restes d'une mise à jour. Le navigateur n'est lancé qu'après.
static DWORD WINAPI Prepare(void*) {
 for (auto f : {L"\\session-comptes.json", L"\\extension.json", L"\\bilan-jour.json"}) Backup(P().data + f);
 if (SyncExtension(P().data)) { Hold x; A.link.extVersion = EXTENSION; } /* annoncée seulement une fois copiée : l'extension se recharge aussitôt */ bool ok = RegisterHost("com.sublycount.app"); if (IsFolder(P().old)) { if (IsFolder(P().old + L"\\Extension")) SyncExtension(P().old); RegisterHost("com.welloxx.duo"); } // une extension installée sous l'ancien nom continue de marcher
 PostMessageW(A.h, WM_READY, ok, 0); DropReplacedFiles(); DeleteFileW((P().data + L"\\maj\\SublyCountSetup.exe").c_str()); // installateur de la mise à jour précédente
 return 0;
}
static void Ready(bool ok) {
 if (A.closing) return; if (!ok) Log(0, "Liaison avec le navigateur non enregistrée");
 if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, L"Local\\sublycountHostStop")) { A.linked = true; CloseHandle(e); } // un relais tourne : l'extension répondra tout de suite
 if (HANDLE e = CreateEventW(nullptr, TRUE, FALSE, L"Local\\sublycountStarted")) { SetEvent(e); SetTimer(A.h, WakeTimer, 1000, nullptr); A.wake = e; }
 if (A.autoStart) { A.opening = true; A.hurry = Now(); OpenPages(); SetTimer(A.h, StartTimer, 50, nullptr); }
}
static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
 if (A.taskbar && m == A.taskbar && !A.closing) { Tray(NIM_ADD); return 0; }
 switch (m) {
  case WM_GETMINMAXINFO: { int dpi = Dpi(h); RECT r{0, 0, MulDiv(MinW, dpi, 96), MulDiv(MinH, dpi, 96)}, a = WorkArea(h); AddFrame(r, WS_OVERLAPPEDWINDOW, dpi); ((MINMAXINFO*)l)->ptMinTrackSize = {std::min(r.right - r.left, a.right - a.left), std::min(r.bottom - r.top, a.bottom - a.top)}; return 0; }
  case WM_DPICHANGED: { RECT* r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); Refresh(); return 0; } // autre écran, ou échelle de Windows changée
  case WM_SIZE: if (w == SIZE_MINIMIZED) { KillTimer(h, FrameTimer); A.ui.number.Show(A.day[A.slot].last); SetTimer(h, TickTimer, 2000, nullptr); SetTimer(h, TrimTimer, 1500, nullptr); } else if (A.src[1].host) { if (A.server.lock) SetTimer(h, TickTimer, 1000, nullptr); InvalidateRect(h, nullptr, FALSE); Refresh(); } return 0;
  case WM_TIMER: if (w == TickTimer) Tick(); else if (w == StartTimer) { // vingt regards par seconde pendant l'ouverture, puis plus rien
    bool wait = false; if (!A.closing) { if (A.opening) OpenPages(); for (int i = 0; i < 2; i++) { Adopt(i); wait |= A.src[i].external && !A.src[i].adopted; } } if (!wait || Now() - A.hurry > 45000) KillTimer(h, StartTimer); } else if (w == FrameTimer) { bool moving = A.ui.number.Moving(); A.ui.RedrawNumber(); if (!A.ui.number.Active()) KillTimer(h, FrameTimer); else if (!moving) SetTimer(h, FrameTimer, 40, nullptr); } /* chiffres arrêtés : le halo s'efface à 25 images par seconde */ else if (w == NotesTimer) A.notes.Frame(); else if (w == WakeTimer) { KillTimer(h, WakeTimer); ResetEvent(A.wake); CloseHandle(A.wake); A.wake = nullptr; } else if (w == TrimTimer) { KillTimer(h, TrimTimer); TrimMemory(); } else if (w == UpdateTimer) { SetTimer(h, UpdateTimer, 6 * 3600000, nullptr); if (A.update.state != 2) LookForUpdate(); } else if (w == CloseTimer) { CloseMarked(); if (++A.closeStep >= 2) { StopRelays(); DestroyWindow(h); } } return 0;
  case WM_POWERBROADCAST: if (w == PBT_APMRESUMEAUTOMATIC && !A.closing) { A.woke = Now(); for (auto& s : A.src) { s.tries = 0; s.again = 0; } Log(0, "Sortie de veille"); Refresh(); } return TRUE;
  case WM_READY: Ready(w); return 0; case WM_LIVE: ReadLive(); return 0; case WM_UPDATE: OnUpdate((int)w, l); return 0; case WM_SHOWME: if (!A.closing) Restore(); else { CloseMarked(); DestroyWindow(h); } return 0; // relancé pendant la fermeture : la place est libérée tout de suite
  case WM_TRAY: if (LOWORD(l) == WM_LBUTTONDBLCLK) Restore(); else if (LOWORD(l) == WM_RBUTTONUP) TrayMenu(); return 0;
  case WM_CLOSE: BeginClose(); return 0; case WM_ENDSESSION: if (w && !A.closing) { SaveSession(); SaveDay(); } return 0; case WM_DESTROY: PostQuitMessage(0); return 0;
 }
 if (A.ui.h && A.ui.Handle(m, w, l)) return m == WM_ERASEBKGND ? 1 : 0; return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR line, int show) {
 if (!wcsncmp(line, L"--maj-", 6)) { InitPaths(); return P().local.empty() ? 1 : UpdateProcess(!wcscmp(line, L"--maj-installer")); }
 HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\sublycountMain"); bool other = GetLastError() == ERROR_ALREADY_EXISTS;
 // Relancé pendant sa fermeture : l'autre finit tout de suite et la place se libère. Lancé deux fois d'affilée : la fenêtre de l'autre arrive.
 for (int k = 0; other && k < 160; k++) { HWND o = FindWindowW(L"SublyCountMain", nullptr); if (o && !GetPropW(o, L"SublyCountFerme")) break; if (o) PostMessageW(o, WM_SHOWME, 0, 0); DWORD r = WaitForSingleObject(one, 50); other = r != WAIT_OBJECT_0 && r != WAIT_ABANDONED; }
 if (other) { HWND o = FindWindowW(L"SublyCountMain", nullptr); if (o) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(o, WM_SHOWME, 0, 0); } else MessageBoxW(nullptr, L"SublyCount est déjà ouvert.", L"SublyCount", MB_ICONINFORMATION); return 0; }
 if (HANDLE o = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\WelloxxDuoMain")) { CloseHandle(o); MessageBoxW(nullptr, L"L'ancienne version du logiciel est encore ouverte. Ferme-la, aussi près de l'horloge, puis relance SublyCount.", L"SublyCount", MB_ICONINFORMATION); return 0; }
 InitPaths(); if (P().local.empty()) return 1; Migrate(); MakeFolder(P().data); InitializeCriticalSectionAndSpinCount(&A.lock, 100); A.started = Now(); A.link.appVersion = APP_VERSION; LoadAll();
 WNDCLASSW c{}; c.hInstance = inst; c.lpfnWndProc = MainProc; c.lpszClassName = L"SublyCountMain"; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&c); c.lpfnWndProc = HostProc; c.lpszClassName = L"SublyCountHost"; c.hIcon = nullptr; c.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&c);
 // Taille du premier affichage : à l'échelle de Windows, plus grande sur un très grand écran, jamais plus grande que l'écran.
 RECT a; SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0); int dpi = Dpi(nullptr); float big = std::max(dpi / 96.f, std::min((a.right - a.left) / 1920.f, (a.bottom - a.top) / 1040.f)); RECT r{0, 0, (int)(FullW * big), (int)(FullH * big)}; AddFrame(r, WS_OVERLAPPEDWINDOW, dpi); int w = std::min(r.right - r.left, a.right - a.left), h = std::min(r.bottom - r.top, a.bottom - a.top);
 A.h = CreateWindowExW(0, L"SublyCountMain", L"SublyCount " TEXT(APP_VERSION), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, a.left + (a.right - a.left - w) / 2, a.top + std::max<int>(0, (a.bottom - a.top - h) / 2), w, h, nullptr, nullptr, inst, nullptr); if (!A.h) return 1; DarkTitle(A.h);
 A.ui.icons = (const BYTE*)LockResource(LoadResource(inst, FindResourceW(inst, MAKEINTRESOURCEW(4), (LPCWSTR)RT_RCDATA))); A.ui.h = A.h; A.ui.click = [](int id) { if (A.ui.modal) A.notes.Click(id); else Click(id); }; A.notes.ui = &A.ui; A.notes.timer = NotesTimer; A.notes.current = APP_VERSION; A.ui.over = [](Canvas& c) { A.notes.Paint(c); }; A.ui.first = [](UINT m, WPARAM w, LPARAM l) { return A.notes.Message(m, w, l); }; A.ui.moved = Refresh; A.ui.number.Show(A.day[A.slot].last);
 for (int i = 0; i < 2; i++) { A.src[i].host = CreateWindowExW(0, L"SublyCountHost", nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 12000 + i * 900, 0, 804, 398, A.h, nullptr, inst, nullptr); SetWindowLongPtrW(A.src[i].host, GWLP_USERDATA, i); }
 // Le port d'abord, en quelques millisecondes : une demande arrivée avant lui attendrait une demi-seconde sous Windows.
 A.server.lock = &A.lock; A.server.link = &A.link; A.server.key = LocalKey(); A.server.store = [](int i, i64 n, bool hidden) { i64 t = Now(); if (!A.filter[i].Accept(n, hidden, t)) return; bool news = A.ext[i].n != n; A.ext[i].n = n; A.ext[i].at = t; if (news) PostMessageW(A.h, WM_LIVE, 0, 0); }; A.serverOk = A.server.Start(); Publish();
 Refresh(); ShowWindow(A.h, show); UpdateWindow(A.h); // la fenêtre tout de suite, avec le dernier nombre connu
 char shown[48]; i64 ms = Now() - A.started; snprintf(shown, sizeof shown, "Fenêtre affichée en %d ms", (int)ms); Log(0, shown);
 if (HANDLE t = CreateThread(nullptr, 0, Prepare, nullptr, 0, nullptr)) CloseHandle(t); else Prepare(nullptr);
 A.taskbar = RegisterWindowMessageW(L"TaskbarCreated"); Tray(NIM_ADD); SetTimer(A.h, TickTimer, 1000, nullptr); SetTimer(A.h, TrimTimer, 4000, nullptr); if (UpdatesOn()) SetTimer(A.h, UpdateTimer, 10000, nullptr);
 if (!A.serverOk) MessageBoxW(A.h, L"Le port local 18765 est déjà utilisé. Ferme l'autre logiciel, puis relance SublyCount.", L"SublyCount", MB_ICONWARNING);
 MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } closesocket(A.server.listener); CloseHandle(one); ExitProcess(0); // le port avant la place
}
