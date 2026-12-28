"""Parcourt chaque écran de SublyCount en français, anglais et espagnol sur un vrai Windows, avec des captures dans captures/langues.
Usage : langues.py DOSSIER_DU_LOGICIEL. Le programme doit être compilé avec CONTROLE_TEXTES : il note les textes trop longs pour leur place."""
from commun import *
from PIL import ImageGrab
S = pathlib.Path("captures/langues"); S.mkdir(parents=True, exist_ok=True); SESSION = DATA / "session-comptes.json"; COUPES = DATA / "textes-coupes.txt"; JOURNAL = DATA / "journal.txt"; rates = []
TEXTES = {l: json.loads((pathlib.Path(__file__).parent.parent / f"langues/{l}.json").read_text(encoding="utf-8")) for l in ("fr", "en", "es")}
NOMBRES = {"fr": ["12 345", "3 127"], "en": ["12,345", "3,127"], "es": ["12.345", "3127"]}
nombre[:] = [12345, 3127]
def verifier(ok, quoi): print("ok   " if ok else "FAUX ", quoi, flush=True); ok or rates.append(quoi)
def session(): return json.loads(SESSION.read_text(encoding="utf-8"))
def titre(h): b = ctypes.create_unicode_buffer(300); U.GetWindowTextW(h, b, 300); return b.value
def photo(nom, h=None):
    h = h or fenetre(); U.SetWindowPos(h, w.HWND(-1), 0, 0, 0, 0, 0x13); time.sleep(.35); r = w.RECT(); U.GetWindowRect(h, ctypes.byref(r)); ImageGrab.grab((r.left, r.top, r.right, r.bottom)).save(S / f"{nom}.png")
def clic(x, y, pause=.6, h=None):
    for m, k in ((0x200, 0), (0x201, 1), (0x202, 0)): U.PostMessageW(h or fenetre(), m, k, y << 16 | x)
    time.sleep(pause)
def dialogue(): return U.FindWindowW("SublyCountDialog", None)
def attendre(f, s=5):
    fin = time.monotonic() + s
    while time.monotonic() < fin:
        if v := f(): return v
        time.sleep(.05)
    return None
def fermer_dialogue(): h = dialogue(); U.PostMessageW(h, 0x10, 0, 0); attendre(lambda: not dialogue()); time.sleep(.3)
def ouvrir(x, y, nom, cle, *v):
    clic(x, y); h = attendre(dialogue); t = TEXTES[L0][cle]
    for i, a in enumerate(v): t = t.replace("{%d}" % i, a)
    verifier(bool(h) and titre(h) == t, f"{L0} : fenêtre {t}"); h and photo(f"{L0}_{nom}", h); h and fermer_dialogue()
def message(): return U.FindWindowW("#32770", None)
def ecrire(langue, vues="1.47.0", sans=False):
    j = {"AutoStart": True, "Shown": 0, "NotesSeen": vues, "Sources": [{"External": not sans, "BrowserExecutable": "" if sans else str(BRAVE), "ChromeProfile": "" if sans else "Default"}] * 2}
    if langue: j["Language"] = langue
    SESSION.write_text(json.dumps(j))
prepare(); COUPES.unlink(missing_ok=True); JOURNAL.unlink(missing_ok=True)

# Première ouverture : la langue de Windows, sans rien demander.
SESSION.unlink(); (DATA / "extension.json").unlink(); p, *_ = lancer(); time.sleep(2); K.GetUserDefaultUILanguage.restype = w.WORD; ici = {0x09: "en", 0x0C: "fr", 0x0A: "es"}.get(K.GetUserDefaultUILanguage() & 0x3FF, "fr"); print("Windows :", hex(K.GetUserDefaultUILanguage()), "->", ici)
photo("0_premiere_ouverture"); fermer(p); time.sleep(2); texte = JOURNAL.read_text(encoding="utf-8"); verifier(TEXTES[ici]["account.name"].replace("{0}", "1") in texte and TEXTES[ici]["log.started"].split("{0}")[0] in texte, f"langue de Windows prise toute seule ({ici})"); verifier("Language" not in session(), "aucune langue imposée dans les réglages")

