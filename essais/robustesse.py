"""Cherche les bugs de SublyCount sur un vrai Windows : heure du PC qui change, fichier abîmé, fermeture puis relance, requêtes tordues, clics au hasard.
Usage : robustesse.py DOSSIER_DU_LOGICIEL. Sort en erreur au premier point faux. Demande un compte administrateur (l'heure du PC est changée puis remise)."""
from commun import *
import random
SESSION = DATA / "session-comptes.json"; rates = []; WNDENUM = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM); hasard = random.Random(7)
def verifier(ok, quoi): print("ok   " if ok else "FAUX ", quoi, flush=True); ok or rates.append(quoi)
def attendre(f, s=10):
    t = time.perf_counter()
    while time.perf_counter() - t < s:
        if f(): return round((time.perf_counter() - t) * 1000)
        time.sleep(.005)
    return None
def texte(i=0): return ((state() or {}).get("text") or ["", ""])[i].replace(" ", "")
def clic(x, y, h=None): [U.PostMessageW(h or fenetre(), m, k, y << 16 | x) for m, k in ((0x200, 0), (0x201, 1), (0x202, 0))]
def pages():
    n, moi = [], w.DWORD(); U.GetWindowThreadProcessId(fenetre(), ctypes.byref(moi))
    def voir(h, _): q = w.DWORD(); U.GetWindowThreadProcessId(h, ctypes.byref(q)); q.value != moi.value and n.append(h); return True
    U.EnumChildWindows(fenetre(), WNDENUM(voir), 0); return len(n)
def demarrer(): x = Extension(); p, *_ = lancer(); x.start(); x.vu.wait(20); time.sleep(4); return x, p
def heure(h): subprocess.run(["powershell", "-NoProfile", "-Command", f"Set-Date (Get-Date).AddHours({h})"], check=True, capture_output=True)

def remettre():
    subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True); time.sleep(.5); prepare(); j = json.loads(SESSION.read_text()); j["NotesSeen"] = "99.0.0"; SESSION.write_text(json.dumps(j))
