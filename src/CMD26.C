/*
 * CMD26.C - Windows 11-style Command Prompt for Windows 3.1
 * Single seamless black console surface, classic #C0C0C0 silver-gray text,
 * MS-DOS 4.00 startup splash, built-in keyboard input (no Run box/buttons!),
 * and real MS-DOS command execution via C:\DOS\ utilities / COMMAND.COM.
 */
#include <windows.h>
#include <dos.h>
#include <direct.h>
#include <string.h>
#include <stdlib.h>

#define BUF_MAX    8192
#define LINE_MAX   256
#define HIST_MAX   16
#define ID_TIMER   1

static HWND  hMain = NULL;
static HFONT hFont = NULL;
static char  szBuf[BUF_MAX];
static int   nBufLen = 0;
static char  szLine[LINE_MAX];
static int   nLineLen = 0;
static char  szHist[HIST_MAX][LINE_MAX];
static int   nHistCnt = 0;
static int   nHistPos = 0;
static char  szCwd[128] = "C:\\WINDOWS";
static char  szOutFile[160] = "C:\\WINDOWS\\CMD26.OUT";
static int   nCharW = 8, nCharH = 15;
static int   nCurX = 4, nCurY = 4;
static int   bCaretOn = 1;
static int   bWaiting = 0;
static int   nWaitTicks = 0;
static int   nScrollOff = 0;
static COLORREF cBgCol = RGB(0, 0, 0);
static COLORREF cFgCol = RGB(192, 192, 192);
static char  szTabBase[64] = "";
static char  szTabPrefix[LINE_MAX] = "";
static int   nTabIdx = 0;

static COLORREF DosColor(char ch)
{
    static const COLORREF pal[16] = {
        RGB(0,0,0),       RGB(0,0,128),     RGB(0,128,0),     RGB(0,128,128),
        RGB(128,0,0),     RGB(128,0,128),   RGB(128,128,0),   RGB(192,192,192),
        RGB(128,128,128), RGB(0,0,255),     RGB(0,255,0),     RGB(0,255,255),
        RGB(255,0,0),     RGB(255,0,255),   RGB(255,255,0),   RGB(255,255,255)
    };
    if (ch >= '0' && ch <= '9') return pal[ch - '0'];
    if (ch >= 'a' && ch <= 'f') return pal[10 + ch - 'a'];
    if (ch >= 'A' && ch <= 'F') return pal[10 + ch - 'A'];
    return pal[7];
}

static void UpdateWinTitle(void)
{
    char t[160];
    if (hMain) {
        wsprintf(t, "Command Prompt - %s", (LPSTR)szCwd);
        SetWindowText(hMain, t);
    }
}

static void DoTabComplete(void)
{
    struct find_t ft;
    int lastSpace = -1, i, match = 0, total = 0;
    char prefix[64], pat[80], chosen[64];

    chosen[0] = '\0';
    for (i = 0; szLine[i]; i++) {
        if (szLine[i] == ' ' || szLine[i] == '\t') lastSpace = i;
    }

    if (szTabBase[0] == '\0') {
        if (lastSpace >= 0) {
            memcpy(szTabPrefix, szLine, lastSpace + 1);
            szTabPrefix[lastSpace + 1] = '\0';
            lstrcpy(szTabBase, szLine + lastSpace + 1);
        } else {
            szTabPrefix[0] = '\0';
            lstrcpy(szTabBase, szLine);
        }
        nTabIdx = 0;
    }

    lstrcpy(prefix, szTabBase);
    wsprintf(pat, "%s*", (LPSTR)prefix);

    /* Count matches */
    if (_dos_findfirst(pat, _A_NORMAL | _A_SUBDIR | _A_RDONLY, &ft) == 0) {
        do {
            if (lstrcmp(ft.name, ".") == 0 || lstrcmp(ft.name, "..") == 0) continue;
            total++;
        } while (_dos_findnext(&ft) == 0);
    }
    if (total == 0) return;

    if (nTabIdx >= total) nTabIdx = 0;
    match = 0;
    if (_dos_findfirst(pat, _A_NORMAL | _A_SUBDIR | _A_RDONLY, &ft) == 0) {
        do {
            if (lstrcmp(ft.name, ".") == 0 || lstrcmp(ft.name, "..") == 0) continue;
            if (match == nTabIdx) {
                lstrcpy(chosen, ft.name);
                break;
            }
            match++;
        } while (_dos_findnext(&ft) == 0);
    }
    if (chosen[0]) {
        wsprintf(szLine, "%s%s", (LPSTR)szTabPrefix, (LPSTR)chosen);
        nLineLen = lstrlen(szLine);
        nTabIdx++;
    }
}

