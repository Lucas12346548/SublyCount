![SublyCount](images/banniere.png)

# SublyCount

<p align="center"><b>Un logiciel Windows libre et léger qui affiche tes abonnés YouTube en direct, dans une fenêtre et dans OBS.</b></p>

<p align="center">
<a href="https://github.com/Lucas12346548/SublyCount/releases/latest"><img src="https://img.shields.io/github/v/release/Lucas12346548/SublyCount?label=version&color=0a84ff" alt="Dernière version"></a>
<a href="https://github.com/Lucas12346548/SublyCount/releases"><img src="https://img.shields.io/github/downloads/Lucas12346548/SublyCount/total?label=t%C3%A9l%C3%A9chargements&color=0a84ff" alt="Nombre de téléchargements"></a>
<img src="https://img.shields.io/badge/Windows-10%20et%2011%2C%2064%20bits-0a84ff" alt="Windows 10 et 11, 64 bits">
<a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-0a84ff" alt="Licence MIT"></a>
<a href="#sécurité"><img src="https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2FLucas12346548%2FSublyCount%2Fvirustotal%2Fbadge.json&cacheSeconds=300" alt="Résultat VirusTotal"></a>
</p>

<p align="center"><a href="https://github.com/Lucas12346548/SublyCount/releases/latest"><img src="https://img.shields.io/badge/T%C3%A9l%C3%A9charger%20pour%20Windows-0a84ff?style=for-the-badge" height="46" alt="Télécharger pour Windows"></a></p>

<p align="center"><a href="#installation-en-images">Installer</a> · <a href="#dans-obs">OBS</a> · <a href="#réglages">Réglages</a> · <a href="#mises-à-jour">Mises à jour</a></p>

Il lit le nombre exact de YouTube Studio dans ton navigateur, là où tu es déjà connecté. Aucune clé API, aucun mot de passe, aucune publicité, aucune télémétrie.

SublyCount est un projet indépendant. Il n'est ni affilié ni approuvé par YouTube ou Google.

![Le compteur en direct : les chiffres défilent à chaque nouvel abonné](images/demo-logiciel.gif)

Les nombres de toutes les images sont fictifs. Les captures viennent d'un PC de test, la police change un peu sur Windows.

## Télécharger