SEUL = len(sys.argv) > 2  # deuxième mot : graine, pour ne lancer que les gestes au hasard
if SEUL: hasard.seed(int(sys.argv[2])); remettre(); x, p = demarrer()
else:
    remettre(); p, *_ = lancer(); t = attendre(lambda: (s := state()) and s["live"] and s["text"][0], 6); verifier(t is not None, f"OBS a le dernier nombre connu dès le lancement ({t} ms après le serveur)")
    fermer(p); time.sleep(2); subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True)

    x, p = demarrer(); nombre[0] += 1; ms = attendre(lambda: texte() == str(nombre[0])); verifier(ms is not None, f"nouveau nombre en {ms} ms"); time.sleep(2)
    heure(-1); nombre[0] += 1; ms = attendre(lambda: texte() == str(nombre[0]), 15); heure(1); verifier(ms is not None, f"l'heure du PC recule d'une heure : le nombre suit ({ms} ms)"); time.sleep(3)
    heure(1); nombre[0] += 1; ms = attendre(lambda: texte() == str(nombre[0]), 15); heure(-1); verifier(ms is not None, f"l'heure du PC avance d'une heure : le nombre suit ({ms} ms)")

    subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True); time.sleep(1); clic(750, 515); time.sleep(.6); clic(760, 245); ms = attendre(lambda: pages() > 0, 15); verifier(ms is not None, f"page Studio rouverte et intégrée en {ms} ms"); clic(750, 515); time.sleep(6)

    U.PostMessageW(fenetre(), 0x10, 0, 0); time.sleep(.15); q, vis, serveur = lancer(); time.sleep(4); verifier(len(pids("SublyCount.exe")) == 1 and state() is not None, f"fermé puis relancé aussitôt : fenêtre en {round(vis or 0)} ms, serveur en {round(serveur or 0)} ms"); 
    # Dix fois de suite, à des moments différents de la fermeture : le port doit toujours revenir.
    rates_port = 0
    for k in range(10): U.PostMessageW(fenetre(), 0x10, 0, 0); time.sleep(.05 + .28 * k); q, vis, serveur = lancer(); rates_port += serveur is None; time.sleep(1.5)
    verifier(rates_port == 0, f"dix relances à différents moments de la fermeture : {rates_port} sans serveur"); x.finir(); fermer(q); time.sleep(2)

    tenu = socket.socket(); tenu.setsockopt(socket.SOL_SOCKET, -5, 1); tenu.bind(("127.0.0.1", 18765)); tenu.listen(1); threading.Timer(.7, tenu.close).start()  # -5 : SO_EXCLUSIVEADDRUSE
    p, *_ = lancer(); verifier((state() or {}).get("live") is True, "port encore pris au lancement : le serveur démarre dès qu'il se libère"); fermer(p); time.sleep(2)

    bon = SESSION.read_bytes(); SESSION.write_bytes(b"\0" * len(bon)); p, *_ = lancer(); time.sleep(1); verifier(bool((state() or {}).get("ready", [0])[0]), "réglages abîmés par une coupure : les comptes reviennent"); fermer(p); time.sleep(2)
    remettre()

    ps = [subprocess.Popen([str(EXE)]) for _ in range(6)]; time.sleep(4); restent = [q for q in ps if q.poll() is None]; verifier(len(restent) == 1 and state() is not None, f"six lancements en même temps : {len(restent)} reste"); p = restent[0]; x = Extension(); x.start(); x.vu.wait(20); time.sleep(3)

    # Serveur : requêtes tordues, connexions muettes, sources OBS en trop.
    cle = (DATA / "liaison-locale.txt").read_text().strip().encode(); tete = b"POST /native HTTP/1.1\r\nHost: 127.0.0.1:18765\r\nAuthorization: Bearer " + cle + b"\r\nX-SublyCount-Origin: chrome-extension://pnbfjiolghionpgbbeojblbpdejcbchn/\r\nContent-Length: "
    def envoyer(d):
        try:
            with socket.create_connection(("127.0.0.1", 18765), 3) as c: c.settimeout(4); c.sendall(d); return c.recv(200)
        except OSError: return b""
    corps = [b"[" * 4000, b'{"a":' * 700, b"\xff" * 4096, b'{"type":"count","channel":"UC","count":"-1"}', b'{"type":"count","count":999999999999999999999}', b"null", b'"\\ud800"']
    for c in corps: r = envoyer(tete + str(len(c)).encode() + b"\r\n\r\n" + c); r.startswith(b"HTTP/1.1 200") or rates.append("corps tordu : " + repr(r[:60]))
    for d in (b"\r\n\r\n", b"GET\r\n\r\n", b"GET / HTTP/1.1\r\n\r\n", b"X" * 13000 + b"\r\n\r\n", tete + b"-5\r\n\r\n", tete + b"99999\r\n\r\nabc", b"GET /events HTTP/1.1\r\nHost: pirate\r\n\r\n", b"\0" * 500): envoyer(d)
    for _ in range(400): envoyer(bytes(hasard.randrange(256) for _ in range(hasard.randrange(1, 300))) + b"\r\n\r\n")
    muets = [socket.create_connection(("127.0.0.1", 18765), 3) for _ in range(36)]; time.sleep(4.5); verifier(attendre(lambda: state() is not None, 5) is not None, "36 connexions muettes : le serveur répond toujours"); [c.close() for c in muets]
    flux = [socket.create_connection(("127.0.0.1", 18765), 3) for _ in range(30)]; [c.sendall(b"GET /events HTTP/1.1\r\nHost: 127.0.0.1:18765\r\n\r\n") for c in flux]; time.sleep(1); nombre[0] += 1; verifier(attendre(lambda: texte() == str(nombre[0])) is not None, "30 sources OBS : le nombre passe"); [c.close() for c in flux]
    verifier(p.poll() is None, "le logiciel tient après les requêtes tordues")

    # Fenêtres de Windows : enregistrer l'image, ouvrir un site, ouvrir l'aide. Elles demandent beaucoup de place dans la pile.
    dialogue = lambda: U.FindWindowW("SublyCountDialog", None)
    for _ in range(3):
        clic(243, 515); attendre(dialogue, 3); time.sleep(.3); clic(430, 400, dialogue()); vu = attendre(lambda: U.FindWindowW("#32770", None), 8); time.sleep(2.5); h = U.FindWindowW("#32770", None); h and U.PostMessageW(h, 0x10, 0, 0); time.sleep(1); (h := dialogue()) and U.PostMessageW(h, 0x10, 0, 0); time.sleep(.5)
        if p.poll() is not None: break
        clic(363, 515); attendre(dialogue, 3); time.sleep(.3); clic(520, 119, dialogue()); time.sleep(3); (h := dialogue()) and U.PostMessageW(h, 0x10, 0, 0); time.sleep(.5)
        if p.poll() is not None: break
    verifier(vu is not None and p.poll() is None, "image, site : trois ouvertures sans plantage")
    if p.poll() is not None: p, *_ = lancer(); time.sleep(5)

