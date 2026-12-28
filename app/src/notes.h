// Panneau des notes de version : « Quoi de neuf » après une mise à jour, et l'historique complet.
// Il se dessine sur la fenêtre principale, assombrie derrière lui. Son contenu vient de CHANGEMENTS.md et de ses traductions, lus dans l'exe : rien à changer ici pour une nouvelle version.
#pragma once
#include "ui.h"
struct NotesPanel {
 enum { IdClose = 100, IdOk, IdHistory, IdRow = 120, Head = 78, Foot = 66, Side = 24, FadeIn = 200, FadeOut = 130 }; // IdRow : une ligne par version, en dernier
 struct Line { int y, h, x, kind, version; Str text; int size; bool bold; COLORREF color; }; // kind : catégorie pour un titre avec icône, -1 texte, -2 ligne de version
 Screen* ui = nullptr; UINT_PTR timer = 0; Str current; i64 since = -1; bool open = false, history = false, leaving = false, dragging = false; ULONGLONG began = 0; float shade = 0;
 std::vector<NoteVersion> list; std::vector<char> wide; std::vector<Line> lines; RECT card{}, view{}; int cw = 0, ch = 0, total = 0, grab = 0; float scroll = 0, target = 0;

 static COLORREF Tint(int kind) { static const COLORREF c[] = {RGB(255, 82, 112), RGB(94, 170, 255), Green, Amber, RGB(190, 146, 255)}; return c[kind]; }
 static Str ReadFile() { Str t = ResourceText(20 + AllTexts().now); return t.empty() ? ResourceText(20) : t; } // le fichier de la langue choisie
 int Max() const { return std::max(0, total - int(view.bottom - view.top)); }
 RECT Bar() const { int h = view.bottom - view.top, t = std::max(36, h * h / std::max(1, total)); return Rc(card.right - 13, view.top + (Max() ? (int)((h - t) * scroll / Max()) : 0), 6, t); }
 void Dirty() { InvalidateRect(ui->h, &card, FALSE); }

 // ---- contenu
 int Height(const Str& t, int width, int size, bool bold) { HDC dc = GetDC(ui->h); HGDIOBJ old = SelectObject(dc, AllFonts().Get(size, bold)); RECT r{0, 0, width, 0}; Wide v = W(t); DrawTextW(dc, v.c_str(), (int)v.size(), &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); SelectObject(dc, old); ReleaseDC(ui->h, dc); return r.bottom; }
 void Layout() {
  if (!open) return; RECT rc; GetClientRect(ui->h, &rc); int W0 = rc.right, H0 = rc.bottom; if (W0 < 200 || H0 < 200) return; cw = W0; ch = H0;
  int w = std::min(510, W0 - 64), inner = w - Side * 2 - 8, y = 6; lines.clear();
  auto text = [&](const Str& t, int x, int size, bool bold, COLORREF c, int gap) { int h = Height(t, inner - x, size, bold); lines.push_back({y, h, x, -1, -1, t, size, bold, c}); y += h + gap; };
  for (size_t i = 0; i < list.size(); i++) {
   auto& v = list[i]; if (history) { lines.push_back({y, 44, 0, -2, (int)i, T("notes.version", {v.name}), 15, true, Text}); y += 50; if (!wide[i]) continue; y += 4; } else if (list.size() > 1) { if (i) y += 6; text(T("notes.version", {v.name}), 0, 17, true, Text, 12); }
   for (size_t k = 0; k < v.notes.size(); k++) {
    auto& n = v.notes[k]; if (!k || v.notes[k - 1].kind != n.kind) { if (k) y += 4; lines.push_back({y, 28, 0, n.kind, -1, T(("notes.kind" + std::to_string(n.kind)).c_str()), 14, true, Tint(n.kind)}); y += 36; }
    text(n.title, 38, 14, true, Text, 2); text(n.text, 38, 13, false, Muted, 12);
   }
   y += 4;
  }
  total = y; int h = std::min(std::min(Head + total + Foot, 560), H0 - 96); card = Rc((W0 - w) / 2, (H0 - h) / 2, w, h); view = Rc(card.left + Side, card.top + Head, inner, h - Head - Foot);
  target = std::min(target, (float)Max()); scroll = std::min(scroll, (float)Max()); Place(); InvalidateRect(ui->h, nullptr, FALSE);
 }
 // Éléments cliquables. Une ligne de version cachée par le défilement ne se clique pas, mais le clavier l'atteint.
 void Place() {
  std::vector<Item>& t = ui->top; t.clear(); int y = card.bottom - 50;
  if (history) for (auto& l : lines) if (l.kind == -2) { RECT r = Rc(view.left - 8, view.top + l.y - (int)scroll, view.right - view.left + 8, l.h), x; if (!IntersectRect(&x, &r, &view)) SetRectEmpty(&x); x.left = IsRectEmpty(&x) ? 0 : r.left; t.push_back({Row, x, "", 0, Text, 0, IdRow + l.version}); }
  if (!history) t.push_back(Btn(IdHistory, card.left + Side, y, 206, 34, T("notes.history"), OnCard));
  t.push_back(Btn(IdOk, card.right - Side - 140, y, 140, 34, history ? T("common.close") : T("notes.understood"), Primary)); t.back().size = 14; t.push_back({Cross, Rc(card.right - 50, card.top + 20, 32, 32), "", 0, Text, 0, IdClose});
 }

