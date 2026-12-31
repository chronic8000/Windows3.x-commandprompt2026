/*
 * SETUP.C - Native Windows 3.1 GUI Installer for Command Prompt 2026 (CMD26.EXE)
 * Works on any stock Windows 3.1 / 3.11 / WfW 3.11 installation.
 * Zero external DLL dependencies (standard KRNL286/GDI/USER only).
 */
#include <windows.h>
#include <dde.h>
#include <string.h>

#define ID_INSTALL   101
#define ID_CANCEL    102
#define ID_PATH      103
#define ID_CHK_ICON  104
#define ID_CHK_RUN   105

static HWND hMain = NULL;
static HWND hEditPath = NULL;
static HWND hChkIcon = NULL;
static HWND hChkRun = NULL;
static HWND hBtnInstall = NULL;
static char szSrcDir[144] = "";
static char szDestDir[144] = "";

static int CopyFileWin16(const char *src, const char *dst)
{
    OFSTRUCT ofIn, ofOut;
    HFILE hIn, hOut;
    static char buf[4096];
    int n;

    hIn = OpenFile(src, &ofIn, OF_READ);
    if (hIn == HFILE_ERROR) return 0;

    hOut = OpenFile(dst, &ofOut, OF_CREATE | OF_WRITE);
    if (hOut == HFILE_ERROR) {
        _lclose(hIn);
        return 0;
    }

    while ((n = _lread(hIn, buf, sizeof(buf))) > 0) {
        if (_lwrite(hOut, buf, n) != (UINT)n) {
            _lclose(hIn);
            _lclose(hOut);
            return 0;
        }
    }

    _lclose(hIn);
    _lclose(hOut);
    return 1;
}

/* Send a DDE Execute command to Program Manager to create/add an icon */
static int bDdeAck = 0;
static HWND hDdeServer = NULL;

static LRESULT CALLBACK DdeWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DDE_ACK) {
        if (!hDdeServer) hDdeServer = (HWND)wp;
        bDdeAck = 1;
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void AddProgmanIcon(HINSTANCE hInst, const char *exePath)
{
    WNDCLASS wc;
    HWND hCli;
    ATOM aApp, aTopic;
    HGLOBAL hCmd;
    LPSTR lpCmd;
    char szCmd[256];
    MSG msg;
    DWORD t0;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = DdeWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "Cmd26DdeCli";
    RegisterClass(&wc);

    hCli = CreateWindow("Cmd26DdeCli", "", WS_OVERLAPPED, 0, 0, 0, 0,
                        NULL, NULL, hInst, NULL);
    if (!hCli) return;

    hDdeServer = NULL;
    bDdeAck = 0;
    aApp = GlobalAddAtom("PROGMAN");
    aTopic = GlobalAddAtom("PROGMAN");
    SendMessage((HWND)0xFFFF, WM_DDE_INITIATE, (WPARAM)hCli, MAKELPARAM(aApp, aTopic));
    GlobalDeleteAtom(aApp);
    GlobalDeleteAtom(aTopic);

    if (hDdeServer) {
        /* Switch to / create "Command Prompt 2026" group and add icon */
        wsprintf(szCmd,
            "[CreateGroup(Command Prompt 2026)][AddItem(%s, Command Prompt 2026)]",
            (LPSTR)exePath);
        hCmd = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, lstrlen(szCmd) + 1);
        if (hCmd) {
            lpCmd = (LPSTR)GlobalLock(hCmd);
            lstrcpy(lpCmd, szCmd);
            GlobalUnlock(hCmd);
            bDdeAck = 0;
            PostMessage(hDdeServer, WM_DDE_EXECUTE, (WPARAM)hCli, MAKELPARAM(0, hCmd));
            t0 = GetTickCount();
            while (!bDdeAck && (GetTickCount() - t0) < 3000) {
                if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }
        }
        PostMessage(hDdeServer, WM_DDE_TERMINATE, (WPARAM)hCli, 0);
    }

    DestroyWindow(hCli);
}

static void EnsureTrailingSlash(char *s)
{
    int n = lstrlen(s);
    if (n > 0 && s[n - 1] != '\\') {
        s[n] = '\\';
        s[n + 1] = '\0';
    }
}

