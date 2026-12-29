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
def capture(D, nom): r = w.RECT(); U.GetClientRect(D, ctypes.byref(r)); q = w.POINT(0, 0); U.ClientToScreen(D, ctypes.byref(q)); ImageGrab.grab((q.x, q.y, q.x + r.right, q.y + r.bottom)).save(S / f"{nom}.png"); U.PostMessageW(D, 0x10, 0, 0); time.sleep(.7)
def session(): return json.loads(SESSION.read_text(encoding="utf-8"))
def affiches(): return JOURNAL.read_text(encoding="utf-8").count("Notes de la version") if JOURNAL.exists() else 0
def bleu(im): c = im.getpixel((im.width // 2, im.height // 2 + 30)); return c[2] > 150 and c[0] < 80
prepare(); JOURNAL.unlink(missing_ok=True)
hier = json.loads((DATA / "bilan-jour.json").read_text()); [d.update(Day="2020-01-01", Start=d["Last"] - 7, Gained=9) for d in hier]; (DATA / "bilan-jour.json").write_text(json.dumps(hier))
(DATA / "maj").mkdir(exist_ok=True); (DATA / "maj/SublyCountSetup.exe").write_bytes(b"reste")
x = Extension(); p, *_ = lancer(); photo("01_demarrage"); x.start(); x.vu.wait(20); time.sleep(6)
photo("02_quoi_de_neuf"); verifier(affiches() == 1, "les notes s'affichent après une mise à jour"); verifier(bool(session().get("NotesSeen")), "version retenue"); verifier(not (DATA / "maj/SublyCountSetup.exe").exists(), "ancien installateur effacé")
molette(4); photo("03_defilement"); clic(272, 477); photo("04_historique"); touche(0x1B); photo("05_ferme")
clic(103, 515, 2); im = photo("06_apercu"); verifier(bleu(im), "la page Studio s'affiche dans l'aperçu"); clic(103, 515, 1); verifier(not bleu(photo("07_apercu_ferme")), "l'aperçu se ferme")
# Dernier abonné : nom et date, puis hausse sans nom, puis nom repéré.
def compte1(): return session()["Sources"][0]
x.dernier = {"last": "Zoé 😀", "lastAt": 0, "lastDay": int(time.time() * 1000) - 5 * 86400000, "lastNote": "liste"}; time.sleep(8); photo("07d_dernier_date"); verifier(compte1().get("LastSubscriber") == "Zoé 😀" and compte1().get("LastSubscriberDay"), "dernier abonné : nom et date écrits"); verifier("liste complète" in JOURNAL.read_text(encoding="utf-8"), "dernier abonné : source notée dans le journal")
avant = x.jour[0]; nombre[0] += 1; time.sleep(8); verifier(avant is not None and x.jour[0] == avant + 1, f"l'extension reçoit l'évolution du jour : {avant} puis {x.jour[0]}"); photo("07e_dernier_sans_nom"); verifier(compte1().get("LastGain") == 1, "hausse sans nom : retenue")
x.dernier = {**x.dernier, "last": "Tom", "lastAt": int(time.time() * 1000)}; time.sleep(8); photo("07f_dernier_repere"); verifier(compte1().get("LastSubscriber") == "Tom", "nouveau nom affiché"); x.dernier = {}
# Fenêtre « Liens OBS » : chaque bouton copie son lien.
clic(243, 515); D = U.FindWindowW("SublyCountDialog", None); verifier(bool(D), "la fenêtre Liens OBS s'ouvre")
for i in range(2):
    subprocess.run(["powershell", "-NoProfile", "-c", "Set-Clipboard vide"]); [U.PostMessageW(D, m, k, (154 + i * 110) << 16 | 500) for m, k in ((0x200, 0), (0x201, 1), (0x202, 0))]; time.sleep(.8)
    if not i: r = w.RECT(); U.GetWindowRect(D, ctypes.byref(r)); ImageGrab.grab((r.left, r.top, r.right, r.bottom)).save(S / "07b_liens_obs.png")
    lu = subprocess.run(["powershell", "-NoProfile", "-c", "Get-Clipboard"], capture_output=True, text=True).stdout.strip(); verifier(lu == f"http://127.0.0.1:18765/{i + 1}", f"le bouton du compte {i + 1} copie {lu}")
time.sleep(3.5); capture(D, "07c_liens_obs")
# Fenêtre de l'extension : le chemin copié mène au bon dossier.
clic(750, 515); clic(760, 377); D = U.FindWindowW("SublyCountDialog", None); verifier(bool(D), "la fenêtre de l'extension s'ouvre")
subprocess.run(["powershell", "-NoProfile", "-c", "Set-Clipboard vide"]); [U.PostMessageW(D, m, k, 378 << 16 | 390) for m, k in ((0x200, 0), (0x201, 1), (0x202, 0))]; time.sleep(.8)
lu = subprocess.run(["powershell", "-NoProfile", "-c", "Get-Clipboard"], capture_output=True, text=True).stdout.strip(); verifier(lu.endswith("Extension") and (pathlib.Path(lu) / "manifest.json").exists(), "le chemin copié contient l'extension")
capture(D, "07g_extension"); clic(750, 515)
clic(750, 515); photo("08_reglages"); clic(560, 440); photo("09_historique_reglages"); touche(0x0D); clic(788, 172, 2.5); photo("10_pause"); verifier(session()["ObsPaused"] is True and not state()["live"], "OBS en pause, réglage écrit")
fermer(p); time.sleep(3); (T / "lancements.txt").unlink(missing_ok=True)
x.finir(); x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(6); photo("11_relance"); verifier(affiches() == 1, "les notes ne reviennent pas"); verifier(not state()["live"], "la pause est gardée après une relance")
clic(750, 515); clic(788, 172, 2.5); verifier(state()["live"] and not session()["ObsPaused"], "OBS repris"); fermer(p); time.sleep(2)
j = session(); j["NotesSeen"] = "1.45.0"; SESSION.write_text(json.dumps(j)); x.finir(); x = Extension(); p, *_ = lancer(); x.start(); time.sleep(8); photo("12_plusieurs_versions"); verifier(affiches() == 2, "versions sautées présentées"); fermer(p); time.sleep(2)
SESSION.unlink(); SESSION.with_name(SESSION.name + ".bak").unlink(missing_ok=True); x.finir(); p, *_ = lancer(); time.sleep(3); photo("13_premiere_installation"); verifier(affiches() == 2, "rien à la première installation"); verifier(bool(session().get("NotesSeen")), "version retenue dès la première installation"); clic(750, 515); clic(760, 377); D = U.FindWindowW("SublyCountDialog", None); verifier(bool(D), "la fenêtre de l'extension s'ouvre à la première installation"); D and capture(D, "14_extension_etapes"); clic(750, 515)
# Fenêtre de connexion : navigateurs en cartes, bouton Coller, compte vraiment lié.
def attendre_pages(): return any(pids("brave.exe") or time.sleep(.5) for _ in range(16))
def ouvrir(): clic(430, 309, .5); return U.FindWindowW("SublyCountDialog", None)
def appui(D, x, y): [U.PostMessageW(D, m, k, y << 16 | x) for m, k in ((0x200, 0), (0x201, 1), (0x202, 0))]; time.sleep(.5)
def ferme(D): U.PostMessageW(D, 0x10, 0, 0); time.sleep(.3)
D = ouvrir(); verifier(bool(D), "la fenêtre de connexion s'ouvre"); ferme(D); avant = etat(p.pid)["gdi"]
for _ in range(15): ferme(ouvrir())
apres = etat(p.pid)["gdi"]; verifier(apres - avant < 6, f"fenêtre de connexion ouverte 15 fois : images {avant} -> {apres}")
D = ouvrir(); r = w.RECT(); U.GetClientRect(D, ctypes.byref(r)); bas = r.bottom - 226; subprocess.run(["powershell", "-NoProfile", "-c", f"Set-Clipboard https://studio.youtube.com/channel/{CH[0]}/analytics"])
appui(D, 400, 160); photo_c = lambda n: (U.ClientToScreen(D, ctypes.byref(q := w.POINT(0, 0))), ImageGrab.grab((q.x, q.y, q.x + r.right, q.y + r.bottom)).save(S / f"{n}.png")); photo_c("15_connexion_choix"); appui(D, 150, 160); C = D; appui(C, 487, bas + 122)
D = U.FindWindowW("SublyCountDialog", "Comment faire"); verifier(bool(D), "Comment faire s'ouvre"); r = w.RECT(); U.GetClientRect(D, ctypes.byref(r)); photo_c("17_comment_faire"); appui(D, 638, 378); verifier(not U.FindWindowW("SublyCountDialog", "Comment faire") and U.IsWindowEnabled(C), "Comment faire se ferme et rend la main"); D = C; U.GetClientRect(D, ctypes.byref(r))
long = U.SendMessageW(U.FindWindowExW(D, None, "EDIT", None), 0x0E, 0, 0); verifier(long == len(f"https://studio.youtube.com/channel/{CH[0]}/analytics"), "Coller le lien remplit le champ")
photo_c("16_connexion"); appui(D, 480, bas + 189); time.sleep(2)
verifier(not U.FindWindowW("SublyCountDialog", None) and compte1().get("External") is True and "brave" in compte1().get("BrowserExecutable", "").lower(), "compte connecté avec le navigateur choisi"); verifier(CH[0] in (DATA / "extension.json").read_text(encoding="utf-8"), "lien collé, chaîne reconnue")
verifier(attendre_pages(), "la page du navigateur choisi s'ouvre"); subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True)  # faux navigateur ouvert exprès, sans extension pour le gérer
fermer(p); time.sleep(3)
verifier(not pids("SublyCount.exe") and not pids("brave.exe"), "tout est fermé"); print(f"{len(rates)} point(s) faux"); sys.exit(bool(rates))