static void PasteClipboard(HWND hwnd)
{
    HGLOBAL hMem;
    LPSTR lp;
    int i;
    if (!OpenClipboard(hwnd)) return;
    hMem = GetClipboardData(CF_TEXT);
    if (hMem) {
        lp = (LPSTR)GlobalLock(hMem);
        if (lp) {
            for (i = 0; lp[i] && nLineLen < LINE_MAX - 1; i++) {
                char c = lp[i];
                if (c == '\r' || c == '\n') break;
                if ((unsigned char)c >= 32) {
                    szLine[nLineLen++] = c;
                    szLine[nLineLen] = '\0';
                }
            }
            GlobalUnlock(hMem);
        }
    }
    CloseClipboard();
}

static void PushStr(const char *s)
{
    int len = lstrlen(s);
    if (nBufLen + len >= BUF_MAX - 1) {
        int drop = BUF_MAX / 2;
        if (drop > nBufLen) drop = nBufLen;
        memmove(szBuf, szBuf + drop, nBufLen - drop);
        nBufLen -= drop;
        szBuf[nBufLen] = '\0';
    }
    memcpy(szBuf + nBufLen, s, len);
    nBufLen += len;
    szBuf[nBufLen] = '\0';
}

static void PushLine(const char *s)
{
    PushStr(s);
    PushStr("\n");
}

static void PushPrompt(void)
{
    nScrollOff = 0;
    szTabBase[0] = '\0';
    PushStr(szCwd);
    PushStr(">");
    UpdateWinTitle();
}

static void DrawCursorOnly(HWND hwnd, int show)
{
    HDC hdc;
    RECT crc;
    HBRUSH hBr;
    if (!hwnd || nScrollOff > 0) return;
    hdc = GetDC(hwnd);
    if (!hdc) return;
    crc.left = nCurX;
    crc.top = nCurY + nCharH - 4;
    crc.right = nCurX + nCharW;
    crc.bottom = nCurY + nCharH - 2;
    hBr = CreateSolidBrush(show ? cFgCol : cBgCol);
    FillRect(hdc, &crc, hBr);
    DeleteObject(hBr);
    ReleaseDC(hwnd, hdc);
}

static void ClearConsole(void)
{
    szBuf[0] = '\0';
    nBufLen = 0;
}

static void Redraw(void)
{
    if (hMain) InvalidateRect(hMain, NULL, FALSE);
}

static void CheckDosOutput(void)
{
    OFSTRUCT of;
    HFILE hf = OpenFile(szOutFile, &of, OF_READ);
    if (hf != HFILE_ERROR) {
        char tmp[1024];
        int n = _lread(hf, tmp, sizeof(tmp) - 1);
        _lclose(hf);
        if (n > 0) {
            int i;
            for (i = 0; i < n; i++) {
                char c = tmp[i];
                if (c == '\r') continue;
                if (nBufLen >= BUF_MAX - 2) {
                    int drop = BUF_MAX / 2;
                    memmove(szBuf, szBuf + drop, nBufLen - drop);
                    nBufLen -= drop;
                }
                szBuf[nBufLen++] = c;
            }
            szBuf[nBufLen] = '\0';
        }
        OpenFile(szOutFile, &of, OF_DELETE);
        bWaiting = 0;
        PushLine("");
        PushPrompt();
        Redraw();
    } else if (++nWaitTicks > 12) {
        /* Timeout waiting for output file */
        bWaiting = 0;
        PushLine("");
        PushPrompt();
        Redraw();
    }
}

static void FormatCommas(unsigned long val, char *out)
{
    char tmp[32];
    int len = 0, i, j = 0;
    if (val == 0) {
        out[0] = '0';
        out[1] = '\0';
        return;
    }
    while (val > 0) {
        tmp[len++] = (char)('0' + (val % 10));
        val /= 10;
    }
    for (i = len - 1; i >= 0; i--) {
        out[j++] = tmp[i];
        if (i > 0 && (i % 3) == 0) out[j++] = ',';
    }
    out[j] = '\0';
}

