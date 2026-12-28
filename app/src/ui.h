// Dessin et fenêtres. Chaque écran est une simple liste d'éléments, comparée à la précédente :
// seules les zones qui changent sont redessinées, dans une image temporaire libérée aussitôt.
#pragma once
#include "system.h"
#include <cmath>
enum : COLORREF { Back = RGB(15, 15, 15), Card = RGB(28, 28, 28), Text = RGB(241, 241, 241), Muted = RGB(170, 170, 170), Red = RGB(255, 0, 51), Amber = RGB(255, 190, 60), Green = RGB(62, 207, 112), Gray = RGB(42, 42, 42) };
enum Kind : unsigned char { Label, Button, Box, Stat, Number, Logo, Switch, Picture, Cross, Row, Flag };
enum : unsigned { Center = 1, Wrap = 2, Bold = 4, Primary = 8, Off = 16, OnCard = 32 };
struct Item { Kind kind; RECT r; Str text; int size = 13; COLORREF color = Text; unsigned flags = 0; int id = 0; bool operator==(const Item& o) const { return kind == o.kind && EqualRect(&r, &o.r) && text == o.text && size == o.size && color == o.color && flags == o.flags && id == o.id; } };
inline RECT Rc(int x, int y, int w, int h) { return {x, y, x + w, y + h}; }

struct Fonts { struct F { int size; bool bold; HFONT h; }; std::vector<F> list; HFONT Get(int size, bool bold) { for (auto& f : list) if (f.size == size && f.bold == bold) return f.h; HFONT h = CreateFontW(-size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, size > 40 ? ANTIALIASED_QUALITY : CLEARTYPE_QUALITY, 0, L"Segoe UI"); if (list.size() > 12) { DeleteObject(list[0].h); list.erase(list.begin()); } list.push_back({size, bold, h}); return h; } };
inline Fonts& AllFonts() { static Fonts f; return f; }

