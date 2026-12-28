"""Outils communs aux essais sur un vrai Windows : faux navigateur, extension jouée, lancement et fermeture du logiciel."""
import ctypes, ctypes.wintypes as w, json, os, pathlib, shutil, socket, statistics, struct, subprocess, sys, tempfile, threading, time
K, U, PS = ctypes.WinDLL("kernel32"), ctypes.WinDLL("user32"), ctypes.WinDLL("psapi")
K.OpenProcess.restype = w.HANDLE; K.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]; K.CloseHandle.argtypes = [w.HANDLE]
class Mem(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("faults", w.DWORD)] + [(n, ctypes.c_size_t) for n in ("peak", "ws", "qpp", "qp", "qnp", "qn", "page", "ppage", "private", "privatews", "commit2")]
PS.GetProcessMemoryInfo.argtypes = [w.HANDLE, ctypes.c_void_p, w.DWORD]; K.GetProcessTimes.argtypes = [w.HANDLE] + [ctypes.c_void_p] * 4; U.GetGuiResources.argtypes = [w.HANDLE, w.DWORD]; K.GetProcessHandleCount.argtypes = [w.HANDLE, ctypes.c_void_p]
APP = pathlib.Path(sys.argv[1])
EXE, RELAIS = APP / "SublyCount.exe", APP / "sublycount-host.exe"
T = pathlib.Path(tempfile.mkdtemp()); os.environ["SUBLY_ESSAI"] = str(T); L = pathlib.Path(os.environ["LOCALAPPDATA"]); DATA = L / "sublycount"
CH = ["UC" + "a" * 22, "UC" + "b" * 22]; nombre = [3157, 127]
url = lambda c: f"https://studio.youtube.com/channel/{c}/analytics/tab-overview/period-default/explore?entity_type=CHANNEL&entity_id={c}&time_period=4_weeks&explore_type=SUBSCRIBERS"
BR = L / "BraveSoftware/Brave-Browser"; BRAVE = BR / "Application/brave.exe"
def prepare():
    (BR / "Application").mkdir(parents=True, exist_ok=True); (BR / "User Data/Default").mkdir(parents=True, exist_ok=True); (BR / "User Data/Local State").write_text('{"profile":{"info_cache":{"Default":{"name":"Essai"}}}}')
    subprocess.check_call(["gcc", "-O2", "-municode", "-mwindows", "-o", str(BRAVE), str(pathlib.Path(__file__).with_name("faux_navigateur.c"))])
    DATA.mkdir(exist_ok=True)
    (DATA / "session-comptes.json").write_text(json.dumps({"AutoStart": True, "Shown": 0, "Sources": [{"External": True, "BrowserExecutable": str(BRAVE), "ChromeProfile": "Default"}] * 2}))
    (DATA / "extension.json").write_text(json.dumps({"Channels": [{"Channel": c, "Slot": i, "Url": url(c)} for i, c in enumerate(CH)], "Ignored": []}))
    jour = time.strftime("%Y-%m-%d"); (DATA / "bilan-jour.json").write_text(json.dumps([{"Channel": c, "Day": jour, "Last": nombre[i], "Start": nombre[i], "Gained": 0, "From": "/Date(1798031415667)/"} for i, c in enumerate(CH)]))
