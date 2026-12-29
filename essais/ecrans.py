"""Essaie SublyCount à toutes les tailles, sur un vrai Windows : petit écran, 4K, fenêtre minuscule, échelle changée en direct, centaines de redimensionnements.
Usage : ecrans.py DOSSIER_DU_LOGICIEL. Les captures vont dans captures/ecrans. Sort en erreur au premier point faux."""
import random
from commun import *
from PIL import Image, ImageChops, ImageGrab
U.SetProcessDpiAwarenessContext.argtypes = [ctypes.c_void_p]; U.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)); U.GetDpiForWindow.argtypes = [w.HWND]
S = pathlib.Path("captures/ecrans"); S.mkdir(parents=True, exist_ok=True); rates = []; FOND = (15, 15, 15)
def verifier(ok, quoi): print("ok   " if ok else "FAUX ", quoi, flush=True); ok or rates.append(quoi)
def client(h): r = w.RECT(); U.GetClientRect(h, ctypes.byref(r)); return r.right, r.bottom
def image(h, nom=None):
    U.SetWindowPos(h, w.HWND(-1), 0, 0, 0, 0, 0x13); time.sleep(.5); W, H = client(h); p = w.POINT(0, 0); U.ClientToScreen(h, ctypes.byref(p)); im = ImageGrab.grab((p.x, p.y, p.x + W, p.y + H)); nom and im.save(S / f"{nom}.png"); return im
def echelle():  # même calcul que le logiciel
    W, H = client(fenetre()); z = min(max(U.GetDpiForWindow(fenetre()) / 96, min(W / 1180, H / 720), min(W / 620, H / 1000)), min(W / 380, H / 400)); return max(.4, int(z * 20 + .01) / 20)
def clic(x, y, h=None): [U.PostMessageW(h or fenetre(), m, k, int(y) << 16 | int(x)) for m, k in ((0x200, 0), (0x201, 1), (0x202, 0))]; time.sleep(.5)
def bas():  # bouton Réglages, toujours en bas à droite
    W, H = client(fenetre()); z = echelle(); marge = 16 if W / z < 620 else 28; clic(W - (marge + 60) * z, H - (marge + 17) * z)
def bords(im, nom):  # rien ne déborde : le tour de la fenêtre reste vide
    W, H = im.size; vide = lambda zone: all(max(abs(a - b) for a, b in zip(c, FOND)) < 12 for _, c in im.convert("RGB").crop(zone).getcolors(1 << 24)); verifier(vide((0, 0, 6, H)) and vide((W - 3, 0, W, H)) and vide((0, H - 6, W, H)) and vide((0, 0, W, 6)), f"{nom} : rien ne déborde")
def ecran(nom):
    a = image(fenetre(), nom); bords(a, nom); blanc = sum(n for n, c in a.convert("L").crop((0, int(a.height * .15), a.width, int(a.height * .75))).point(lambda v: 255 if v > 200 else 0).getcolors() if c); verifier(blanc > 300, f"{nom} : le nombre est là")
    bas(); b = image(fenetre(), nom + "_reglages"); bords(b, nom + " réglages"); verifier(ImageChops.difference(a.convert("L"), b.convert("L")).getbbox() is not None and b.convert("RGB").tobytes().count(bytes((230, 0, 46))) > 200, f"{nom} : les réglages s'ouvrent"); return a
class DevMode(ctypes.Structure): _fields_ = [("nom", w.WCHAR * 32), ("v", w.WORD), ("dv", w.WORD), ("taille", w.WORD), ("extra", w.WORD), ("champs", w.DWORD), ("x", ctypes.c_long), ("y", ctypes.c_long), ("sens", w.DWORD), ("fixe", w.DWORD), ("c", ctypes.c_short * 5), ("forme", w.WCHAR * 32), ("log", w.WORD), ("bits", w.DWORD), ("larg", w.DWORD), ("haut", w.DWORD), ("reste", w.DWORD * 10)]
def modes():
    vus = set(); d = DevMode(); d.taille = ctypes.sizeof(d); i = 0
    while U.EnumDisplaySettingsW(None, i, ctypes.byref(d)): vus.add((d.larg, d.haut)); i += 1
    return vus
def resolution(W, H): d = DevMode(); d.taille = ctypes.sizeof(d); d.champs = 0x180000; d.larg, d.haut = W, H; ok = U.ChangeDisplaySettingsW(ctypes.byref(d), 0) == 0; time.sleep(1.5); return ok
def echelle_windows(pour_cent):  # comme le curseur des paramètres d'affichage
    n, m = w.UINT(), w.UINT(); U.GetDisplayConfigBufferSizes(2, ctypes.byref(n), ctypes.byref(m)); chemins, infos = (ctypes.c_byte * (72 * n.value))(), (ctypes.c_byte * (64 * m.value))()
    if U.QueryDisplayConfig(2, ctypes.byref(n), chemins, ctypes.byref(m), infos, None): return False
    qui = bytes(chemins)[:12]; lire = ctypes.create_string_buffer(struct.pack("<iI", -3, 32) + qui + bytes(12), 32)
    if U.DisplayConfigGetDeviceInfo(lire): return False
    mini = struct.unpack("<i", lire.raw[20:24])[0]; pas = [100, 125, 150, 175, 200, 225, 250, 300, 350]; ecrire = ctypes.create_string_buffer(struct.pack("<iI", -4, 24) + qui + struct.pack("<i", pas.index(pour_cent) + mini), 24); ok = U.DisplayConfigSetDeviceInfo(ecrire) == 0; time.sleep(2); return ok