for L0 in TEXTES:
    t = TEXTES[L0]; prepare(); ecrire(L0); x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(5)
    verifier(attendre(lambda: (state() or {}).get("text") == NOMBRES[L0], 8), f"{L0} : nombres exacts {NOMBRES[L0]}")
    photo(f"{L0}_01_notes"); clic(272, 477); photo(f"{L0}_02_historique"); U.PostMessageW(fenetre(), 0x100, 0x1B, 0); time.sleep(.6); photo(f"{L0}_03_compteur")
    ouvrir(243, 515, "04_liens_obs", "menu.obs"); ouvrir(363, 515, "05_liens_utiles", "menu.useful")
    clic(103, 515, 2); photo(f"{L0}_06_apercu"); clic(103, 515, 1); clic(750, 515); photo(f"{L0}_07_reglages")
    ouvrir(760, 343, "08_extension", "settings.extension"); ouvrir(760, 459, "09_langue", "settings.language")
    clic(485, 515); m = attendre(lambda: U.FindWindowW("#32768", None)); verifier(bool(m), f"{L0} : menu de dépannage"); m and photo(f"{L0}_10_depannage", m); U.PostMessageW(fenetre(), 0x1F, 0, 0); time.sleep(.4)
    U.PostMessageW(fenetre(), 0x8002, 0, 0x205); m = attendre(lambda: U.FindWindowW("#32768", None)); m and photo(f"{L0}_11_icone", m); U.PostMessageW(fenetre(), 0x1F, 0, 0); time.sleep(.4)
    clic(750, 515); clic(770, 42); m = attendre(message); b = [titre(U.GetDlgItem(m, i)) for i in (6, 7)] if m else []; verifier(b == [t["common.yes"], t["common.no"]] and titre(m) == t["account.disconnect"], f"{L0} : boutons {b}"); m and photo(f"{L0}_12_question", m); m and U.PostMessageW(m, 0x111, 7, 0); time.sleep(.6)
    x.etat = "hors"; time.sleep(18); photo(f"{L0}_13_sans_internet"); x.etat = "google"; time.sleep(4); photo(f"{L0}_14_session_expiree"); clic(750, 515); photo(f"{L0}_15_reglages_expiree")
    fermer(p); x.finir(); time.sleep(2); verifier(session().get("Language") == L0, f"{L0} : choix gardé après la fermeture")
    ecrire(L0, "9.0.0", True); (DATA / "extension.json").unlink(missing_ok=True); p, *_ = lancer(); time.sleep(1.5); photo(f"{L0}_16_sans_compte"); clic(430, 325, 1); h = attendre(dialogue); verifier(bool(h) and titre(h) == t["connect.title"].replace("{0}", "1"), f"{L0} : fenêtre de connexion"); h and photo(f"{L0}_17_connexion", h); h and fermer_dialogue()
    clic(103, 515, 1); photo(f"{L0}_18_apercu_vide"); clic(750, 515); photo(f"{L0}_19_reglages_vides"); fermer(p); time.sleep(2)

# Changement à la main pendant que tout tourne : immédiat, gardé, sans toucher aux nombres.
prepare(); ecrire("fr", "9.0.0"); x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(5); clic(750, 515); clic(760, 459); h = attendre(dialogue); bilan = (DATA / "bilan-jour.json").read_text()
for i, L0 in ((1, "en"), (2, "es"), (0, "fr"), (1, "en")):
    clic(102 + i * 158, 168, .1, h); a = time.monotonic(); ok = attendre(lambda: (state() or {}).get("text") == NOMBRES[L0], 2); verifier(ok and titre(h) == TEXTES[L0]["settings.language"], f"passage en {L0} en {int((time.monotonic() - a) * 1000)} ms, sans relancer")
photo("20_change", h); photo("21_change_reglages"); fermer_dialogue(); fermer(p); time.sleep(2); verifier((DATA / "bilan-jour.json").read_text() == bilan, "les nombres enregistrés ne changent pas avec la langue"); x.finir()
x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(4); verifier(session()["Language"] == "en" and state()["text"] == NOMBRES["en"], "langue gardée après une relance")
clic(750, 515); clic(760, 459); h = attendre(dialogue); clic(448, 59, 1, h); verifier(session()["Language"] == "auto" and state()["text"] == NOMBRES[ici], "retour à la langue de Windows"); fermer_dialogue(); fermer(p); x.finir()
c = COUPES.read_text(encoding="utf-8") if COUPES.exists() else ""; verifier(not c, "aucun texte coupé"); print(c)
print(f"{len(rates)} point(s) faux"); sys.exit(bool(rates))