 // ---- dessin
 void Paint(Canvas& c) {
  float k = Fade(); int dim = 256 - (int)(150 * k); GdiFlush(); for (int i = 0, n = c.w * c.h; i < n; i++) { DWORD p = c.px[i]; c.px[i] = ((p & 0xFF00FF) * dim >> 8 & 0xFF00FF) | ((p & 0xFF00) * dim >> 8 & 0xFF00); }
  int slide = (int)((1 - k) * 14); RECT r = card, x; OffsetRect(&r, 0, slide); if (!IntersectRect(&x, &r, &c.area)) return;
  std::vector<DWORD> under; int uw = x.right - x.left; if (k < 1) { under.resize(uw * (x.bottom - x.top)); for (int y = x.top; y < x.bottom; y++) memcpy(&under[(y - x.top) * uw], c.px + (y - c.area.top) * c.w + x.left - c.area.left, uw * 4); }
  c.Round(r, 18, RGB(58, 58, 58)); InflateRect(&r, -1, -1); c.Round(r, 17, RGB(24, 24, 24)); int L = card.left + Side, Y0 = card.top + slide;
  if (ui->logo) c.Pixels(ui->logo, ui->logoSize, ui->logoSize, L, Y0 + 16);
  c.Write(history ? T("notes.history") : T("notes.new"), Rc(L + 58, Y0 + 14, card.right - L - 116, 28), 20, true, Text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
  c.Write(history ? T("notes.installed", {current}) : list.size() > 1 && since > 0 ? T("notes.since", {current, Name(since)}) : "SublyCount " + current, Rc(L + 58, Y0 + 42, card.right - L - 116, 20), 13, false, Muted, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
  c.Fill(Rc(card.left + 1, view.top + slide - 1, card.right - card.left - 2, 1), RGB(44, 44, 44)); c.Fill(Rc(card.left + 1, view.bottom + slide, card.right - card.left - 2, 1), RGB(44, 44, 44));
  RECT v = view; v.left -= 8; OffsetRect(&v, 0, slide); c.Clip(&v);
  for (auto& l : lines) {
   int y = view.top + slide + l.y - (int)scroll, X = view.left + l.x, W0 = view.right - X; if (y + l.h < v.top || y > v.bottom) continue;
   if (l.kind == -2) { int id = IdRow + l.version; bool hot = ui->hot == id, foc = ui->keys && ui->focus == id; if (foc) c.Round(Rc(X - 8, y, W0 + 8, l.h), 12, Text); RECT b = Rc(X - 8, y, W0 + 8, l.h); InflateRect(&b, -2, -2); c.Round(b, 10, hot ? RGB(50, 50, 50) : RGB(36, 36, 36)); c.Write(l.text, Rc(X + 8, y, W0 - 50, l.h), l.size, true, l.color, DT_SINGLELINE | DT_VCENTER); if (list[l.version].name == current) c.Write(T("notes.installedTag"), Rc(X + 8, y, W0 - 52, l.h), 13, false, Green, DT_SINGLELINE | DT_VCENTER | DT_RIGHT); Chevron(c, view.right - 22, y + l.h / 2, wide[l.version]); }
   else if (l.kind >= 0) { c.Round(Rc(X, y, 28, 28), 9, Blend(l.color)); if (ui->icons) c.Mask(ui->icons + l.kind * 324, 18, X + 5, y + 5, l.color); c.Write(l.text, Rc(X + 38, y, W0 - 38, l.h), l.size, true, l.color, DT_SINGLELINE | DT_VCENTER); }
   else c.Write(l.text, Rc(X, y, W0, l.h), l.size, l.bold, l.color, DT_WORDBREAK);
  }
  c.Clip(nullptr); if (Max()) { RECT b = Bar(); OffsetRect(&b, 0, slide); c.Round(b, 3, dragging ? RGB(130, 130, 130) : RGB(84, 84, 84)); }
  for (Item t : ui->top) if (t.kind != Row) { OffsetRect(&t.r, 0, slide); ui->Draw(c, t); }
  if (k < 1) { GdiFlush(); int a = (int)(k * 256); for (int y = x.top; y < x.bottom; y++) for (int X = 0; X < uw; X++) { DWORD& p = c.px[(y - c.area.top) * c.w + x.left - c.area.left + X]; DWORD u = under[(y - x.top) * uw + X]; p = (((p & 0xFF00FF) * a + (u & 0xFF00FF) * (256 - a)) >> 8 & 0xFF00FF) | (((p & 0xFF00) * a + (u & 0xFF00) * (256 - a)) >> 8 & 0xFF00); } }
 }
 static COLORREF Blend(COLORREF c) { auto m = [](int v) { return 24 + (v - 24) * 38 / 255; }; return RGB(m(GetRValue(c)), m(GetGValue(c)), m(GetBValue(c))); }
 static void Chevron(Canvas& c, int x, int y, bool down) { for (int i = 0; i < 2; i++) for (int k = 0; k < 5; k++) { int d = k, e = i ? 1 : -1; if (down) c.Fill(Rc(x + e * (4 - d) - 1, y - 2 + d, 2, 2), Muted); else c.Fill(Rc(x - 2 + d, y + e * (4 - d) - 1, 2, 2), Muted); } }
 static Str Name(i64 n) { return std::to_string(n / 1000000) + "." + std::to_string(n / 1000 % 1000) + "." + std::to_string(n % 1000); }
 float Fade() const { double t = std::min(1.0, (double)(GetTickCount64() - began) / (leaving ? FadeOut : FadeIn)); t = 1 - (1 - t) * (1 - t) * (1 - t); return (float)(leaving ? 1 - t : t); }

 // ---- vie du panneau
 void Show(std::vector<NoteVersion> v, bool all) {
  list = std::move(v); if (list.empty()) return; history = all; wide.assign(list.size(), 0); wide[0] = 1; scroll = target = 0; dragging = false; ui->hot = ui->focus = ui->pressed = 0; ui->keys = false;
  if (!open || leaving) began = GetTickCount64(); open = true; leaving = false; ui->modal = true; Layout(); SetTimer(ui->h, timer, 15, nullptr); if (GetForegroundWindow() == ui->h) SetFocus(ui->h);
 }
 // Autre langue : les mêmes versions, relues dans le fichier de cette langue.
 void Reload() { if (!open || leaving) return; std::vector<NoteVersion> all = ReadNotes(ReadFile()), keep; for (auto& v : all) for (auto& o : list) if (o.number == v.number) { keep.push_back(v); break; } if (keep.size() == list.size()) list.swap(keep); Layout(); }
 void Hide() { if (!open || leaving) return; leaving = true; began = GetTickCount64(); SetTimer(ui->h, timer, 15, nullptr); }
 // Le minuteur ne tourne que pendant une ouverture, une fermeture ou un défilement.
 void Frame() {
  bool fading = GetTickCount64() - began < (ULONGLONG)(leaving ? FadeOut : FadeIn), moving = std::fabs(target - scroll) > .5f;
  if (leaving && !fading) { KillTimer(ui->h, timer); open = leaving = ui->modal = false; ui->hot = ui->focus = ui->pressed = 0; ui->keys = false; std::vector<Item>().swap(ui->top); std::vector<NoteVersion>().swap(list); std::vector<Line>().swap(lines); InvalidateRect(ui->h, nullptr, FALSE); return; }
  if (moving) scroll += (target - scroll) * .32f; else scroll = target; Place();
  if (fading || shade != (fading ? 0.f : 1.f)) { shade = fading ? 0.f : 1.f; InvalidateRect(ui->h, nullptr, FALSE); } else Dirty();
  if (!fading && !moving) KillTimer(ui->h, timer);
 }
 void ScrollTo(float y) { target = std::max(0.f, std::min((float)Max(), y)); SetTimer(ui->h, timer, 15, nullptr); }
 void Click(int id) {
  if (leaving) return; if (id == IdClose || id == IdOk) Hide(); else if (id == IdHistory) Show(ReadNotes(ReadFile()), true);
  else if (id >= IdRow && id - IdRow < (int)wide.size()) { wide[id - IdRow] ^= 1; Layout(); }
 }
 // Vrai si le panneau garde le message pour lui. Le reste suit le chemin normal de l'écran.
 bool Message(UINT m, WPARAM wp, LPARAM lp) {
  int x = (short)LOWORD(lp), y = (short)HIWORD(lp), page = view.bottom - view.top - 40;
  switch (m) {
   case WM_MOUSEWHEEL: ScrollTo(target - (short)HIWORD(wp) * 72.f / WHEEL_DELTA); return true;
   case WM_LBUTTONDOWN: if (Max() && x >= card.right - 20 && x < card.right && y >= view.top && y < view.bottom) { RECT b = Bar(); if (y < b.top || y >= b.bottom) ScrollTo(target + (y < b.top ? -page : page)); else { dragging = true; grab = y - b.top; SetCapture(ui->h); Dirty(); } return true; } return false;
   case WM_MOUSEMOVE: if (dragging) { RECT b = Bar(); int room = view.bottom - view.top - (b.bottom - b.top); if (room > 0) { scroll = target = std::max(0.f, std::min((float)Max(), (y - grab - view.top) * (float)Max() / room)); Place(); Dirty(); } return true; } return false;
   case WM_LBUTTONUP: if (dragging) { dragging = false; ReleaseCapture(); Dirty(); return true; } return false;
   case WM_CAPTURECHANGED: if (dragging) { dragging = false; Dirty(); } return false;
   case WM_KEYDOWN:
    if (wp == VK_ESCAPE || (wp == VK_RETURN && !ui->keys)) { Hide(); return true; }
    if (wp == VK_DOWN || wp == VK_UP) ScrollTo(target + (wp == VK_DOWN ? 60 : -60)); else if (wp == VK_NEXT || wp == VK_PRIOR) ScrollTo(target + (wp == VK_NEXT ? page : -page)); else if (wp == VK_HOME) ScrollTo(0); else if (wp == VK_END) ScrollTo((float)Max());
    else if (wp == VK_TAB) { ui->Next(GetKeyState(VK_SHIFT) < 0); for (auto& l : lines) if (l.kind == -2 && IdRow + l.version == ui->focus) { if (l.y < target) ScrollTo((float)l.y - 6); else if (l.y + l.h > target + page + 40) ScrollTo((float)(l.y + l.h - page - 34)); } Dirty(); }
    else return false;
    return true;
  }
  return false;
 }
};
