"""Compare l'ouverture de deux versions sur la même machine, lancées à tour de rôle. Usage : demarrage.py DOSSIER_NOUVEAU DOSSIER_PUBLIE"""
import commun
from commun import *
prepare(); temps = {0: [], 1: []}; dossiers = [pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])]
for k in range(24):
    commun.EXE = dossiers[k % 2] / "SublyCount.exe"; p, fen, serveur = lancer(); k > 3 and temps[k % 2].append((fen, serveur)); time.sleep(1); fermer(p); subprocess.run(["taskkill", "/f", "/im", "brave.exe"], capture_output=True); time.sleep(.5)
m = [[round(statistics.median(t[i] for t in temps[v]), 1) for i in (0, 1)] for v in (0, 1)]; print(f"nouvelle : fenêtre {m[0][0]} ms, serveur {m[0][1]} ms\npubliée : fenêtre {m[1][0]} ms, serveur {m[1][1]} ms"); sys.exit(m[0][0] > m[1][0] * 1.5 + 15)
