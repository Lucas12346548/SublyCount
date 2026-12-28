// Logique de SublyCount, sans aucune dépendance à Windows : JSON, filtre des lectures, bilan du jour, protocole de l'extension.
#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <functional>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <algorithm>

typedef std::string Str;
typedef int64_t i64; // dates : millisecondes depuis 1970, UTC

// ---------------------------------------------------------------- JSON
struct Json {
 enum Type : unsigned char { Null, Bool, Number, String, Array, Object } type = Null;
 bool b = false;
 Str s;                                      // texte, ou nombre tel qu'écrit
 std::vector<Json> a;
 std::vector<std::pair<Str, Json>> o;
 static Json Text(const Str& v) { Json j; j.type = String; j.s = v; return j; }
 static Json Num(i64 v) { Json j; j.type = Number; j.s = std::to_string(v); return j; }
 static Json Flag(bool v) { Json j; j.type = Bool; j.b = v; return j; }
 static Json List() { Json j; j.type = Array; return j; }
 static Json Map() { Json j; j.type = Object; return j; }
 const Json* Find(const char* key) const { if (type == Object) for (auto& p : o) if (p.first == key) return &p.second; return nullptr; }
 Json& operator[](const char* key) { type = Object; for (auto& p : o) if (p.first == key) return p.second; o.push_back({key, Json()}); return o.back().second; }
 Str GetText(const char* key) const { auto* v = Find(key); return v && v->type == String ? v->s : Str(); }
 i64 GetInt(const char* key, i64 none = 0) const { auto* v = Find(key); return v && v->type == Number ? strtoll(v->s.c_str(), nullptr, 10) : none; }
 bool GetBool(const char* key, bool none = false) const { auto* v = Find(key); return v && v->type == Bool ? v->b : none; }
 // Dates écrites par les versions .NET : "/Date(1798031415667)/"
 i64 GetDate(const char* key) const { Str t = GetText(key); size_t p = t.find("/Date("); return p == Str::npos ? 0 : std::max<i64>(0, strtoll(t.c_str() + p + 6, nullptr, 10)); }
 void Write(Str& out) const;
 Str ToText() const { Str r; Write(r); return r; }
};
inline Json DateJson(i64 ms) { return Json::Text("/Date(" + std::to_string(ms) + ")/"); }
inline void WriteText(Str& out, const Str& v) {
 out += '"';
 for (unsigned char c : v) {
  if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
  else if (c < 32) { char t[8]; snprintf(t, sizeof t, "\\u%04x", c); out += t; }
  else out += (char)c;
 }
 out += '"';
}
inline void Json::Write(Str& out) const {
 switch (type) {
  case Null: out += "null"; break;
  case Bool: out += b ? "true" : "false"; break;
  case Number: out += s; break;
  case String:
   // Le slash des dates reste échappé, comme l'attendent les anciennes versions.
   if (s.compare(0, 6, "/Date(") == 0) out += "\"\\/" + s.substr(1, s.size() - 2) + "\\/\""; else WriteText(out, s);
   break;
  case Array: out += '['; for (size_t i = 0; i < a.size(); i++) { if (i) out += ','; a[i].Write(out); } out += ']'; break;
  case Object: out += '{'; for (size_t i = 0; i < o.size(); i++) { if (i) out += ','; WriteText(out, o[i].first); out += ':'; o[i].second.Write(out); } out += '}'; break;
 }
}
struct JsonReader {
 const char *p, *end; int depth = 0;
 static void Utf8(Str& out, unsigned c) {
  if (c < 0x80) out += (char)c;
  else if (c < 0x800) { out += (char)(0xC0 | c >> 6); out += (char)(0x80 | (c & 63)); }
  else if (c < 0x10000) { out += (char)(0xE0 | c >> 12); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
  else { out += (char)(0xF0 | c >> 18); out += (char)(0x80 | (c >> 12 & 63)); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
 }
 void Space() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
 bool Hex(unsigned& v) { if (end - p < 4) return false; v = 0; for (int i = 0; i < 4; i++) { char c = *p++; int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (d < 0) return false; v = v * 16 + d; } return true; }
 bool Text(Str& out) {
  if (p >= end || *p != '"') return false;
  p++;
  while (p < end && *p != '"') {
   if ((unsigned char)*p < 32) return false;
   if (*p != '\\') { out += *p++; continue; }
   if (++p >= end) return false;
   char c = *p++;
   if (c == 'n') out += '\n'; else if (c == 't') out += '\t'; else if (c == 'r') out += '\r'; else if (c == 'b') out += '\b'; else if (c == 'f') out += '\f';
   else if (c == '"' || c == '\\' || c == '/') out += c;
   else if (c == 'u') {
    unsigned v, w; if (!Hex(v)) return false;
    if (v >= 0xD800 && v < 0xDC00) { if (end - p < 6 || p[0] != '\\' || p[1] != 'u') return false; p += 2; if (!Hex(w) || w < 0xDC00 || w > 0xDFFF) return false; v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00); }
    else if (v >= 0xDC00 && v < 0xE000) return false;
    Utf8(out, v);
   } else return false;
  }
  if (p >= end) return false;
  p++; return true;
 }
 bool Word(const char* w) { size_t n = strlen(w); if ((size_t)(end - p) < n || memcmp(p, w, n)) return false; p += n; return true; }
 bool Value(Json& j) {
  Space(); if (p >= end || depth > 40) return false;
  if (*p == '"') { j.type = Json::String; return Text(j.s); }
  if (*p == '{') {
   p++; depth++; j.type = Json::Object; Space();
   if (p < end && *p == '}') { p++; depth--; return true; }
   for (;;) { Space(); Str k; if (!Text(k)) return false; Space(); if (p >= end || *p++ != ':') return false; j.o.push_back({k, Json()}); if (!Value(j.o.back().second)) return false; Space(); if (p >= end) return false; char c = *p++; if (c == '}') { depth--; return true; } if (c != ',') return false; }
  }
  if (*p == '[') {
   p++; depth++; j.type = Json::Array; Space();
   if (p < end && *p == ']') { p++; depth--; return true; }
   for (;;) { j.a.push_back(Json()); if (!Value(j.a.back())) return false; Space(); if (p >= end) return false; char c = *p++; if (c == ']') { depth--; return true; } if (c != ',') return false; }
  }
  if (*p == 't') { j.type = Json::Bool; j.b = true; return Word("true"); }
  if (*p == 'f') { j.type = Json::Bool; return Word("false"); }
  if (*p == 'n') return Word("null");
  const char* q = p; if (*p == '-') p++;
  if (p >= end || *p < '0' || *p > '9') return false;
  while (p < end && ((*p >= '0' && *p <= '9') || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-')) p++;
  j.type = Json::Number; j.s.assign(q, p); return true;
 }
};
inline bool ParseJson(const Str& text, Json& out) {
 JsonReader r{text.data(), text.data() + text.size()};
 if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) r.p += 3;
 out = Json(); if (!r.Value(out)) return false; r.Space(); return r.p == r.end;
}

#include "langues.h"

// ---------------------------------------------------------------- contrôles
inline bool IsDigits(const Str& s) { if (s.empty() || s.size() > 15 || (s.size() > 1 && s[0] == '0')) return false; for (char c : s) if (c < '0' || c > '9') return false; return true; }
inline bool IdChar(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-'; }
inline bool ValidChannel(const Str& s) { if (s.size() < 22 || s.size() > 32 || s.compare(0, 2, "UC")) return false; for (char c : s) if (!IdChar(c)) return false; return true; }
// Première suite « UC » + 22 caractères dans un lien ou un texte collé.
inline Str ChannelIn(const Str& t) {
 for (size_t i = 0; i + 24 <= t.size(); i++) {
  if (t.compare(i, 2, "UC") || (i && IdChar(t[i - 1]))) continue;
  size_t n = 0; while (i + n < t.size() && IdChar(t[i + n])) n++;
  if (n == 24) return t.substr(i, 24);
  i += n;
 }
 return "";
}
inline bool StudioUrl(const Str& u) {
 const char* base = "https://studio.youtube.com"; size_t n = strlen(base);
 if (u.size() > 600 || u.compare(0, n, base) || (u.size() > n && u[n] != '/' && u[n] != '?')) return false;
 for (unsigned char c : u) if (c <= 32 || c == '"' || c == '\\' || c == 127) return false;
 return true;
}
inline bool SubscriberPage(const Str& u, const Str& channel) {
 if (!StudioUrl(u)) return false;
 size_t q = u.find('?'), n = strlen("https://studio.youtube.com"); if (q == Str::npos) return false;
 Str path = u.substr(n, q - n), query = "&" + u.substr(q + 1); size_t h = query.find('#'); if (h != Str::npos) query.resize(h); query += "&";
 Str start = "/channel/" + channel + "/analytics/", tail = "/explore";
 auto has = [&](const Str& v) { return query.find("&" + v + "&") != Str::npos; };
 return !path.compare(0, start.size(), start) && path.size() >= tail.size() && !path.compare(path.size() - tail.size(), tail.size(), tail) && has("entity_type=CHANNEL") && has("entity_id=" + channel) && has("explore_type=SUBSCRIBERS");
}
inline Str UrlFor(const Str& channel) { return "https://studio.youtube.com/channel/" + channel + "/analytics/tab-overview/period-default/explore?entity_type=CHANNEL&entity_id=" + channel + "&time_period=4_weeks&explore_type=SUBSCRIBERS"; }
inline bool SameSecret(const Str& a, const Str& b) { if (a.empty() || a.size() != b.size()) return false; int d = 0; for (size_t i = 0; i < a.size(); i++) d |= a[i] ^ b[i]; return !d; }
inline bool HexText(const Str& s, size_t n) { if (s.size() != n) return false; for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false; return true; }
inline bool ExtensionOrigin(Str o) { if (!o.empty() && o.back() == '/') o.pop_back(); const char* p = "chrome-extension://"; if (o.compare(0, 19, p) || o.size() != 51) return false; for (size_t i = 19; i < 51; i++) if (o[i] < 'a' || o[i] > 'p') return false; return true; }

// ---------------------------------------------------------------- filtre des lectures
// Plusieurs pages de la même chaîne peuvent envoyer leur nombre, dont une figée sur un ancien total.
class SourceFilter {
 i64 current = -1, since = 0, seen = 0, visible = INT64_MIN / 2; std::map<i64, i64> candidates, replaced;
 void Follow(i64 n, i64 now) {
  if (current >= 0) replaced[current] = now;
  replaced.erase(n); candidates.clear();
  if (replaced.size() > 20) replaced.erase(std::min_element(replaced.begin(), replaced.end(), [](auto& x, auto& y) { return x.second < y.second; }));
  current = n; since = seen = now;
 }
public:
 void Reset() { *this = SourceFilter(); }
 bool Accept(i64 n, bool hidden, i64 now) {
  if (!hidden) visible = now; else if (now - visible < 5000) return false;
  if (current < 0) { Follow(n, now); return true; }
  if (n == current) { seen = now; return true; }
  auto r = replaced.find(n);
  if (r != replaced.end()) {
   if (now - r->second < 4000 && now - seen < 4000) { r->second = now; return false; } // page figée
   replaced.erase(r);                                                                  // vrai retour
  }
  auto c = candidates.find(n);
  if (c == candidates.end() || now - c->second > 5000) { candidates[n] = now; return false; }
  if (now - c->second < 250) return false; // chiffres en cours de défilement
  if (c->second - since < 5000 && seen >= c->second && n < current) { replaced[n] = now; candidates.erase(c); return false; }
  Follow(n, now); return true;
 }
};

// ---------------------------------------------------------------- bilan du jour
struct DayCount {
 Str channel, day; i64 last = -1, start = -1, gained = 0, from = 0;
 i64 Change() const { return start < 0 || last < 0 ? 0 : last - start; }
 i64 ChangeOn(const Str& today) const { return day == today ? Change() : 0; } // chiffres d'un autre jour : pas ceux d'aujourd'hui
 void Begin(const Str& today, i64 now) { day = today; start = last; gained = 0; from = now; }
 bool Feed(const Str& ch, i64 value, i64 now, const Str& today) {
  if (!ch.empty() && channel != ch) { *this = DayCount(); channel = ch; }
  if (value == last) { if (day != today) Begin(today, now); return false; }
  i64 before = last; last = value;
  if (before < 0 || day != today) { Begin(today, now); return true; }
  if (value > before) gained += value - before;
  return true;
 }
 Json Save() const { Json j; j["Channel"] = Json::Text(channel); j["Day"] = Json::Text(day); j["Last"] = Json::Num(last); j["Start"] = Json::Num(start); j["Gained"] = Json::Num(gained); j["From"] = DateJson(from); return j; }
 void Load(const Json& j) { channel = j.GetText("Channel"); day = j.GetText("Day"); last = j.GetInt("Last", -1); start = j.GetInt("Start", -1); gained = j.GetInt("Gained"); from = j.GetDate("From"); }
};

// ---------------------------------------------------------------- notes de version
// CHANGEMENTS.md et ses traductions, dans langues, sont inclus tels quels dans le logiciel. Le format est expliqué en haut de ce fichier.
struct Note { int kind; Str title, text; };                      // kind : rang dans NoteKinds
struct NoteVersion { Str name; i64 number; std::vector<Note> notes; };
// Titres acceptés dans les fichiers : les mêmes que notes.kind0 à notes.kind4 de chaque langue.
inline int NoteKind(const Str& t) { static const char* const k[] = {"Nouveautés", "Améliorations", "Corrections de bugs", "Performances", "Interface", "New", "Improvements", "Bug fixes", "Performance", "Interface", "Novedades", "Mejoras", "Corrección de errores", "Rendimiento", "Interfaz"}; for (int i = 0; i < 15; i++) if (t == k[i]) return i % 5; return -1; }
// « 1.48.0 » devient 1048000, « 1.40 » devient 1040000. Renvoie -1 si ce n'est pas une version.
inline i64 NoteNumber(const Str& s) { i64 r = 0, n = 0; int parts = 0, digits = 0; for (size_t i = 0; i <= s.size(); i++) { char c = i < s.size() ? s[i] : '.'; if (c == '.') { if (!digits || ++parts > 3) return -1; r = r * 1000 + n; n = digits = 0; } else if (c >= '0' && c <= '9' && ++digits < 4) n = n * 10 + c - '0'; else return -1; } if (parts < 2) return -1; return parts == 2 ? r * 1000 : r; }
// Lignes non comprises : ajoutées à wrong, pour les tests. Dans le logiciel, elles sont ignorées.
inline std::vector<NoteVersion> ReadNotes(const Str& text, std::vector<Str>* wrong = nullptr) {
 std::vector<NoteVersion> out; int kind = -1; bool hidden = false; auto bad = [&](const Str& l) { if (wrong) wrong->push_back(l); };
 for (size_t p = 0; p < text.size();) {
  size_t e = text.find('\n', p); if (e == Str::npos) e = text.size(); Str l = text.substr(p, e - p); p = e + 1; while (!l.empty() && (l.back() == ' ' || l.back() == '\r')) l.pop_back();
  if (hidden || !l.compare(0, 4, "<!--")) { hidden = l.find("-->") == Str::npos; continue; }
  if (l.empty() || !l.compare(0, 2, "# ")) continue;
  if (!l.compare(0, 11, "## Version ")) { Str v = l.substr(11); i64 n = NoteNumber(v); kind = -1; if (n < 0) bad(l); out.push_back({v, n, {}}); continue; }
  if (!l.compare(0, 4, "### ")) { kind = NoteKind(l.substr(4)); if (kind < 0) bad(l); continue; }
  size_t cut = l.find(" : "), after = cut + 3; if (cut == Str::npos) { cut = l.find(": "); after = cut + 2; } // « titre : texte » en français, « titre: texte » ailleurs
  if (out.empty() || kind < 0 || l.compare(0, 2, "- ") || cut == Str::npos || cut < 3 || after >= l.size()) { bad(l); continue; }
  Note n{kind, l.substr(2, cut - 2), l.substr(after)}; for (Str* t : {&n.title, &n.text}) t->erase(std::remove(t->begin(), t->end(), '`'), t->end()); unsigned char& c = (unsigned char&)n.text[0]; if (c >= 'a' && c <= 'z') c -= 32; else if (c == 0xC3 && (unsigned char)n.text[1] >= 0xA0) n.text[1] -= 32;
  out.back().notes.push_back(n);
 }
 out.erase(std::remove_if(out.begin(), out.end(), [](auto& v) { return v.number < 0 || v.notes.empty(); }), out.end());
 for (auto& v : out) std::stable_sort(v.notes.begin(), v.notes.end(), [](auto& a, auto& b) { return a.kind < b.kind; });
 std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.number > b.number; }); return out;
}
// Versions à présenter après une mise à jour. seen : dernière version déjà présentée, ou -1 si le logiciel n'en a jamais présenté.
inline std::vector<NoteVersion> UnseenNotes(std::vector<NoteVersion> all, i64 seen, i64 current) { all.erase(std::remove_if(all.begin(), all.end(), [&](auto& v) { return v.number > current || (seen < 0 ? v.number != current : v.number <= seen); }), all.end()); return all; }

// ---------------------------------------------------------------- liaison avec l'extension
// Un nom de chaîne est écrit par un inconnu : une ligne, sans caractère de commande, 200 octets au plus.
inline Str CleanName(const Str& s) { if (s.size() > 200) return ""; Str r; for (unsigned char c : s) r += c < 32 || c == 127 ? ' ' : (char)c; return r; }
struct Link {
 struct Channel { Str id, url; int slot; };
 struct Pending { Str id, url, count; bool prompted; };
 struct Recent { Str name, note; i64 at = 0; } recent[2]; // dernier abonné public, lu par l'extension
 Str extVersion, appVersion;
 std::vector<Channel> channels; std::vector<Str> ignored; std::set<Str> sessionIgnored; std::vector<Pending> pending;
 i64 mute = 0; bool stuck = false; Str restart; // pages vues sans aucun nombre depuis mute
 Str token[2], embed[2], client; i64 seen = 0; bool offline = false, expired[2] = {}; /* internet coupé, session Google expirée */ bool closing = false, dirty = false;

