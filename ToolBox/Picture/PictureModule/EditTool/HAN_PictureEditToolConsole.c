#include <windows.h>
#include <commctrl.h>

#include "HAN_PictureEditToolConsole.h"

typedef struct tagPICTUREEDITTOOLCONSOLEWNDEXTRA {
    HANDLE              hHeap;
    HINSTANCE           hInst;
    HWND                hSelf;
    HWND                hEditTool;
    struct {
        HWND            hKey;
        HWND            hValue;
        HWND            hBar;
    } alpha;
    struct {
        HWND            hButton;
    } grayscale;
    struct {
        HFONT           hHex;
        HFONT           hSys;
    } hFont;            /* 字体 */
} PICTUREEDITTOOLCONSOLEWNDEXTRA, * PPICTUREEDITTOOLCONSOLEWNDEXTRA;

static LRESULT CALLBACK PictureEditToolConsoleWndProc(HWND hPictureEditToolConsole, UINT message, WPARAM wParam, LPARAM lParam);

static LRESULT CreateCallback(HWND hPictureEditToolConsole, LPARAM lParam);
static void CommandCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WPARAM wParam);
static BOOL HScrollCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WIDPICTURE wId);
static void DestroyCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

static void InitAlpha(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static void AlphaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

static void InitGrayscale(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static void GrayscaleCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

void RegisterHANPictureEditToolConsole(HINSTANCE hInst)
{
    WNDCLASSEX wcex = {
        .cbSize         = sizeof(WNDCLASSEX),
        .style          = 0,
        .lpfnWndProc    = PictureEditToolConsoleWndProc,
        .cbClsExtra     = 0,
        .cbWndExtra     = 0,
        .hInstance      = hInst,
        .hIcon          = LoadIcon(NULL, IDI_APPLICATION),
        .hCursor        = LoadCursor(NULL, IDC_ARROW),
        .hbrBackground  = GetStockObject(HAN_PICTURE_EDIT_TOOL_CONSOLE_BK_BRUSH),
        .lpszMenuName   = NULL,
        .lpszClassName  = HAN_PICTURE_EDIT_TOOL_CONSOLE_CLASS,
        .hIconSm        = NULL,
    };
    RegisterClassEx(&wcex);
}

static LRESULT CALLBACK PictureEditToolConsoleWndProc(HWND hPictureEditToolConsole, UINT message, WPARAM wParam, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;

    // 读取属性
    PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo = (PPICTUREEDITTOOLCONSOLEWNDEXTRA)GetWindowLongPtr(hPictureEditToolConsole, GWLP_USERDATA);

    switch (message) {
        case WM_CREATE: {
            lWndProcRet = CreateCallback(hPictureEditToolConsole, lParam);
        } break;
        case WM_COMMAND: {
            CommandCallback(etcInfo, wParam);
        } break;
        case WM_HSCROLL: {
            lWndProcRet = (LRESULT)HScrollCallback(etcInfo, GetDlgCtrlID((HWND)lParam));
        } break;
        case WM_CTLCOLORSTATIC: {
            lWndProcRet = (LRESULT)GetStockObject(HAN_PICTURE_EDIT_TOOL_CONSOLE_BK_BRUSH);
        } break;
        case WM_DESTROY: {
            DestroyCallback(etcInfo);
            lWndProcRet = DefWindowProc(hPictureEditToolConsole, message, wParam, lParam);
        } break;

        default: {
            lWndProcRet = DefWindowProc(hPictureEditToolConsole, message, wParam, lParam);
        } break;
    }

    return lWndProcRet;
}

static LRESULT CreateCallback(HWND hPictureEditToolConsole, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;
    PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo;
    HINSTANCE hInst = ((LPCREATESTRUCT)lParam)->hInstance;

    HANINT nWinX;
    HANINT nWinY;
    HANINT nWinW;
    HANINT nWinH;

    HANDLE hHeap = GetProcessHeap();
    if (NULL == hHeap) { lWndProcRet = -1; }
    if (-1 != lWndProcRet)
    {
        etcInfo = (PPICTUREEDITTOOLCONSOLEWNDEXTRA)HANWinHeapAlloc(hHeap, NULL, sizeof(PICTUREEDITTOOLCONSOLEWNDEXTRA));
        if (NULL == etcInfo) { lWndProcRet = -1; }
    }
    if (-1 != lWndProcRet)
    {
        SetWindowLongPtr(hPictureEditToolConsole, GWLP_USERDATA, (LONG_PTR)etcInfo);

        etcInfo->hHeap = hHeap;
        etcInfo->hInst = hInst;
        etcInfo->hSelf = hPictureEditToolConsole;
        etcInfo->hEditTool =((LPCREATESTRUCT)lParam)->hwndParent;

        etcInfo->hFont.hHex = CreateFontIndirect(&g_lfHexFont);
        etcInfo->hFont.hSys = CreateFontIndirect(&g_lfInfoFont);

        nWinX = PICTURE_WINDOW_DX;
        nWinY = PICTURE_WINDOW_DY;
        nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_KEY_W;
        nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
        etcInfo->alpha.hKey = CreateWindow(WC_STATIC, TEXT("不透明度："),
            WS_CHILD | WS_VISIBLE,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_KEY, hInst, NULL);
        nWinX = PICTURE_WINDOW_DX;
        nWinY += nWinH;
        nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_WIDTH - HAN_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_VALUE_W - (PICTURE_WINDOW_DX * 3);
        etcInfo->alpha.hBar = CreateWindow(TRACKBAR_CLASS, NULL,
            WS_CHILD | WS_VISIBLE | TBS_NOTICKS | TBS_DOWNISLEFT,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_BAR, hInst, NULL);
        nWinX += nWinW;
        nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_VALUE_W;
        nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
        etcInfo->alpha.hValue = CreateWindow(WC_EDIT, TEXT("100%"),
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_VALUE, hInst, NULL);

        nWinX = PICTURE_WINDOW_DX;
        nWinY += nWinH + PICTURE_WINDOW_DY;
        nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_GRAYSCALE_W;
        nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
        etcInfo->grayscale.hButton = CreateWindow(WC_BUTTON, TEXT("灰度"),
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_GRAYSCALE_BUTTON, hInst, NULL);

        InitAlpha(etcInfo);
        InitGrayscale(etcInfo);
    }

    return lWndProcRet;
}
static void CommandCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WPARAM wParam)
{
    switch (LOWORD(wParam)) {
        case WID_PICTURE_EDIT_TOOL_CONSOLE_GRAYSCALE_BUTTON: { GrayscaleCallback(etcInfo); } break;
        default: { /* 其它窗口 */ } break;
    }
}
static BOOL HScrollCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WIDPICTURE wId)
{
    BOOL bRet = FALSE;

    switch (wId) {
        case WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_BAR: { AlphaBarCallback(etcInfo); } break;
        default: { bRet = TRUE; } break;
    }

    return bRet;
}
static void DestroyCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    HANWinHeapFree(etcInfo->hHeap, 0, etcInfo);
}

