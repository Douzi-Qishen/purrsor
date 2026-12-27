Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
Name "Purrsor for Windows"
OutFile "..\dist\Purrsor-1.3.1.4-Windows-x64-Setup.exe"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\Purrsor"
SetCompressor /SOLID lzma
SetCompressorDictSize 16
BrandingText "Purrsor 1.3.1.4  ·  Windows x64"
VIProductVersion "1.3.1.4"
VIAddVersionKey "ProductName" "Purrsor for Windows"
VIAddVersionKey "FileDescription" "Purrsor for Windows Setup"
VIAddVersionKey "LegalCopyright" "CatKit © 2026 Leolty · Windows port © 2026 Douzi-Qishen · MIT"
VIAddVersionKey "FileVersion" "1.3.1.4"
VIAddVersionKey "ProductVersion" "1.3.1.4"
!define MUI_ICON "..\assets\purrsor.ico"
!define MUI_UNICON "..\assets\purrsor.ico"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\Purrsor.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(LaunchApp)"
!define MUI_FINISHPAGE_NOREBOOTSUPPORT
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"
LangString LaunchApp ${LANG_ENGLISH} "Launch Purrsor"
LangString LaunchApp ${LANG_SIMPCHINESE} "启动 Purrsor"
LangString NeedWin ${LANG_ENGLISH} "Purrsor requires 64-bit Windows 10 or later."
LangString NeedWin ${LANG_SIMPCHINESE} "请在 64 位 Windows 10 或更高版本上运行此安装程序。"
LangString BusyApp ${LANG_ENGLISH} "Quit Purrsor using the tray icon, then try again."
LangString BusyApp ${LANG_SIMPCHINESE} "请先右键单击系统托盘中的猫咪图标，选择“退出 Purrsor”，然后重试。"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PurrsorWin"
!macro EnsureClosed
    FindWindow $0 "PurrsorWindowsSettings"
    ${If} $0 != 0
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(BusyApp)" /SD IDOK
        SetErrorLevel 12
        Abort
    ${EndIf}
!macroend
Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP|MB_OK "$(NeedWin)" /SD IDOK
        SetErrorLevel 11
        Abort
    ${EndIf}
    !insertmacro EnsureClosed
FunctionEnd
Function un.onInit
    !insertmacro EnsureClosed
FunctionEnd
Section
    !insertmacro EnsureClosed
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File "..\build\Purrsor.exe"
    File "..\LICENSE"
    File "..\README.txt"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateShortCut "$SMPROGRAMS\Purrsor.lnk" "$INSTDIR\Purrsor.exe"
    WriteRegStr HKCU "${UNKEY}" "DisplayName" "Purrsor for Windows"
    WriteRegStr HKCU "${UNKEY}" "DisplayVersion" "1.3.1.4"
    WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\Purrsor.exe"
    WriteRegStr HKCU "${UNKEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegDWORD HKCU "${UNKEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNKEY}" "NoRepair" 1
SectionEnd
Section "Uninstall"
    !insertmacro EnsureClosed
    SetShellVarContext current
    Delete "$SMPROGRAMS\Purrsor.lnk"
    Delete "$SMSTARTUP\Purrsor for Windows.lnk"
    Delete "$INSTDIR\Purrsor.exe"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\README.txt"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${UNKEY}"
SectionEnd
