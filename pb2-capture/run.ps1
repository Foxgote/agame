param(
    [string]$PB2SwfPath = (Join-Path $env:APPDATA 'data.pb2modlauncher\data\pb2_re34.swf'),
    [string]$PlayerPath = (Join-Path $env:ProgramFiles 'Adobe\Adobe Animate 2023\Players\Release\FlashPlayer.exe'),
    [switch]$BuildOnly
)

$ErrorActionPreference = 'Stop'
$sourceMovie = (Resolve-Path -LiteralPath $PB2SwfPath).Path
& (Join-Path $PSScriptRoot 'build.ps1')
$recorder = Join-Path $PSScriptRoot 'bin\pb2-capture.swf'
$playableMovie = Join-Path $PSScriptRoot 'bin\pb2-offline-capture.swf'
& python (Join-Path $PSScriptRoot 'attach_recorder.py') $sourceMovie $recorder $playableMovie
if ($LASTEXITCODE -ne 0) { throw "Could not attach the recorder to $sourceMovie." }
if ($BuildOnly) { Get-Item -LiteralPath $playableMovie; return }
if (-not (Test-Path -LiteralPath $PlayerPath -PathType Leaf)) { throw "Flash projector not found at $PlayerPath." }
Start-Process -FilePath $PlayerPath -ArgumentList ('"{0}"' -f $playableMovie) -PassThru