VERSION = json.loads((APP / "Extension-Chrome-Brave/manifest.json").read_text(encoding="utf-8"))["version"]
CADENCE = 3 if int(VERSION.split(".")[1]) >= 20 else 1  # l'extension lit la page toutes les secondes avant la 2.20
class Extension(threading.Thread):
    """Même dialogue que background.js, à la même cadence. Un nombre qui change part tout de suite, puis est confirmé."""
    def __init__(s): super().__init__(daemon=True); s.stop = False; s.p = None; s.confirme = 0; s.vu = threading.Event(); s.lances = set(); s.etat = ""  # etat : hors (internet coupé), google (session expirée)
    def ask(s, m):
        b = json.dumps(m).encode(); s.p.stdin.write(struct.pack("<I", len(b)) + b); s.p.stdin.flush()
        while True:
            n = struct.unpack("<I", s.p.stdout.read(4))[0]; r = json.loads(s.p.stdout.read(n))
            if r.get("type") != "wake": return r
    def run(s):
        dernier = None
        while not s.stop:
            try:
                if s.p is None: s.p = subprocess.Popen([str(RELAIS), "chrome-extension://pnbfjiolghionpgbbeojblbpdejcbchn/"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, creationflags=0x08000000)
                r = s.ask({"type": "hello", "v": VERSION, "browser": "brave", "online": s.etat != "hors"}) if dernier is None else {"state": "ok", "embeds": None}
                if s.etat:
                    s.ask({"type": "hello", "v": VERSION, "online": s.etat != "hors"}); s.etat == "google" and s.ask({"type": "signin", "channel": CH[0]}); time.sleep(1); continue
                if r["state"] != "ok": time.sleep(.2); continue
                for e in r["embeds"] or []:
                    (T / f"jeton{e['slot']}").write_text(e["token"])
                    if e["slot"] == 1 and 1 not in s.lances: s.lances.add(1); subprocess.Popen([str(BRAVE), "--app=" + url(CH[1])])
                for i, c in enumerate(CH): r = s.ask({"type": "count", "channel": c, "count": str(nombre[i]), "url": url(c), "hidden": False, "v": VERSION, "embedStatus": "ok"})
                if r["state"] != "ok": dernier = None; continue
                s.vu.set(); neuf = dernier is not None and dernier != nombre; dernier = list(nombre); fin = time.monotonic() + (.3 if neuf else CADENCE)
                while time.monotonic() < fin and nombre == dernier and not s.stop: time.sleep(.02)
            except (OSError, struct.error): s.p = None; dernier = None; time.sleep(.3)
    def finir(s): s.stop = True; s.join(5); s.p and s.p.kill()
def fenetre(): return U.FindWindowW("SublyCountMain", None)
def pids(nom): return [int(x.split('","')[1]) for x in subprocess.run(["tasklist", "/fo", "csv", "/nh", "/fi", f"imagename eq {nom}"], capture_output=True, text=True).stdout.splitlines() if x.startswith('"')]
def etat(pid):
    h = K.OpenProcess(0x1000 | 0x400, False, pid)
    if not h: return None
    m = Mem(); m.cb = ctypes.sizeof(m)
    if not PS.GetProcessMemoryInfo(h, ctypes.byref(m), m.cb): m.cb = Mem.privatews.offset; PS.GetProcessMemoryInfo(h, ctypes.byref(m), m.cb)
    t = [w.FILETIME() for _ in range(4)]; K.GetProcessTimes(h, *[ctypes.byref(x) for x in t]); cpu = sum((x.dwHighDateTime << 32 | x.dwLowDateTime) for x in t[2:]) / 1e7; n = w.DWORD(); K.GetProcessHandleCount(h, ctypes.byref(n))
    r = dict(prive=m.private / 1e6, ws=m.ws / 1e6, wsprive=m.privatews / 1e6, cpu=cpu, gdi=U.GetGuiResources(h, 0), poignees=n.value); K.CloseHandle(h); return r
def total():
    r = [e for n in ("SublyCount.exe", "sublycount-host.exe") for p in pids(n) if (e := etat(p))]; return {k: sum(x[k] for x in r) for k in r[0]} | {"processus": len(r)} if r else None
def cpu_pendant(s):
    a, t = total(), time.monotonic(); time.sleep(s); b = total(); return (b["cpu"] - a["cpu"]) / (time.monotonic() - t) * 100
def state():
    try:
        with socket.create_connection(("127.0.0.1", 18765), 1) as c: c.sendall(b"GET /state HTTP/1.1\r\nHost: 127.0.0.1:18765\r\n\r\n"); d = b"".join(iter(lambda: c.recv(4096), b"")); return json.loads(d.split(b"\r\n\r\n", 1)[1])
    except (OSError, ValueError, IndexError): return None
def lancer():
    (T / "jeton0").unlink(missing_ok=True); (T / "jeton1").unlink(missing_ok=True); t = time.perf_counter(); p = subprocess.Popen([str(EXE)]); vis = serveur = None
    while time.perf_counter() - t < 15 and vis is None:
        h = fenetre()
        if h and U.IsWindowVisible(h): vis = (time.perf_counter() - t) * 1000
        else: time.sleep(.001)
    while time.perf_counter() - t < 15 and serveur is None:
        s = state(); serveur = (time.perf_counter() - t) * 1000 if s and s["ready"][0] else None
    return p, vis, serveur
def fermer(p):
    t = time.perf_counter(); U.PostMessageW(fenetre(), 0x10, 0, 0); p.wait(20); return time.perf_counter() - t
