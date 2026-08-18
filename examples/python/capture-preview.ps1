$exe = Join-Path $PSScriptRoot "build\bin\python.exe"
$out = Join-Path $PSScriptRoot "img\preview.png"
$work = Split-Path $exe
if (-not (Test-Path $exe)) { throw "Build the hero first under $PSScriptRoot\build" }

$ws = Join-Path $work "data\user\workspaces"
Remove-Item (Join-Path $ws "imgui.ini") -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $ws "Standard.ini") -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $ws "current.json") -Force -ErrorAction SilentlyContinue

New-Item -ItemType Directory -Path (Split-Path $out) -Force | Out-Null
$proc = Start-Process -FilePath $exe -ArgumentList "--screenshot=$out" -WorkingDirectory $work -PassThru -Wait
if ($proc.ExitCode -ne 0) { throw "python --screenshot failed: $($proc.ExitCode)" }
if (-not (Test-Path $out)) { throw "screenshot did not write $out" }
Write-Output "Saved $out"