 Str ChannelOf(int slot) const { for (auto& c : channels) if (c.slot == slot) return c.id; return ""; }
 int SlotOf(const Str& id) const { for (auto& c : channels) if (c.id == id) return c.slot; return -1; }
 bool IsIgnored(const Str& id) const { return sessionIgnored.count(id) || std::find(ignored.begin(), ignored.end(), id) != ignored.end(); }
 void Drop(const Str& id) { pending.erase(std::remove_if(pending.begin(), pending.end(), [&](const Pending& p) { return p.id == id; }), pending.end()); }
 void Forget(int slot) { channels.erase(std::remove_if(channels.begin(), channels.end(), [&](const Channel& c) { return c.slot == slot; }), channels.end()); recent[slot] = Recent(); expired[slot] = false; dirty = true; }
 void Assign(const Str& id, int slot, const Str& url) { Forget(slot); channels.push_back({id, url, slot}); ignored.erase(std::remove(ignored.begin(), ignored.end(), id), ignored.end()); sessionIgnored.erase(id); Drop(id); }
 void Ignore(const Str& id, bool forever) { Drop(id); if (!forever) sessionIgnored.insert(id); else if (!IsIgnored(id)) { ignored.push_back(id); dirty = true; } }
 void NotePending(const Str& id, const Str& count, const Str& url) { for (auto& p : pending) if (p.id == id) { p.count = count; if (!url.empty()) p.url = url; return; } if (pending.size() < 20) pending.push_back({id, url, count, false}); }
 void SetUrl(const Str& id, const Str& url) { for (auto& c : channels) if (c.id == id && c.url != url) { c.url = url; dirty = true; } }
 void NoteVersion(const Str& v) { if (v.empty() || v.size() > 20) return; for (char c : v) if (c != '.' && (c < '0' || c > '9')) return; client = v; }