static void DoDirCommand(const char *args)
{
    struct find_t ft;
    struct diskfree_t df;
    char pattern[128] = "*.*";
    char out[256], szSize[32], szTotal[32], szFree[32], wideLine[128];
    int bWide = 0, bBare = 0, wideCol = 0;
    int rc, files = 0, dirs = 0, shown = 0;
    unsigned long totalBytes = 0;
    unsigned long freeBytes = 0;
    unsigned curDrive = 3;
    const char *p = args;

    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '/') {
            p++;
            if (*p == 'w' || *p == 'W') bWide = 1;
            else if (*p == 'b' || *p == 'B') bBare = 1;
            while (*p && *p != ' ') p++;
        } else {
            int k = 0;
            while (*p && *p != ' ' && k < (int)sizeof(pattern) - 1)
                pattern[k++] = *p++;
            pattern[k] = '\0';
        }
    }

    if (!bBare) {
        wsprintf(out, " Volume in drive %c is WIN31_2026", szCwd[0]);
        PushLine(out);
        wsprintf(out, " Directory of %s", (LPSTR)szCwd);
        PushLine(out);
        PushLine("");
    }

    wideLine[0] = '\0';
    rc = _dos_findfirst(pattern, _A_NORMAL | _A_SUBDIR | _A_RDONLY, &ft);
    if (rc != 0) {
        PushLine("File Not Found");
        PushLine("");
        return;
    }

    while (rc == 0) {
        if (bBare) {
            PushLine(ft.name);
        } else if (bWide) {
            char cell[24];
            if (ft.attrib & _A_SUBDIR)
                wsprintf(cell, "[%-12s]  ", (LPSTR)ft.name);
            else
                wsprintf(cell, "%-14s  ", (LPSTR)ft.name);
            if (wideCol == 0) wideLine[0] = '\0';
            lstrcat(wideLine, cell);
            wideCol++;
            if (wideCol >= 4) {
                PushLine(wideLine);
                wideLine[0] = '\0';
                wideCol = 0;
            }
        } else if (shown < 120) {
            unsigned yr  = 1980 + ((ft.wr_date >> 9) & 0x7F);
            unsigned mon = (ft.wr_date >> 5) & 0x0F;
            unsigned day = ft.wr_date & 0x1F;
            unsigned hr  = (ft.wr_time >> 11) & 0x1F;
            unsigned min = (ft.wr_time >> 5) & 0x3F;
            if (ft.attrib & _A_SUBDIR) {
                wsprintf(out, "%04u-%02u-%02u  %02u:%02u    <DIR>          %s",
                    yr, mon, day, hr, min, (LPSTR)ft.name);
            } else {
                FormatCommas((unsigned long)ft.size, szSize);
                wsprintf(out, "%04u-%02u-%02u  %02u:%02u %14s  %s",
                    yr, mon, day, hr, min, (LPSTR)szSize, (LPSTR)ft.name);
            }
            PushLine(out);
            shown++;
        }

        if (ft.attrib & _A_SUBDIR) {
            dirs++;
        } else {
            files++;
            totalBytes += (unsigned long)ft.size;
        }
        rc = _dos_findnext(&ft);
    }

    if (bWide && wideCol > 0)
        PushLine(wideLine);

    if (!bBare) {
        if (!bWide && (files + dirs) > shown) {
            wsprintf(out, "  ... (%d more entries; use DIR /W for wide listing)", (files + dirs) - shown);
            PushLine(out);
        }
        FormatCommas(totalBytes, szTotal);
        wsprintf(out, "%16d File(s) %14s bytes", files, (LPSTR)szTotal);
        PushLine(out);

        if (szCwd[0] >= 'A' && szCwd[0] <= 'Z')
            curDrive = (unsigned)(szCwd[0] - 'A' + 1);
        if (_dos_getdiskfree(curDrive, &df) == 0) {
            freeBytes = (unsigned long)df.avail_clusters *
                        (unsigned long)df.sectors_per_cluster *
                        (unsigned long)df.bytes_per_sector;
            FormatCommas(freeBytes, szFree);
            wsprintf(out, "%16d Dir(s)  %14s bytes free", dirs, (LPSTR)szFree);
        } else {
            wsprintf(out, "%16d Dir(s)", dirs);
        }
        PushLine(out);
        PushLine("");
    }
}

static void ExecExternal(const char *cmd);

