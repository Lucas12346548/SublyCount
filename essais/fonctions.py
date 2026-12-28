"""Essaie les fonctions de SublyCount sur un vrai Windows : notes de version, historique, aperçu, réglages, pause OBS, relance.
Usage : fonctions.py DOSSIER_DU_LOGICIEL. Les captures vont dans le dossier captures. Sort en erreur au premier point faux."""
from commun import *
from PIL import Image, ImageGrab
S = pathlib.Path("captures"); S.mkdir(exist_ok=True); SESSION = DATA / "session-comptes.json"; JOURNAL = DATA / "journal.txt"; rates = []
def photo(nom):
    U.SetWindowPos(fenetre(), w.HWND(-1), 0, 0, 0, 0, 0x13); time.sleep(.3)  # au-dessus de tout le temps de la capture
    r = w.RECT(); U.GetClientRect(fenetre(), ctypes.byref(r)); p = w.POINT(0, 0); U.ClientToScreen(fenetre(), ctypes.byref(p)); im = ImageGrab.grab((p.x, p.y, p.x + r.right, p.y + r.bottom)); im.save(S / f"{nom}.png"); return im
def clic(x, y, pause=.7):
    for m, k in ((0x200, 0), (0x201, 1), (0x202, 0)): U.PostMessageW(fenetre(), m, k, y << 16 | x)
    time.sleep(pause)
def touche(k, pause=.6): U.PostMessageW(fenetre(), 0x100, k, 0); time.sleep(pause)
def molette(n): [(U.PostMessageW(fenetre(), 0x20A, (-120 & 0xFFFF) << 16, 0), time.sleep(.05)) for _ in range(n)]; time.sleep(.8)
def verifier(ok, quoi): print("ok   " if ok else "FAUX ", quoi, flush=True); ok or rates.append(quoi)
def session(): return json.loads(SESSION.read_text(encoding="utf-8"))
NOTES = json.loads((pathlib.Path(__file__).parent.parent / "langues/fr.json").read_text(encoding="utf-8"))["log.notes"].split(" {0}")[0]
def affiches(): return JOURNAL.read_text(encoding="utf-8").count(NOTES) if JOURNAL.exists() else 0
def bleu(im): c = im.getpixel((im.width // 2, im.height // 2 + 30)); return c[2] > 150 and c[0] < 80
prepare(); j = session(); j["Language"] = "fr"; SESSION.write_text(json.dumps(j)); JOURNAL.unlink(missing_ok=True)
hier = json.loads((DATA / "bilan-jour.json").read_text()); [d.update(Day="2020-01-01", Start=d["Last"] - 7, Gained=9) for d in hier]; (DATA / "bilan-jour.json").write_text(json.dumps(hier))
(DATA / "maj").mkdir(exist_ok=True); (DATA / "maj/SublyCountSetup.exe").write_bytes(b"reste")
x = Extension(); p, *_ = lancer(); photo("01_demarrage"); x.start(); x.vu.wait(20); time.sleep(6)
photo("02_quoi_de_neuf"); verifier(affiches() == 1, "les notes s'affichent après une mise à jour"); verifier(bool(session().get("NotesSeen")), "version retenue"); verifier(not (DATA / "maj/SublyCountSetup.exe").exists(), "ancien installateur effacé")
molette(4); photo("03_defilement"); clic(272, 477); photo("04_historique"); touche(0x1B); photo("05_ferme")
clic(103, 515, 2); im = photo("06_apercu"); verifier(bleu(im), "la page Studio s'affiche dans l'aperçu"); clic(103, 515, 1); verifier(not bleu(photo("07_apercu_ferme")), "l'aperçu se ferme")
clic(750, 515); photo("08_reglages"); clic(560, 401); photo("09_historique_reglages"); touche(0x0D); clic(788, 168, 2.5); photo("10_pause"); verifier(session()["ObsPaused"] is True and not state()["live"], "OBS en pause, réglage écrit")
fermer(p); time.sleep(3); (T / "lancements.txt").unlink(missing_ok=True)
x.finir(); x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(6); photo("11_relance"); verifier(affiches() == 1, "les notes ne reviennent pas"); verifier(not state()["live"], "la pause est gardée après une relance")
clic(750, 515); clic(788, 168, 2.5); verifier(state()["live"] and not session()["ObsPaused"], "OBS repris"); fermer(p); time.sleep(2)
j = session(); j["NotesSeen"] = "1.45.0"; SESSION.write_text(json.dumps(j)); x.finir(); x = Extension(); p, *_ = lancer(); x.start(); time.sleep(8); photo("12_plusieurs_versions"); verifier(affiches() == 2, "versions sautées présentées"); fermer(p); time.sleep(2)
SESSION.unlink(); avant = affiches(); x.finir(); p, *_ = lancer(); time.sleep(3); photo("13_premiere_installation"); verifier(affiches() == avant, "rien à la première installation"); verifier(bool(session().get("NotesSeen")), "version retenue dès la première installation"); fermer(p); time.sleep(3)
verifier(not pids("SublyCount.exe") and not pids("brave.exe"), "tout est fermé"); print(f"{len(rates)} point(s) faux"); sys.exit(bool(rates))
