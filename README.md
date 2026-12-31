# Command Prompt 2026 for Windows 3.1 / 3.11

A standalone, flicker-free, Windows 11-style Command Prompt (`CMD26.EXE`) and native Win16 GUI installer (`SETUP.EXE`) designed to run on **any stock Windows 3.1, Windows 3.11, or Windows for Workgroups 3.11** installation.

![Command Prompt 2026 Console](screenshots/cmd26_console.png)

## Features

- **Seamless black console** with classic `#C0C0C0` silver-gray fixed-width text
- **Neon DOS Version 1.00 startup banner** and built-in keyboard input (no separate Run box or buttons)
- **Flicker-free blinking cursor** and clean blank line spacing between commands
- **16-entry DOSKEY-style command history** (`Up` / `Down` arrows)
- **Modernized `DIR` command** with `YYYY-MM-DD HH:MM` timestamps, `<DIR>` alignment, right-aligned comma-separated file sizes, free disk space via `_dos_getdiskfree()`, wildcards (`*.exe`), `/W` (wide), and `/B` (bare)
- **Built-in commands:** `DIR`, `CD`, `CLS`, `VER`, `HELP`, `DATE`, `TIME`, `TYPE`, `ECHO`, `MD`/`MKDIR`, `RD`/`RMDIR`, `DEL`/`ERASE`, `SET`/`PATH`, `EXIT`
- **Optional `C:\NEONDOS\` utility bundle:** Includes 16 MIT-licensed DOS 4.0-derived utilities (`ATTRIB`, `CHKDSK`, `COMMAND`, `COMP`, `DEBUG`, `EDLIN`, `FC`, `FIND`, `LABEL`, `MEM`, `MODE`, `MORE`, `SORT`, `TREE`, `XCOPY`) installed to a separate `C:\NEONDOS\` folder so they never overwrite your existing `C:\DOS\` files. *(Note: On MS-DOS 5.0 / 6.22, use `SETVER` if a utility reports `Incorrect DOS version`.)*
- **External command fallback** via `COMMAND.COM` (auto-detects your Windows directory with `GetWindowsDirectory()` and prefers `C:\NEONDOS\` when installed)
- **Zero extra DLL dependencies** — links only against standard Win16 `KRNL286`/`GDI`/`USER` (`libw slibcew`)

| Setup Installer | Modernized `DIR` |
|---|---|
| ![Setup GUI](screenshots/setup_gui.png) | ![DIR Output](screenshots/cmd26_dir.png) |

### Multiple Stacked Instances

![Command Prompt 2026 Stacked Consoles](screenshots/cmd26_stacked.jpg)

## Quick Install (Windows 3.1 / 3.11)

1. Download [`dist/CMD26_SETUP.ZIP`](dist/CMD26_SETUP.ZIP) (~12 KB — fits easily on a single 1.44 MB floppy!).
2. Extract it to a folder on your Windows 3.1 machine.
3. In **Program Manager**, select **File → Run...** and run `SETUP.EXE`.
4. Confirm your Windows directory (auto-detected) and click **Install**.
5. `SETUP.EXE` copies `CMD26.EXE`, optionally adds a **Command Prompt 2026** group via DDE, and launches it immediately.

### DOS Fallback Installer

```bat
INSTALL.BAT C:\WINDOWS
```

### Uninstall

1. Delete the **Command Prompt 2026** group in Program Manager.
2. Delete `CMD26.EXE` from your Windows directory.

## Building from Source

Both `CMD26.EXE` and `SETUP.EXE` are standard 16-bit Windows C programs compiled with Microsoft C/C++ (16-bit) and the Windows 3.1 SDK:

```bat
cl -c -AS -G2sw -Oas -W3 -Zpe src\CMD26.C
link /NOD /NOE CMD26.OBJ, CMD26.EXE, NUL, libw slibcew, src\CMD26.DEF;
rc -31 CMD26.EXE

cl -c -AS -G2sw -Oas -W3 -Zpe src\SETUP.C
link /NOD /NOE SETUP.OBJ, SETUP.EXE, NUL, libw slibcew, src\SETUP.DEF;
rc -31 SETUP.EXE
```

## Notes & License

- **This repository contains only the standalone Command Prompt 2026 and Setup Installer source code and built package** — no Windows 3.1 source code or proprietary system binaries are included.
- Companion **Neon DOS Version 1.00** command-line utilities in our separate OS build were derived from Microsoft's open-source MIT-licensed [MS-DOS v4.0](https://github.com/microsoft/MS-DOS/tree/main/v4.0) release.
- Licensed under the [MIT License](LICENSE).