static void ExecCommand(HWND hwnd, const char *raw)
{
    char cmd[LINE_MAX], low[LINE_MAX], out[256];
    int i;
    while (*raw == ' ') raw++;
    lstrcpy(cmd, raw);
    for (i = 0; cmd[i]; i++) {
        char c = cmd[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        low[i] = c;
    }
    low[i] = '\0';

    if (cmd[0] == '\0') {
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "cls") == 0 || lstrcmp(low, "clear") == 0) {
        ClearConsole();
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "pwd") == 0) {
        PushLine("");
        PushLine(szCwd);
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "sysinfo") == 0 || lstrcmp(low, "uname") == 0) {
        DWORD wf = GetWinFlags();
        DWORD freeKB = GetFreeSpace(0) / 1024UL;
        PushLine("");
        PushLine("Neon DOS Version 1.00 (2026)  |  Neon Windows 2026");
        wsprintf(out, "Mode: %s", (LPSTR)((wf & WF_ENHANCED) ? "386 Enhanced (KRNL386 + WIN386)" : "Standard (KRNL286)"));
        PushLine(out);
        wsprintf(out, "Display: %dx%d  |  Free Memory: %lu KB",
                 GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), freeKB);
        PushLine(out);
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "color") == 0) {
        cBgCol = RGB(0, 0, 0);
        cFgCol = RGB(192, 192, 192);
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "color ", 6) == 0) {
        const char *arg = cmd + 6;
        while (*arg == ' ') arg++;
        if (arg[0] && arg[1]) {
            cBgCol = DosColor(arg[0]);
            cFgCol = DosColor(arg[1]);
        } else if (arg[0]) {
            cFgCol = DosColor(arg[0]);
        }
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "ls") == 0 || lstrcmp(low, "ll") == 0) {
        ExecCommand(hwnd, "dir");
        return;
    }
    if (_fstrncmp(low, "cat ", 4) == 0) {
        wsprintf(out, "type %s", (LPSTR)(cmd + 4));
        ExecCommand(hwnd, out);
        return;
    }
    if (_fstrncmp(low, "rm ", 3) == 0) {
        wsprintf(out, "del %s", (LPSTR)(cmd + 3));
        ExecCommand(hwnd, out);
        return;
    }
    if (_fstrncmp(low, "touch ", 6) == 0) {
        OFSTRUCT of;
        HFILE hf;
        const char *arg = cmd + 6;
        while (*arg == ' ') arg++;
        hf = OpenFile(arg, &of, OF_EXIST);
        if (hf == HFILE_ERROR) {
            hf = OpenFile(arg, &of, OF_CREATE | OF_WRITE);
            if (hf != HFILE_ERROR) _lclose(hf);
        }
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "exit") == 0) {
        PostMessage(hwnd, WM_CLOSE, 0, 0L);
        return;
    }
    if (lstrcmp(low, "ver") == 0) {
        PushLine("");
        PushLine("Neon DOS Version 1.00 (2026)");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "help") == 0) {
        PushLine("");
        PushLine("Neon DOS Version 1.00 Built-in Commands:");
        PushLine("  DIR, CD, CLS, VER, HELP, DATE, TIME, TYPE, ECHO");
        PushLine("  MD/MKDIR, RD/RMDIR, DEL, REN, SET, PATH, EXIT");
        PushLine("  [Up/Down] Command History  [Esc] Clear Line  [Ctrl+L] CLS");
        PushLine("Neon DOS / C:\\NEONDOS Utilities:");
        PushLine("  ATTRIB, CHKDSK, COMMAND, COMP, DEBUG, EDLIN, FC, FIND");
        PushLine("  LABEL, MEM, MODE, MORE, SORT, TREE, XCOPY");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "date") == 0) {
        struct dosdate_t d;
        _dos_getdate(&d);
        wsprintf(out, "Current date is %04d-%02d-%02d", (int)d.year, (int)d.month, (int)d.day);
        PushLine(out);
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "time") == 0) {
        struct dostime_t t;
        _dos_gettime(&t);
        wsprintf(out, "Current time is %02d:%02d:%02d.%02d", (int)t.hour, (int)t.minute, (int)t.second, (int)t.hsecond);
        PushLine(out);
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "echo ", 5) == 0) {
        PushLine(cmd + 5);
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "echo") == 0) {
        PushLine("ECHO is on");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "md ", 3) == 0 || _fstrncmp(low, "mkdir ", 6) == 0) {
        const char *arg = (low[1] == 'd') ? cmd + 3 : cmd + 6;
        while (*arg == ' ') arg++;
        if (mkdir(arg) != 0) PushLine("Unable to create directory");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "rd ", 3) == 0 || _fstrncmp(low, "rmdir ", 6) == 0) {
        const char *arg = (low[1] == 'd') ? cmd + 3 : cmd + 6;
        while (*arg == ' ') arg++;
        if (rmdir(arg) != 0) PushLine("Invalid path, not directory, or directory not empty");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "del ", 4) == 0 || _fstrncmp(low, "erase ", 6) == 0) {
        const char *arg = (low[0] == 'd') ? cmd + 4 : cmd + 6;
        OFSTRUCT of;
        while (*arg == ' ') arg++;
        if (OpenFile(arg, &of, OF_DELETE) == HFILE_ERROR)
            PushLine("File not found");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "path") == 0 || lstrcmp(low, "set") == 0) {
        char *p = getenv("PATH");
        if (p) {
            wsprintf(out, "PATH=%s", (LPSTR)p);
            PushLine(out);
        } else {
            PushLine("PATH=C:\\DOS;C:\\WINDOWS;C:\\WINDOWS\\SYSTEM");
        }
        PushLine("COMSPEC=C:\\DOS\\COMMAND.COM");
        PushLine("VER=Neon DOS 1.00");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "cd ", 3) == 0 || _fstrncmp(low, "chdir ", 6) == 0) {
        const char *arg = (low[1] == 'd') ? cmd + 3 : cmd + 6;
        while (*arg == ' ') arg++;
        if (chdir(arg) == 0) {
            getcwd(szCwd, sizeof(szCwd) - 1);
            strupr(szCwd);
        } else {
            PushLine("Invalid directory");
        }
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (low[1] == ':' && low[2] == '\0') {
        char drv = low[0];
        if (drv >= 'a' && drv <= 'z') {
            unsigned total;
            _dos_setdrive((unsigned)(drv - 'a' + 1), &total);
            getcwd(szCwd, sizeof(szCwd) - 1);
            strupr(szCwd);
        }
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }
    if (lstrcmp(low, "dir") == 0 || _fstrncmp(low, "dir ", 4) == 0 || _fstrncmp(low, "dir/", 4) == 0) {
        DoDirCommand((lstrcmp(low, "dir") == 0) ? "" : cmd + 3);
        PushPrompt();
        Redraw();
        return;
    }
    if (_fstrncmp(low, "type ", 5) == 0) {
        OFSTRUCT of;
        HFILE hf = OpenFile(cmd + 5, &of, OF_READ);
        if (hf == HFILE_ERROR) {
            PushLine("File not found");
        } else {
            char tmp[1024];
            int n = _lread(hf, tmp, sizeof(tmp) - 1);
            _lclose(hf);
            if (n > 0) {
                for (i = 0; i < n; i++) {
                    if (tmp[i] == '\r') continue;
                    if (nBufLen >= BUF_MAX - 2) break;
                    szBuf[nBufLen++] = tmp[i];
                }
                szBuf[nBufLen] = '\0';
                PushStr("\n");
            }
        }
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }

    ExecExternal(cmd);
}

