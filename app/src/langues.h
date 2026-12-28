// Langues du logiciel. Tous les textes sont dans langues/fr.json, en.json et es.json, inclus dans l'exe. Ici, aucun texte affiché.
// Ajouter une langue : un fichier langues/xx.json avec les mêmes clés, une ligne dans Languages() et une ressource dans app.rc.
#pragma once
struct Language { const char* code; int windows; };                 // windows : identifiant de la langue dans Windows, sans le pays
inline const std::vector<Language>& Languages() { static const std::vector<Language> l = {{"fr", 0x0C}, {"en", 0x09}, {"es", 0x0A}}; return l; }
inline int LanguageNamed(const Str& code) { for (size_t i = 0; i < Languages().size(); i++) if (code == Languages()[i].code) return (int)i; return -1; }
inline int LanguageOfWindows(int id) { for (size_t i = 0; i < Languages().size(); i++) if (Languages()[i].windows == (id & 0x3FF)) return (int)i; return -1; } // -1 : langue pas disponible

struct Texts {
 typedef std::vector<std::pair<Str, Str>> List;
 List list, spare; int now = 0; Str group = " "; size_t groupFrom = 4; std::function<Str(int)> read; // read : contenu d'un fichier de langue
 static List Parse(const Str& text) {
  Json j; List l; if (!ParseJson(text, j)) return l; l.reserve(j.o.size()); for (auto& p : j.o) if (p.first.compare(0, 6, "setup.") && p.first.compare(0, 6, "popup.")) l.push_back({p.first, p.second.s}); // le reste sert à l'installateur et à l'extension
  std::sort(l.begin(), l.end()); return l;
 }
 static const Str* Find(const List& l, const char* key) { auto p = std::lower_bound(l.begin(), l.end(), key, [](const std::pair<Str, Str>& a, const char* k) { return a.first.compare(k) < 0; }); return p != l.end() && p->first == key ? &p->second : nullptr; }
 bool Use(int language) { if (language < 0 || language >= (int)Languages().size()) language = 0; List l = Parse(read(language)); if (l.empty()) return false; list.swap(l); now = language; group = Get("number.group"); groupFrom = (size_t)atoi(Get("number.groupFrom").c_str()); return true; }
 // Texte absent : le français, puis la clé. Les tests refusent la publication dans ce cas.
 const Str& Get(const char* key) { if (auto* t = Find(list, key)) return *t; if (spare.empty() && now && read) spare = Parse(read(0)); if (auto* t = Find(spare, key)) return *t; static Str none; return none = key; }
};
inline Texts& AllTexts() { static Texts t; return t; }
inline const Str& T(const char* key) { return AllTexts().Get(key); }
// {0}, {1} et {2} sont remplacés par les valeurs. Une valeur n'est jamais relue : un nom qui contient {0} reste tel quel.
inline Str Filled(const Str& t, const std::vector<Str>& v) { Str r; for (size_t i = 0; i < t.size(); i++) { size_t k = i + 2 < t.size() && t[i] == '{' && t[i + 2] == '}' ? (size_t)(t[i + 1] - '0') : 99; if (k < v.size()) { r += v[k]; i += 2; } else r += t[i]; } return r; }
inline Str T(const char* key, const std::vector<Str>& v) { return Filled(T(key), v); }
// Séparateur de milliers de la langue, pour l'affichage seulement : 3 155, 3,155 ou 12.345. Le nombre lui-même ne change jamais.
inline Str Grouped(i64 v) { if (v < 0) return "–"; auto& l = AllTexts(); Str d = std::to_string(v), r; if (d.size() < l.groupFrom) return d; for (size_t i = 0; i < d.size(); i++) { if (i && (d.size() - i) % 3 == 0) r += l.group; r += d[i]; } return r; }
