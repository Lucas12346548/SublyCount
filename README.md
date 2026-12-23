![SublyCount](images/banniere.png)

# SublyCount

Un logiciel Windows libre et léger qui affiche tes abonnés YouTube en direct, dans une fenêtre et dans OBS.

Il lit le nombre exact de YouTube Studio dans ton navigateur, là où tu es déjà connecté. Aucune clé API, aucun mot de passe, aucune publicité, aucune télémétrie.

SublyCount est un projet indépendant. Il n'est ni affilié ni approuvé par YouTube ou Google.

## Télécharger

[Télécharge SublyCountSetup.exe dans la dernière version](https://github.com/Lucas12346548/SublyCount/releases/latest)

1. Lance le fichier et suis l'assistant. Aucun droit administrateur n'est demandé.
2. Le programme n'est pas signé. Si Windows affiche "Windows a protégé votre ordinateur", vérifie que le fichier vient de cette page, clique sur "Informations complémentaires" puis "Exécuter quand même".
3. Ouvre SublyCount, connecte ta chaîne, puis installe l'extension comme indiqué à l'écran.

Windows 10 ou 11, 64 bits. Navigateur Brave, Chrome ou Edge. Pour vérifier le fichier, compare `Get-FileHash SublyCountSetup.exe` avec le fichier `.sha256` de la même page.

![Le logiciel](images/logiciel.png)

## Ce que fait le logiciel

1. Le nombre exact de tes abonnés, lu chaque seconde.
2. Deux chaînes en même temps.
3. Un lien par chaîne pour OBS et Streamlabs, sur fond transparent.
4. Les chiffres défilent à chaque abonné en plus ou en moins.
5. L'évolution et les nouveaux abonnés du jour.

![Dans OBS](images/animation-obs.gif)

Les nombres de ces images sont fictifs.

## Dans OBS

1. Clique sur "Liens OBS" dans SublyCount et copie le lien de ta chaîne.
2. Ajoute une source Navigateur dans OBS et colle le lien.
3. Mets 500 en largeur et 150 en hauteur.

## Bon à savoir

1. YouTube Studio doit rester ouvert. SublyCount garde la page dans sa fenêtre.
2. Si YouTube change cette page, le compteur peut s'arrêter jusqu'à la version suivante.
3. L'extension se charge avec le Mode développeur du navigateur. Elle lit seulement le nombre affiché dans YouTube Studio.

### Ligne de commande

| Commande | Effet |
|---|---|
| `SublyCountSetup.exe /S` | installe ou met à jour sans fenêtre |
| `SublyCountSetup.exe /S /D=D:\Mes logiciels\SublyCount` | choisit le dossier, à écrire en dernier |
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

1. Change le numéro dans `VERSION`, par exemple `1.42.0`.
2. Envoie le changement, puis le tag : `git tag v1.42.0` et `git push origin v1.42.0`.

GitHub compile, teste sur Windows, puis publie `SublyCountSetup.exe`, son SHA-256 et la fiche signée `sublycount-update.txt`. Sans le secret, la version sort quand même, mais elle ne propose pas de mises à jour.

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
