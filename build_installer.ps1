<#
Construit SublyCount-<version>.exe en une commande : .\build_installer.ps1
Options, toutes facultatives, lues dans l'environnement :
  UPDATE_REPO              dépôt GitHub, par exemple pseudo/sublycount
  UPDATE_SIGNING_KEY       clé privée PEM qui signe les mises à jour (PowerShell 7). La clé publique en est tirée.
  UPDATE_PUBLIC_KEY        clé publique seule, pour compiler sans signer
  SIGN_PFX, SIGN_PASSWORD  certificat Windows qui signe les .exe
Sans dépôt ni clé, le logiciel ne propose pas de mises à jour et l'installateur ne les annonce pas.
#>
param([switch]$Tests)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2
$racine = $PSScriptRoot
$windows = $env:OS -eq 'Windows_NT'
# Sous Windows : outils de Microsoft, comme les versions publiées. Ailleurs : MinGW, pour les essais.
$cible = if ($windows) { 'x86_64-pc-windows-msvc' } else { 'x86_64-pc-windows-gnu' }
$sortie = Join-Path $racine 'dist'

function Etape($texte) { Write-Host "`n== $texte" -ForegroundColor Cyan }
function Lancer($programme, [string[]]$arguments) {
    & $programme @arguments
    if ($LASTEXITCODE -ne 0) { throw "$programme a échoué, code $LASTEXITCODE." }
}
function Outil([string[]]$noms, $aide) {
    foreach ($n in $noms) { $c = Get-Command $n -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { return $c.Source } }
    throw "$($noms[0]) est introuvable. $aide"
}
function Env($nom) { $v = [Environment]::GetEnvironmentVariable($nom); if ($v) { $v.Trim() } else { '' } }
function Hexa([byte[]]$octets) { -join ($octets | ForEach-Object { $_.ToString('x2') }) }
function EcrireTexte($chemin, $texte) { [IO.File]::WriteAllText($chemin, $texte, (New-Object Text.UTF8Encoding $false)) }

Etape 'Vérification des outils'
if ($windows) {
    $aideVs = 'Installe Visual Studio Build Tools avec « Développement Desktop en C++ ».'
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "Visual Studio est introuvable. $aideVs" }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
    if (-not $vs) { throw "Le compilateur C++ est introuvable. $aideVs" }
    # Reprend les chemins du compilateur, comme l'invite de commandes de Visual Studio.
    foreach ($l in & cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set") { if ($l -match '^(PATH|INCLUDE|LIB|LIBPATH)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2]) } }
    $cl = Outil @('cl.exe') $aideVs
    $rc = Outil @('rc.exe') $aideVs
} else {
    $aideMingw = 'Installe g++-mingw-w64-x86-64.'
    $gpp = Outil @('x86_64-w64-mingw32-g++') $aideMingw
    $gcc = Outil @('x86_64-w64-mingw32-gcc') $aideMingw
    $windres = Outil @('x86_64-w64-mingw32-windres') $aideMingw
}
$cargo = Outil @('cargo') 'Installe Rust : https://rustup.rs'

$version = [IO.File]::ReadAllText((Join-Path $racine 'VERSION')).Trim()
if ($version -notmatch '^\d{1,3}\.\d{1,3}\.\d{1,3}$') { throw "VERSION doit ressembler à 1.41.0, pas à « $version »." }
$repo = Env 'UPDATE_REPO'
if ($repo -and $repo -notmatch '^[A-Za-z0-9-]+/[A-Za-z0-9._-]+$') { throw 'UPDATE_REPO doit ressembler à pseudo/sublycount.' }

$cle = $null
$publique = Env 'UPDATE_PUBLIC_KEY'
if (Env 'UPDATE_SIGNING_KEY') {
    if ($PSVersionTable.PSVersion.Major -lt 7) { throw 'La signature des mises à jour demande PowerShell 7 (winget install Microsoft.PowerShell).' }
    $cle = [Security.Cryptography.ECDsa]::Create()
    $cle.ImportFromPem((Env 'UPDATE_SIGNING_KEY'))
    if ($cle.KeySize -ne 256) { throw 'La clé doit être une clé ECDSA P-256. Crée-la avec nouvelle_cle.ps1.' }
    $q = $cle.ExportParameters($false).Q
    $publique = Hexa ($q.X + $q.Y)
}
if ($publique -and $publique -cnotmatch '^[0-9a-f]{128}$') { throw 'UPDATE_PUBLIC_KEY doit contenir 128 caractères hexadécimaux.' }
$env:UPDATE_REPO = $repo
$env:UPDATE_PUBLIC_KEY = $publique
if ($repo -and $publique) { Write-Host "Mises à jour actives : $repo" } else { Write-Host 'Mises à jour inactives : UPDATE_REPO ou la clé manque.' }

