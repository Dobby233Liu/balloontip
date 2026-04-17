#include <windows.h>
#include <shellapi.h>
#include <stdlib.h>
#include <winuser.h>
#include <strsafe.h>
#include <commctrl.h>
#include "resource.h"

// https://blog.yuo.be/2018/03/22/the-mystery-of-the-windows-10-message-box-icons/
BOOL g_bAttemptedToFindLiws = FALSE;
typedef WINAPI HRESULT (*LoadIconWithScaleDown_t)(HINSTANCE hinst, PCTSTR pszName, int cx, int cy, HICON *phico);
LoadIconWithScaleDown_t g_fLoadIconWithScaleDown = NULL;
HANDLE MyLoadStandardIcon(LPCTSTR name, int cx, int cy)
{
    int _cx = cx <= 0 ? GetSystemMetrics(SM_CXICON) : cx;
    int _cy = cy <= 0 ? GetSystemMetrics(SM_CYICON) : cy;

    if (!g_bAttemptedToFindLiws)
    {
        HMODULE hmCommctrl = GetModuleHandle(TEXT("comctl32.dll"));
        if (hmCommctrl)
            g_fLoadIconWithScaleDown = (LoadIconWithScaleDown_t)GetProcAddress(hmCommctrl, "LoadIconWithScaleDown");
        g_bAttemptedToFindLiws = TRUE;
    }

    HICON hIcon = NULL;
    if (g_fLoadIconWithScaleDown)
        g_fLoadIconWithScaleDown(NULL, name, _cx, _cy, &hIcon);
    if (!hIcon)
        hIcon = LoadImage(NULL, name, IMAGE_ICON, _cx, _cy, LR_SHARED);
    return hIcon;
}

#define NIID_BALLOON 1

#define WMAPP_BALLOONEVENT (WM_APP + 1)
#define WMAPP_BALLOONFINISHED (WM_APP + 2)
#define IDT_FAILSAFE_TERMINATE 1
volatile BOOL g_bBalloonShown = FALSE;

#define EXIT_SUCCESS 0
#define EXIT_INIT_FAILURE 1
#define EXIT_SHOW_FAILURE 2

LRESULT CALLBACK HostWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE unref1, LPWSTR lpCmdLine, int unref2)
{
    UNREFERENCED_PARAMETER(unref1);
    UNREFERENCED_PARAMETER(unref2);

    int exitReason = EXIT_INIT_FAILURE;

    int argc = 0;
    LPWSTR *argv = NULL;
    if (lpCmdLine[0] != '\0')
    {
        argv = CommandLineToArgvW(lpCmdLine, &argc);
        if (!argv)
            goto fail2;
    }

    InitCommonControls(); // noop but makes sure comctl32.dll is loaded

    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInstance;
    LPCTSTR lpszClassName = TEXT("BalloonTipTest_HostWnd");
    wc.lpszClassName = lpszClassName;
    wc.lpfnWndProc = HostWndProc;
    if (!RegisterClassEx(&wc))
        goto fail2;

    HWND hwnd = NULL;
    hwnd = CreateWindowEx(
        0, lpszClassName, NULL, // no ex styles, no window name
        0, 0, 0, 0, 0, // no styles, x,y,w,h set to zero
        NULL, NULL, hInstance, NULL); // no parent and menu
    if (!hwnd)
        goto fail2;

    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.uVersion = NOTIFYICON_VERSION;
    nid.uID = NIID_BALLOON;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.hWnd = hwnd;
    nid.uCallbackMessage = WMAPP_BALLOONEVENT;
    HICON hIconSm = MyLoadStandardIcon(IDI_INFORMATION, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    if (!hIconSm)
        goto fail2;
    nid.hIcon = hIconSm;
    if (!Shell_NotifyIconW(NIM_ADD, &nid))
        goto fail2;
    if (!Shell_NotifyIconW(NIM_SETVERSION, &nid))
        goto fail;

    nid.uFlags = NIF_INFO;
    if (argv && argc >= 2)
    {
        if (FAILED(StringCchCopyW(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), argv[1])))
            goto fail;
    }
    else
    {
        LoadStringW(hInstance, IDS_INFO_TITLE, nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle));
    }
    if (argv && argc >= 1)
    {
        if (FAILED(StringCchCopyW(nid.szInfo, ARRAYSIZE(nid.szInfo), argv[0])))
            goto fail;
    }
    else
    {
        LoadStringW(hInstance, IDS_INFO, nid.szInfo, ARRAYSIZE(nid.szInfo));
    }
    nid.dwInfoFlags = (argv && argc >= 3) ? wcstol(argv[2], NULL, 0) : NIIF_INFO;

    exitReason = EXIT_SHOW_FAILURE;
    if (!Shell_NotifyIconW(NIM_MODIFY, &nid))
        goto fail;
    if (!SetTimer(hwnd, IDT_FAILSAFE_TERMINATE, 5000, NULL))
        goto fail;

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    exitReason = msg.wParam;

    fail:
    Shell_NotifyIconW(NIM_DELETE, &nid);
    fail2:
    if (hwnd) DestroyWindow(hwnd);
    if (hIconSm) DestroyIcon(hIconSm);
    if (argv) LocalFree(argv);
    return exitReason;
}

LRESULT CALLBACK HostWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WMAPP_BALLOONEVENT:
            if (wParam != NIID_BALLOON)
                break;

            if (lParam == NIN_BALLOONSHOW)
                g_bBalloonShown = TRUE;
            else if (lParam == NIN_BALLOONHIDE || lParam == NIN_BALLOONTIMEOUT)
                SendMessage(hwnd, WMAPP_BALLOONFINISHED, 0, 0);
            else if (lParam == NIN_BALLOONUSERCLICK)
                SendMessage(hwnd, WMAPP_BALLOONFINISHED, 0, 1);
            else if (lParam == NIN_SELECT || lParam == NIN_KEYSELECT)
                DestroyWindow(hwnd);
            return 0;

        case WMAPP_BALLOONFINISHED:
            DestroyWindow(hwnd);
            return 0;

        case WM_TIMER:
            if (wParam == IDT_FAILSAFE_TERMINATE)
            {
                KillTimer(hwnd, IDT_FAILSAFE_TERMINATE);
                if (!g_bBalloonShown)
                    DestroyWindow(hwnd);
            }
            return 0;

        case WM_DESTROY:
            PostQuitMessage(!g_bBalloonShown ? EXIT_SHOW_FAILURE : EXIT_SUCCESS);
            return 0;
    }

    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}