static void DoInstall(HINSTANCE hInst)
{
    char src[192], dst[192], msg[320];
    int addIcon, runNow;

    GetWindowText(hEditPath, szDestDir, sizeof(szDestDir) - 1);
    if (lstrlen(szDestDir) == 0) {
        MessageBox(hMain, "Please enter a destination Windows directory.",
                   "Command Prompt 2026 Setup", MB_ICONEXCLAMATION | MB_OK);
        return;
    }
    EnsureTrailingSlash(szDestDir);

    lstrcpy(src, szSrcDir);
    lstrcat(src, "CMD26.EXE");
    lstrcpy(dst, szDestDir);
    lstrcat(dst, "CMD26.EXE");

    if (!CopyFileWin16(src, dst)) {
        wsprintf(msg,
            "Could not copy:\n  %s\nto:\n  %s\n\nMake sure CMD26.EXE is in the same folder as SETUP.EXE and the destination directory exists.",
            (LPSTR)src, (LPSTR)dst);
        MessageBox(hMain, msg, "Command Prompt 2026 Setup", MB_ICONSTOP | MB_OK);
        return;
    }

    addIcon = (SendMessage(hChkIcon, BM_GETCHECK, 0, 0) == 1);
    runNow  = (SendMessage(hChkRun,  BM_GETCHECK, 0, 0) == 1);

    if (addIcon) {
        AddProgmanIcon(hInst, dst);
    }

    wsprintf(msg,
        "Command Prompt 2026 was installed successfully!\n\nInstalled to: %s\n\n%s",
        (LPSTR)dst,
        (LPSTR)(addIcon ? "A Program Manager group 'Command Prompt 2026' has been added." : "You can run CMD26.EXE via File -> Run in Program Manager."));
    MessageBox(hMain, msg, "Setup Complete", MB_ICONINFORMATION | MB_OK);

    if (runNow) {
        WinExec(dst, SW_SHOWNORMAL);
    }
    PostQuitMessage(0);
}

static LRESULT CALLBACK SetupWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    static HINSTANCE hInst;
    switch (msg) {
    case WM_CREATE:
        hInst = ((LPCREATESTRUCT)lp)->hInstance;
        CreateWindow("STATIC",
            "Command Prompt 2026 for Windows 3.1",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            18, 14, 370, 20, hwnd, NULL, hInst, NULL);
        CreateWindow("STATIC",
            "Installs the flicker-free MS-DOS console (CMD26.EXE) onto any Windows 3.1 or 3.11 system.",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            18, 36, 370, 36, hwnd, NULL, hInst, NULL);
        CreateWindow("STATIC",
            "Install to Windows directory:",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            18, 78, 220, 18, hwnd, NULL, hInst, NULL);

        hEditPath = CreateWindow("EDIT", szDestDir,
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            18, 98, 368, 24, hwnd, (HMENU)ID_PATH, hInst, NULL);

        hChkIcon = CreateWindow("BUTTON",
            "Add icon to Program Manager",
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            18, 134, 280, 20, hwnd, (HMENU)ID_CHK_ICON, hInst, NULL);
        SendMessage(hChkIcon, BM_SETCHECK, 1, 0);

        hChkRun = CreateWindow("BUTTON",
            "Launch Command Prompt 2026 after setup",
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            18, 158, 300, 20, hwnd, (HMENU)ID_CHK_RUN, hInst, NULL);
        SendMessage(hChkRun, BM_SETCHECK, 1, 0);

        hBtnInstall = CreateWindow("BUTTON", "&Install",
            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            112, 194, 88, 28, hwnd, (HMENU)ID_INSTALL, hInst, NULL);
        CreateWindow("BUTTON", "&Cancel",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            212, 194, 88, 28, hwnd, (HMENU)ID_CANCEL, hInst, NULL);
        return 0;

    case WM_COMMAND:
        if (wp == ID_INSTALL) {
            DoInstall(hInst);
            return 0;
        }
        if (wp == ID_CANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int PASCAL WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow)
{
    WNDCLASS wc;
    MSG msg;
    char mod[160];
    int i, lastSlash = -1;

    (void)hPrev; (void)lpCmd;

    /* Find folder containing SETUP.EXE */
    GetModuleFileName(hInst, mod, sizeof(mod));
    for (i = 0; mod[i]; i++) {
        if (mod[i] == '\\' || mod[i] == ':') lastSlash = i;
    }
    if (lastSlash >= 0) {
        mod[lastSlash + 1] = '\0';
        lstrcpy(szSrcDir, mod);
    }

    /* Auto-detect Windows directory */
    if (GetWindowsDirectory(szDestDir, sizeof(szDestDir)) == 0) {
        lstrcpy(szDestDir, "C:\\WINDOWS");
    }

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = SetupWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "Cmd26SetupCls";
    if (!RegisterClass(&wc)) return 1;

    hMain = CreateWindow("Cmd26SetupCls",
        "Command Prompt 2026 Setup",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        112, 100, 412, 262,
        NULL, NULL, hInst, NULL);
    if (!hMain) return 1;

    ShowWindow(hMain, nShow);
    UpdateWindow(hMain);

    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
