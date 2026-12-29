// Dessin et fenêtres. Chaque écran est une simple liste d'éléments, comparée à la précédente :
// seules les zones qui changent sont redessinées, dans une image temporaire libérée aussitôt.
// Toutes les positions sont en unités fixes. L'échelle z les transforme en points au dernier moment : texte et formes restent nets à toutes les tailles.
#pragma once
#include "system.h"
#include <cmath>
enum : COLORREF { Back = RGB(15, 15, 15), Card = RGB(28, 28, 28), Text = RGB(241, 241, 241), Muted = RGB(170, 170, 170), Red = RGB(255, 0, 51), Amber = RGB(255, 190, 60), Green = RGB(62, 207, 112), Gray = RGB(42, 42, 42) };
enum Kind : unsigned char { Label, Button, Box, Stat, Number, Logo, Switch, Picture, Cross, Row, Sketch };
enum : unsigned { Center = 1, Wrap = 2, Bold = 4, Primary = 8, OnCard = 16, Body = 32 }; // Body : dans la zone qui défile
struct Item { Kind kind; RECT r; Str text; int size = 13; COLORREF color = Text; unsigned flags = 0; int id = 0; bool operator==(const Item& o) const { return kind == o.kind && EqualRect(&r, &o.r) && text == o.text && size == o.size && color == o.color && flags == o.flags && id == o.id; } };
inline RECT Rc(int x, int y, int w, int h) { return {x, y, x + w, y + h}; }
inline int Px(double v, float z) { return (int)std::floor(v * z + .5); }
inline RECT Scale(const RECT& r, float z) { return {Px(r.left, z), Px(r.top, z), Px(r.right, z), Px(r.bottom, z)}; }
inline int FontPx(int size, float z) { return std::max(7, (int)(size * z + .4f)); }
inline int Dpi(HWND h) { static auto get = (UINT(WINAPI*)(HWND))(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"); int v = get && h ? (int)get(h) : 0; if (!v) { HDC d = GetDC(nullptr); v = GetDeviceCaps(d, LOGPIXELSX); ReleaseDC(nullptr, d); } return v > 0 ? v : 96; }
inline void AddFrame(RECT& r, DWORD style, int dpi) { static auto f = (BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT))(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi"); if (!f || !f(&r, style, FALSE, 0, dpi)) AdjustWindowRectEx(&r, style, FALSE, 0); }
inline RECT WorkArea(HWND h) { MONITORINFO m{}; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m); return m.rcWork; }
// L'icône du logiciel à la taille demandée, réduite depuis la plus grande : nette partout. Seule la dernière taille est gardée.
inline HICON AppIcon(int px) { static HICON h = nullptr; static int size = 0; if (size == px) return h; if (h) DestroyIcon(h); h = nullptr; size = px; HINSTANCE me = GetModuleHandleW(nullptr); static auto load = (HRESULT(WINAPI*)(HINSTANCE, PCWSTR, int, int, HICON*))(void*)GetProcAddress(LoadLibraryW(L"comctl32.dll"), "LoadIconWithScaleDown"); if (!load || FAILED(load(me, MAKEINTRESOURCEW(1), px, px, &h))) h = (HICON)LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, px, px, 0); return h; }

struct Fonts { struct F { int size; bool bold; HFONT h; }; std::vector<F> list; HFONT Get(int size, bool bold) { for (auto& f : list) if (f.size == size && f.bold == bold) return f.h; HFONT h = CreateFontW(-size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, size > 40 ? ANTIALIASED_QUALITY : CLEARTYPE_QUALITY, 0, L"Segoe UI"); if (list.size() > 20) { DeleteObject(list[0].h); list.erase(list.begin()); } list.push_back({size, bold, h}); return h; } void Clear() { for (auto& f : list) DeleteObject(f.h); list.clear(); } };
inline Fonts& AllFonts() { static Fonts f; return f; }

// Boutons carrés aux coins arrondis, la même courbe partout, selon leur hauteur.
inline float Corner(int height) { return std::min(14.f, height * .28f); }

struct Canvas {
 HDC dc; HBITMAP bmp; HGDIOBJ old; DWORD* px; RECT area, box; int w, h; float z; // area et box en points ; box : partie où le dessin est permis
 Canvas(HDC target, RECT a, float zoom) : area(a), box(a), w(a.right - a.left), h(a.bottom - a.top), z(zoom) { BITMAPINFO i{}; i.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}; dc = CreateCompatibleDC(target); bmp = CreateDIBSection(target, &i, DIB_RGB_COLORS, (void**)&px, nullptr, 0); old = SelectObject(dc, bmp); SetWindowOrgEx(dc, a.left, a.top, nullptr); SetBkMode(dc, TRANSPARENT); }
 void Clip(const RECT* r) { if (!r) { box = area; SelectClipRgn(dc, nullptr); return; } RECT d = Scale(*r, z); if (!IntersectRect(&box, &d, &area)) box = {area.left, area.top, area.left, area.top}; HRGN g = CreateRectRgn(box.left - area.left, box.top - area.top, box.right - area.left, box.bottom - area.top); SelectClipRgn(dc, g); DeleteObject(g); }
 ~Canvas() { SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); }
 static DWORD Mix(DWORD b, COLORREF c, int a) { int r = b >> 16 & 255, g = b >> 8 & 255, l = b & 255; return (r + (GetRValue(c) - r) * a / 255) << 16 | (g + (GetGValue(c) - g) * a / 255) << 8 | (l + (GetBValue(c) - l) * a / 255); }
 void Fill(RECT r, COLORREF c) { r = Scale(r, z); RECT x; if (!IntersectRect(&x, &r, &box)) return; GdiFlush(); DWORD v = GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c); for (int y = x.top; y < x.bottom; y++) std::fill_n(px + (y - area.top) * w + x.left - area.left, x.right - x.left, v); }
 // Seuls les quatre coins se calculent point par point. Le reste se remplit par lignes entières.
 void Round(RECT r, float radius, COLORREF c) {
  r = Scale(r, z); radius = std::min({radius * z, (r.right - r.left) / 2.f, (r.bottom - r.top) / 2.f}); RECT x; if (!IntersectRect(&x, &r, &box)) return; GdiFlush(); int k = (int)std::ceil(radius); DWORD v = GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c);
  for (int y = x.top; y < x.bottom; y++) {
   DWORD* line = px + (y - area.top) * w - area.left; float dy = std::max(r.top + radius - (y + .5f), y + .5f - (r.bottom - radius)); if (dy <= 0) { std::fill(line + x.left, line + x.right, v); continue; }
   int a = std::min<int>(x.right, std::max<int>(x.left, r.left + k)), b = std::max<int>(a, std::min<int>(x.right, r.right - k)); std::fill(line + a, line + b, v);
   for (int X = x.left; X < x.right; X++) { if (X == a) X = b; if (X >= x.right) break; float dx = std::max({r.left + radius - (X + .5f), X + .5f - (r.right - radius), 0.f}), d = dx > 0 ? radius - std::sqrt(dx * dx + dy * dy) + .5f : 1; if (d >= 1) line[X] = v; else if (d > 0) line[X] = Mix(line[X], c, (int)(d * 255)); }
  }
 }
 // Halo dessiné sur le fond uni, avant les chiffres. Les teintes sont calculées une fois par image, pas une fois par point.
 void Glow(RECT r, float strength) {
  r = Scale(r, z); RECT x; if (!IntersectRect(&x, &r, &area)) return; GdiFlush(); float cx = (r.left + r.right) / 2.f, cy = (r.top + r.bottom) / 2.f, rx = (r.right - r.left) * .44f, ry = (r.bottom - r.top) / 2.f, k = 1 / (rx * rx);
  DWORD shade[1025], ground = GetRValue(Back) << 16 | GetGValue(Back) << 8 | GetBValue(Back); for (int i = 0; i <= 1024; i++) shade[i] = Mix(ground, Red, (int)(120 * strength * (1 - std::sqrt(i / 1024.f))));
  for (int y = x.top; y < x.bottom; y++) { float v = (y - cy) / ry, v2 = v * v; if (v2 >= 1) continue; int half = (int)(rx * std::sqrt(1 - v2)), a = std::max<int>(x.left, (int)cx - half), b = std::min<int>(x.right, (int)cx + half + 1); DWORD* p = px + (y - area.top) * w - area.left; for (int X = a; X < b; X++) { float u = X - cx; p[X] = shade[std::min(1024, (int)((u * u * k + v2) * 1024))]; } }
 }
 void Write(const Str& t, RECT r, int size, bool bold, COLORREF c, UINT how) { r = Scale(r, z); RECT x; if (!IntersectRect(&x, &r, &box)) return; SelectObject(dc, AllFonts().Get(FontPx(size, z), bold)); SetTextColor(dc, c); Wide v = W(t); DrawTextW(dc, v.c_str(), (int)v.size(), &r, how | DT_NOPREFIX); }
 // Dessin de n x n opacités, ramené à la taille voulue par la moyenne des points couverts.
 void Mask(const BYTE* a, int n, int size, int x0, int y0, COLORREF c) {
  RECT r = Scale(Rc(x0, y0, size, size), z), x; if (!IntersectRect(&x, &r, &box)) return; GdiFlush(); int d = std::max<int>(1, r.right - r.left), e = std::max<int>(1, r.bottom - r.top);
  for (int Y = x.top; Y < x.bottom; Y++) for (int X = x.left; X < x.right; X++) {
   int u0 = (X - r.left) * n / d, u1 = std::max<int>(u0 + 1, ((X - r.left + 1) * n + d - 1) / d), v0 = (Y - r.top) * n / e, v1 = std::max<int>(v0 + 1, ((Y - r.top + 1) * n + e - 1) / e), sum = 0, many = 0; for (int v = v0; v < std::min(v1, n); v++) for (int k = u0; k < std::min(u1, n); k++) { sum += a[v * n + k]; many++; }
   if (sum) { DWORD& p = px[(Y - area.top) * w + X - area.left]; p = Mix(p, c, sum / many); }
  }
 }
 void Icon(HICON i, int x, int y, int size) { if (!i) return; RECT r = Scale(Rc(x, y, size, size), z); GdiFlush(); DrawIconEx(dc, r.left, r.top, i, r.right - r.left, r.bottom - r.top, 0, nullptr, DI_NORMAL); }
 // Image déjà à la bonne taille : iw et ih en points, la place en unités.
 void Pixels(const BYTE* bgra, int iw, int ih, int x0, int y0) { GdiFlush(); x0 = Px(x0, z); y0 = Px(y0, z); for (int y = 0; y < ih; y++) for (int x = 0; x < iw; x++) { int X = x0 + x - area.left, Y = y0 + y - area.top; if (X < 0 || Y < 0 || X >= w || Y >= h) continue; const BYTE* s = bgra + (y * iw + x) * 4; if (s[3]) px[Y * w + X] = Mix(px[Y * w + X], RGB(s[2], s[1], s[0]), s[3]); } }
};

