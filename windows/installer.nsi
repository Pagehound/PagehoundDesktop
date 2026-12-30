Unicode True
RequestExecutionLevel user
!include "x64.nsh"
!include "MUI2.nsh"
!define MUI_ICON "${APPICON}"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PagehoundDesktop"

Name "Pagehound"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\Pagehound"
SetCompressor /SOLID lzma
VIProductVersion "${VERSION}.0"
VIAddVersionKey ProductName "Pagehound"
VIAddVersionKey FileDescription "Pagehound Setup (${CPU})"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey LegalCopyright "Copyright 2026 MelonSmasher"

!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\Pagehound.exe"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${IsNative${CPU}}
    MessageBox MB_OK|MB_ICONSTOP "This installer requires Windows for ${CPU}. Download the other Windows installer from Pagehound Releases." /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}
FunctionEnd

Section
  SetShellVarContext current
  SetRegView 64
  SetOutPath "$INSTDIR"
  File /r "${PAYLOAD}\*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\Pagehound.lnk" "$INSTDIR\Pagehound.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "Pagehound"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${KEY}" "Publisher" "Pagehound"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\Pagehound.exe"
  WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  SetRegView 64
  Delete "$INSTDIR\Pagehound.exe"
  IfFileExists "$INSTDIR\Pagehound.exe" 0 +3
    MessageBox MB_OK|MB_ICONSTOP "Close Pagehound and try again." /SD IDOK
    Abort
  Delete "$SMPROGRAMS\Pagehound.lnk"
  DeleteRegKey HKCU "${KEY}"
  Delete "$INSTDIR\SDL2.dll"
  Delete "$INSTDIR\VCRUNTIME140.dll"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\NOTICE"
  Delete "$INSTDIR\PRIVACY.md"
  Delete "$INSTDIR\SDL2-2.32.10-LICENSE.txt"
  RMDir /r "$INSTDIR\assets"
  RMDir /r "$INSTDIR\fixtures"
  RMDir /r "$INSTDIR\llvm-mingw-licenses"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