struct Canvas {
 HDC dc; HBITMAP bmp; HGDIOBJ old; DWORD* px; RECT area, box; int w, h; // box : partie où le dessin est permis
 Canvas(HDC target, RECT a) : area(a), box(a), w(a.right - a.left), h(a.bottom - a.top) { BITMAPINFO i{}; i.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}; dc = CreateCompatibleDC(target); bmp = CreateDIBSection(target, &i, DIB_RGB_COLORS, (void**)&px, nullptr, 0); old = SelectObject(dc, bmp); SetWindowOrgEx(dc, a.left, a.top, nullptr); SetBkMode(dc, TRANSPARENT); }
 void Clip(const RECT* r) { if (!r) { box = area; SelectClipRgn(dc, nullptr); return; } if (!IntersectRect(&box, r, &area)) box = {area.left, area.top, area.left, area.top}; HRGN g = CreateRectRgn(box.left - area.left, box.top - area.top, box.right - area.left, box.bottom - area.top); SelectClipRgn(dc, g); DeleteObject(g); }
 ~Canvas() { SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); }
 static DWORD Mix(DWORD b, COLORREF c, int a) { int r = b >> 16 & 255, g = b >> 8 & 255, l = b & 255; return (r + (GetRValue(c) - r) * a / 255) << 16 | (g + (GetGValue(c) - g) * a / 255) << 8 | (l + (GetBValue(c) - l) * a / 255); }
 void Fill(RECT r, COLORREF c) { RECT x; if (!IntersectRect(&x, &r, &box)) return; GdiFlush(); DWORD v = GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c); for (int y = x.top; y < x.bottom; y++) std::fill_n(px + (y - area.top) * w + x.left - area.left, x.right - x.left, v); }
 void Round(RECT r, float radius, COLORREF c) {
  RECT x; if (!IntersectRect(&x, &r, &box)) return; GdiFlush();
  for (int y = x.top; y < x.bottom; y++) for (int X = x.left; X < x.right; X++) {
   float dx = std::max({r.left + radius - (X + .5f), X + .5f - (r.right - radius), 0.f}), dy = std::max({r.top + radius - (y + .5f), y + .5f - (r.bottom - radius), 0.f});
   int a = 255; if (dx > 0 && dy > 0) { float d = radius - std::sqrt(dx * dx + dy * dy) + .5f; a = d <= 0 ? 0 : d >= 1 ? 255 : (int)(d * 255); }
   if (a) { DWORD& p = px[(y - area.top) * w + X - area.left]; p = Mix(p, c, a); }
  }
 }
 // Halo dessiné sur le fond uni, avant les chiffres. Les teintes sont calculées une fois par image, pas une fois par point.
 void Glow(RECT r, float strength) {
  RECT x; if (!IntersectRect(&x, &r, &area)) return; GdiFlush(); float cx = (r.left + r.right) / 2.f, cy = (r.top + r.bottom) / 2.f, rx = (r.right - r.left) * .44f, ry = (r.bottom - r.top) / 2.f, k = 1 / (rx * rx);
  DWORD shade[1025], ground = GetRValue(Back) << 16 | GetGValue(Back) << 8 | GetBValue(Back); for (int i = 0; i <= 1024; i++) shade[i] = Mix(ground, Red, (int)(120 * strength * (1 - std::sqrt(i / 1024.f))));
  for (int y = x.top; y < x.bottom; y++) { float v = (y - cy) / ry, v2 = v * v; if (v2 >= 1) continue; int half = (int)(rx * std::sqrt(1 - v2)), a = std::max<int>(x.left, (int)cx - half), b = std::min<int>(x.right, (int)cx + half + 1); DWORD* p = px + (y - area.top) * w - area.left; for (int X = a; X < b; X++) { float u = X - cx; p[X] = shade[std::min(1024, (int)((u * u * k + v2) * 1024))]; } }
 }
 void Write(const Str& t, RECT r, int size, bool bold, COLORREF c, UINT how) {
  SelectObject(dc, AllFonts().Get(size, bold)); SetTextColor(dc, c); Wide v = W(t);
#ifdef CONTROLE_TEXTES // essais seulement : note les textes plus grands que leur place
  RECT need{0, 0, r.right - r.left, 0}; DrawTextW(dc, v.c_str(), (int)v.size(), &need, how | DT_NOPREFIX | DT_CALCRECT); int room = r.right - r.left - (how & DT_CENTER && !(how & DT_WORDBREAK) ? 12 : 0);
  if (need.right > room || (how & DT_WORDBREAK && need.bottom > r.bottom - r.top + 1)) { static std::set<Str> seen; if (seen.insert(t).second) if (FILE* f = _wfopen((P().data + L"\\textes-coupes.txt").c_str(), L"ab")) { fprintf(f, "%d x %d dans %d x %d : %s\n", (int)need.right, (int)need.bottom, room, (int)(r.bottom - r.top), t.c_str()); fclose(f); } }
#endif
  DrawTextW(dc, v.c_str(), (int)v.size(), &r, how | DT_NOPREFIX);
 }
 // Dessin d'un octet d'opacité par point, dans la couleur voulue.
 void Mask(const BYTE* a, int size, int x0, int y0, COLORREF c) { GdiFlush(); for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) { int X = x0 + x, Y = y0 + y; if (X < box.left || Y < box.top || X >= box.right || Y >= box.bottom) continue; DWORD& p = px[(Y - area.top) * w + X - area.left]; p = Mix(p, c, a[y * size + x]); } }
 void Pixels(const BYTE* bgra, int iw, int ih, int x0, int y0) { GdiFlush(); for (int y = 0; y < ih; y++) for (int x = 0; x < iw; x++) { int X = x0 + x - area.left, Y = y0 + y - area.top; if (X < 0 || Y < 0 || X >= w || Y >= h) continue; const BYTE* s = bgra + (y * iw + x) * 4; if (s[3]) px[Y * w + X] = Mix(px[Y * w + X], RGB(s[2], s[1], s[0]), s[3]); } }
};

