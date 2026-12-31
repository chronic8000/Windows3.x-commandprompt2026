========================================================================
Command Prompt 2026 (CMD26.EXE) for Windows 3.1 / 3.11
========================================================================

A standalone, flicker-free, Windows 11-style Command Prompt for ANY
stock Windows 3.1, Windows 3.11, or Windows for Workgroups 3.11 PC.

Features:
- Seamless black console with classic #C0C0C0 silver-gray fixed text
- Neon DOS Version 1.00 startup banner and built-in keyboard input
- Flicker-free cursor blinking and blank line between commands
- 16-entry Up/Down command history (DOSKEY-style)
- Modernized DIR (YYYY-MM-DD HH:MM, <DIR>, comma sizes, /W, /B)
- Built-in commands: DIR, CD, CLS, VER, HELP, DATE, TIME, TYPE, ECHO,
  MD/MKDIR, RD/RMDIR, DEL/ERASE, SET/PATH, EXIT
- External MS-DOS command fallback via COMMAND.COM
- Zero extra DLL dependencies (uses standard KRNL286/GDI/USER only)
- Auto-detects Windows directory via GetWindowsDirectory()

Requirements:
- Microsoft Windows 3.1 or 3.11 (Standard or 386 Enhanced Mode)
- ~64 KB free disk space

How to Install (Recommended - Inside Windows 3.1):
1. Copy CMD26.EXE and SETUP.EXE to a folder or floppy disk.
2. In Program Manager, choose File -> Run...
3. Browse to SETUP.EXE and click OK.
4. Confirm your Windows directory (auto-detected) and click Install.
5. SETUP.EXE copies CMD26.EXE and optionally adds a Program Manager
   group called "Command Prompt 2026" and launches it immediately!

How to Install (From DOS):
   INSTALL.BAT [C:\WINDOWS]

How to Uninstall:
1. Delete the "Command Prompt 2026" group in Program Manager.
2. Delete CMD26.EXE from your Windows directory (e.g. C:\WINDOWS).
========================================================================
