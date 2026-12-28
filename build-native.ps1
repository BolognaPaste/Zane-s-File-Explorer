param([string]$Qt="$PSScriptRoot\.native-sdk\6.8.3\msvc2022_64",[switch]$Run,[switch]$Test,[switch]$Deploy,[switch]$Installer,[ValidateRange(0,1800)][int]$StressSeconds=0)
if ($Installer) { $Deploy=$true }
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
 $crt=Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT" -Directory | Sort-Object FullName -Descending | Select-Object -First 1
 if (!$crt) { throw 'Install the MSVC x64 CRT redistributable files' }
 Copy-Item "$($crt.FullName)\*.dll" -Destination out\ZanesExplorer
 Copy-Item native\licenses -Destination out\ZanesExplorer -Recurse -Force
}
if ($Test) {
 $env:QT_QPA_PLATFORM='offscreen'
 $env:QT_QPA_PLATFORM_PLUGIN_PATH="$Qt\plugins\platforms"
 try {
  $process=Start-Process -FilePath $exe -ArgumentList '--self-test' -PassThru -WindowStyle Hidden
  if (!$process.WaitForExit(60000) -or $process.ExitCode) { throw 'Native tests failed' }
 } finally { Remove-Item Env:\QT_QPA_PLATFORM, Env:\QT_QPA_PLATFORM_PLUGIN_PATH }
}
if ($StressSeconds -gt 0) {
 $seconds=[Math]::Max(10,$StressSeconds)
 $stress=Start-Process -FilePath $exe -ArgumentList '--stress',$seconds -PassThru -WindowStyle Hidden
 if (!$stress.WaitForExit(($seconds+180)*1000) -or $stress.ExitCode) { throw 'Native load test failed. Check out\performance.txt' }
 Get-Content out\performance.txt -Tail 7
}
if ($Installer) {
 $nsis="$env:USERPROFILE\AppData\Local\tauri\NSIS\makensis.exe"
 if (!(Test-Path $nsis)) { $nsis=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'NSIS\makensis.exe' }
 if (!(Test-Path $nsis)) { $nsis='makensis.exe' }
 $dir=(Resolve-Path out\ZanesExplorer).Path
 $manifest=Get-ChildItem -LiteralPath $dir -Recurse | Sort-Object FullName -Descending | ForEach-Object {
  $verb=if ($_.PSIsContainer) {'RMDir'} else {'Delete'}
  $verb+' "$INSTDIR'+$_.FullName.Substring($dir.Length)+'"'
 }
 $manifest | Set-Content -LiteralPath out\installed-files.nsh -Encoding utf8
 & $nsis /V2 native\installer.nsi
 if ($LASTEXITCODE) { throw 'Installer creation failed' }
}
if ($Run) { Start-Process -FilePath $exe }