// Grand nombre à chiffres défilants. L'animation ne tourne que pendant un changement.
struct Rolling {
 i64 from = -1, to = -1; ULONGLONG began = 0; enum { Roll = 900, Glow = 2400 };
 bool Active() const { return began && GetTickCount64() - began < Glow; } // à l'heure, pas au dessin : un nombre caché ne se dessine pas
 bool Moving() const { return began && GetTickCount64() - began < Roll; }
 void Show(i64 v) { from = to = v; began = 0; }
 void Animate(i64 v) { if (to < 0) { Show(v); return; } from = to; to = v; began = GetTickCount64(); }
 void Paint(Canvas& c, RECT r) {
  double e = began ? (double)(GetTickCount64() - began) : (double)Glow; if (began && e >= Glow) { began = 0; from = to; e = (double)Glow; }
  double t = std::min(1.0, e / Roll); t = 1 - std::pow(1 - t, 3); bool up = to >= from; int W0 = r.right - r.left, H = r.bottom - r.top;
  Str a = Grouped(from), b = Grouped(to); if (to < 0) return; size_t n = std::max(a.size(), b.size());
  int size = std::max(24, std::min((int)(H * .62), (int)(W0 / (std::max<int>((int)n, 5) * .62)))); HFONT f = AllFonts().Get(size, true);
  if (began && up && to != from) c.Glow(r, (float)(1 - e / Glow));
  SelectObject(c.dc, f); TEXTMETRICW m; GetTextMetricsW(c.dc, &m); int dw = 0; for (wchar_t d = '0'; d <= '9'; d++) { SIZE z; GetTextExtentPoint32W(c.dc, &d, 1, &z); dw = std::max(dw, (int)z.cx); } int sp = dw * 32 / 100, line = m.tmHeight, top = r.top + (H - line) / 2;
  int mark = sp; for (wchar_t d : {L',', L'.'}) { SIZE z; GetTextExtentPoint32W(c.dc, &d, 1, &z); mark = std::max(mark, (int)z.cx); } auto wide = [&](char ch) { return ch == ' ' ? sp : ch >= '0' && ch <= '9' ? dw : mark; };
  auto width = [&](const Str& s) { int w = 0; for (char ch : s) w += wide(ch); return w; };
  int wa = from < 0 ? width(b) : width(a), wb = width(b), x = r.left + (W0 + wa + (int)((wb - wa) * t)) / 2;
  a.insert(0, n - a.size(), ' '); b.insert(0, n - b.size(), ' ');
  HRGN clip = CreateRectRgn(r.left - c.area.left, top - c.area.top, r.right - c.area.left, top + line - c.area.top); SelectClipRgn(c.dc, clip); DeleteObject(clip);
  SetTextColor(c.dc, Text); UINT align = SetTextAlign(c.dc, TA_CENTER | TA_TOP); auto put = [&](char ch, int X, int Y) { if (ch != ' ') { wchar_t w = ch; TextOutW(c.dc, X, Y, &w, 1); } };
  for (size_t i = n; i-- > 0;) { int w = t >= 1 ? wide(b[i]) : std::max(wide(a[i]), wide(b[i])); x -= w; if (a[i] == b[i] || t >= 1) put(b[i], x + w / 2, top); else { int d = (int)(line * t) * (up ? -1 : 1); put(a[i], x + w / 2, top + d); put(b[i], x + w / 2, top + d + (up ? line : -line)); } }
  SetTextAlign(c.dc, align); SelectClipRgn(c.dc, nullptr);
  if (began && to > from) { double k = e / Glow, o = std::min(1.0, (1 - k) * 2); COLORREF col = RGB((int)(15 + 240 * o), (int)(15 * (1 - o)), (int)(15 + 36 * o)); int fs = std::max(18, size * 24 / 100), X = r.left + (W0 + wb) / 2 + 6; c.Write("+" + Grouped(to - from), Rc(std::min(X, (int)r.right - fs * 4), top + (int)(line * .16 * (1 - k)), fs * 6, fs * 2), fs, true, col, DT_LEFT | DT_TOP | DT_SINGLELINE); }
 }
};

