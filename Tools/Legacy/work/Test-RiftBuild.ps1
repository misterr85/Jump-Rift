param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][ValidateSet('rules','shop','menu','pad','duel','story')][string]$Mode,
    [string]$Label = 'release'
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$buildPath = (Resolve-Path -LiteralPath $Build).Path
$exe = Join-Path $buildPath 'JumpRift\Binaries\Win64\JumpRift.exe'
$log = Join-Path $root "$Label-$Mode.log"
$capture = (New-Item -ItemType Directory -Path (Join-Path $root "$Label-$Mode") -Force).FullName
$args = "-unattended -nosplash -windowed -ResX=1600 -ResY=900 -abslog=`"$log`" "
$args += switch ($Mode) {
    rules { '-nullrhi -nosound -RiftCheck' }
    shop { "-RiftMarketReview=`"$capture`"" }
    menu { "-RiftMenuReview=`"$capture`"" }
    pad { '-nosound -RiftPadReview' }
    duel { "-RiftReview=`"$capture`"" }
    story { "-RiftStoryReview=`"$capture`"" }
}
$process = Start-Process -FilePath $exe -ArgumentList $args -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(51000)) {
    Stop-Process -Id $process.Id
    throw "$Mode replay timed out"
}
& rg 'RIFT_(SUMMON|MARKET|CHECK|STORY|COMBAT|PAD|AUDIO)|Error:' $log
Get-ChildItem $capture -File -Name
exit $process.ExitCode