// Grand nombre à chiffres défilants. L'animation ne tourne que pendant un changement.
struct Rolling {
 i64 from = -1, to = -1; ULONGLONG began = 0, at = 0; enum { Roll = 900, Glow = 2400 };
 bool Active() const { return began && GetTickCount64() - began < Glow; } // à l'heure, pas au dessin : un nombre caché ne se dessine pas
 bool Moving() const { return began && GetTickCount64() - began < Roll; }
 void Show(i64 v) { from = to = v; began = 0; }
 void Animate(i64 v) { if (to < 0) { Show(v); return; } from = to; to = v; began = GetTickCount64(); }
 // at : l'instant de l'image, le même pour toutes ses bandes. Ici tout est en points.
 void Paint(Canvas& c, RECT r) {
  const float z = c.z; r = Scale(r, z); c.z = 1; Digits(c, r, z); c.z = z;
 }
 void Digits(Canvas& c, RECT r, float z) {
  double e = began ? (double)(at - began) : (double)Glow; if (began && e >= Glow) { began = 0; from = to; e = (double)Glow; }
  double t = std::min(1.0, e / Roll); t = 1 - std::pow(1 - t, 3); bool up = to >= from; int W0 = r.right - r.left, H = r.bottom - r.top;
  Str a = Grouped(from), b = Grouped(to); if (to < 0) return; size_t n = std::max(a.size(), b.size());
  int size = std::max(Px(24, z), std::min((int)(H * .62), (int)(W0 / (std::max<int>((int)n, 5) * .62)))); HFONT f = AllFonts().Get(size, true);
  if (began && up && to != from) c.Glow(r, (float)(1 - e / Glow));
  SelectObject(c.dc, f); TEXTMETRICW m; GetTextMetricsW(c.dc, &m); int dw = 0; for (wchar_t d = '0'; d <= '9'; d++) { SIZE z; GetTextExtentPoint32W(c.dc, &d, 1, &z); dw = std::max(dw, (int)z.cx); } int sp = dw * 32 / 100, line = m.tmHeight, top = r.top + (H - line) / 2;
  auto width = [&](const Str& s) { int w = 0; for (char ch : s) w += ch == ' ' ? sp : dw; return w; };
  int wa = from < 0 ? width(b) : width(a), wb = width(b), x = r.left + (W0 + wa + (int)((wb - wa) * t)) / 2;
  a.insert(0, n - a.size(), ' '); b.insert(0, n - b.size(), ' ');
  HRGN clip = CreateRectRgn(r.left - c.area.left, top - c.area.top, r.right - c.area.left, top + line - c.area.top); SelectClipRgn(c.dc, clip); DeleteObject(clip);
  SetTextColor(c.dc, Text); UINT align = SetTextAlign(c.dc, TA_CENTER | TA_TOP); auto put = [&](char ch, int X, int Y) { if (ch != ' ') { wchar_t w = ch; TextOutW(c.dc, X, Y, &w, 1); } };
  for (size_t i = n; i-- > 0;) { int w = b[i] == ' ' && (a[i] == ' ' || t >= 1) ? sp : dw; x -= w; if (a[i] == b[i] || t >= 1) put(b[i], x + w / 2, top); else { int d = (int)(line * t) * (up ? -1 : 1); put(a[i], x + w / 2, top + d); put(b[i], x + w / 2, top + d + (up ? line : -line)); } }
  SetTextAlign(c.dc, align); SelectClipRgn(c.dc, nullptr);
  if (began && to > from) { double k = e / Glow, o = std::min(1.0, (1 - k) * 2); COLORREF col = RGB((int)(15 + 240 * o), (int)(15 * (1 - o)), (int)(15 + 36 * o)); int fs = std::max(Px(18, z), size * 24 / 100), X = r.left + (W0 + wb) / 2 + Px(6, z); c.Write("+" + Grouped(to - from), Rc(std::min(X, (int)r.right - fs * 4), top + (int)(line * .16 * (1 - k)), fs * 6, fs * 2), fs, true, col, DT_LEFT | DT_TOP | DT_SINGLELINE); }
 }
};