// Drapeau de la langue, dessiné au point : Windows n'a pas d'émojis de drapeaux. Neuf essais par point pour des bords lisses.
inline void DrawFlag(Canvas& c, RECT r, int language) {
 RECT x; if (!IntersectRect(&x, &r, &c.box)) return; GdiFlush(); float w = (float)(r.right - r.left), h = (float)(r.bottom - r.top), q = 3.f; const COLORREF white = RGB(255, 255, 255);
 auto at = [&](float u, float v) -> COLORREF {
  if (language == 0) return u < w / 3 ? RGB(0, 38, 153) : u < w * 2 / 3 ? white : RGB(225, 0, 32); if (language == 2) return v < h / 4 || v >= h * 3 / 4 ? RGB(198, 11, 30) : RGB(255, 196, 0);
  float dx = std::fabs(u - w / 2), dy = std::fabs(v - h / 2), len = std::sqrt(w * w + h * h), a = std::fabs((u * h - v * w) / len), b = std::fabs((u * h + v * w - w * h) / len), d = std::min(a, b);
  if (dx < h * .1f || dy < h * .1f) return RGB(200, 16, 46); if (dx < h * .17f || dy < h * .17f) return white; return d < h * .045f ? RGB(200, 16, 46) : d < h * .11f ? white : RGB(1, 33, 105);
 };
 for (int Y = x.top; Y < x.bottom; Y++) for (int X = x.left; X < x.right; X++) {
  int R = 0, G = 0, B = 0, n = 0; for (int k = 0; k < 9; k++) { float u = X - r.left + (k % 3 + .5f) / 3, v = Y - r.top + (k / 3 + .5f) / 3, ex = std::max({q - u, u - (w - q), 0.f}), ey = std::max({q - v, v - (h - q), 0.f}); if (ex * ex + ey * ey > q * q) continue; COLORREF p = at(u, v); R += GetRValue(p); G += GetGValue(p); B += GetBValue(p); n++; }
  if (n) { DWORD& p = c.px[(Y - c.area.top) * c.w + X - c.area.left]; p = Canvas::Mix(p, RGB(R / n, G / n, B / n), n * 255 / 9); }
 }
}
struct Screen {
 HWND h = nullptr; std::vector<Item> items; int hot = 0, pressed = 0, focus = 0; bool keys = false;
 std::vector<Item> top; bool modal = false; std::function<void(Canvas&)> over; std::function<bool(UINT, WPARAM, LPARAM)> first; // panneau posé sur l'écran : ses éléments, son dessin, ses messages
 std::vector<Item>& Active() { return modal ? top : items; }
 Rolling number; const BYTE* icons = nullptr; const BYTE* logo = nullptr; int logoSize = 0; std::vector<BYTE> picture; int pw = 0, ph = 0; std::function<void(int)> click;
 void Put(std::vector<Item>& next) {
  if (next == items) return; size_t n = std::max(items.size(), next.size());
  for (size_t i = 0; i < n; i++) { bool a = i < items.size(), b = i < next.size(); if (a && b && items[i] == next[i]) continue; if (a) InvalidateRect(h, &items[i].r, FALSE); if (b) InvalidateRect(h, &next[i].r, FALSE); }
  items.swap(next); items.shrink_to_fit();
 }
 Item* At(int x, int y) { auto& list = Active(); for (size_t i = list.size(); i-- > 0;) { auto& t = list[i]; if (t.id && !(t.flags & Off) && x >= t.r.left && x < t.r.right && y >= t.r.top && y < t.r.bottom) return &t; } return nullptr; }
 void Redraw(int id) { for (auto& t : Active()) if (t.id == id && id) InvalidateRect(h, &t.r, FALSE); }
 void RedrawNumber() { for (auto& t : items) if (t.kind == Number) InvalidateRect(h, &t.r, FALSE); }
 void Draw(Canvas& c, const Item& t) {
    int height = t.r.bottom - t.r.top; bool off = t.flags & Off, over = t.id && t.id == hot && !off;
    switch (t.kind) {
     case Label: c.Write(t.text, t.r, t.size, t.flags & Bold, t.color, (t.flags & Center ? DT_CENTER : DT_LEFT) | (t.flags & Wrap ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)); break;
     case Button: { bool p = t.flags & Primary; COLORREF f = off ? RGB(30, 30, 30) : p ? over ? RGB(255, 45, 85) : RGB(230, 0, 46) : over ? RGB(62, 62, 62) : t.flags & OnCard ? RGB(52, 52, 52) : Gray; if (keys && focus == t.id) { c.Round(t.r, 18, Text); RECT r = t.r; InflateRect(&r, -2, -2); c.Round(r, std::min(16.f, (height - 4) / 2.f), f); } else { RECT r = t.r; InflateRect(&r, -1, -1); c.Round(r, std::min(18.f, (height - 2) / 2.f), f); } c.Write(t.text, t.r, t.size, true, off ? RGB(110, 110, 110) : RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE); break; }
     case Box: c.Round(t.r, 12, t.color); break;
     case Stat: { c.Round(t.r, 12, Card); size_t a = t.text.find('\n'), b = t.text.find('\n', a + 1); int l = t.r.left + 16, w = t.r.right - t.r.left - 28; c.Write(t.text.substr(0, a), Rc(l, t.r.top + 11, w, 20), 13, false, Muted, DT_SINGLELINE | DT_END_ELLIPSIS); c.Write(t.text.substr(a + 1, b - a - 1), Rc(l, t.r.top + 31, w, 36), b - a > 17 ? 19 : 26, true, t.color, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS); c.Write(t.text.substr(b + 1), Rc(l, t.r.top + 70, w, 20), 13, false, Muted, DT_SINGLELINE | DT_END_ELLIPSIS); break; }
     case Number: number.Paint(c, t.r); break;
     case Logo: if (logo) c.Pixels(logo, logoSize, logoSize, t.r.left, t.r.top); break;
     case Picture: c.Round(t.r, 8, RGB(70, 70, 70)); if (!picture.empty()) c.Pixels(picture.data(), pw, ph, t.r.left, t.r.top); break;
     case Cross: { if (over || (keys && focus == t.id)) c.Round(t.r, height / 2.f, keys && focus == t.id ? RGB(90, 90, 90) : RGB(58, 58, 58)); if (icons) c.Mask(icons + 5 * 324, 18, (t.r.left + t.r.right) / 2 - 9, (t.r.top + t.r.bottom) / 2 - 9, over ? Text : Muted); break; }
     case Row: break; // dessinée par le panneau
     case Flag: DrawFlag(c, t.r, t.size); break;
     case Switch: { bool on = t.size; COLORREF f = on ? RGB(230, 0, 46) : over ? RGB(90, 90, 90) : RGB(74, 74, 74); if (keys && focus == t.id) { RECT r = t.r; InflateRect(&r, 0, 0); c.Round(r, height / 2.f, Text); } RECT r = t.r; InflateRect(&r, -2, -2); c.Round(r, (height - 4) / 2.f, f); int d = height - 10, X = on ? r.right - 3 - d : r.left + 3; c.Round(Rc(X, t.r.top + 5, d, d), d / 2.f, RGB(255, 255, 255)); break; }
    }
 }
 void Paint() {
  PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
  if (!IsRectEmpty(&ps.rcPaint)) {
   Canvas c(dc, ps.rcPaint); c.Fill(ps.rcPaint, Back);
   for (auto& t : items) { RECT x; if (IntersectRect(&x, &t.r, &ps.rcPaint)) Draw(c, t); }
   if (modal && over) over(c);
   GdiFlush(); BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top, c.w, c.h, c.dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
  }
  EndPaint(h, &ps);
 }
 void Next(bool back) { std::vector<int> ids; for (auto& t : Active()) if (t.id && !(t.flags & Off)) ids.push_back(t.id); if (ids.empty()) return; int at = -1; for (size_t i = 0; i < ids.size(); i++) if (ids[i] == focus) at = (int)i; int old = focus, n = (int)ids.size(); focus = ids[at < 0 ? (back ? n - 1 : 0) : (at + (back ? n - 1 : 1)) % n]; keys = true; Redraw(old); Redraw(focus); }
 // Vrai si le message est entièrement traité.
 bool Handle(UINT m, WPARAM wp, LPARAM lp) {
  if (modal && first && first(m, wp, lp)) return true;
  int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
  switch (m) {
   case WM_PAINT: Paint(); return true;
   case WM_ERASEBKGND: return true;
   case WM_MOUSEMOVE: { Item* t = At(x, y); int id = t ? t->id : 0; if (id != hot) { int old = hot; hot = id; Redraw(old); Redraw(id); if (id) { TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0}; TrackMouseEvent(&e); } } return true; }
   case WM_MOUSELEAVE: { int old = hot; hot = 0; Redraw(old); return true; }
   case WM_LBUTTONDOWN: { Item* t = At(x, y); pressed = t ? t->id : 0; if (keys) { keys = false; Redraw(focus); } SetFocus(h); if (pressed) SetCapture(h); return true; }
   case WM_LBUTTONUP: { int was = pressed; pressed = 0; if (GetCapture() == h) ReleaseCapture(); Item* t = At(x, y); if (was && t && t->id == was) { focus = was; if (click) click(was); } return true; }
   case WM_KEYDOWN: if (wp == VK_TAB) { Next(GetKeyState(VK_SHIFT) < 0); return true; } if ((wp == VK_RETURN || wp == VK_SPACE) && keys && focus) { for (auto& t : Active()) if (t.id == focus && !(t.flags & Off)) { int id = focus; if (click) click(id); break; } return true; } return false;
   case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT && (HWND)wp == h) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); SetCursor(LoadCursor(nullptr, At(p.x, p.y) ? IDC_HAND : IDC_ARROW)); return true; } return false;
  }
  return false;
 }
};
inline Item Txt(int x, int y, int w, int h, const Str& t, int size = 13, COLORREF c = Text, unsigned f = 0) { return {Label, Rc(x, y, w, h), t, size, c, f, 0}; }
inline Item Btn(int id, int x, int y, int w, int h, const Str& t, unsigned f = 0) { return {Button, Rc(x, y, w, h), t, f & Primary ? 16 : 13, Text, f, id}; }