 Json Save() const {
  Json j; Json& list = j["Channels"]; list.type = Json::Array;
  for (auto& c : channels) { Json x; x["Channel"] = Json::Text(c.id); x["Slot"] = Json::Num(c.slot); x["Url"] = Json::Text(c.url); list.a.push_back(x); }
  Json& g = j["Ignored"]; g.type = Json::Array; for (auto& s : ignored) g.a.push_back(Json::Text(s)); return j;
 }
 void Load(const Json& j) {
  if (auto* l = j.Find("Channels")) for (auto& x : l->a) { Str id = x.GetText("Channel"); i64 slot = x.GetInt("Slot", -1); if (ValidChannel(id) && (slot == 0 || slot == 1) && ChannelOf((int)slot).empty()) channels.push_back({id, x.GetText("Url"), (int)slot}); }
  if (auto* g = j.Find("Ignored")) for (auto& x : g->a) if (ValidChannel(x.s)) ignored.push_back(x.s);
 }
 Str Reply(const char* state, int slot, const Str& channel) const {
  Json r; r["type"] = Json::Text("ack"); r["state"] = Json::Text(closing ? "closing" : state); r["slot"] = Json::Num(slot); r["app"] = Json::Text(appVersion); r["extLatest"] = Json::Text(stuck ? restart : extVersion);
  r["lang"] = Json::Text(Languages()[AllTexts().now].code); Json& e = r["embeds"]; e.type = Json::Array;
  if (!closing) for (auto& c : channels) if (!token[c.slot].empty()) { Json x; x["channel"] = Json::Text(c.id); x["token"] = Json::Text(token[c.slot]); x["slot"] = Json::Num(c.slot); e.a.push_back(x); }
  if (!channel.empty()) r["channel"] = Json::Text(channel);
  return r.ToText();
 }
 // Un message de l'extension, une réponse. store reçoit chaque nombre valide.
 Str Process(const Str& text, i64 now, const std::function<void(int, i64, bool)>& store) {
  Json m; if (!ParseJson(text, m) || m.type != Json::Object) return Reply("rejected", -1, "");
  Str type = m.GetText("type"), id = m.GetText("channel"), url = m.GetText("url"), note = m.GetText("embedStatus");
  if (note.size() > 300) note.clear();
  if (auto* net = m.Find("online")) offline = net->type == Json::Bool && !net->b;
  if (type == "hello") { NoteVersion(m.GetText("v")); seen = now; return Reply("ok", -1, ""); }
  // La page de ce compte attend une connexion à Google : elle est affichée dans l'aperçu.
  if (type == "signin") { int k = ValidChannel(id) ? SlotOf(id) : -1; if (k < 0) return Reply("rejected", -1, ""); seen = now; expired[k] = true; return Reply("ok", k, id); }
  if (type != "studio" && type != "count") return Reply("rejected", -1, "");
  Str count = m.GetText("count");
  if (!ValidChannel(id) || (type == "studio" ? !SubscriberPage(url, id) : !IsDigits(count))) return Reply("rejected", -1, "");
  seen = now; NoteVersion(m.GetText("v"));
  // Après une mise à jour faite navigateur fermé, il peut garder l'ancien code de l'extension : la page est vue, le nombre jamais.
  // Un numéro plus récent demande à l'extension de se relancer. Le même numéro sert toute la session : une seule relance.
  if (type == "count") { mute = 0; stuck = false; } else if (offline) mute = 0; else if (SlotOf(id) >= 0) { if (!mute) mute = now; stuck = now - mute > 20000; if (stuck && restart.empty()) restart = extVersion.substr(0, extVersion.rfind('.') + 1) + std::to_string(now / 60000); }
  if (IsIgnored(id)) return Reply("ignored", -1, id);
  if (!StudioUrl(url)) url.clear();
  int slot = SlotOf(id);
  if (slot < 0) { NotePending(id, type == "count" ? count : "", url); return Reply("pending", -1, id); }
  if (!url.empty()) SetUrl(id, url);
  if (type == "count" && m.Find("lastNote")) { Recent r{CleanName(m.GetText("last")), m.GetText("lastNote"), std::max<i64>(0, m.GetInt("lastAt"))}; if (r.note.size() < 20) for (auto& c : channels) if (c.id == id) recent[c.slot] = r; }
  for (auto& c : channels) if (c.id == id) { if (!note.empty()) embed[c.slot] = note; if (type == "count") expired[c.slot] = false, store(c.slot, strtoll(count.c_str(), nullptr, 10), m.GetBool("hidden")); }
  return Reply("ok", slot, id);
 }
};

// ---------------------------------------------------------------- page OBS
// Le navigateur d'OBS dessine lui-même le nombre : net à toute taille, rien à garder en mémoire ici.
inline Str NumberSvg(const Str& text, const Str& extra = "") { return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 700 160' width='700' height='160'" + extra + "><text x='350' y='84' text-anchor='middle' dominant-baseline='central' font-family='Segoe UI,sans-serif' font-weight='700' font-size='100' fill='#fff'>" + text + "</text></svg>"; }
// Chaque chiffre est une colonne qui défile comme dans YouTube Studio : vers le haut pour un abonné de plus, vers le bas pour un de moins.
inline Str OverlayPage(const Str& mode, const Str& version) {
 bool one = mode == "1" || mode == "2";
 Str css = one ? ".n{left:0;top:0;width:100%;height:100%}" : "#a{left:10.4%}#b{left:71.8%}#a,#b{top:88%;width:18%;height:6.2%}@media(min-aspect-ratio:3/1){#a,#b{top:0;width:48%;height:100%}#a{left:0}#b{left:52%}}";
 auto place = [](const Str& more) { return "<svg class='n' viewBox='0 0 700 160' " + more + "></svg>"; };
 Str body = one ? place(mode == "1" ? "data-i='0'" : "data-i='1'") : place("id='a' data-i='0'") + place("id='b' data-i='1'");
 return "<!doctype html><meta charset='utf-8'><title>SublyCount</title><style>html,body{margin:0;width:100%;height:100%;overflow:hidden;background:transparent}.n{position:absolute}text{font:700 100px 'Segoe UI',sans-serif;fill:#fff;text-anchor:middle;dominant-baseline:central}" + css + "</style>" + body + "<script>const V='" + version + "';" + R"JS(
const NS='http://www.w3.org/2000/svg',H=130,MS=900,EASE='cubic-bezier(.2,.7,.2,1)';let gone=0;
const make=(tag,at,to)=>{const e=document.createElementNS(NS,tag);for(const k in at)e.setAttribute(k,at[k]);to.append(e);return e;};
function sizes(s){const t=make('text',{},s);t.textContent='00000';const d=t.getComputedTextLength()/5||56;t.remove();return c=>c===' '?d*.4:/\d/.test(c)?d:d*.5;}
const wide=(v,w)=>[...v].reduce((n,c)=>n+w(c),0);
// Affiche v. Avec old, seules les colonnes qui changent défilent de old vers v.
function draw(s,v,old){
 s.replaceChildren();s.dataset.v=v;if(!v)return;const w=sizes(s),g=make('g',{},s),W=wide(v,w);let x=350+W/2;
 const up=old&&+v.replace(/\D/g,'')>+old.replace(/\D/g,''),n=old?Math.max(v.length,old.length):v.length,a=(old||v).padStart(n),b=v.padStart(n);
 for(let i=n;i--;){
  const now=b[i],was=a[i],size=w(now===' '&&was!==' '?was:now);x-=size;if(now===' '&&was===' ')continue;
  const box=make('svg',{x,y:80-H/2,width:size,height:H,viewBox:`0 0 ${size} ${H}`,overflow:'hidden'},g),strip=make('g',{},box),steps=[was];
  if(now!==was){if(/\d/.test(now)&&/\d/.test(was)){for(let d=+was;d!==+now;){d=(d+(up?1:9))%10;steps.push(d);}}else steps.push(now);}
  steps.forEach((c,k)=>{make('text',{x:size/2,y:H/2+4+(up?k:-k)*H},strip).textContent=c;});
  if(steps.length>1){const end=`translateY(${(up?-1:1)*(steps.length-1)*H}px)`;strip.style.transform=end;strip.animate([{transform:'translateY(0)'},{transform:end}],{duration:MS,easing:EASE});}
 }
 if(old){const d=(wide(old,w)-W)/2;if(d)g.animate([{transform:`translateX(${d}px)`},{transform:'none'}],{duration:MS,easing:EASE});}
}
// Un nombre reçu pendant un défilement attend la fin, puis défile à son tour.
function put(s,v){const old=s.dataset.v||'';s.next=v;if(s.busy||v===old)return;if(!v||!old||v.replace(/\D/g,'')===old.replace(/\D/g,'')){draw(s,v);return;} // même nombre, autre langue : pas d'animation
 s.busy=true;draw(s,v,old);setTimeout(()=>{s.busy=false;draw(s,v);put(s,s.next);},MS+40);}
const all=[...document.querySelectorAll('.n')];
// Le logiciel écrit ici seulement quand un nombre change. Liaison coupée : nouvel essai chaque seconde, nombre effacé après 4 s.
function show(s){if(s.version&&s.version!==V){location.reload();return;}clearTimeout(gone);gone=0;for(const e of all){const i=+e.dataset.i;put(e,s.live&&s.ready[i]?s.text[i]:'');}}
function listen(){const l=new EventSource('/events');l.onmessage=e=>show(JSON.parse(e.data));l.onerror=()=>{gone=gone||setTimeout(()=>all.forEach(e=>put(e,'')),4000);if(l.readyState===2)setTimeout(listen,1000);};}
listen();</script>)JS";
}
