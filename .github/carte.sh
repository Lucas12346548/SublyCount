#!/bin/sh
# Pose la carte et le badge VirusTotal sur la branche virustotal : un seul commit, l'historique de main reste propre.
set -e
cd resultat
rm -f notes.md
git init -q -b virustotal
git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
git add -A
git commit -qm "Analyse VirusTotal de $1"
git push -qf "https://x-access-token:$GH_TOKEN@github.com/$GITHUB_REPOSITORY" virustotal
