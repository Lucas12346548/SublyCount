#requires -Version 7
<#
Crée la clé qui signe les mises à jour. À lancer une seule fois, sur ton PC.
La clé privée ne va jamais dans le dépôt : garde le fichier en lieu sûr et colle son contenu dans le secret GitHub UPDATE_SIGNING_KEY.
Si tu la perds, les versions déjà installées refuseront tes prochaines mises à jour.
#>
param([string]$Fichier = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'sublycount-cle-privee.pem'))
$ErrorActionPreference = 'Stop'
if (Test-Path $Fichier) { throw "$Fichier existe déjà. Je ne le remplace pas." }
if ([IO.Path]::GetFullPath($Fichier).StartsWith([IO.Path]::GetFullPath($PSScriptRoot))) { throw 'Range la clé hors du dossier du projet.' }
$cle = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve]::CreateFromFriendlyName('nistP256'))
[IO.File]::WriteAllText($Fichier, $cle.ExportPkcs8PrivateKeyPem() + "`n")
$q = $cle.ExportParameters($false).Q
Write-Host "Clé privée : $Fichier"
Write-Host "Clé publique : $(-join (($q.X + $q.Y) | ForEach-Object { $_.ToString('x2') }))"
Write-Host 'Étape suivante : sur GitHub, Settings, Secrets and variables, Actions, New repository secret. Nom : UPDATE_SIGNING_KEY. Valeur : le contenu du fichier.'