static void InitAlpha(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    SendMessage(etcInfo->alpha.hKey, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->alpha.hValue, WM_SETFONT, (WPARAM)(etcInfo->hFont.hHex), (LPARAM)TRUE);
    SendMessage(etcInfo->alpha.hBar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessage(etcInfo->alpha.hBar, TBM_SETPOS, TRUE, 100);
}
static void AlphaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    uint32_t nPos = (uint32_t)SendMessage(etcInfo->alpha.hBar, TBM_GETPOS, 0, 0);
    HANCHAR pText[HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE] = TEXT("");

    HAN_snprintf(pText, ArrLen(pText), TEXT("%u%%"), nPos);
    SetWindowText(etcInfo->alpha.hValue, pText);

    SendMessage(etcInfo->hEditTool, PETM_SETALPHA, (WPARAM)nPos, 0);
}

static void InitGrayscale(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    SendMessage(etcInfo->grayscale.hButton, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->grayscale.hButton, BM_SETCHECK, BST_UNCHECKED, 0);
}
static void GrayscaleCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    BOOL bCheck;

    if (BST_CHECKED == SendMessage(etcInfo->grayscale.hButton, BM_GETCHECK, 0, 0)) { bCheck = TRUE; }
    else { bCheck = FALSE; }
    SendMessage(etcInfo->hEditTool, PETM_SETGRAYSCALE, (WPARAM)bCheck, 0);
}
