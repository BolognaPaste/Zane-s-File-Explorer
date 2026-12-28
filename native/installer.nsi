Unicode true
RequestExecutionLevel user
Name "Zane's File Explorer"
OutFile "..\out\ZanesExplorer-Setup-x64.exe"
InstallDir "$LOCALAPPDATA\Programs\ZanesExplorer"
Icon "..\src-tauri\icons\icon.ico"
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section
  SetOutPath "$INSTDIR"
  File /r "..\out\ZanesExplorer\*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortCut "$SMPROGRAMS\Zane's File Explorer (x64).lnk" "$INSTDIR\ZanesExplorer.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZanesExplorer" "DisplayName" "Zane's File Explorer (x64)"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZanesExplorer" "DisplayVersion" "0.4.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZanesExplorer" "DisplayIcon" "$INSTDIR\ZanesExplorer.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZanesExplorer" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  Delete "$SMPROGRAMS\Zane's File Explorer (x64).lnk"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZanesExplorer"
  !include "..\out\installed-files.nsh"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