# Chaque fenêtre ouverte et fermée trente fois : images Windows, poignées et mémoire doivent rester stables.
dialogue = lambda: U.FindWindowW("SublyCountDialog", None)
def systeme(): return U.FindWindowW("#32770", None)
ouvertes = [0]
def vue(f): ms = attendre(f, 4); ouvertes[0] += ms is not None
def fermer_dialogue(): (h := dialogue()) and U.PostMessageW(h, 0x10, 0, 0); attendre(lambda: not dialogue(), 3)
def liens(): clic(243, 515); vue(dialogue); fermer_dialogue()
def utiles(): clic(363, 515); vue(dialogue); fermer_dialogue()
def question(): clic(770, 42); vue(systeme); h = systeme(); h and U.PostMessageW(h, 0x111, 7, 0); attendre(lambda: not systeme(), 3)
def reglages(): clic(750, 515); time.sleep(.05); clic(750, 515); time.sleep(.05)
def extension(): clic(750, 515); time.sleep(.1); clic(760, 377); vue(dialogue); fermer_dialogue(); clic(750, 515); time.sleep(.05)
def notes(): clic(750, 515); time.sleep(.1); clic(560, 440); time.sleep(.3); U.PostMessageW(fenetre(), 0x100, 0x1B, 0); time.sleep(.25); clic(750, 515); time.sleep(.05)
def tailles(): U.SetWindowPos(fenetre(), None, 0, 0, hasard.randrange(860, 1500), hasard.randrange(560, 1000), 0x16); time.sleep(.05)
def image(): clic(243, 515); attendre(dialogue, 3); time.sleep(.2); clic(430, 400, dialogue()); vue(systeme); time.sleep(.8); h = systeme(); h and U.PostMessageW(h, 0x10, 0, 0); attendre(lambda: not systeme(), 5); fermer_dialogue()
def chiffres(): nombre[0] += 1; time.sleep(1)
if len(sys.argv) < 4:
    for f, n in ((liens, 30), (utiles, 30), (question, 30), (reglages, 60), (extension, 30), (notes, 30), (tailles, 60), (chiffres, 15), (image, 12)):
        ouvertes[0] = 0; f(); f(); time.sleep(.5); a = etat(p.pid); [f() for _ in range(n)]; U.SetWindowPos(fenetre(), None, 0, 0, 876, 599, 0x16); time.sleep(.5); b = etat(p.pid)
        if not b: verifier(False, f"{f.__name__} : plantage"); break
        if f in (liens, utiles, question, extension, image) and ouvertes[0] != n + 2:
            verifier(False, f"{f.__name__} : ouverte {ouvertes[0]} fois sur {n + 2}"); from PIL import ImageGrab; pathlib.Path("captures").mkdir(exist_ok=True); ImageGrab.grab().save(f"captures/robustesse_{f.__name__}.png")
        verifier(f is image or (b["gdi"] - a["gdi"] < 12 and b["poignees"] - a["poignees"] < 25), f"{f.__name__} x{n} : images {a['gdi']} -> {b['gdi']}, poignées {a['poignees']} -> {b['poignees']}, mémoire {a['prive']:.1f} -> {b['prive']:.1f} Mo")
    # Quitter pendant qu'une fenêtre est ouverte.
    for nom, ouvre in (("les liens", lambda: clic(243, 515)), ("une question", lambda: clic(770, 42)), ("l'enregistrement de l'image", lambda: (clic(243, 515), attendre(dialogue, 3), time.sleep(.3), clic(430, 400, dialogue()), attendre(systeme, 8), time.sleep(1)))):
        ouvre(); time.sleep(.5); U.PostMessageW(fenetre(), 0x10, 0, 0); ms = attendre(lambda: p.poll() is not None, 12); verifier(p.poll() == 0, f"quitter pendant {nom} : {ms} ms, code {p.poll()}"); p.poll() is None and p.kill(); time.sleep(1.5); p, *_ = lancer(); time.sleep(4)

