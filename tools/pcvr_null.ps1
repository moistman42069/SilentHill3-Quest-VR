# SH3 Quest VR (0.1.18, the PC VR release): the PC build on this PC's SteamVR with its null driver (a headset that is
# not there; the owner's OK for the Halo and Ratchet ports' PC VR tests, the same rig, as Ratchet's
# vr/tests/pcvr_null.ps1): the real game and the real OpenXR backend (no QUEST_SIM_SCRIPT), the Khronos loader beside
# the exe as the release zip has it. SteamVR's OpenXR runtime is given to this process only (XR_RUNTIME_JSON): Windows'
# own setting (the player's runtime) is not touched. The null driver is turned on in steamvr.vrsettings for the run and
# the file put back after it, SteamVR stopped first (it writes the file as it closes); the run refuses to start if
# SteamVR is running or the file still holds a run's settings.
#
#   & tools\pcvr_null.ps1 [-Name pcvr] [-Seconds 90] [-Exe <SH3QuestVR.exe or build\pc\sh3.exe>] [-Game <folder>]
#
# The game's own log is <Game>\sh3.log (the PC release's); the left eye and the panel as they go to the runtime are
# saved every 900 frames as .ppm files in C:\SH3Quest\pcvr\<Name> (QUEST_PC_SHOTS); delete them after.
param([string]$Name = "pcvr", [int]$Seconds = 90, [string]$Exe = "C:\SH3Quest\SH3QuestVR\build\pc\sh3.exe",
    [string]$Game = "C:\SH3Quest\gamedir", [string]$Keys = "22:Return,25:Return,28:Return,31:Return,34:Return")
$ErrorActionPreference = "Stop"
$settings = "C:\Program Files (x86)\Steam\config\steamvr.vrsettings"
$original = "C:\SH3Quest\pcvr\steamvr.vrsettings.original"  # the first run's copy, kept
$prerun = "C:\SH3Quest\pcvr\steamvr.vrsettings.prerun"
$runtime = "C:\Program Files (x86)\Steam\steamapps\common\SteamVR\steamxr_win64.json"
$loader = "C:\RACQuest\b\openxr-windows-1.1.63\x64\bin\openxr_loader.dll"
New-Item -ItemType Directory -Force "C:\SH3Quest\pcvr" | Out-Null
if ((Get-Content $settings -Raw) -match '"forcedDriver"') {
    "steamvr.vrsettings still holds a null-driver run's settings: put $original back first"; exit 1
}
if (Get-Process -Name vrserver, vrmonitor, vrcompositor -ErrorAction SilentlyContinue) { "SteamVR is running: not started"; exit 1 }
if (Get-Process -Name sh3, SH3QuestVR -ErrorAction SilentlyContinue) { "the game is running: not started"; exit 1 }
if (-not (Test-Path $runtime)) { "SteamVR's OpenXR runtime is not at $runtime"; exit 1 }
if (-not (Test-Path $original)) { Copy-Item $settings $original }
Copy-Item $settings $prerun -Force

$out = "C:\SH3Quest\pcvr\$Name"
New-Item -ItemType Directory -Force $out | Out-Null
Remove-Item -Force -ErrorAction SilentlyContinue "$out\stdout.txt", "$out\stderr.txt"
# The loader beside the exe, as in the release zip (the build folder has none of its own).
$exeDir = Split-Path -Parent $Exe
$placedLoader = $false
if (-not (Test-Path "$exeDir\openxr_loader.dll")) { Copy-Item $loader "$exeDir\openxr_loader.dll"; $placedLoader = $true }
try {
    $json = Get-Content $settings -Raw | ConvertFrom-Json
    if (-not $json.steamvr) { $json | Add-Member -NotePropertyName steamvr -NotePropertyValue ([pscustomobject]@{}) }
    $json.steamvr | Add-Member -Force -NotePropertyName requireHmd -NotePropertyValue $false
    $json.steamvr | Add-Member -Force -NotePropertyName forcedDriver -NotePropertyValue "null"
    $json.steamvr | Add-Member -Force -NotePropertyName activateMultipleDrivers -NotePropertyValue $true
    $json.steamvr | Add-Member -Force -NotePropertyName startMonitorFromAppLaunch -NotePropertyValue $false
    $json.steamvr | Add-Member -Force -NotePropertyName enableHomeApp -NotePropertyValue $false
    $json | Add-Member -Force -NotePropertyName power -NotePropertyValue ([pscustomobject]@{
        pauseCompositorOnStandby = $false; turnOffScreensTimeout = 86400; turnOffControllersTimeout = 0 })
    $json | Add-Member -Force -NotePropertyName driver_null -NotePropertyValue ([pscustomobject]@{
        enable = $true; serialNumber = "Null Serial Number"; modelNumber = "Null Model Number";
        windowX = 0; windowY = 0; windowWidth = 1280; windowHeight = 720; renderWidth = 1440; renderHeight = 1600;
        secondsFromVsyncToPhotons = 0.1; displayFrequency = 90 })
    $json | ConvertTo-Json -Depth 20 | Set-Content -Path $settings -Encoding utf8

    Remove-Item Env:QUEST_SIM_SCRIPT, Env:QUEST_SIM_OUT, Env:QUEST_SIM_HEADSET -ErrorAction SilentlyContinue
    $env:XR_RUNTIME_JSON = $runtime
    $env:QUEST_PC_SHOTS = $out
    $env:SH3_KEYS = $Keys
    $p = Start-Process -FilePath $Exe -ArgumentList @("`"$Game`"") -PassThru -WorkingDirectory $exeDir `
        -RedirectStandardOutput "$out\stdout.txt" -RedirectStandardError "$out\stderr.txt"
    Start-Sleep -Seconds $Seconds
    $alive = -not $p.HasExited
    if ($alive) { Stop-Process -Id $p.Id -Force }
    "run ${Name}: the game was still running at the end: $alive (exit code $(if ($alive) { 'none' } else { $p.ExitCode }))"
} finally {
    foreach ($process in @("vrmonitor", "vrcompositor", "vrserver", "vrdashboard", "vrwebhelper", "vrstartup")) {
        Get-Process -Name $process -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Seconds 3
    Copy-Item $prerun $settings -Force
    "steamvr.vrsettings put back as it was: " + ((Get-FileHash $settings).Hash -eq (Get-FileHash $prerun).Hash)
    if ($placedLoader) { Remove-Item -Force "$exeDir\openxr_loader.dll" -ErrorAction SilentlyContinue }
}