static int FileExistsExact(const char *path)
{
    OFSTRUCT of;
    return (OpenFile(path, &of, OF_EXIST) != HFILE_ERROR);
}

/* Return 1 if path is a Windows 16-bit NE executable (so we NEVER spawn COMMAND.COM!) */
static int IsWin16NE(const char *path)
{
    OFSTRUCT of;
    HFILE hf;
    BYTE mz[0x40];
    WORD neOff;
    BYTE sig[2];

    hf = OpenFile(path, &of, OF_READ | OF_SHARE_DENY_NONE);
    if (hf == HFILE_ERROR) return 0;
    if (_lread(hf, mz, sizeof(mz)) != sizeof(mz) || mz[0] != 'M' || mz[1] != 'Z') {
        _lclose(hf);
        return 0;
    }
    neOff = *(WORD *)(mz + 0x3C);
    if (neOff < 0x40) {
        _lclose(hf);
        return 0;
    }
    _llseek(hf, (LONG)neOff, 0);
    sig[0] = sig[1] = 0;
    _lread(hf, sig, 2);
    _lclose(hf);
    return (sig[0] == 'N' && sig[1] == 'E');
}

/* Search current dir + C:\NEONDOS + PATH + C:\WINDOWS for .COM/.EXE/.BAT */
static int FindCommandPath(const char *word, char *outPath)
{
    static const char *exts[4] = { "", ".COM", ".EXE", ".BAT" };
    char searchDirs[12][80];
    int nDirs = 0, d, e, hasExt = 0, i;
    const char *pEnv;
    char winDir[80];

    for (i = 0; word[i]; i++) {
        if (word[i] == '.') hasExt = 1;
    }

    /* If user gave an explicit path (contains \ or :), check it directly */
    for (i = 0; word[i]; i++) {
        if (word[i] == '\\' || word[i] == '/' || word[i] == ':') {
            for (e = (hasExt ? 0 : 1); e < (hasExt ? 1 : 4); e++) {
                wsprintf(outPath, "%s%s", (LPSTR)word, (LPSTR)exts[e]);
                if (FileExistsExact(outPath)) return 1;
            }
            return 0;
        }
    }

    /* Current directory first */
    searchDirs[nDirs++][0] = '\0';
    /* Prefer C:\NEONDOS\ */
    lstrcpy(searchDirs[nDirs++], "C:\\NEONDOS\\");
    /* Windows directory */
    if (GetWindowsDirectory(winDir, sizeof(winDir) - 2) > 0) {
        int wl = lstrlen(winDir);
        if (wl > 0 && winDir[wl - 1] != '\\') {
            winDir[wl] = '\\'; winDir[wl + 1] = '\0';
        }
        lstrcpy(searchDirs[nDirs++], winDir);
    }
    /* Parse PATH environment variable */
    pEnv = getenv("PATH");
    if (pEnv) {
        while (*pEnv && nDirs < 11) {
            int j = 0;
            while (*pEnv && *pEnv != ';' && j < 76) {
                searchDirs[nDirs][j++] = *pEnv++;
            }
            if (*pEnv == ';') pEnv++;
            if (j > 0) {
                if (searchDirs[nDirs][j - 1] != '\\') searchDirs[nDirs][j++] = '\\';
                searchDirs[nDirs][j] = '\0';
                nDirs++;
            }
        }
    }
    if (nDirs < 12) lstrcpy(searchDirs[nDirs++], "C:\\DOS\\");

    for (d = 0; d < nDirs; d++) {
        for (e = (hasExt ? 0 : 1); e < (hasExt ? 1 : 4); e++) {
            wsprintf(outPath, "%s%s%s", (LPSTR)searchDirs[d], (LPSTR)word, (LPSTR)exts[e]);
            if (FileExistsExact(outPath)) return 1;
        }
    }
    return 0;
}