$pfx = Env 'SIGN_PFX'
function Signer($fichier) {
    if (-not $pfx) { return }
    if ($windows) {
        $st = Get-Command signtool -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
        if (-not $st) { $st = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName }
        if (-not $st) { throw 'signtool est introuvable. Installe le SDK Windows.' }
        Lancer $st @('sign', '/f', $pfx, '/p', (Env 'SIGN_PASSWORD'), '/fd', 'sha256', '/tr', 'http://timestamp.digicert.com', '/td', 'sha256', $fichier)
    } else {
        $os = Outil @('osslsigncode') 'Installe osslsigncode.'
        $a = @('sign', '-pkcs12', $pfx, '-pass', (Env 'SIGN_PASSWORD'), '-h', 'sha256', '-n', 'SublyCount')
        if (-not (Env 'SIGN_NO_TIMESTAMP')) { $a += @('-ts', 'http://timestamp.digicert.com') }
        Lancer $os ($a + @('-in', $fichier, '-out', "$fichier.signe"))
        Move-Item -Force "$fichier.signe" $fichier
    }
}

Etape "Compilation de SublyCount $version"
$src = Join-Path $racine 'app/src'
$build = Join-Path $racine 'app/build'
New-Item -ItemType Directory -Force $build, $sortie | Out-Null
EcrireTexte (Join-Path $build 'version.h') "#define APP_VERSION `"$version`"`n#define APP_NUMBERS $($version.Replace('.', ',')),0`n#define UPDATE_REPO `"$repo`"`n#define UPDATE_KEY `"$publique`"`n"
Push-Location $src
try {
    if ($windows) {
        Lancer $rc @('/nologo', '/c65001', '/dMAIN', "/I$build", "/fo$build\main.res", 'app.rc')
        Lancer $rc @('/nologo', '/c65001', "/I$build", "/fo$build\host.res", 'app.rc')
        # /MT : rien à installer à côté. /Brepro : le même code donne le même fichier.
        $c = @('/nologo', '/utf-8', '/O1', '/Gy', '/Gw', '/GL', '/MT', '/W3', '/DNDEBUG', '/DNOMINMAX', '/D_CRT_SECURE_NO_WARNINGS', "/I$build", "/Fo$build\")
        $l = @('/link', '/LTCG', '/OPT:REF', '/OPT:ICF', '/DYNAMICBASE', '/NXCOMPAT', '/HIGHENTROPYVA', '/Brepro', '/MANIFEST:NO')
        $libs = @('ws2_32.lib', 'gdi32.lib', 'user32.lib', 'shell32.lib', 'advapi32.lib', 'comdlg32.lib')
        Lancer $cl ($c + @('/std:c++17', '/GR-', '/D_HAS_EXCEPTIONS=0', "/Fe$build\SublyCount.exe", 'main.cpp', "$build\main.res") + $l + @('/SUBSYSTEM:WINDOWS', '/STACK:262144') + $libs)
        Lancer $cl ($c + @("/Fe$build\sublycount-host.exe", 'host.c', "$build\host.res") + $l + @('/SUBSYSTEM:CONSOLE', '/STACK:131072') + $libs)
    } else {
        Lancer $windres @('-DMAIN', '-I.', "-I$build", 'app.rc', "$build/main.res.o")
        Lancer $windres @('-I.', "-I$build", 'app.rc', "$build/host.res.o")
        $plus = @((Env 'APP_FLAGS') -split ' ' | Where-Object { $_ })
        Lancer $gpp (@('-std=c++17', '-Os', '-fno-exceptions', '-fno-rtti', '-ffunction-sections', '-fdata-sections', '-Wall', '-Wextra', '-Wno-misleading-indentation', '-Wno-missing-field-initializers', '-Wno-cast-function-type', '-municode', '-mwindows', '-static', '-s', "-I$build") + $plus + @('-Wl,--gc-sections,--stack,262144,--dynamicbase,--nxcompat,--high-entropy-va', '-o', "$build/SublyCount.exe", 'main.cpp', "$build/main.res.o", '-lws2_32', '-lgdi32', '-luser32', '-lshell32', '-ladvapi32', '-lcomdlg32'))
        Lancer $gcc @('-Os', '-Wall', '-static', '-s', '-Wl,--gc-sections,--stack,131072,--dynamicbase,--nxcompat', '-o', "$build/sublycount-host.exe", 'host.c', "$build/host.res.o", '-lws2_32')
    }
} finally { Pop-Location }
Signer (Join-Path $build 'SublyCount.exe')
Signer (Join-Path $build 'sublycount-host.exe')

Etape 'Préparation des fichiers'
$charge = Join-Path $racine 'installer/payload'
if (Test-Path $charge) { Remove-Item -Recurse -Force $charge }
New-Item -ItemType Directory -Force $charge, (Join-Path $charge 'Images'), (Join-Path $charge 'Extension-Chrome-Brave') | Out-Null
Copy-Item (Join-Path $build 'SublyCount.exe'), (Join-Path $build 'sublycount-host.exe'), (Join-Path $src 'sublycount.ico'), (Join-Path $racine 'app/logo-128.png') $charge
Copy-Item (Join-Path $racine 'app/images/*') (Join-Path $charge 'Images')
Get-ChildItem (Join-Path $racine 'extension') -File | Copy-Item -Destination (Join-Path $charge 'Extension-Chrome-Brave')
EcrireTexte (Join-Path $charge 'LIRE-MOI.html') ([IO.File]::ReadAllText((Join-Path $racine 'app/LIRE-MOI.html')).Replace('@VERSION@', $version))
$licences = "LICENCE DE SUBLYCOUNT`n`n" + [IO.File]::ReadAllText((Join-Path $racine 'LICENSE'))
foreach ($f in Get-ChildItem (Join-Path $racine 'installer/licences') -File | Sort-Object Name) { $licences += "`n`n========== $($f.BaseName) ==========`n`n" + [IO.File]::ReadAllText($f.FullName) }
EcrireTexte (Join-Path $charge 'LICENCES.txt') $licences

Etape "Compilation de l'installateur"
Push-Location (Join-Path $racine 'installer')
try {
    $env:SUBLYCOUNT_PAYLOAD = $charge
    # Le moteur C++ est inclus dans l'exe : rien à installer à côté.
    if ($windows) { $env:CARGO_TARGET_X86_64_PC_WINDOWS_MSVC_RUSTFLAGS = '-C target-feature=+crt-static -C link-arg=/Brepro' }
    if ($Tests) { Lancer $cargo @('test', '--locked', '--target', $cible) }
    Lancer $cargo @('build', '--release', '--locked', '--target', $cible)
} finally { Pop-Location }

Etape 'Livraison'
# Le nom dit la version. Le dossier ne garde que celle-ci.
$nom = "SublyCount-$version.exe"
Get-ChildItem $sortie -File | Where-Object { $_.Name -match '^SublyCount.*\.exe(\.sha256)?$' } | Remove-Item -Force
$exe = Join-Path $sortie $nom
Copy-Item -Force (Join-Path $racine "installer/target/$cible/release/SublyCountSetup.exe") $exe
Signer $exe
$sha = (Get-FileHash -Algorithm SHA256 $exe).Hash.ToLower()
$taille = (Get-Item $exe).Length
EcrireTexte "$exe.sha256" "$sha  $nom`n"
$fiche = Join-Path $sortie 'sublycount-update.txt'
if (Test-Path $fiche) { Remove-Item $fiche }
if ($cle) {
    # Même texte que SignedText dans app/src/update.h.
    $texte = [Text.Encoding]::UTF8.GetBytes("sublycount`n$version`n$taille`n$sha`n")
    $signature = Hexa ($cle.SignData($texte, [Security.Cryptography.HashAlgorithmName]::SHA256))
    EcrireTexte $fiche "version=$version`nsize=$taille`nsha256=$sha`nsignature=$signature`n"
}
$utile = (Get-ChildItem $charge -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ("$nom : {0:N2} Mo. Fichiers de l'application avant compression : {1:N2} Mo." -f ($taille / 1MB), ($utile / 1MB))
Write-Host "SHA-256 : $sha"
Write-Host "Dossier : $sortie"
