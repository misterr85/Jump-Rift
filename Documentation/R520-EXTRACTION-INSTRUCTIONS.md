# Restore the private R520 handoff

1. Transfer Part01-Core and Part08-Documentation first. Open Documentation/R520-TECHNICAL-HANDOFF.md. Follow with Part06-GameData, Part07-Dependencies, Part04-Worlds, Part02-Characters, Part03-Animations and Part05-Audio. All eight ZIPs are independent. There is no Part09. Keep the loose checksum and manifest files with the ZIPs.
2. In the download directory verify SHA-256 before extraction. Use a short, new local destination outside the existing installation. This example uses PowerShell.

```powershell
$ErrorActionPreference = 'Stop'
Get-Content R520-SHA256SUMS.txt | ForEach-Object {
    $h, $name = $_ -split '  ', 2
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $name).Hash -ne $h) { throw $name }
}
$dest = 'D:\JR520\Project'
if (Test-Path $dest) { throw 'Choose an empty new destination' }
New-Item -ItemType Directory -Path $dest | Out-Null
Get-ChildItem Jump-Rift-R520-Part*.zip | ForEach-Object { Expand-Archive -LiteralPath $_.FullName -DestinationPath $dest }
Import-Csv R520-PACKAGE-MANIFEST.csv | ForEach-Object {
    $p = Join-Path $dest $_.Path
    if ((Get-Item -LiteralPath $p).Length -ne [long]$_.Bytes -or (Get-FileHash -LiteralPath $p).Hash -ne $_.SHA256) { throw $p }
}
```

3. Confirm JumpRift.uproject and Source/JumpRift/RiftLaunch.inl at the extracted root. The complete external manifest includes all documentation. The embedded manifest lists the project and tools only to avoid self-reference. The external SHA list covers ZIPs and loose reports, excluding itself.
4. Follow R520-BUILD-INSTRUCTIONS.md. Inspect R520-RIGHTS-REGISTER.csv before any additional transfer. Keep original installations and saves outside this destination.