static void ExecExternal(const char *cmd)
{
    OFSTRUCT of;
    char word[64], found[144], runCmd[320];
    const char *cp = cmd;
    const char *args = "";
    int wi = 0;
    UINT r;

    while (*cp && *cp != ' ' && *cp != '\t' && wi < 62) word[wi++] = *cp++;
    word[wi] = '\0';
    while (*cp == ' ' || *cp == '\t') cp++;
    args = cp;

    if (!FindCommandPath(word, found)) {
        PushLine("Bad command or file name");
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }

    /* Windows GUI app? Launch directly — ZERO DOS box or screen flicker! */
    if (IsWin16NE(found)) {
        if (args[0]) wsprintf(runCmd, "%s %s", (LPSTR)found, (LPSTR)args);
        else lstrcpy(runCmd, found);
        r = WinExec(runCmd, SW_SHOWNORMAL);
        if (r < 32) {
            PushLine("Bad command or file name");
        }
        PushLine("");
        PushPrompt();
        Redraw();
        return;
    }

    /* Real DOS .COM/.EXE/.BAT -> run with stdout redirected */
    OpenFile(szOutFile, &of, OF_DELETE);
    if (args[0])
        wsprintf(runCmd, "COMMAND.COM /C %s %s > %s", (LPSTR)found, (LPSTR)args, (LPSTR)szOutFile);
    else
        wsprintf(runCmd, "COMMAND.COM /C %s > %s", (LPSTR)found, (LPSTR)szOutFile);
    r = WinExec(runCmd, SW_HIDE);
    if (r >= 32) {
        bWaiting = 1;
        nWaitTicks = 0;
        Redraw();
        return;
    }
    PushLine("Bad command or file name");
    PushLine("");
    PushPrompt();
    Redraw();
}

static void ExecExternal_unused(const char *cmd, char *out)
{
    /* kept empty only to anchor edit cleanly */
    (void)cmd; (void)out;
}

