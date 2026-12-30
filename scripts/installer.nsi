!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "FileFunc.nsh" ; Needed for ${GetSize}
!include "WinMessages.nsh" ; Needed for ${WM_WININICHANGE}

!define APP_NAME "OpenParEM"
!ifndef APP_VERSION
  !define APP_VERSION "1.0.0" ; Can be overridden via: makensis -DAPP_VERSION=x.y.z
!endif

!define UNINSTALL_EXE "OpenParEM-Uninstall.exe"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_NAME}"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "OpenParEM-${APP_VERSION}-Setup.exe"
InstallDir "$PROGRAMFILES64\OpenParEM"
InstallDirRegKey HKLM "${UNINSTALL_KEY}" "InstallLocation"
RequestExecutionLevel admin ; Required for system PATH, HKLM registry, and MS-MPI

; --- Windows File Properties Metadata (Details Tab) ---
VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "CompanyName" "OpenParEM"
VIAddVersionKey "FileDescription" "${APP_NAME} Installer"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "OpenParEM"

; --- Icon ---
!define MUI_ICON "..\src\OpenParEMg\images\logo2.ico"
!define MUI_UNICON "..\src\OpenParEMg\images\logo2.ico"

; --- Interface Pages ---
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\license_win.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

; Finish Page with Terminal Restart Note & Optional Desktop Shortcut Checkbox
!define MUI_FINISHPAGE_TEXT "${APP_NAME} ${APP_VERSION} has been installed on your computer.$\r$\n$\r$\nNote: Please restart any open Command Prompt, PowerShell, or terminal windows to pick up the updated system PATH.$\r$\n$\r$\nClick Finish to close Setup."
!define MUI_FINISHPAGE_SHOWREADME ""
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Create Desktop Shortcut"
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION CreateDesktopShortcut
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; --- Installer Initialization (Upgrade Check) ---
Function .onInit
  SetRegView 64
  ReadRegStr $R0 HKLM "${UNINSTALL_KEY}" "UninstallString"
  ReadRegStr $R1 HKLM "${UNINSTALL_KEY}" "DisplayVersion"

  ${If} $R0 != ""
    MessageBox MB_YESNOCANCEL|MB_ICONQUESTION \
      "${APP_NAME} (version $R1) is already installed.$\r$\n$\r$\nDo you want to uninstall the existing version before installing ${APP_VERSION}?$\r$\n(Click Yes to uninstall first, No to overwrite in place, or Cancel to exit.)" \
      /SD IDYES IDYES runUninstaller IDNO skipUninstall
    Abort ; User clicked Cancel

    runUninstaller:
      ExecWait '"$R0" _?=$INSTDIR\bin' $R2
      ${If} $R2 != 0
        MessageBox MB_ICONEXCLAMATION "Previous uninstaller exited with code $R2. Continuing installation..."
      ${EndIf}
    skipUninstall:
  ${EndIf}
FunctionEnd