**[Télécharger SublyCount, dernière version](https://github.com/Lucas12346548/SublyCount/releases/latest)**

Windows 10 ou 11, 64 bits. Navigateur Brave, Chrome ou Edge.

## Ce que fait le logiciel

1. Le nombre exact de tes abonnés, lu chaque seconde.
2. Deux chaînes, avec un bouton pour passer de l'une à l'autre.
3. Les chiffres défilent quand le nombre change. Un +1 rouge apparaît quand tu gagnes un abonné.
4. L'évolution du jour et les nouveaux abonnés du jour.
5. Un lien par chaîne pour OBS et Streamlabs, sur fond transparent.
6. Une image de compteur à mettre derrière le nombre dans ton stream.
7. Une icône près de l'horloge pour ouvrir le logiciel, mettre OBS en pause ou quitter.
8. Le dernier abonné public. YouTube ne donne pas le nom des abonnés privés.

## Installation en images

### 1. Installer

Lance le fichier et suis l'assistant. Aucun droit administrateur n'est demandé.

<img src="images/installateur.png" width="640" alt="Écran d'accueil de l'installateur">

Le programme n'est pas signé. Si Windows affiche "Windows a protégé votre ordinateur", vérifie que le fichier vient de cette page, clique sur "Informations complémentaires" puis "Exécuter quand même". Quand la version contient un fichier `.sha256`, compare-le avec `Get-FileHash`.

### 2. Connecter ta chaîne

Clique sur "Connecter mon compte Google", puis choisis le navigateur où tu es déjà connecté à YouTube.

<img src="images/accueil.png" width="49%" alt="Premier lancement du logiciel"> <img src="images/connexion.png" width="49%" alt="Choix du navigateur et de la chaîne">

### 3. Ajouter l'extension

Clique sur "Installer l'extension". Le logiciel t'indique les trois étapes, à faire une seule fois.

<img src="images/installer-extension.png" width="640" alt="Les trois étapes pour ajouter l'extension">

Le bouton de l'extension, dans ton navigateur, montre la liaison et le nombre lu.

<img src="images/extension.png" width="340" alt="Fenêtre de l'extension">

## Dans OBS

1. Clique sur "Liens OBS" dans SublyCount et copie le lien de ta chaîne.
2. Ajoute une source Navigateur dans OBS et colle le lien.
3. Mets 500 en largeur et 150 en hauteur.

<img src="images/liens-obs.png" width="600" alt="Fenêtre Liens OBS">

Le fond est transparent. Seuls les chiffres apparaissent sur ton stream :

<img src="images/animation-obs.gif" width="500" alt="Les chiffres qui défilent dans OBS">

Avec l'image du compteur : clique sur "Enregistrer l'image" dans "Liens OBS", ajoute-la comme source Image, puis place le nombre par-dessus.

<img src="images/obs-compteur.gif" width="600" alt="Le nombre posé sur l'image du compteur">

## Réglages

Ouverture des pages au démarrage, pause de l'affichage dans OBS, état de tes deux comptes et de l'extension.

<img src="images/reglages.png" width="640" alt="Écran des réglages">

## Sécurité

<a href="https://github.com/Lucas12346548/SublyCount/deployments/VirusTotal"><img src="https://raw.githubusercontent.com/Lucas12346548/SublyCount/virustotal/carte.svg" width="760" alt="Résultat de l'analyse VirusTotal de la dernière version"></a>

Avant la publication d'une nouvelle version, l'installateur, le logiciel et le relais passent chez [VirusTotal](https://www.virustotal.com), qui les teste avec environ 70 antivirus. La version n'est pas publiée si un antivirus reconnaît un virus connu, ou si au moins 8 antivirus signalent le même fichier. Le rapport est dans les notes de chaque version et dans "Deployments".

Des antivirus peuvent signaler SublyCount, car il est récent et pas signé. Un nom qui finit par `!ml` ou qui donne un score vient d'une détection automatique, sans virus connu reconnu. Ces détections ne bloquent pas la version, mais elles sont toujours affichées. Si tu as un doute, ne lance pas le fichier : le code est public, tu peux le lire et le compiler.

## Bon à savoir

1. YouTube Studio doit rester ouvert. SublyCount garde la page dans sa fenêtre.
2. Si YouTube change cette page, le compteur peut s'arrêter jusqu'à la version suivante.
3. L'extension se charge avec le Mode développeur du navigateur. Elle lit seulement le nombre d'abonnés et la carte "Abonnés récents" de YouTube Studio.

### Ligne de commande

| Commande | Effet |
|---|---|
| `SublyCount-1.46.0.exe /S` | installe ou met à jour sans fenêtre |
| `SublyCount-1.46.0.exe /S /D=D:\Mes logiciels\SublyCount` | choisit le dossier, à écrire en dernier |
| `sublycount-uninstall.exe /uninstall /S` | désinstalle et garde les réglages |
| `sublycount-uninstall.exe /uninstall /S /purge` | désinstalle et efface les réglages |

Codes de sortie : 0 réussi, 1 erreur, 2 SublyCount est ouvert, 3 annulé. Journal : `%TEMP%\sublycount_setup.log`.

## Compiler

Il te faut Rust, et MinGW-w64 pour l'application :

```powershell
winget install Rustlang.Rustup MSYS2.MSYS2
C:\msys64\usr\bin\bash -lc "pacman -S --noconfirm mingw-w64-x86_64-gcc"
$env:PATH = "C:\msys64\mingw64\bin;$env:PATH"
```

Puis une seule commande :

```powershell
powershell -ExecutionPolicy Bypass -File build_installer.ps1
```

Le résultat arrive dans `dist`. Le script marche aussi sous Linux avec PowerShell 7 et `g++-mingw-w64-x86-64`.

## Publier une version

Une seule fois :

1. Lance `pwsh nouvelle_cle.ps1` sur ton PC. Le script crée ta clé privée dans tes Documents.
2. Sur GitHub, ouvre Settings, Secrets and variables, Actions. Ajoute le secret `UPDATE_SIGNING_KEY` avec le contenu du fichier.
3. Garde une copie de la clé en lieu sûr. Sans elle, les versions déjà installées refusent tes mises à jour.

À chaque version :

1. Change le numéro dans `VERSION`, par exemple `1.43.0`.
2. Ajoute les nouveautés dans `CHANGEMENTS.md`, sous `## Version 1.43.0`.
3. Envoie le changement sur `main`. C'est tout.

GitHub compile, teste sur Windows, vérifie avec VirusTotal (secret `VT_API_KEY`), puis publie tout seul `SublyCount-1.43.0.exe`, son SHA-256 et la fiche signée `sublycount-update.txt`. Sans le secret, la version sort quand même, mais elle ne propose pas de mises à jour.

Pour signer aussi les `.exe` avec un certificat Windows, ajoute les secrets `SIGN_PFX_BASE64` (le fichier .pfx en base64) et `SIGN_PASSWORD`.

## Mises à jour

Actives seulement si la version a été publiée avec la clé `UPDATE_SIGNING_KEY`.

Dix secondes après son lancement, SublyCount lit la fiche de la dernière version sur GitHub, dans un processus à part. Il vérifie la signature ECDSA P-256 avec la clé publique intégrée, demande ton accord, télécharge en HTTPS, puis compare le SHA-256 avant de lancer l'installateur.

## Dossiers

| Dossier | Contenu |
|---|---|
| `app` | le logiciel, en C++ et C |
| `extension` | l'extension Brave, Chrome et Edge |
| `installer` | l'installateur, en Rust et Slint |
| `images` | la bannière, le logo et les captures |

## Licence

[MIT](LICENSE) pour le code de ce dépôt. Les composants tiers gardent la leur, voir `installer/licences`.

[![Made with Slint](https://raw.githubusercontent.com/slint-ui/slint/master/logo/MadeWithSlint-logo-light.svg)](https://slint.dev)