static void PaintConsole(HWND hwnd, HDC hdc)
{
    RECT rc;
    HBRUSH hBg;
    HFONT hOld;
    int maxLines, y, totalLines, startLine, curLine, i, start, len, cx = 4, cy = 4;
    static char full[BUF_MAX + LINE_MAX + 2];
    int fullLen;

    GetClientRect(hwnd, &rc);
    hBg = CreateSolidBrush(cBgCol);

    hOld = (HFONT)SelectObject(hdc, hFont ? hFont : GetStockObject(OEM_FIXED_FONT));
    SetBkMode(hdc, OPAQUE);
    SetBkColor(hdc, cBgCol);
    SetTextColor(hdc, cFgCol);

    lstrcpy(full, szBuf);
    lstrcat(full, szLine);
    fullLen = lstrlen(full);

    /* Count lines */
    totalLines = 1;
    for (i = 0; i < fullLen; i++)
        if (full[i] == '\n') totalLines++;

    maxLines = (rc.bottom - 8) / nCharH;
    if (maxLines < 1) maxLines = 1;
    if (nScrollOff > totalLines - maxLines) nScrollOff = totalLines - maxLines;
    if (nScrollOff < 0) nScrollOff = 0;
    startLine = (totalLines > maxLines) ? (totalLines - maxLines - nScrollOff) : 0;

    /* Clear small left/top margins once */
    {
        RECT mrc;
        mrc.left = 0; mrc.top = 0; mrc.right = 4; mrc.bottom = rc.bottom;
        FillRect(hdc, &mrc, hBg);
        mrc.left = 0; mrc.top = 0; mrc.right = rc.right; mrc.bottom = 4;
        FillRect(hdc, &mrc, hBg);
    }

    curLine = 0;
    start = 0;
    y = 4;
    for (i = 0; i <= fullLen; i++) {
        if (i == fullLen || full[i] == '\n') {
            if (curLine >= startLine) {
                RECT trc;
                len = i - start;
                TextOut(hdc, 4, y, full + start, len);
                trc.left = 4 + len * nCharW;
                trc.top = y;
                trc.right = rc.right;
                trc.bottom = y + nCharH;
                FillRect(hdc, &trc, hBg);
                if (i == fullLen) {
                    cx = 4 + len * nCharW;
                    cy = y;
                }
                y += nCharH;
            }
            curLine++;
            start = i + 1;
        }
    }

    /* Clear only remaining area below the last line */
    if (y < rc.bottom) {
        RECT brc;
        brc.left = 0; brc.top = y; brc.right = rc.right; brc.bottom = rc.bottom;
        FillRect(hdc, &brc, hBg);
    }
    DeleteObject(hBg);

    nCurX = cx;
    nCurY = cy;

    /* Classic blinking underscore cursor */
    if (bCaretOn && !bWaiting && nScrollOff == 0) {
        RECT crc;
        HBRUSH hCur = CreateSolidBrush(cFgCol);
        crc.left = cx;
        crc.top = cy + nCharH - 4;
        crc.right = cx + nCharW;
        crc.bottom = cy + nCharH - 2;
        FillRect(hdc, &crc, hCur);
        DeleteObject(hCur);
    }

    SelectObject(hdc, hOld);
}