struct Screen {
 HWND h = nullptr; std::vector<Item> items; int hot = 0, pressed = 0, focus = 0; bool keys = false;
 std::vector<Item> top; bool modal = false; std::function<void(Canvas&)> over; std::function<bool(UINT, WPARAM, LPARAM)> first; // panneau posé sur l'écran : ses éléments, son dessin, ses messages
 float z = 1; RECT body{}; int tall = 0, scroll = 0, grab = -1, shown = 0; std::function<void()> moved; // échelle ; zone qui défile, hauteur de son contenu, position
 void Dirty(const RECT& r) { RECT d = Scale(r, z); InflateRect(&d, 1, 1); InvalidateRect(h, &d, FALSE); }
 SIZE Room() const { RECT r; GetClientRect(h, &r); return {(LONG)(r.right / z), (LONG)(r.bottom / z)}; } // place disponible, en unités
 // Hauteur d'un texte qui passe à la ligne.
 int Tall(const Str& t, int width, int size, bool bold) { HDC dc = GetDC(h); HGDIOBJ old = SelectObject(dc, AllFonts().Get(FontPx(size, z), bold)); RECT r{0, 0, std::max(1, (int)(width * z) - 1), 0}; Wide v = W(t); DrawTextW(dc, v.c_str(), (int)v.size(), &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); SelectObject(dc, old); ReleaseDC(h, dc); return (int)std::ceil(r.bottom / z); }
 int MaxScroll() const { return std::max(0, tall - int(body.bottom - body.top)); }
 RECT Bar() const { int v = body.bottom - body.top, t = std::max(36, v * v / std::max(1, tall)); return Rc(body.right - 10, body.top + (MaxScroll() ? (v - t) * scroll / MaxScroll() : 0), 6, t); }
 void ScrollTo(int y) { y = std::max(0, std::min(MaxScroll(), y)); if (y == scroll) return; scroll = y; if (moved) moved(); Dirty(body); }
 std::vector<Item>& Active() { return modal ? top : items; }
 Rolling number; const BYTE* icons = nullptr; std::vector<BYTE> picture; int pw = 0, ph = 0; std::function<void(int)> click; std::function<void(Canvas&, const Item&)> sketch;
 // Une action à la fois : un double appui, ou un appui reçu pendant qu'une autre fenêtre est ouverte, ne la lance pas deux fois.
 bool busy = false;
 void Act(int id) { if (!click || busy || !IsWindowEnabled(h)) return; busy = true; click(id); busy = false; }
 void Put(std::vector<Item>& next) {
  if (int bar = MaxScroll() ? tall * 31 + body.bottom * 7 + body.top + 1 : 0; bar != shown) { shown = bar; Dirty({body.right - 14, body.top, body.right, body.bottom}); } // la barre apparaît, change ou disparaît
  if (next == items) return; size_t n = std::max(items.size(), next.size());
  for (size_t i = 0; i < n; i++) { bool a = i < items.size(), b = i < next.size(); if (a && b && items[i] == next[i]) continue; if (a) Dirty(items[i].r); if (b) Dirty(next[i].r); }
  items.swap(next); items.shrink_to_fit();
 }
 Item* At(int x, int y) { auto& list = Active(); for (size_t i = list.size(); i-- > 0;) { auto& t = list[i]; if (t.id && x >= t.r.left && x < t.r.right && y >= t.r.top && y < t.r.bottom && (!(t.flags & Body) || (y >= body.top && y < body.bottom))) return &t; } return nullptr; }
 void Redraw(int id) { for (auto& t : Active()) if (t.id == id && id) Dirty(t.r); }
 void RedrawNumber() { for (auto& t : items) if (t.kind == Number) Dirty(t.r); }
 void Draw(Canvas& c, const Item& t) { if (t.flags & Body) c.Clip(&body); Shape(c, t); if (t.flags & Body) c.Clip(nullptr); }
 void Shape(Canvas& c, const Item& t) {
    int height = t.r.bottom - t.r.top; bool over = t.id && t.id == hot;
    switch (t.kind) {
     case Label: c.Write(t.text, t.r, t.size, t.flags & Bold, t.color, (t.flags & Center ? DT_CENTER : DT_LEFT) | (t.flags & Wrap ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)); break;
     case Button: { bool p = t.flags & Primary; COLORREF f = p ? over ? RGB(255, 45, 85) : RGB(230, 0, 46) : over ? RGB(62, 62, 62) : t.flags & OnCard ? RGB(52, 52, 52) : Gray; if (keys && focus == t.id) { c.Round(t.r, Corner(height) + 1, Text); RECT r = t.r; InflateRect(&r, -2, -2); c.Round(r, Corner(height) - 1, f); } else { RECT r = t.r; InflateRect(&r, -1, -1); c.Round(r, Corner(height), f); } c.Write(t.text, t.r, t.size, true, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE); break; }
     case Box: c.Round(t.r, t.size > 13 ? std::min(t.size * 1.f, height / 2.f) : 12.f, t.color); break;
     case Stat: { c.Round(t.r, 12, Card); size_t a = t.text.find('\n'), b = t.text.find('\n', a + 1); int l = t.r.left + 16, w = t.r.right - t.r.left - 28;
      if (height < 90) { const UINT one = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS; c.Write(t.text.substr(0, a), Rc(l, t.r.top, w * 56 / 100, height), 13, false, Muted, one); c.Write(t.text.substr(a + 1, b - a - 1), Rc(l + w * 56 / 100, t.r.top, w - w * 56 / 100 - 4, height), 17, true, t.color, one | DT_RIGHT); break; } // petite fenêtre : une ligne
      c.Write(t.text.substr(0, a), Rc(l, t.r.top + 11, w, 20), 13, false, Muted, DT_SINGLELINE | DT_END_ELLIPSIS); c.Write(t.text.substr(a + 1, b - a - 1), Rc(l, t.r.top + 31, w, 36), b - a > 17 ? 19 : 26, true, t.color, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS); c.Write(t.text.substr(b + 1), Rc(l, t.r.top + 70, w, 20), 13, false, Muted, DT_SINGLELINE | DT_END_ELLIPSIS); break; }
     case Number: number.Paint(c, t.r); break;
     case Logo: c.Icon(AppIcon(Px(height, z)), t.r.left, t.r.top, height); break;
     case Picture: c.Round(t.r, 14, RGB(58, 58, 58)); if (!picture.empty()) c.Pixels(picture.data(), pw, ph, t.r.left, t.r.top); break;
     case Cross: { if (over || (keys && focus == t.id)) c.Round(t.r, height / 2.f, keys && focus == t.id ? RGB(90, 90, 90) : RGB(58, 58, 58)); if (icons) c.Mask(icons + 5 * 54 * 54, 54, 18, (t.r.left + t.r.right) / 2 - 9, (t.r.top + t.r.bottom) / 2 - 9, over ? Text : Muted); break; }
     case Row: break; // dessinée par le panneau
     case Sketch: if (sketch) sketch(c, t); break;
     case Switch: { bool on = t.size; COLORREF f = on ? RGB(230, 0, 46) : over ? RGB(90, 90, 90) : RGB(74, 74, 74); if (keys && focus == t.id) c.Round(t.r, height / 2.f, Text); RECT r = t.r; InflateRect(&r, -2, -2); c.Round(r, (height - 4) / 2.f, f); int d = height - 10, X = on ? r.right - 3 - d : r.left + 3; c.Round(Rc(X, t.r.top + 5, d, d), d / 2.f, RGB(255, 255, 255)); break; }
    }
 }
 void Paint() {
  PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
  if (!IsRectEmpty(&ps.rcPaint)) {
   // Par bandes de 6 Mo au plus : un écran 4K ne prend pas plus de mémoire qu'une petite fenêtre.
   RECT p = ps.rcPaint; number.at = GetTickCount64(); const int step = std::max<int>(16, 1500000 / std::max<int>(1, p.right - p.left));
   for (int y = p.top; y < p.bottom; y += step) {
    RECT part{p.left, y, p.right, std::min<int>(p.bottom, y + step)}; Canvas c(dc, part, z); if (!c.px) break; DWORD back = GetRValue(Back) << 16 | GetGValue(Back) << 8 | GetBValue(Back); std::fill_n(c.px, (size_t)c.w * c.h, back);
    for (auto& t : items) { RECT d = Scale(t.r, z), x; if (IntersectRect(&x, &d, &part)) Draw(c, t); }
    if (MaxScroll()) c.Round(Bar(), 3, grab >= 0 ? RGB(130, 130, 130) : RGB(84, 84, 84));
    if (modal && over) over(c);
    GdiFlush(); BitBlt(dc, part.left, part.top, c.w, c.h, c.dc, part.left, part.top, SRCCOPY);
   }
  }
  EndPaint(h, &ps);
 }
 void Next(bool back) { std::vector<int> ids; for (auto& t : Active()) if (t.id) ids.push_back(t.id); if (ids.empty()) return; int at = -1; for (size_t i = 0; i < ids.size(); i++) if (ids[i] == focus) at = (int)i; int old = focus, n = (int)ids.size(); focus = ids[at < 0 ? (back ? n - 1 : 0) : (at + (back ? n - 1 : 1)) % n]; keys = true; Redraw(old); Redraw(focus);
  if (!modal) for (auto& t : items) if (t.id == focus && t.flags & Body) { if (t.r.top < body.top + 14) ScrollTo(scroll + t.r.top - body.top - 14); else if (t.r.bottom > body.bottom - 14) ScrollTo(scroll + t.r.bottom - body.bottom + 14); break; } }
 // Vrai si le message est entièrement traité.
 bool Handle(UINT m, WPARAM wp, LPARAM lp) {
  if (z != 1 && (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP)) lp = MAKELPARAM((int)std::floor((short)LOWORD(lp) / z), (int)std::floor((short)HIWORD(lp) / z)); // points vers unités
  if (modal && first && first(m, wp, lp)) return true;
  int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
  if (!modal && MaxScroll()) {
   const int page = body.bottom - body.top - 40;
   if (m == WM_MOUSEWHEEL) { ScrollTo(scroll - (short)HIWORD(wp) * 66 / WHEEL_DELTA); return true; }
   if (m == WM_LBUTTONDOWN && x >= body.right - 14 && y >= body.top && y < body.bottom) { RECT b = Bar(); if (y < b.top || y >= b.bottom) ScrollTo(scroll + (y < b.top ? -page : page)); else { grab = y - b.top; SetCapture(h); Dirty(b); } return true; }
   if (m == WM_MOUSEMOVE && grab >= 0) { RECT b = Bar(); int room = body.bottom - body.top - (b.bottom - b.top); if (room > 0) ScrollTo((y - grab - body.top) * MaxScroll() / room); return true; }
   if (m == WM_KEYDOWN && (wp == VK_DOWN || wp == VK_UP || wp == VK_NEXT || wp == VK_PRIOR || wp == VK_HOME || wp == VK_END)) { ScrollTo(wp == VK_HOME ? 0 : wp == VK_END ? MaxScroll() : scroll + (wp == VK_DOWN ? 40 : wp == VK_UP ? -40 : wp == VK_NEXT ? page : -page)); return true; }
  }
  if (grab >= 0 && (m == WM_LBUTTONUP || m == WM_CAPTURECHANGED)) { grab = -1; Dirty(body); if (m == WM_LBUTTONUP) { ReleaseCapture(); return true; } }
  switch (m) {
   case WM_PAINT: Paint(); return true;
   case WM_ERASEBKGND: return true;
   case WM_MOUSEMOVE: { Item* t = At(x, y); int id = t ? t->id : 0; if (id != hot) { int old = hot; hot = id; Redraw(old); Redraw(id); if (id) { TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0}; TrackMouseEvent(&e); } } return true; }
   case WM_MOUSELEAVE: { int old = hot; hot = 0; Redraw(old); return true; }
   case WM_LBUTTONDOWN: { Item* t = At(x, y); pressed = t ? t->id : 0; if (keys) { keys = false; Redraw(focus); } SetFocus(h); if (pressed) SetCapture(h); return true; }
   case WM_LBUTTONUP: { int was = pressed; pressed = 0; if (GetCapture() == h) ReleaseCapture(); Item* t = At(x, y); if (was && t && t->id == was) { focus = was; Act(was); } return true; }
   case WM_KEYDOWN: if (wp == VK_TAB) { Next(GetKeyState(VK_SHIFT) < 0); return true; } if ((wp == VK_RETURN || wp == VK_SPACE) && keys && focus) { for (auto& t : Active()) if (t.id == focus) { Act(focus); break; } return true; } return false;
   case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT && (HWND)wp == h) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); SetCursor(LoadCursor(nullptr, At((int)std::floor(p.x / z), (int)std::floor(p.y / z)) ? IDC_HAND : IDC_ARROW)); return true; } return false;
  }
  return false;
 }
};
inline Item Txt(int x, int y, int w, int h, const Str& t, int size = 13, COLORREF c = Text, unsigned f = 0) { return {Label, Rc(x, y, w, h), t, size, c, f, 0}; }
inline Item Btn(int id, int x, int y, int w, int h, const Str& t, unsigned f = 0) { return {Button, Rc(x, y, w, h), t, h >= 44 ? 16 : 14, Text, f, id}; }

