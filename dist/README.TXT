Command Prompt 2026 (Neon DOS Version 1.00) for Windows 3.1 / 3.11
===================================================================

A standalone, flicker-free, Windows 11-style console (CMD26.EXE) and
native Win16 GUI installer (SETUP.EXE) for Windows 3.1 / 3.11.

Features:
- Seamless black console with silver-gray fixed-width text
- Neon DOS Version 1.00 startup banner and built-in keyboard input
- 16-entry DOSKEY-style command history (Up/Down arrows)
- Modernized DIR command with YYYY-MM-DD HH:MM timestamps & commas
- Built-in commands: DIR, CD, CLS, VER, HELP, DATE, TIME, TYPE, ECHO,
  MD/MKDIR, RD/RMDIR, DEL/ERASE, REN, SET/PATH, EXIT
- External command fallback via COMMAND.COM (prefers C:\NEONDOS\)

Optional Neon DOS Tools (C:\NEONDOS\):
- SETUP.EXE can optionally install 16 MIT-licensed DOS 4.0-derived
  utilities into a separate C:\NEONDOS\ folder so your existing
  C:\DOS\ files are never overwritten.
- Note: Classic DOS 4.0 utilities check INT 21h AH=30h. On MS-DOS
  5.0 / 6.22, use SETVER if a tool reports "Incorrect DOS version".
- CMD26.EXE built-in commands work on ANY DOS version with zero issues.

Install (GUI - Recommended):
  1. Unzip all files (including the NEONDOS folder) to a temp folder.
  2. In Program Manager, click File -> Run -> SETUP.EXE
  3. Confirm your Windows directory and click Install.
  4. Choose whether to create a Program Manager icon when prompted.

MIT License - https://github.com/chronic8000/Windows3.x-commandprompt2026
