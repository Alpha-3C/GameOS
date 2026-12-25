param(
    [ValidateSet('setup','prepare','build','boot','test','run','record')]
    [string]$Action = 'test',
    [ValidateSet('MENU-001','MENU-002','MENU-003','SCHED-003','PROF-001','PROF-002','PROF-003','PROF-004','PROF-005','FS-001','FS-002','FS-003','FS-004','REPLAY-001','COMPARE','REPLAY-002','REPLAY-003','SAVE-001','SAVE-002','SAVE-003','REWIND-001','REWIND-002','REWIND-003','RESCUE','PRESENT-001','PRESENT-002','PACE-001','SYNC','BOOT','LCD','AUDIO','GBA','PAGE','HEAP','IRQ','FAULT','SCHED','KEYS','MUSIC','PLAY','LIVE')]
    [string]$Case
)
$ErrorActionPreference = 'Stop'
$Image = 'gameos-dev'
if ($Action -eq 'setup') {
    $Cache = Join-Path $PSScriptRoot 'build/apt'
    if (Test-Path -LiteralPath (Join-Path $Cache 'dists/noble/InRelease')) {
        docker build -t $Image -f (Join-Path $PSScriptRoot 'scripts/Dockerfile.cached') $Cache
    } else {
        docker build -t $Image $PSScriptRoot
    }
    exit $LASTEXITCODE
}
$Options = @('run','--rm','--mount',"type=bind,source=$PSScriptRoot,target=/work")
if ($Action -eq 'run') {
    $Wslg = '/run/desktop/mnt/host/wslg'
    $Options += @('-v',"${Wslg}/.X11-unix:/tmp/.X11-unix:ro",
                 '-v',"${Wslg}:/mnt/wslg:ro",'-e','DISPLAY=:0',
                 '-e','PULSE_SERVER=unix:/mnt/wslg/PulseServer','-e','GDK_BACKEND=x11')
}
$Target = if ($Action -eq 'build') { 'all' } else { $Action }
$Options += @($Image,'make',$Target)
if ($Case) { $Options += "CASE=$Case" }
docker @Options
exit $LASTEXITCODE
