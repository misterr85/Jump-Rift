[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$EngineRoot,
    [switch]$SocketCheck
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$project = Join-Path $root 'JumpRift.uproject'
$engine = (Resolve-Path "$EngineRoot/Engine").Path
$version = Get-Content "$engine/Build/Build.version" -Raw | ConvertFrom-Json
if ("$($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion)" -ne '5.6.1') {
    throw 'Expected UE 5.6.1'
}
$batch = "$engine/Build/BatchFiles"
$output = Join-Path $env:TEMP ("JumpRift-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output | Out-Null
Write-Host "Build evidence in $output"
foreach ($target in 'JumpRift','JumpRiftEditor') {
    & "$batch/Build.bat" $target Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE) { throw "$target failed" }
}
& "$batch/RunUAT.bat" BuildCookRun "-project=$project" -nop4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -package -archive "-archivedirectory=$output/Archive" -unattended -utf8output
if ($LASTEXITCODE) { throw 'Packaging failed' }
$exe = (Resolve-Path "$output/Archive/Windows/JumpRift/Binaries/Win64/JumpRift.exe").Path
Get-FileHash $exe | Format-List | Out-File "$output/Build.txt"
$version | ConvertTo-Json | Add-Content "$output/Build.txt"

function Invoke-RiftValidation([string]$Name, [string]$Flags, [string[]]$Markers) {
    $profileDir = Join-Path $output $Name
    New-Item -ItemType Directory -Path $profileDir | Out-Null
    $log = Join-Path $output "$Name.log"
    $arguments = "JumpRift $Flags -nosound -unattended -NoSplash -UserDir=`"$profileDir`" -abslog=`"$log`""
    $game = Start-Process $exe -WorkingDirectory (Split-Path $exe) -ArgumentList $arguments -PassThru
    if (!$game.WaitForExit(1200000)) {
        $game.Kill()
        throw "$Name timed out"
    }
    if ($game.ExitCode -ne 0) { throw "$Name exited with $($game.ExitCode)" }
    foreach ($marker in $Markers) {
        if (!(Select-String -LiteralPath $log -SimpleMatch $marker -Quiet)) {
            throw "Missing $marker in $log"
        }
    }
}
Invoke-RiftValidation 'Logic' '-RiftCheck -nullrhi' @(
    'RIFT_CHECK R25 PASS', 'RIFT_TRIALS PASS: count=180 failed=0', 'RIFT_CHECK PASS:'
)
if ($SocketCheck) {
    Invoke-RiftValidation 'Sockets' '-RiftSocketCheck' @('RIFT_SOCKET PASS checks=1668 failed=0')
}
Write-Host "Requested checks passed. Evidence in $output"
