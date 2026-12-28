param([string]$Qt="$PSScriptRoot\.native-sdk\6.8.3\msvc2022_64",[switch]$Run,[switch]$Test,[switch]$Deploy)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if (!(Test-Path "$Qt\bin\windeployqt.exe")) { throw "Qt 6.8 missing. See README.md or supply -Qt" }
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake="$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (!(Test-Path $cmake)) { $cmake='cmake.exe' }
$env:PATH="$Qt\bin;$env:PATH"
& $cmake -S . -B out/build -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$Qt"
if ($LASTEXITCODE) { throw 'Configuration failed' }
& $cmake --build out/build --config Release --parallel 4 -- /nologo /v:minimal
if ($LASTEXITCODE) { throw 'Build failed' }
$exe="$PSScriptRoot\out\build\Release\ZanesExplorer.exe"
if ($Deploy) {
 New-Item -ItemType Directory -Force out\ZanesExplorer | Out-Null
 Copy-Item -LiteralPath $exe -Destination out\ZanesExplorer
 $exe="$PSScriptRoot\out\ZanesExplorer\ZanesExplorer.exe"
 & "$Qt\bin\windeployqt.exe" --release --no-translations --no-opengl-sw --no-compiler-runtime --no-system-d3d-compiler $exe
 if ($LASTEXITCODE) { throw 'Deployment failed' }
}
if ($Test) {
 $env:QT_QPA_PLATFORM='offscreen'
 try {
  $process=Start-Process -FilePath $exe -ArgumentList '--self-test' -PassThru -WindowStyle Hidden
  if (!$process.WaitForExit(60000) -or $process.ExitCode) { throw 'Native tests failed' }
 } finally { Remove-Item Env:\QT_QPA_PLATFORM }
}
if ($Run) { Start-Process -FilePath $exe }
