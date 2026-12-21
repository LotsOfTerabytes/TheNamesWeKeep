<#
.SYNOPSIS
Launches a packaged Development game with native PSO recording in a fresh temp profile.

.DESCRIPTION
Enter or drive the named route and exit the game normally so the runtime can flush the
recording. The isolated profile is retained for inspection. The route label is diagnostic.
#>
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(Mandatory)]
    [string] $PackagedExe,

    [Parameter(Mandatory)]
    [ValidatePattern('^[A-Za-z0-9_-]{1,64}$')]
    [string] $Route,

    [ValidatePattern('^/Game/[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*$')]
    [string] $Map = '/Game/Maps/L_Bootstrap'
)

$ErrorActionPreference = 'Stop'
$game = Get-Item -LiteralPath $PackagedExe
if ($game -isnot [IO.FileInfo] -or $game.Name -ne 'TheNamesWeKeep.exe') {
    throw 'Supply the packaged Development TheNamesWeKeep.exe.'
}

$temp = Get-Item -LiteralPath ([IO.Path]::GetTempPath())
if ($temp -isnot [IO.DirectoryInfo]) {
    throw 'The Windows temporary directory is unavailable.'
}
for ($directory = $temp; $null -ne $directory; $directory = $directory.Parent) {
    if (($directory.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'The temporary directory must resolve without reparse points.'
    }
}

$profileName = 'TNWK-PSO-' + [Guid]::NewGuid().ToString('N')
$recordingProfile = New-Item -ItemType Directory -Path $temp.FullName -Name $profileName
if ($recordingProfile.Parent.FullName -ine $temp.FullName -or
    ($recordingProfile.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
    (Get-ChildItem -LiteralPath $recordingProfile.FullName -Force | Select-Object -First 1)) {
    throw 'Could not establish a fresh isolated recording profile.'
}

$log = Join-Path $recordingProfile.FullName 'TNWK-PSORecording.log'
$gameArgs = @(
    $Map
    '-dx12'
    '-sm5'
    '-tnwkrecordpso'
    '-psocache'
    '-logPSO'
    "-tnwkpsoroute=$Route"
    "-UserDir=$($recordingProfile.FullName)"
    "-abslog=$log"
)
Write-Host "Recording route $Route in $($recordingProfile.FullName)"
& $game.FullName @gameArgs
$gameExit = $LASTEXITCODE
if ($gameExit -ne 0) {
    throw "The recording game exited with code $gameExit. Log $log"
}

if (!(Test-Path -LiteralPath $log -PathType Leaf) -or
    !(Select-String -LiteralPath $log -SimpleMatch "state=artifact_verified route=$Route " -Quiet)) {
    throw "The game did not verify a recording artifact. Log $log"
}
Write-Host "Find the engine-verified cache and map in $log"
