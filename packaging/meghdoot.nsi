; Installer for the current user; no administrator rights needed. Run from the repository's folder:
;   makensis packaging\meghdoot.nsi     (expects meghdoot.exe there)
Unicode true
SetCompressor /SOLID lzma
!include "MUI2.nsh"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Meghdoot"
Name "Meghdoot"
OutFile "..\dist\Meghdoot-${VERSION}-windows-x64-setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Meghdoot"
RequestExecutionLevel user
!define MUI_ICON "..\aprs-app\native\meghdoot.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\meghdoot.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section
  SetOutPath "$INSTDIR"
  File "..\meghdoot.exe" "..\README.md"
  File /oname=LICENSE.txt "..\LICENSE"
  File /oname=blood-MIT.txt "licenses\blood-MIT.txt"
  File "..\vcruntime140.dll"
  SetOutPath "$INSTDIR\data"
  File "..\data\world.amap" "..\data\symbols.bin"
  SetOutPath "$INSTDIR"
  CreateShortcut "$SMPROGRAMS\Meghdoot.lnk" "$INSTDIR\meghdoot.exe"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "Meghdoot"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${KEY}" "Publisher" "VU3RAZ"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\meghdoot.exe"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd

; Settings in %APPDATA%\Meghdoot stay.
Section "Uninstall"
  Delete "$SMPROGRAMS\Meghdoot.lnk"
  Delete "$INSTDIR\data\world.amap"
  Delete "$INSTDIR\data\symbols.bin"
  RMDir "$INSTDIR\data"
  Delete "$INSTDIR\meghdoot.exe"
  Delete "$INSTDIR\vcruntime140.dll"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\blood-MIT.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${KEY}"
SectionEnd
