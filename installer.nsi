Unicode true
!include "LogicLib.nsh"
!include "x64.nsh"

Name "FLIXORA"
OutFile "FLIXORA-PC-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\FLIXORA"
InstallDirRegKey HKCU "Software\FLIXORA" "InstallDir"
RequestExecutionLevel user
ShowInstDetails show
ShowUnInstDetails nevershow
SetCompressor /SOLID lzma

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "Install"
  ; Remove stale shortcuts from any earlier broken installation.
  Delete "$DESKTOP\FLIXORA.lnk"
  Delete "$SMPROGRAMS\FLIXORA\FLIXORA.lnk"

  SetOutPath "$INSTDIR"
  ${If} ${RunningX64}
    File /oname=FLIXORA-PC.exe "dist\x64\FLIXORA-PC.exe"
    File /oname=sparkbox_ffi.dll "dist\x64\sparkbox_ffi.dll"
  ${Else}
    File /oname=FLIXORA-PC.exe "dist\x86\FLIXORA-PC.exe"
    File /oname=sparkbox_ffi.dll "dist\x86\sparkbox_ffi.dll"
  ${EndIf}

  ; Stop installation rather than create a broken shortcut if payload is absent.
  IfFileExists "$INSTDIR\FLIXORA-PC.exe" app_present
    MessageBox MB_ICONSTOP|MB_OK "FLIXORA could not be installed because its application file is missing. Please download the installer again."
    Abort
  app_present:

  WriteRegStr HKCU "Software\FLIXORA" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\FLIXORA"
  CreateShortcut "$SMPROGRAMS\FLIXORA\FLIXORA.lnk" "$INSTDIR\FLIXORA-PC.exe" "" "$INSTDIR\FLIXORA-PC.exe" 0
  CreateShortcut "$DESKTOP\FLIXORA.lnk" "$INSTDIR\FLIXORA-PC.exe" "" "$INSTDIR\FLIXORA-PC.exe" 0
  CreateShortcut "$SMPROGRAMS\FLIXORA\Uninstall FLIXORA.lnk" "$INSTDIR\Uninstall.exe"

  ; Launch only after verifying that the real executable exists.
  Exec '"$INSTDIR\FLIXORA-PC.exe"'
SectionEnd

Section "Uninstall"
  Delete "$DESKTOP\FLIXORA.lnk"
  Delete "$SMPROGRAMS\FLIXORA\FLIXORA.lnk"
  Delete "$SMPROGRAMS\FLIXORA\Uninstall FLIXORA.lnk"
  RMDir "$SMPROGRAMS\FLIXORA"
  Delete "$INSTDIR\FLIXORA-PC.exe"
  Delete "$INSTDIR\sparkbox_ffi.dll"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\FLIXORA"
SectionEnd
