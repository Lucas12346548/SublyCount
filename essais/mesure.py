"""Mesure SublyCount sur un vrai Windows : fenêtre, RAM, CPU, délai vers OBS, puis longue durée.
Le vrai logiciel et le vrai relais tournent. L'extension et YouTube Studio sont joués par ce script, OBS par Edge sans fenêtre.
Usage : mesure.py DOSSIER_DU_LOGICIEL minutes_longue_duree"""
from commun import *
MINUTES = float(sys.argv[2])
res = {"version": VERSION}
prepare(); aff = lambda **k: (res.update(k), print(json.dumps(k, ensure_ascii=False), flush=True))
# 1. Dix démarrages, sans extension : temps du logiciel seul.
v, s = [], []
for k in range(10): p, a, b = lancer(); v.append(a); s.append(b); time.sleep(1.5); fermer(p); subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True)
aff(fenetre_ms=dict(mediane=round(statistics.median(v)), pire=round(max(v)), premier=round(v[0])), serveur_ms=dict(mediane=round(statistics.median(s)), pire=round(max(s))))
# 2. Démarrage complet jusqu'au premier nombre.
x = Extension(); t = time.perf_counter(); p, *_ = lancer(); x.start(); x.vu.wait(20); aff(premier_nombre_s=round(time.perf_counter() - t, 2)); time.sleep(25)
# 3. Repos : pages connectées, nombre stable, aucune source OBS.
m = total(); aff(repos_ouvert=dict(cpu=round(cpu_pendant(60), 3), **{k: round(z, 2) for k, z in m.items() if k != "cpu"}))
U.ShowWindow(fenetre(), 6); time.sleep(5); aff(repos_reduit=dict(cpu=round(cpu_pendant(60), 3), **{k: round(z, 2) for k, z in total().items() if k != "cpu"})); U.ShowWindow(fenetre(), 9)
# 4. Direct : deux sources OBS dans Edge, un nombre qui change toutes les 5 secondes.
edge = next(q for q in (pathlib.Path(os.environ[e]) / "Microsoft/Edge/Application/msedge.exe" for e in ("ProgramFiles(x86)", "ProgramFiles")) if q.exists())
obs = [subprocess.Popen([str(edge), "--headless=new", "--no-first-run", f"--user-data-dir={T}/obs{i}", f"http://127.0.0.1:18765/{i}"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) for i in (1, 2)]; time.sleep(8)
def change():
    nombre[0] += 1; t = time.perf_counter()
    while time.perf_counter() - t < 8:
        r = state()
        if r and r["text"][0].replace(" ", "") == str(nombre[0]): return time.perf_counter() - t
        time.sleep(.02)
    return 99
d = [change() for _ in range(12) if not time.sleep(3)]; aff(delai_nombre_s=dict(mediane=round(statistics.median(d), 2), pire=round(max(d), 2)))
aff(direct_sans_changement=dict(cpu=round(cpu_pendant(60), 3)))
vivant = [True]
def bouge():
    while vivant[0]: nombre[0] += 1; time.sleep(5)
b = threading.Thread(target=bouge, daemon=True); b.start(); m = total(); aff(direct=dict(cpu=round(cpu_pendant(60), 3), **{k: round(z, 2) for k, z in total().items() if k != "cpu"}))
# 5. Longue durée, en direct.
points, debut, c0 = [], time.monotonic(), total()["cpu"]
while time.monotonic() - debut < MINUTES * 60:
    q = total(); points.append((round((time.monotonic() - debut) / 60, 1), round(q["prive"], 2), round(q["ws"], 2), round(q["wsprive"], 2), q["gdi"], q["poignees"])); print("minute, privée, totale, privée active, GDI, poignées :", *points[-1], flush=True); time.sleep(60)
aff(longue_duree=dict(minutes=MINUTES, cpu=round((total()["cpu"] - c0) / (time.monotonic() - debut) * 100, 3), debut=points[1], fin=points[-1], maximum_prive=max(q[1] for q in points)))
vivant[0] = False; final = state(); assert final["text"][0].replace(" ", "") in (str(nombre[0]), str(nombre[0] - 1)), (final, nombre)
# 6. Fermeture : que reste-t-il ? L'extension jouée ici garde son relais, comme un navigateur resté ouvert.
aff(fermeture_s=round(fermer(p), 2)); time.sleep(3); aff(apres_fermeture=dict(sublycount=len(pids("SublyCount.exe")), pages=len(pids("brave.exe"))))
x.finir(); [subprocess.run(["taskkill", "/f", "/t", "/pid", str(o.pid)], capture_output=True) for o in obs]
pathlib.Path("resultat.json").write_text(json.dumps(res, indent=1, ensure_ascii=False), encoding="utf-8")
