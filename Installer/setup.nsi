Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "Sections.nsh"
Name "Chirp Circle"
OutFile "../Builds/Chirp-Setup-v0.2.3.exe"
InstallDir "$LOCALAPPDATA\Programs\ChirpCircle"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define MUI_ICON "..\Application\board.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\ChirpCircle.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
; Quit a running Chirp, tray included: post WM_APP+9 (0x8009), which 0.2.2+ handles, and wait up to 10 s;
; older builds that ignore it are closed with taskkill.
!macro CloseChirp
FindWindow $0 "Chirp Circle"
StrCmp $0 0 +8
System::Call 'user32::PostMessageW(p r0, i 0x8009, p 0, p 0)'
StrCpy $1 0
Sleep 250
FindWindow $0 "Chirp Circle"
StrCmp $0 0 +3
IntOp $1 $1 + 1
IntCmp $1 40 0 -4 0
nsExec::Exec 'taskkill /F /IM ChirpCircle.exe'
Sleep 500
!macroend
!define reg "Software\Microsoft\Windows\CurrentVersion\Uninstall\ChirpCircle"
Section "Chirp Circle" core
SectionIn RO
!insertmacro CloseChirp
SetOutPath "$INSTDIR"
File "..\Application\ChirpCircle.exe"
File "..\Application\*.wav"
File "..\Application\LICENSES.txt"
WriteUninstaller "$INSTDIR\Uninstall.exe"
CreateShortcut "$SMPROGRAMS\Chirp Circle.lnk" "$INSTDIR\ChirpCircle.exe"
WriteRegStr HKCU "${reg}" "DisplayName" "Chirp Circle"
WriteRegStr HKCU "${reg}" "DisplayVersion" "0.2.3"
WriteRegStr HKCU "${reg}" "DisplayIcon" "$INSTDIR\ChirpCircle.exe"
WriteRegStr HKCU "${reg}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section "Desktop shortcut" desktop
CreateShortcut "$DESKTOP\Chirp Circle.lnk" "$INSTDIR\ChirpCircle.exe"
SectionEnd
Section /o "Start with Windows" startup
CreateShortcut "$SMSTARTUP\Chirp Circle.lnk" "$INSTDIR\ChirpCircle.exe"
SectionEnd
Section "Uninstall"
!insertmacro CloseChirp
Delete "$INSTDIR\LICENSES.txt"
Delete "$INSTDIR\ChirpCircle.exe"
Delete "$INSTDIR\pop.wav"
Delete "$INSTDIR\bell.wav"
Delete "$INSTDIR\arcade.wav"
Delete "$INSTDIR\laser.wav"
Delete "$INSTDIR\orbit.wav"
Delete "$INSTDIR\drop.wav"
Delete "$INSTDIR\Uninstall.exe"
Delete "$SMPROGRAMS\Chirp Circle.lnk"
Delete "$DESKTOP\Chirp Circle.lnk"
Delete "$SMSTARTUP\Chirp Circle.lnk"
DeleteRegKey HKCU "${reg}"
RMDir "$INSTDIR"
SectionEnd

