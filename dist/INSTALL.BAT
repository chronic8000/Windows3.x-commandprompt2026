@echo off
REM Command Prompt 2026 - DOS Fallback Installer for Windows 3.1 / 3.11
set WINDIR_TGT=C:\WINDOWS
if not "%1"=="" set WINDIR_TGT=%1
if not exist %WINDIR_TGT%\WIN.COM goto NO_WIN
echo Installing CMD26.EXE to %WINDIR_TGT%...
copy CMD26.EXE %WINDIR_TGT%\CMD26.EXE >nul
echo Done!
echo Start Windows 3.1 and choose File - Run - CMD26.EXE
echo (Or run SETUP.EXE inside Windows 3.1 to add a Program Manager icon!)
goto END
:NO_WIN
echo Could not find WIN.COM in %WINDIR_TGT%.
echo Usage: INSTALL.BAT [C:\WINDOWS]
:END