; --- Main Application Section (Mandatory) ---
Section "Application Files" SecApp
  SectionIn RO

  ; License
  SetOutPath "$INSTDIR"
  File "..\LICENSE"

  ; Executables, MinGW DLLs, & Uninstaller (make sure msmpi.dll is NOT in ..\bin)
  SetOutPath "$INSTDIR\bin"
  File "..\bin\OpenParEM2D.exe"
  File "..\bin\OpenParEM3D.exe"
  File "..\bin\OpenParEMg.exe"
  File "..\bin\OpenParEMg_bin.exe"
  File "..\bin\process2D.exe"
  File "..\bin\process3D.exe"
  File "..\bin\builder.exe"
  File "..\bin\*.dll"
  WriteUninstaller "$INSTDIR\bin\${UNINSTALL_EXE}"

  ; Qt Plugins (copied into bin while preserving subfolders like platforms\, styles\, etc.)
  SetOutPath "$INSTDIR\bin"
  File /r "..\plugins\*.*"

  ; Scripts
  SetOutPath "$INSTDIR\scripts"
  File "..\scripts\*.cmd"
  File /r "..\scripts\*.ps1"

  ; Documents
  SetOutPath "$INSTDIR\docs"
  File "..\doc\*.pdf"

  ; Start Menu Shortcuts (System-wide)
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"

  ; Documentation & Uninstall (Start in $INSTDIR)
  SetOutPath "$INSTDIR"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Documentation.lnk" "$INSTDIR\docs"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall.lnk" "$INSTDIR\bin\${UNINSTALL_EXE}"

  ; GUI & Command Prompt (Start in user's OpenParEM home workspace)
  SetOutPath "$PROFILE\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\OpenParEMg.lnk" "$INSTDIR\bin\OpenParEMg.exe"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\OpenParEM Command Prompt.lnk" "$SYSDIR\cmd.exe" '/k "title OpenParEM Command Prompt"' "$SYSDIR\cmd.exe" 0

  ; 1. Add bin and scripts to System PATH (HKLM) and broadcast change
  EnVar::SetHKLM
  EnVar::AddValue "Path" "$INSTDIR\bin"
  EnVar::AddValue "Path" "$INSTDIR\scripts"
  SendMessage ${HWND_BROADCAST} ${WM_WININICHANGE} 0 "STR:Environment" /TIMEOUT=5000

  ; 2. Calculate total installed size in KB ($0)
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2

  ; 3. Register in Windows Installed Apps (64-bit Registry View)
  SetRegView 64
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" "$INSTDIR\bin\${UNINSTALL_EXE}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\bin\OpenParEMg.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "OpenParEM"
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "EstimatedSize" $0
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
SectionEnd

; --- Optional Tutorials Section (Checked by default) ---
Section "Tutorials" SecTutorials
  SetShellVarContext current

  SetOutPath "$PROFILE\${APP_NAME}\tutorials"
  File /r /x *.sh "..\tutorials\*.*"

  ; User-specific Start Menu shortcut to their workspace
  SetOutPath "$PROFILE\${APP_NAME}"
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Workspace (Tutorials & Regression).lnk" "$PROFILE\${APP_NAME}"

  SetShellVarContext all
SectionEnd

; --- Optional Regression Suite Section (Checked by default) ---
Section "Regression Suite" SecRegression
  SetShellVarContext current

  SetOutPath "$PROFILE\${APP_NAME}\regression"
  File /r /x *.sh "..\regression\*.*"

  ; User-specific Start Menu shortcut to their workspace (created if Tutorials wasn't selected)
  SetOutPath "$PROFILE\${APP_NAME}"
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Workspace (Tutorials & Regression).lnk" "$PROFILE\${APP_NAME}"

  SetShellVarContext all
SectionEnd

; --- MS-MPI Runtime Section (Checked by default, skipped if already installed) ---
Section "Microsoft MPI Runtime" SecMPI
  SetRegView 64
  ReadRegStr $0 HKLM "SOFTWARE\Microsoft\MPI" "InstallRoot"

  ${If} $0 != ""
  ${OrIf} ${FileExists} "$SYSDIR\msmpi.dll"
    DetailPrint "Microsoft MPI Runtime is already installed. Skipping..."
  ${Else}
    SetOutPath "$TEMP"
    File "..\external_packages\msmpisetup.exe"
    DetailPrint "Installing Microsoft MPI Runtime..."
    ExecWait '"$TEMP\msmpisetup.exe" -unattend -force' $0
    Delete "$TEMP\msmpisetup.exe"
    ${If} $0 != 0
    ${AndIf} $0 != 3010
      MessageBox MB_ICONEXCLAMATION "MS-MPI installation returned code $0. You may need to install it manually."
    ${EndIf}
  ${EndIf}
SectionEnd

; --- Optional .proj File Association (Unchecked by default to avoid Visual Studio conflicts) ---
Section /o "Associate .proj files with OpenParEMg" SecFileAssoc
  SetRegView 64
  WriteRegStr HKLM "Software\Classes\.proj" "" "OpenParEM.Project"
  WriteRegStr HKLM "Software\Classes\OpenParEM.Project" "" "OpenParEM Project File"
  WriteRegStr HKLM "Software\Classes\OpenParEM.Project\DefaultIcon" "" "$INSTDIR\bin\OpenParEMg.exe,0"
  WriteRegStr HKLM "Software\Classes\OpenParEM.Project\shell\open\command" "" '"$INSTDIR\bin\OpenParEMg.exe" "%1"'
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

; --- Component Descriptions (Shown on hover in Components page) ---
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} "Core OpenParEM executables, GUI, plugins, helper scripts, and PDF documentation (Required)."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecTutorials} "Example tutorial projects installed into your personal user folder ($PROFILE\${APP_NAME}\tutorials)."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecRegression} "Validation and regression test suite installed into your personal user folder ($PROFILE\${APP_NAME}\regression)."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMPI} "Microsoft MPI Runtime required for parallel simulations (skipped automatically if already installed)."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecFileAssoc} "Open .proj files with OpenParEMg when double-clicked in File Explorer (leave unchecked if you use Visual Studio/MSBuild)."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; --- Desktop Shortcut Callback (Triggered from Finish Page) ---
Function CreateDesktopShortcut
  SetShellVarContext current
  SetOutPath "$PROFILE\${APP_NAME}"
  CreateShortcut "$DESKTOP\OpenParEMg.lnk" "$INSTDIR\bin\OpenParEMg.exe"
  SetShellVarContext all
FunctionEnd