inline void DarkTitle(HWND h) { static auto set = (HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD))(void*)GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute"); BOOL on = TRUE; if (set) set(h, 20, &on, sizeof on); }
inline void TrimMemory() { SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
inline void OpenLink(HWND owner, const Wide& what) { if ((INT_PTR)ShellExecuteW(owner, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32) MessageBoxW(owner, L"Windows n'a pas pu ouvrir ce lien.", L"SublyCount", MB_ICONWARNING); }
inline bool CopyText(HWND h, const Str& t) { Wide v = W(t); for (int i = 0; i < 5; i++) { if (OpenClipboard(h)) { EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (v.size() + 1) * 2); bool ok = false; if (g) { memcpy(GlobalLock(g), v.c_str(), (v.size() + 1) * 2); GlobalUnlock(g); ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr; if (!ok) GlobalFree(g); } CloseClipboard(); return ok; } Sleep(20); } return false; }

// Fenêtre secondaire : bloque la principale, garde la boucle de messages active.
struct Dialog : Screen {
 bool done = false; int result = 0; HWND owner = nullptr; std::vector<HWND> fields; std::function<void()> refresh; static float& Zoom() { static float v = 1; return v; } /* échelle de la fenêtre principale */ static Dialog*& Current() { static Dialog* d = nullptr; return d; }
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
 void Field(HWND f) { SendMessageW(f, WM_SETFONT, (WPARAM)AllFonts().Get(FontPx(14, z), false), TRUE); fields.push_back(f); }
 void Edit(int x, int y, int w, const Str& t, bool readOnly, bool bare = false) { Field(CreateWindowExW(0, L"EDIT", W(t).c_str(), WS_CHILD | WS_VISIBLE | (bare ? 0 : WS_BORDER) | ES_AUTOHSCROLL | (readOnly ? ES_READONLY : 0), Px(x, z), Px(y, z), Px(w, z), Px(bare ? 20 : 26, z), h, nullptr, GetModuleHandleW(nullptr), nullptr)); }
 HWND List(int x, int y, int w) { HWND f = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST, Px(x, z), Px(y, z), Px(w, z), Px(300, z), h, nullptr, GetModuleHandleW(nullptr), nullptr); static auto theme = (HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR))(void*)GetProcAddress(LoadLibraryW(L"uxtheme.dll"), "SetWindowTheme"); if (theme) theme(f, L"DarkMode_CFD", nullptr); Field(f); return f; }
 Str TextOf(size_t i) { int n = GetWindowTextLengthW(fields[i]); Wide v(n + 1, 0); GetWindowTextW(fields[i], &v[0], n + 1); v.resize(n); return U(v); }
 void Create(HWND own, const Str& title, int w, int ht) {
  static bool once = false; HINSTANCE inst = GetModuleHandleW(nullptr); if (!once) { once = true; WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = L"SublyCountDialog"; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&c); }
  // Même échelle que la fenêtre principale, réduite si l'écran est trop petit. Toujours entière dans l'écran où se trouve le logiciel.
  owner = own; const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN; const int dpi = Dpi(own); RECT a = WorkArea(own), o, f{}; AddFrame(f, style, dpi); GetWindowRect(own, &o); const int fw = f.right - f.left, fh = f.bottom - f.top;
  z = std::min({Zoom(), (a.right - a.left - fw) / (float)w, (a.bottom - a.top - fh) / (float)ht}); z = std::max(.4f, std::floor(z * 20 + .01f) / 20);
  int W0 = Px(w, z) + fw, H0 = Px(ht, z) + fh, x = std::max<int>(a.left, std::min<int>(a.right - W0, (o.left + o.right - W0) / 2)), y = std::max<int>(a.top, std::min<int>(a.bottom - H0, (o.top + o.bottom - H0) / 2));
  CreateWindowExW(0, L"SublyCountDialog", W(title).c_str(), style, x, y, W0, H0, own, nullptr, inst, this); DarkTitle(h);
 }
 int Run(int enter = 0) {
  Dialog* before = Current(); Current() = this; if (refresh) refresh(); EnableWindow(owner, FALSE); ShowWindow(h, SW_SHOW); SetFocus(h); MSG m; bool quit = false;
  while (!done) {
   if (GetMessageW(&m, nullptr, 0, 0) <= 0) { quit = true; break; }
   if (m.message == WM_KEYDOWN && (m.hwnd == h || IsChild(h, m.hwnd))) {
    if (m.wParam == VK_ESCAPE) { done = true; continue; }
    if (m.wParam == VK_RETURN && !keys && enter) { Act(enter); continue; }
    if (m.wParam == VK_TAB && m.hwnd != h) { size_t i = 0; while (i < fields.size() && fields[i] != m.hwnd) i++; if (GetKeyState(VK_SHIFT) >= 0 && i + 1 < fields.size()) SetFocus(fields[i + 1]); else { SetFocus(h); focus = 0; Next(false); } continue; }
   }
   TranslateMessage(&m); DispatchMessageW(&m);
  }
  Current() = before; EnableWindow(owner, TRUE); SetForegroundWindow(owner); HWND x = h; SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(x); if (quit) PostQuitMessage(0); TrimMemory(); return result;
 }
};
