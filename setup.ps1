# One-time native build prerequisites. Run from the project directory.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$vswhere=Join-Path ([Environment]::GetFolderPath("ProgramFilesX86")) 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path $vswhere) -or !(& $vswhere -products * -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)) {
    winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
    if ($LASTEXITCODE) { throw 'Install Visual Studio 2022 Desktop development with C++ and CMake, then rerun setup.' }
}
if (!(Test-Path "$env:USERPROFILE\AppData\Local\tauri\NSIS\makensis.exe") -and !(Get-Command makensis.exe -ErrorAction SilentlyContinue) -and !(Test-Path (Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'NSIS\makensis.exe'))) {
    winget install -e --id NSIS.NSIS
}
if (!(Test-Path .native-sdk\6.8.3\msvc2022_64\bin\windeployqt.exe)) {
    if (!(Get-Command py.exe -ErrorAction SilentlyContinue)) { throw 'Install Python 3 with the Python launcher to download Qt, or pass -Qt to build-native.ps1.' }
    py -3 -m venv .native-sdk\venv
    if ($LASTEXITCODE) { throw 'Python 3 is required to bootstrap Qt' }
    & .native-sdk\venv\Scripts\python.exe -m pip install aqtinstall==3.3.0
    if ($LASTEXITCODE) { throw 'Could not install aqt' }
    & .native-sdk\venv\Scripts\aqt.exe install-qt windows desktop 6.8.3 win64_msvc2022_64 -O .native-sdk -m qtmultimedia qtimageformats qtpdf --archives qtbase qttools qtsvg qttranslations qtmultimedia qtimageformats qtpdf
    if ($LASTEXITCODE) { throw 'Qt installation failed' }
}
Write-Host 'Ready. Run powershell -ExecutionPolicy Bypass -File build-native.ps1 -Deploy -Test -Installer'