; --- Helper Function: Check if any folder/file inside $R0 is locked ---
Function un.CheckDirInUse
  Push $R1
  Push $R2
  Push $R3

  ; $R0 contains the directory path to check
  ${If} ${FileExists} "$R0\*.*"
    ; 1. Test if the root directory itself has an open handle (e.g., terminal CWD)
    ClearErrors
    Rename "$R0" "$R0"
    ${If} ${Errors}
      StrCpy $R9 "1"
      Goto done
    ${EndIf}

    ; 2. Recursively check subdirectories and files
    FindFirst $R1 $R2 "$R0\*.*"
    ${DoWhile} $R2 != ""
      ${If} $R2 != "."
      ${AndIf} $R2 != ".."
        StrCpy $R3 "$R0\$R2"
        ClearErrors
        Rename "$R3" "$R3"
        ${If} ${Errors}
          StrCpy $R9 "1"
          FindClose $R1
          Goto done
        ${EndIf}

        ; If it's a directory, recurse into it
        ${If} ${FileExists} "$R3\*.*"
          Push $R0
          StrCpy $R0 "$R3"
          Call un.CheckDirInUse
          Pop $R0
          ${If} $R9 == "1"
            FindClose $R1
            Goto done
          ${EndIf}
        ${EndIf}
      ${EndIf}
      FindNext $R1 $R2
    ${Loop}
    FindClose $R1
  ${EndIf}

done:
  Pop $R3
  Pop $R2
  Pop $R1
FunctionEnd

; --- Pre-Uninstall Check ---
Function un.onInit
  ; Resolve the parent root folder (...\OpenParEM) from ...\OpenParEM\bin
  GetFullPathName $0 "$INSTDIR\.."

  ; Move uninstaller's own working directory out of $INSTDIR\bin so it doesn't lock itself
  SetOutPath "$TEMP"

  ; Loop until neither directory is locked or the user clicks Cancel
  ${Do}
    StrCpy $R9 "0"

    ; Check system installation folder (bin, scripts, docs, etc.)
    StrCpy $R0 "$0"
    Call un.CheckDirInUse

    ; Check user workspace folder if system folder was clear
    ${If} $R9 == "0"
      SetShellVarContext current
      StrCpy $R0 "$PROFILE\${APP_NAME}"
      Call un.CheckDirInUse
      SetShellVarContext all
    ${EndIf}

    ${If} $R9 == "1"
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Cannot uninstall ${APP_NAME} because a file or folder is currently in use inside $R0. Close any open terminals, File Explorer windows, or OpenParEM programs and click Retry." /SD IDCANCEL IDRETRY continueCheck
      Abort ; User clicked Cancel (or silent uninstall aborted safely)
      continueCheck:
    ${Else}
      ${ExitDo}
    ${EndIf}
  ${Loop}
FunctionEnd

; --- Uninstaller Section ---
Section Uninstall
  ; Resolve the parent root folder (...\OpenParEM) from ...\OpenParEM\bin into $0
  GetFullPathName $0 "$INSTDIR\.."

  ; Move working directory out of the install tree so Windows can delete it cleanly
  SetOutPath "$TEMP"

  ; 1. Remove bin and scripts from System PATH and broadcast change
  EnVar::SetHKLM
  EnVar::DeleteValue "Path" "$0\bin"
  EnVar::DeleteValue "Path" "$0\scripts"
  SendMessage ${HWND_BROADCAST} ${WM_WININICHANGE} 0 "STR:Environment" /TIMEOUT=5000

  ; 2. Remove Installed Apps registry entry & optional .proj file association
  SetRegView 64
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  ReadRegStr $1 HKLM "Software\Classes\.proj" ""
  ${If} $1 == "OpenParEM.Project"
    DeleteRegKey HKLM "Software\Classes\.proj"
  ${EndIf}
  DeleteRegKey HKLM "Software\Classes\OpenParEM.Project"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'

  ; 3. Remove root system installation folder and All-Users Start Menu folder
  RMDir /r "$0"
  RMDir /r "$SMPROGRAMS\${APP_NAME}"

  ; 4. Clean up user-specific Start Menu & Desktop shortcuts, then ask about user workspace
  SetShellVarContext current
  RMDir /r "$SMPROGRAMS\${APP_NAME}"
  Delete "$DESKTOP\OpenParEMg.lnk"

  ${If} ${FileExists} "$PROFILE\${APP_NAME}\*.*"
  ${OrIf} ${FileExists} "$PROFILE\.OpenParEMg"
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "Delete personal ${APP_NAME} workspace and settings in $PROFILE?" /SD IDNO IDYES deleteUserFiles IDNO keepUserFiles
    deleteUserFiles:
      RMDir /r "$PROFILE\${APP_NAME}"
      Delete "$PROFILE\.OpenParEMg"
    keepUserFiles:
  ${EndIf}
  SetShellVarContext all
SectionEnd