# Singe : clics, touches et tailles au hasard dans chaque fenêtre. Les questions sont refusées, les menus refermés.
moi = p.pid; derniers = []; avant = etat(moi); fin = time.monotonic() + 150; actions = 0
def fermer_autres():
    if h := U.FindWindowW("#32770", None): U.PostMessageW(h, 0x111, 7, 0); U.PostMessageW(h, 0x10, 0, 0); time.sleep(.3)  # Non, puis Fermer
    U.FindWindowW("#32768", None) and U.PostMessageW(fenetre(), 0x1F, 0, 0)
while time.monotonic() < fin and p.poll() is None:
    for _ in range(40):
        h = U.FindWindowW("SublyCountDialog", None) or fenetre()
        if not h or not U.IsWindowEnabled(h): break  # une fenêtre de Windows est devant : un clic ne passe pas
        r = w.RECT(); U.GetClientRect(h, ctypes.byref(r)); k = hasard.random(); actions += 1; fait = None
        if k < .7: fait = (hasard.randrange(max(1, r.right)), hasard.randrange(max(1, r.bottom))); clic(*fait, h)
        elif k < .9: fait = hasard.choice([9, 13, 27, 32, 33, 34, 35, 36, 38, 40]); U.PostMessageW(h, 0x100, fait, 0)
        elif k < .95: U.PostMessageW(h, 0x20A, hasard.choice([120, -120 & 0xFFFF]) << 16, 0)
        elif h == fenetre(): U.SetWindowPos(h, None, 0, 0, hasard.randrange(300, 1500), hasard.randrange(300, 1000), 0x16)
        derniers.append((h == fenetre(), round(k, 2), fait)); time.sleep(.015)
    time.sleep(.05); fermer_autres(); nombre[0] += hasard.choice([-1, 0, 1, 2]); U.IsHungAppWindow(fenetre()) and rates.append("fenêtre figée")
    if hasard.random() < .1: U.ShowWindow(fenetre(), hasard.choice([6, 9, 3, 9]))
for _ in range(10): fermer_autres(); (h := U.FindWindowW("SublyCountDialog", None)) and U.PostMessageW(h, 0x10, 0, 0); time.sleep(.3)
if p.poll() is not None:
    print("code de sortie", hex(p.returncode & 0xFFFFFFFF)); print("derniers gestes", derniers[-40:]); print((DATA / "journal.txt").read_text(encoding="utf-8")[-1500:]); print(subprocess.run(["powershell", "-NoProfile", "-Command", "Get-WinEvent -FilterHashtable @{LogName='Application'; StartTime=(Get-Date).AddMinutes(-4)} -MaxEvents 6 | Format-List TimeCreated, ProviderName, Message"], capture_output=True, text=True).stdout[:4000])
apres = p.poll() is None and etat(moi); verifier(bool(apres), f"{actions} gestes au hasard : toujours ouvert"); print("avant", avant, "après", apres)
verifier(bool(apres) and apres["gdi"] - avant["gdi"] < 250 and apres["poignees"] - avant["poignees"] < 1400 and apres["prive"] - avant["prive"] < 20, "mémoire, images et poignées sous contrôle, avec ce que Windows charge pour ses propres fenêtres")
U.PostMessageW(fenetre(), 0x10, 0, 0); ms = attendre(lambda: p.poll() is not None, 15); x.finir(); verifier(ms is not None, f"fermé en {ms} ms, plus aucun processus")
print(f"{len(rates)} point(s) faux", *rates, sep="\n"); sys.exit(bool(rates))
