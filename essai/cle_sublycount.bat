@echo off
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t = Get-Content -Raw -LiteralPath '%~f0'; iex $t.Substring($t.LastIndexOf('#PS#') + 4)"
echo.
pause
exit /b
#PS#
$ErrorActionPreference = 'Stop'
$fichier = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'sublycount-cle-privee.pem'
if (Test-Path -LiteralPath $fichier) {
    Write-Host "La clé existe déjà. Je la reprends sans la changer."
} else {
    # Clé ECDSA P-256, au même format que nouvelle_cle.ps1 (PKCS8).
    $reglages = New-Object System.Security.Cryptography.CngKeyCreationParameters
    $reglages.ExportPolicy = [System.Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
    $cle = [System.Security.Cryptography.CngKey]::Create([System.Security.Cryptography.CngAlgorithm]::ECDsaP256, $null, $reglages)
    $blob = $cle.Export([System.Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
    $cle.Dispose()
    if ($blob.Length -ne 104) { throw "Windows a rendu une clé inattendue." }
    [byte[]]$der = @(0x30,0x81,0x87,0x02,0x01,0x00,0x30,0x13,0x06,0x07,0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01,0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07,0x04,0x6D,0x30,0x6B,0x02,0x01,0x01,0x04,0x20) + $blob[72..103] + @(0xA1,0x44,0x03,0x42,0x00,0x04) + $blob[8..71]
    $texte = [Convert]::ToBase64String($der)
    $lignes = for ($i = 0; $i -lt $texte.Length; $i += 64) { $texte.Substring($i, [Math]::Min(64, $texte.Length - $i)) }
    $pem = (@('-----BEGIN PRIVATE KEY-----') + $lignes + @('-----END PRIVATE KEY-----')) -join "`n"
    [IO.File]::WriteAllText($fichier, $pem + "`n")
    Write-Host "Clé créée."
}
Set-Clipboard -Value ([IO.File]::ReadAllText($fichier))
Write-Host "Elle est dans : $fichier"
Write-Host "Elle est aussi copiée. Ne l'envoie à personne."
Write-Host ""
Write-Host "Sur la page GitHub qui s'ouvre :"
Write-Host "1. Dans Name, écris UPDATE_SIGNING_KEY"
Write-Host "2. Clique dans Secret et fais Ctrl+V"
Write-Host "3. Clique sur Add secret"
if (-not $env:CI) { Start-Process 'https://github.com/Lucas12346548/SublyCount/settings/secrets/actions/new' }
