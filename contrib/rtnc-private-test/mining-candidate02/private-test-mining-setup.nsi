; Compile from the candidate folder after RTNCPrivateTestMining.exe has been built.
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
Name "RTNC Private Test Mining Candidate 0.2"
OutFile "RTNC-PrivateTest-Candidate02-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\RTNC-PrivateTest-Candidate02"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  SetShellVarContext current
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "This private-test package requires 64-bit Windows."
    Abort
  ${EndIf}
FunctionEnd

Section "Private-test launcher"
  SetOutPath "$INSTDIR"
  File "RTNCPrivateTestMining.exe"
  File "README-WINDOWS-MINING.txt"
  File "COPYING.txt"
  SetOutPath "$INSTDIR\bin"
  File "bin\rtncd.exe"
  File "bin\rtnc-cli.exe"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateDirectory "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2"
  CreateShortcut "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2\RTNC Private Test.lnk" "$INSTDIR\RTNCPrivateTestMining.exe"
  CreateShortcut "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2\Uninstall.lnk" "$INSTDIR\uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02" "DisplayName" "RTNC Private Test Mining Candidate 0.2"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02" "DisplayVersion" "0.1"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02" "UninstallString" '$\"$INSTDIR\uninstall.exe$\"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02" "NoRepair" 1
SectionEnd

Function un.onInit
  SetShellVarContext current
FunctionEnd

Section "Uninstall"
  MessageBox MB_OKCANCEL "Stop the test node and close its launcher before continuing. Your test data will be preserved." IDOK +2
  Abort
  ClearErrors
  Delete "$INSTDIR\RTNCPrivateTestMining.exe"
  Delete "$INSTDIR\bin\rtncd.exe"
  Delete "$INSTDIR\bin\rtnc-cli.exe"
  IfErrors blocked
  Delete "$INSTDIR\README-WINDOWS-MINING.txt"
  Delete "$INSTDIR\COPYING.txt"
  Delete "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2\RTNC Private Test.lnk"
  Delete "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2\Uninstall.lnk"
  RMDir "$SMPROGRAMS\RTNC Private Test Mining Candidate 0.2"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RTNCPrivateTestCandidate02"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR\bin"
  RMDir "$INSTDIR"
  Goto done
blocked:
  MessageBox MB_OK|MB_ICONSTOP "A program file could not be removed. Close RTNC Private Test, then run uninstall again. Test data has not been removed."
  SetErrorLevel 1
done:
SectionEnd
