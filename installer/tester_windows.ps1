<#
Teste l'installateur sur un vrai Windows, en mode silencieux : installation neuve, réparation, désinstallation.
S'arrête si SublyCount est déjà installé, pour ne pas toucher à ta version.
#>
param([Parameter(Mandatory)][string]$Installateur)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path $Installateur).Path
$cle = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\sublycount'
$dossier = Join-Path $env:LOCALAPPDATA 'Essai été\Sous dossier\SublyCount'
$bureau = Join-Path ([Environment]::GetFolderPath('Desktop')) 'SublyCount.lnk'
if (Test-Path $cle) { throw 'SublyCount est déjà installé ici. Lance ce test sur un autre PC.' }
function Verifier($condition, $texte) { if (-not $condition) { Get-Content (Join-Path $env:TEMP 'sublycount_setup.log') -Encoding UTF8 -ErrorAction SilentlyContinue | Select-Object -Last 30; throw "Échec : $texte" }; Write-Host "ok  $texte" }
function Installer { $code = (Start-Process $exe -ArgumentList "/S /D=$dossier" -Wait -PassThru).ExitCode; Write-Host "code $code"; $code }
function Fichiers {
    foreach ($l in Get-Content (Join-Path $dossier 'sublycount-install.txt') -Encoding UTF8 | Where-Object { $_ -like 'fichier=*' }) {
        $sha, $nom = $l.Substring(8).Split(' ', 2)
        $p = Join-Path $dossier $nom
        if (-not (Test-Path $p) -or (Get-FileHash $p -Algorithm SHA256).Hash -ne $sha) { return $false }
    }
    $true
}
Verifier ((Installer) -eq 0) 'installation neuve, chemin avec espaces et accents'
Verifier (Fichiers) 'fichiers identiques en SHA-256'
Verifier ((Get-ItemProperty $cle).InstallLocation -eq $dossier) 'liste des applications Windows'
$lien = (New-Object -ComObject WScript.Shell).CreateShortcut($bureau)
Verifier ($lien.TargetPath -eq (Join-Path $dossier 'SublyCount.exe')) 'raccourci du bureau'

$app = Start-Process (Join-Path $dossier 'SublyCount.exe') -PassThru
Start-Sleep 4
Verifier (-not $app.HasExited) 'le logiciel démarre'
Verifier ((Installer) -eq 2) 'installation refusée quand le logiciel est ouvert'
Stop-Process -Id $app.Id
$app.WaitForExit()

Set-Content (Join-Path $dossier 'LIRE-MOI.html') 'abîmé'
Remove-Item (Join-Path $dossier 'sublycount-host.exe')
Set-Content (Join-Path $dossier 'ma note.txt') 'à moi'
Verifier ((Installer) -eq 0) 'réparation'
Verifier (Fichiers) 'fichiers remis en place'

Start-Process (Join-Path $dossier 'sublycount-uninstall.exe') -ArgumentList '/uninstall /S' -Wait
for ($i = 0; $i -lt 60 -and (Test-Path $cle); $i++) { Start-Sleep -Milliseconds 500 }
Start-Sleep 3
Verifier (-not (Test-Path $cle) -and -not (Test-Path $bureau)) 'désinstallation, registre et raccourcis retirés'
Verifier (((Get-ChildItem $dossier -Force).Name -join ',') -eq 'ma note.txt') 'seul le fichier ajouté par l''utilisateur reste'
Remove-Item (Join-Path $dossier 'ma note.txt')
Write-Host 'Tout est bon.'
