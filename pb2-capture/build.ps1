param([switch]$SmokeTest)
$ErrorActionPreference = 'Stop'

$animateConfig = Join-Path $env:ProgramFiles 'Adobe\Adobe Animate 2023\Common\Configuration\ActionScript 3.0'
$compiler = Join-Path $animateConfig 'bin\mxmlc.jar'
$playerApi = Join-Path $animateConfig 'FP11.4\playerglobal.swc'
$outputDirectory = Join-Path $PSScriptRoot 'bin'
$output = Join-Path $outputDirectory 'pb2-capture.swf'
if ($SmokeTest) { $output = Join-Path $outputDirectory 'pb2-capture-probe.swf' }

foreach ($requiredPath in @($compiler, $playerApi)) {
    if (-not (Test-Path -LiteralPath $requiredPath)) {
        throw "Required Adobe Animate compiler file was not found: $requiredPath"
    }
}

New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null
$source = Join-Path $PSScriptRoot 'PB2Capture.as'
$room = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../main/project/assets/pb2/switchyard.xml'))
$roomLiteral = ConvertTo-Json -Compress -InputObject $room
$roomConstant = 'private static const ROOM_XML:String = ' + $roomLiteral + ';'
Set-Content -LiteralPath (Join-Path $outputDirectory 'switchyard_room.asinc') -Value $roomConstant -Encoding UTF8
$compilerArguments = @(
    '-target-player=11.4',
    '-theme=',
    '-compiler.fonts.local-fonts-snapshot=',
    ("-define=CONFIG::smoke," + $SmokeTest.IsPresent.ToString().ToLowerInvariant()),
    "-library-path+=$playerApi",
    "-output=$output",
    '--',
    $source
)
Push-Location $PSScriptRoot
try {
    & java -jar $compiler @compilerArguments
    if ($LASTEXITCODE -ne 0) {
        throw "ActionScript compilation failed with exit code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}
if (-not (Test-Path -LiteralPath $output)) {
    throw "ActionScript compiler completed without creating $output"
}

Get-Item -LiteralPath $output | Select-Object FullName, Length, LastWriteTime