inline void DarkTitle(HWND h) { static auto set = (HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD))(void*)GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute"); BOOL on = TRUE; if (set) set(h, 20, &on, sizeof on); }
inline void TrimMemory() { SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
// Message de Windows avec les boutons dans la langue du logiciel : ceux de Windows suivent la langue de Windows.
inline int Say(HWND owner, const Str& text, UINT flags = MB_ICONINFORMATION, const Str& title = "SublyCount") {
 static HHOOK hook = nullptr; hook = SetWindowsHookExW(WH_CBT, [](int code, WPARAM w, LPARAM l) -> LRESULT {
  if (code == HCBT_ACTIVATE) { UnhookWindowsHookEx(hook); hook = nullptr; HWND h = (HWND)w; bool ask = GetDlgItem(h, IDYES); for (int id : {IDOK, IDCANCEL, IDYES, IDNO}) if (GetDlgItem(h, id)) SetDlgItemTextW(h, id, W(id == IDYES ? T("common.yes") : id == IDNO ? T("common.no") : ask ? T("common.cancel") : T("common.ok")).c_str()); return 0; }
  return CallNextHookEx(nullptr, code, w, l);
 }, nullptr, GetCurrentThreadId());
 int r = MessageBoxW(owner, W(text).c_str(), W(title).c_str(), flags); if (hook) { UnhookWindowsHookEx(hook); hook = nullptr; } return r;
}
inline void OpenLink(HWND owner, const Wide& what) { if ((INT_PTR)ShellExecuteW(owner, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32) Say(owner, T("error.link"), MB_ICONWARNING); }
inline bool CopyText(HWND h, const Str& t) { Wide v = W(t); for (int i = 0; i < 5; i++) { if (OpenClipboard(h)) { EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (v.size() + 1) * 2); bool ok = false; if (g) { memcpy(GlobalLock(g), v.c_str(), (v.size() + 1) * 2); GlobalUnlock(g); ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr; if (!ok) GlobalFree(g); } CloseClipboard(); return ok; } Sleep(20); } return false; }

// Fenêtre secondaire : bloque la principale, garde la boucle de messages active.
struct Dialog : Screen {
 bool done = false; int result = 0; HWND owner = nullptr; std::vector<HWND> fields; std::function<void()> refresh; static Dialog*& Current() { static Dialog* d = nullptr; return d; }
 static HBRUSH FieldBrush() { static HBRUSH b = CreateSolidBrush(Gray); return b; }
 static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  Dialog* d = (Dialog*)GetWindowLongPtrW(h, GWLP_USERDATA);
  if (m == WM_NCCREATE) { d = (Dialog*)((CREATESTRUCTW*)l)->lpCreateParams; d->h = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)d); }
  if (d) {
   if (m == WM_CLOSE) { d->done = true; return 0; }
   if (m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX || m == WM_CTLCOLORSTATIC) { SetTextColor((HDC)w, Text); SetBkColor((HDC)w, Gray); return (LRESULT)FieldBrush(); }
   if (d->Handle(m, w, l)) return m == WM_ERASEBKGND ? 1 : 0;
  }
  return DefWindowProcW(h, m, w, l);
 }
 void Field(HWND f) { SendMessageW(f, WM_SETFONT, (WPARAM)AllFonts().Get(14, false), TRUE); fields.push_back(f); }
 void Edit(int x, int y, int w, const Str& t, bool readOnly) { Field(CreateWindowExW(0, L"EDIT", W(t).c_str(), WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | (readOnly ? ES_READONLY : 0), x, y, w, 26, h, nullptr, GetModuleHandleW(nullptr), nullptr)); }
 HWND List(int x, int y, int w) { HWND f = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST, x, y, w, 300, h, nullptr, GetModuleHandleW(nullptr), nullptr); static auto theme = (HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR))(void*)GetProcAddress(LoadLibraryW(L"uxtheme.dll"), "SetWindowTheme"); if (theme) theme(f, L"DarkMode_CFD", nullptr); Field(f); return f; }
 Str TextOf(size_t i) { int n = GetWindowTextLengthW(fields[i]); Wide v(n + 1, 0); GetWindowTextW(fields[i], &v[0], n + 1); v.resize(n); return U(v); }
 void Create(HWND own, const Str& title, int w, int ht) {
  static bool once = false; HINSTANCE inst = GetModuleHandleW(nullptr); if (!once) { once = true; WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = L"SublyCountDialog"; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&c); }
  owner = own; RECT r{0, 0, w, ht}; DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN; AdjustWindowRectEx(&r, style, FALSE, 0); RECT o; GetWindowRect(own, &o); int W0 = r.right - r.left, H0 = r.bottom - r.top, x = (o.left + o.right - W0) / 2, y = (o.top + o.bottom - H0) / 2;
  CreateWindowExW(0, L"SublyCountDialog", W(title).c_str(), style, std::max(x, 0), std::max(y, 0), W0, H0, own, nullptr, inst, this); DarkTitle(h);
 }
 int Run(int enter = 0) {
  Dialog* before = Current(); Current() = this; if (refresh) refresh(); EnableWindow(owner, FALSE); ShowWindow(h, SW_SHOW); SetFocus(h); MSG m; bool quit = false;
  while (!done) {
   if (GetMessageW(&m, nullptr, 0, 0) <= 0) { quit = true; break; }
   if (m.message == WM_KEYDOWN && (m.hwnd == h || IsChild(h, m.hwnd))) {
    if (m.wParam == VK_ESCAPE) { done = true; continue; }
    if (m.wParam == VK_RETURN && !keys && enter && click) { click(enter); continue; }
    if (m.wParam == VK_TAB && m.hwnd != h) { size_t i = 0; while (i < fields.size() && fields[i] != m.hwnd) i++; if (GetKeyState(VK_SHIFT) >= 0 && i + 1 < fields.size()) SetFocus(fields[i + 1]); else { SetFocus(h); focus = 0; Next(false); } continue; }
   }
   TranslateMessage(&m); DispatchMessageW(&m);
  }
  Current() = before; EnableWindow(owner, TRUE); SetForegroundWindow(owner); HWND x = h; SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(x); if (quit) PostQuitMessage(0); TrimMemory(); return result;
 }
};
