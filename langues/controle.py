"""Contrôle les langues et prépare les textes de l'extension. À lancer depuis la racine du dépôt.
  python3 langues/controle.py            contrôle tout, sort en erreur au premier problème
  python3 langues/controle.py --ecrire   réécrit d'abord les textes de l'extension à partir de fr.json, en.json et es.json"""
import json, pathlib, re, sys
R = pathlib.Path(__file__).resolve().parent.parent
LANGUES = ["fr", "en", "es"]
faux = []
def lire(p): return (R / p).read_text(encoding="utf-8")
def sans_double(paires):
    d = {}
    for k, v in paires:
        if k in d: faux.append(f"clé en double : {k}")
        d[k] = v
    return d
textes = {l: json.loads(lire(f"langues/{l}.json"), object_pairs_hook=sans_double) for l in LANGUES}
fr = textes["fr"]

# Mêmes clés, mêmes valeurs à remplacer, rien de vide.
trous = lambda t: sorted(re.findall(r"\{\d\}", t))
for l in LANGUES[1:]:
    for k in fr.keys() - textes[l].keys(): faux.append(f"{l}.json : {k} manque")
    for k in textes[l].keys() - fr.keys(): faux.append(f"{l}.json : {k} n'existe pas en français")
    for k in fr.keys() & textes[l].keys():
        a, b = trous(fr[k]), trous(textes[l][k])
        if k == "stats.seenDay": a, b = set(b) - {"{0}", "{1}", "{2}"}, set()  # l'ordre et la forme de la date changent
        if a != b: faux.append(f"{l}.json : {k} n'a pas les mêmes valeurs que le français")
        if fr[k].count("\n") != textes[l][k].count("\n"): faux.append(f"{l}.json : {k} n'a pas les mêmes lignes")
for l in LANGUES:
    for k, v in textes[l].items():
        if not v.strip() and k not in ("number.group",): faux.append(f"{l}.json : {k} est vide")
    if textes[l]["common.months"].count(",") != 11: faux.append(f"{l}.json : common.months doit avoir douze mois")
# Phrase identique au français : sans doute oubliée. Les mots communs aux deux langues sont listés.
COMMUNS = {"SublyCount", "OK", "Installation", "Interface", "Image", "Extension {0}", "Version {0}", "Version {0}.", "SublyCount · extension {0}", "C'est", "No"}
for l in LANGUES[1:]:
    for k, v in textes[l].items():
        if v == fr.get(k) and v not in COMMUNS and re.search(r"[A-Za-zÀ-ÿ]{3}", v): faux.append(f"{l}.json : {k} n'est pas traduit ({v})")

# Chaque clé demandée existe, chaque clé existe pour quelque chose.
sources = {p: lire(p) for p in [str(x.relative_to(R)).replace("\\", "/") for d, m in (("app/src", "*.h"), ("app/src", "main.cpp"), ("extension", "*.js"), ("extension", "*.html"), ("installer/src", "*.rs"), ("installer/ui", "*.slint")) for x in sorted((R / d).glob(m))]}
tout = "\n".join(sources.values())
demandees = set(re.findall(r'"((?:[a-z]+|setup)\.[A-Za-z0-9]+(?:\.[A-Za-z0-9]+)?)"', tout)) | set(re.findall(r"'((?:popup|stage)\.[A-Za-z]+)'", tout)) | set(re.findall(r"data-t=\"([a-z]+\.[A-Za-z]+)\"", tout)) | {f"notes.kind{i}" for i in range(5)}
demandees |= set(re.findall(r'"(window\.refused) "', tout)) | set(re.findall(r"'(stage\.error) '", tout)) | {"popup.name", "popup.description"}
familles = {k.split(".")[0] for k in fr}
for k in sorted(demandees):
    if k.split(".")[0] in familles and k not in fr and k != "notes.kind" and not re.search(r"\.(h|json|html|js|png|ico|exe|dll|log|txt|bin|svg|ttf|slint|json\.tmp)$", k): faux.append(f"clé demandée mais absente : {k}")
for k in fr:
    if k not in demandees: faux.append(f"clé jamais utilisée : {k}")

# Texte écrit en dur : une chaîne avec un accent, des guillemets français ou plusieurs mots français hors des fichiers de langue.
FRANCAIS = re.compile(r"\b(le|la|les|un|une|des|du|ton|tes|ta|est|pas|dans|avec|pour|sur|ce|cette|Compte|abonn|Installer|Fermer|Ouvrir|Ouvre|Choisis|Réglages|Mise|Aide)\b")
permis = [r"Réglages repris depuis", r"Nouveautés", r"nombre d\['’\]", r"abonn", r"mise à jour en direct|actualiza", r"voir le nombre en direct", r"r\[ée\]cent", r"ultim|últim", r"code \{code\}"]
for p, t in sources.items():
    if p.endswith("tests.rs"): continue
    t = re.sub(r"/\*.*?\*/", "", t, flags=re.S)
    for n, ligne in enumerate(t.split("\n"), 1):
        if re.match(r"\s*(//|\*|<!--)", ligne): continue
        for s in re.findall(r'"((?:[^"\\]|\\.)*)"', re.sub(r"(?<![:\"'])//(?!127|\*).*$", "", ligne)) + (re.findall(r"'((?:[^'\\]|\\.)*)'", ligne) if p.endswith(".js") and "//" not in ligne else []) + (re.findall(r">([^<>]*[A-Za-zÀ-ÿ]{3}[^<>]*)<", ligne) if p.endswith(".html") else []):
            if any(re.search(x, s) or re.search(x, ligne) for x in permis): continue
            if re.search(r"[àâçéèêëîïôùûüœÀÇÉÈ’«»]", s) or (" " in s.strip() and FRANCAIS.search(s) and not re.search(r"[<>{};=\\/]|DT_|--", s)): faux.append(f"{p}:{n} : texte écrit en dur : {s[:90]}")

# Textes de l'extension : ils viennent des mêmes fichiers.
popup = {l: {k: v for k, v in textes[l].items() if k.startswith("popup.") or k in ("number.group", "number.groupFrom")} for l in LANGUES}
sorties = {"extension/langues.json": json.dumps(popup, ensure_ascii=False, indent=1) + "\n"}
for l in LANGUES: sorties[f"extension/_locales/{l}/messages.json"] = json.dumps({"name": {"message": textes[l]["popup.name"]}, "description": {"message": textes[l]["popup.description"]}}, ensure_ascii=False, indent=1) + "\n"
for p, t in sorties.items():
    f = R / p
    if "--ecrire" in sys.argv: f.parent.mkdir(parents=True, exist_ok=True); f.write_text(t, encoding="utf-8", newline="\n")
    elif not f.exists() or f.read_text(encoding="utf-8") != t: faux.append(f"{p} n'est pas à jour : lance python3 langues/controle.py --ecrire")

for f in faux: print("FAUX", f)
print(f"{len(fr)} textes, {len(LANGUES)} langues, {len(faux)} problème(s)")
sys.exit(bool(faux))