dialogue = lambda: U.FindWindowW("SublyCountDialog", None)
def entiere(nom):  # fenêtre secondaire entière dans l'écran
    D = dialogue(); verifier(bool(D), f"{nom} s'ouvre")
    if not D: return
    r, a = w.RECT(), w.RECT(); U.GetWindowRect(D, ctypes.byref(r)); U.SystemParametersInfoW(0x30, 0, ctypes.byref(a), 0); image(D, nom.replace(" ", "_")); verifier(r.left >= a.left and r.top >= a.top and r.right <= a.right and r.bottom <= a.bottom, f"{nom} tient dans l'écran : {r.right - r.left} x {r.bottom - r.top} dans {a.right} x {a.bottom}"); U.PostMessageW(D, 0x10, 0, 0); time.sleep(.6)
def attends(): U.SendMessageW(fenetre(), 0, 0, 0)

prepare(); s = json.loads((DATA / "session-comptes.json").read_text()); s["NotesSeen"] = "99.0.0"; (DATA / "session-comptes.json").write_text(json.dumps(s)); x = Extension(); x.start(); p, *_ = lancer(); h = fenetre(); time.sleep(6); origine = (U.GetSystemMetrics(0), U.GetSystemMetrics(1)); dispo = modes(); print("écran", origine, "modes", sorted(dispo))
try:
    vus = 0
    for W, H in ((800, 600), (1024, 768), (1280, 720), (1366, 768), (1600, 900), (1920, 1080), (1920, 1200), (2560, 1440), (2560, 1600), (3840, 2160)):
        if (W, H) not in dispo or not resolution(W, H): print("absent ici :", W, H); continue
        vus += 1; U.ShowWindow(h, 9); time.sleep(.3); U.ShowWindow(h, 3); time.sleep(.8); a = ecran(f"plein_{W}x{H}"); bas()
        z = echelle(); W2, H2 = client(h); marge = 16 if W2 / z < 620 else 28
        if W2 / z >= 660: clic((marge + 215) * z, H2 - (marge + 17) * z); entiere(f"liens {W}x{H}")
        if W >= 1366: c = total(); t = time.monotonic(); nombre[0] += 1; time.sleep(3.5); d = total(); print(f"{W}x{H} : nombre animé, CPU {(d['cpu'] - c['cpu']) / (time.monotonic() - t) * 100:.1f} %, mémoire {d['prive']:.1f} Mo")
    verifier(vus >= 3, f"{vus} résolutions essayées"); resolution(1920, 1080) if (1920, 1080) in dispo else resolution(*origine)
    U.ShowWindow(h, 9); time.sleep(.5)
    for W, H in ((50, 50), (420, 700), (620, 480), (700, 1000), (1000, 440), (1500, 460)):
        U.SetWindowPos(h, None, 0, 0, W, H, 0x14); time.sleep(.6); ecran(f"fenetre_{W}x{H}"); bas()
    U.SetWindowPos(h, None, 0, 0, 50, 50, 0x14); time.sleep(.4); verifier(client(h) == (380, 400), f"plus petite taille : {client(h)}")
    bas(); [(U.PostMessageW(h, 0x20A, (-120 & 0xFFFF) << 16, 0), time.sleep(.05)) for _ in range(12)]; time.sleep(.5); image(h, "petite_defilee"); clic(280, 226); im = image(h, "petite_historique"); verifier(im.getpixel((100, 380))[0] < 40 and sum(im.getpixel((190, 30))) < 120, "historique ouvert dans la petite fenêtre"); U.PostMessageW(h, 0x100, 0x1B, 0); time.sleep(.6); bas()
    for v in (150, 175, 125, 100):  # 175 : le maximum de Windows sur un écran de 1080 points
        if not echelle_windows(v): print("échelle non réglable ici :", v); break
        dpi = U.GetDpiForWindow(h); verifier(dpi == 96 * v // 100, f"échelle {v} % reçue en direct : {dpi}"); U.ShowWindow(h, 9); U.SetWindowPos(h, None, 0, 0, 860 * v // 100 + 40, min(600 * v // 100, U.GetSystemMetrics(1) - 60), 0x14); time.sleep(.5); ecran(f"echelle_{v}"); bas()
    # Redimensionnements au hasard : rapides, sans plantage et sans fuite.
    moi = p.pid; U.SetWindowPos(h, None, 0, 0, 900, 620, 0x14); time.sleep(1); avant = etat(moi); durees = []; hasard = random.Random(7)
    for k in range(600):
        t = time.perf_counter(); U.SetWindowPos(h, None, 0, 0, hasard.randrange(200, 1900), hasard.randrange(200, 1060), 0x14); U.UpdateWindow(h); attends(); durees.append((time.perf_counter() - t) * 1000)
        if k % 40 == 0: bas()
        if k % 90 == 0: nombre[0] += 1
    U.SetWindowPos(h, None, 0, 0, 900, 620, 0x14); time.sleep(2); apres = p.poll() is None and etat(moi); verifier(bool(apres), "600 redimensionnements : toujours ouvert")
    if apres: durees.sort(); print(f"redimensionnement : {statistics.median(durees):.1f} ms, pire sur cent {durees[-6]:.1f} ms"); verifier(statistics.median(durees) < 16, "redimensionnement fluide, moins de 16 ms"); verifier(apres["gdi"] - avant["gdi"] < 30 and apres["prive"] - avant["prive"] < 4, f"aucune fuite : images {avant['gdi']} -> {apres['gdi']}, mémoire {avant['prive']:.1f} -> {apres['prive']:.1f} Mo")
finally: resolution(*origine)
fermer(p); x.finir(); subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True); print(f"{len(rates)} point(s) faux", *rates, sep="\n"); sys.exit(bool(rates))