long FAR PASCAL WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HDC hdc;
        TEXTMETRIC tm;
        HFONT hOld;
        hFont = (HFONT)GetStockObject(OEM_FIXED_FONT);
        hdc = GetDC(hwnd);
        hOld = (HFONT)SelectObject(hdc, hFont);
        GetTextMetrics(hdc, &tm);
        nCharW = tm.tmAveCharWidth;
        nCharH = tm.tmHeight;
        if (nCharH < 10) nCharH = 14;
        SelectObject(hdc, hOld);
        ReleaseDC(hwnd, hdc);

        getcwd(szCwd, sizeof(szCwd) - 1);
        strupr(szCwd);
        ClearConsole();
        PushLine("Neon DOS Version 1.00 (2026)");
        PushLine("Based on MIT-licensed DOS 4.00 source.");
        PushLine("");
        PushPrompt();
        SetTimer(hwnd, ID_TIMER, 400, NULL);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintConsole(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        bCaretOn = !bCaretOn;
        if (bWaiting)
            CheckDosOutput();
        else
            DrawCursorOnly(hwnd, bCaretOn);
        return 0;
    case WM_KEYDOWN: {
        if (bWaiting) return 0;
        if (wp == VK_UP && nHistCnt > 0) {
            DrawCursorOnly(hwnd, 0);
            if (nHistPos > 0) nHistPos--;
            lstrcpy(szLine, szHist[nHistPos]);
            nLineLen = lstrlen(szLine);
            Redraw();
            return 0;
        } else if (wp == VK_DOWN && nHistCnt > 0) {
            DrawCursorOnly(hwnd, 0);
            if (nHistPos < nHistCnt) nHistPos++;
            if (nHistPos < nHistCnt) lstrcpy(szLine, szHist[nHistPos]);
            else szLine[0] = '\0';
            nLineLen = lstrlen(szLine);
            Redraw();
            return 0;
        } else if (wp == VK_PRIOR) {  /* PgUp scrollback */
            nScrollOff += 8;
            Redraw();
            return 0;
        } else if (wp == VK_NEXT) {   /* PgDn scrollback */
            nScrollOff -= 8;
            if (nScrollOff < 0) nScrollOff = 0;
            Redraw();
            return 0;
        } else if (wp == VK_END && (GetKeyState(VK_CONTROL) & 0x8000)) {
            nScrollOff = 0;
            Redraw();
            return 0;
        } else if (wp == VK_HOME && (GetKeyState(VK_CONTROL) & 0x8000)) {
            nScrollOff = 500;
            Redraw();
            return 0;
        }
        return 0;
    }
    case WM_CHAR: {
        unsigned char ch = (unsigned char)wp;
        if (bWaiting) return 0;
        DrawCursorOnly(hwnd, 0);
        if (ch == 9) {  /* Tab completion! */
            DoTabComplete();
            Redraw();
            return 0;
        }
        if (ch == 3) {  /* Ctrl+C cancels line */
            PushLine(szLine);
            PushLine("^C");
            szLine[0] = '\0';
            nLineLen = 0;
            szTabBase[0] = '\0';
            PushPrompt();
            Redraw();
            return 0;
        }
        if (ch == 22) { /* Ctrl+V pastes from Windows clipboard */
            PasteClipboard(hwnd);
            Redraw();
            return 0;
        }
        szTabBase[0] = '\0';
        nScrollOff = 0;
        if (ch == 13) {  /* Enter */
            PushLine(szLine);
            {
                char copy[LINE_MAX];
                lstrcpy(copy, szLine);
                if (copy[0] != '\0') {
                    if (nHistCnt < HIST_MAX) {
                        lstrcpy(szHist[nHistCnt++], copy);
                    } else {
                        int k;
                        for (k = 1; k < HIST_MAX; k++)
                            lstrcpy(szHist[k - 1], szHist[k]);
                        lstrcpy(szHist[HIST_MAX - 1], copy);
                    }
                }
                nHistPos = nHistCnt;
                szLine[0] = '\0';
                nLineLen = 0;
                ExecCommand(hwnd, copy);
            }
        } else if (ch == 8) {  /* Backspace */
            if (nLineLen > 0) {
                szLine[--nLineLen] = '\0';
                Redraw();
            }
        } else if (ch == 27) {  /* Esc clears current input line */
            szLine[0] = '\0';
            nLineLen = 0;
            Redraw();
        } else if (ch == 12) {  /* Ctrl+L clears screen */
            ClearConsole();
            szLine[0] = '\0';
            nLineLen = 0;
            PushPrompt();
            Redraw();
        } else if (ch >= 32 && ch < 127 && nLineLen < LINE_MAX - 1) {
            szLine[nLineLen++] = (char)ch;
            szLine[nLineLen] = '\0';
            Redraw();
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int PASCAL WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow)
{
    WNDCLASS wc;
    MSG msg;

    if (!hPrev) {
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = WndProc;
        wc.cbClsExtra    = 0;
        wc.cbWndExtra    = 0;
        wc.hInstance     = hInst;
        wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
        wc.hCursor       = LoadCursor(NULL, IDC_IBEAM);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszMenuName  = NULL;
        wc.lpszClassName = "Win31Cmd26Win11";
        if (!RegisterClass(&wc)) return 0;
    }
    {
        char wd[128];
        if (GetWindowsDirectory(wd, sizeof(wd)) > 0) {
            int wl = lstrlen(wd);
            if (wl > 0 && wd[wl - 1] != '\\') lstrcat(wd, "\\");
            lstrcpy(szOutFile, wd);
            lstrcat(szOutFile, "CMD26.OUT");
        }
    }
    hMain = CreateWindow("Win31Cmd26Win11", "Command Prompt",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 592, 340,
        NULL, NULL, hInst, NULL);
    ShowWindow(hMain, nShow);
    UpdateWindow(hMain);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
    (void)lpCmd;
}
