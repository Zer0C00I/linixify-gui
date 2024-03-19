Name "Linixify Linux Installer"
OutFile "linixify.exe"
ShowInstDetails hide
SilentInstall silent
Unicode true
Icon "files\linixify.ico"

Section "Linixify Linux Installer"
    SetOutPath "$TEMP\Linixify"
    File "Release\linixify-gui.exe"
    File /r "files"
    ExecWait '$TEMP\Linixify\linixify-gui.exe'
SectionEnd
