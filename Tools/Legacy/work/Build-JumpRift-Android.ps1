[CmdletBinding()]
param(
    [string]$UnrealRoot = 'C:/UE_5.6',
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '../outputs/JumpRift-Android')
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '../outputs/JumpRift')).Path
$engine = Join-Path $UnrealRoot 'Engine'
$uat = Join-Path $engine 'Build/BatchFiles/RunUAT.bat'
if (!(Test-Path -LiteralPath $uat -PathType Leaf)) {
    throw "Unreal AutomationTool was not found at $uat."
}
if ((Test-Path -LiteralPath (Join-Path $engine 'Build/InstalledBuild.txt')) -and
    !(Test-Path -LiteralPath (Join-Path $engine 'Binaries/Android/UnrealGame.target'))) {
    throw 'Enable Android in Epic Games Launcher > Unreal Engine > Library > UE 5.6 > Options, then apply the download.'
}

$stagingRoot = (Resolve-Path -LiteralPath $env:USERPROFILE).Path
$snapshot = Join-Path $stagingRoot ('jr-android-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $snapshot | Out-Null
try {
    foreach ($directory in @('Source', 'Config', 'Content')) {
        $copyArgs = @((Join-Path $project $directory), (Join-Path $snapshot $directory), '/E', '/MT:16', '/R:1', '/W:1',
            '/NFL', '/NDL', '/NJH', '/NJS', '/NP')
        if ($directory -eq 'Content') {
            $copyArgs += @('/XD', (Join-Path $project 'Content/Duel/Gamecast'),
                (Join-Path $project 'Content/Duel/Gamecast2'), (Join-Path $project 'Content/Duel/ReferenceArt'))
        }
        & robocopy @copyArgs
        if ($LASTEXITCODE -ge 8) { throw "Could not stage $directory for Android. Robocopy exit $LASTEXITCODE." }
    }
    $stagedProject = Join-Path $snapshot 'JumpRift.uproject'
    Copy-Item -LiteralPath (Join-Path $project 'JumpRift.uproject') -Destination $stagedProject
    $archivePath = [IO.Path]::GetFullPath($OutputDirectory)
    $buildArgs = @('BuildCookRun', "-project=$stagedProject", '-platform=Android', '-cookflavor=ETC2',
        '-clientconfig=Development', '-build', '-cook', '-stage', '-pak', '-package', '-archive',
        "-archivedirectory=$archivePath", '-unattended', '-utf8output')
    & $uat @buildArgs
    if ($LASTEXITCODE -ne 0) { throw "Android packaging failed with exit $LASTEXITCODE." }
    $apks = @(Get-ChildItem -LiteralPath $archivePath -Filter '*.apk' -File -Recurse)
    if ($apks.Count -eq 0) { throw "Packaging finished without producing an APK in $archivePath." }
    $apks | Select-Object -ExpandProperty FullName
}
finally {
    $resolved = (Resolve-Path -LiteralPath $snapshot).Path
    if ([IO.Path]::GetDirectoryName($resolved) -eq $stagingRoot -and
        [IO.Path]::GetFileName($resolved) -match '^jr-android-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
