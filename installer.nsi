Unicode true
!include "LogicLib.nsh"
!include "x64.nsh"

Name "FLIXORA"
OutFile "FLIXORA-PC-Setup.exe"
InstallDir "$LOCALAPPDATA\\Programs\\FLIXORA"
InstallDirRegKey HKCU "Software\\FLIXORA" "InstallDir"
RequestExecutionLevel user
ShowInstDetails nevershow
ShowUnInstDetails nevershow

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "Install"
  SetOutPath "$INSTDIR"
  File /oname=FLIXORA-PC-x64.exe "dist\\x64\\FLIXORA-PC.exe"
  File /oname=FLIXORA-PC-x86.exe "dist\\x86\\FLIXORA-PC.exe"

  ${If} ${RunningX64}
    CopyFiles /SILENT "$INSTDIR\\FLIXORA-PC-x64.exe" "$INSTDIR\\FLIXORA-PC.exe"
  ${Else}
    CopyFiles /SILENT "$INSTDIR\\FLIXORA-PC-x86.exe" "$INSTDIR\\FLIXORA-PC.exe"
  ${EndIf}
  Delete "$INSTDIR\\FLIXORA-PC-x64.exe"
  Delete "$INSTDIR\\FLIXORA-PC-x86.exe"

  WriteRegStr HKCU "Software\\FLIXORA" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\\FLIXORA"
  CreateShortcut "$SMPROGRAMS\\FLIXORA\\FLIXORA.lnk" "$INSTDIR\\FLIXORA-PC.exe"
  CreateShortcut "$DESKTOP\\FLIXORA.lnk" "$INSTDIR\\FLIXORA-PC.exe"
  CreateShortcut "$SMPROGRAMS\\FLIXORA\\Uninstall FLIXORA.lnk" "$INSTDIR\\Uninstall.exe"
  ExecShell "open" "$INSTDIR\\FLIXORA-PC.exe"
SectionEnd

Section "Uninstall"
  Delete "$DESKTOP\\FLIXORA.lnk"
  Delete "$SMPROGRAMS\\FLIXORA\\FLIXORA.lnk"
  Delete "$SMPROGRAMS\\FLIXORA\\Uninstall FLIXORA.lnk"
  RMDir "$SMPROGRAMS\\FLIXORA"
  Delete "$INSTDIR\\FLIXORA-PC.exe"
  Delete "$INSTDIR\\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\\FLIXORA"
SectionEnd
