#include <windows.h>
#include <commctrl.h>

#include "HAN_PictureEditToolConsole.h"

typedef struct tagPICTUREEDITTOOLCONSOLEWNDEXTRA {
    HANDLE              hHeap;
    HINSTANCE           hInst;
    HWND                hSelf;
    HWND                hEditTool;
    struct { // 不透明度
        HWND            hKey;
        HWND            hBar;
        HWND            hValue;
    } alpha;
    struct { // 灰度
        HWND            hButton;
    } grayscale;
    struct { // gama 校正
        HWND            hKey;
        HWND            hBar;
        HWND            hValue;
        HANCHAR         pText[8];
    } gama;
    struct { // 反相
        HWND            hButton;
    } invert;
    struct {
        HFONT           hHex;
        HFONT           hSys;
    } hFont;            /* 字体 */
} PICTUREEDITTOOLCONSOLEWNDEXTRA, * PPICTUREEDITTOOLCONSOLEWNDEXTRA;

static LRESULT CALLBACK PictureEditToolConsoleWndProc(HWND hPictureEditToolConsole, UINT message, WPARAM wParam, LPARAM lParam);

static LRESULT CreateCallback(HWND hPictureEditToolConsole, LPARAM lParam);
static BOOL CommandCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WPARAM wParam);
static BOOL HScrollCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WIDPICTURE wId);
static void DestroyCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

static HANINT CreateAlphaWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY);
static void AlphaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

static HANINT CreateGrayscaleWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY);
static void GrayscaleCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

static HANINT CreateGamaWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY);
static void GamaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static LRESULT GamaValueSubClassProc(HWND hGama, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
static BOOL GamaValueCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WORD nCmd);
static void GamaValueUpdateCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static void GamaValueKillFocusCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static HANDOUBLE GamaTrackBarGetValue(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);
static void GamaTrackBarSetValue(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANDOUBLE nValue);
static void GamaUpdateValueWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANDOUBLE nValue);

static HANINT CreateInvertWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY);
static void InvertCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo);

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
            lWndProcRet = (LRESULT)CommandCallback(etcInfo, wParam);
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

    HANINT nWinY = 0;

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

        nWinY = CreateAlphaWindow(etcInfo, nWinY);
        nWinY = CreateGrayscaleWindow(etcInfo, nWinY);
        nWinY = CreateGamaWindow(etcInfo, nWinY);
        nWinY = CreateInvertWindow(etcInfo, nWinY);
    }

    return lWndProcRet;
}
static BOOL CommandCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WPARAM wParam)
{
    BOOL bRet = FALSE; // 默认处理此消息

    switch (LOWORD(wParam)) {
        case WID_PICTURE_EDIT_TOOL_CONSOLE_GRAYSCALE_BUTTON: { GrayscaleCallback(etcInfo); } break;
        case WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_VALUE: { bRet = GamaValueCallback(etcInfo, HIWORD(wParam)); } break;
        case WID_PICTURE_EDIT_TOOL_CONSOLE_INVERT_BUTTON: { InvertCallback(etcInfo); } break;
        default: { bRet = TRUE; } break;
    }

    return bRet;
}
static BOOL HScrollCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WIDPICTURE wId)
{
    BOOL bRet = FALSE;

    switch (wId) {
        case WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_BAR: { AlphaBarCallback(etcInfo); } break;
        case WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_BAR: { GamaBarCallback(etcInfo); } break;
        default: { bRet = TRUE; } break;
    }

    return bRet;
}
static void DestroyCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    HANWinHeapFree(etcInfo->hHeap, 0, etcInfo);
}

static HANINT CreateAlphaWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY)
{
    HWND hPictureEditToolConsole = etcInfo->hSelf;
    HINSTANCE hInst = etcInfo->hInst;
    HANINT nWinX;
    HANINT nWinY = nWinStartY;
    HANINT nWinW;
    HANINT nWinH;

    nWinX = PICTURE_WINDOW_DX;
    nWinY += PICTURE_WINDOW_DY;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_KEY_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->alpha.hKey = CreateWindow(WC_STATIC, TEXT("不透明度："),
        WS_CHILD | WS_VISIBLE,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_KEY, hInst, NULL);
    nWinX = PICTURE_WINDOW_DX;
    nWinY += nWinH;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_WIDTH - HAN_PICTURE_EDIT_TOOL_CONSOLE_VALUE_W - (PICTURE_WINDOW_DX * 3);
    etcInfo->alpha.hBar = CreateWindow(TRACKBAR_CLASS, NULL,
        WS_CHILD | WS_VISIBLE | TBS_NOTICKS | TBS_DOWNISLEFT,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_BAR, hInst, NULL);
    nWinX += nWinW;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_VALUE_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->alpha.hValue = CreateWindow(WC_EDIT, TEXT("100%"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_ALPHA_VALUE, hInst, NULL);
    nWinY += nWinH;

    SendMessage(etcInfo->alpha.hKey, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->alpha.hValue, WM_SETFONT, (WPARAM)(etcInfo->hFont.hHex), (LPARAM)TRUE);
    SendMessage(etcInfo->alpha.hBar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessage(etcInfo->alpha.hBar, TBM_SETPOS, TRUE, 100);

    return nWinY;
}
static void AlphaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    uint32_t nPos = (uint32_t)SendMessage(etcInfo->alpha.hBar, TBM_GETPOS, 0, 0);
    HANCHAR pText[HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE];

    HAN_snprintf(pText, ArrLen(pText), TEXT("%u%%"), nPos);
    pText[HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE - 1] = TEXT('\0');
    SetWindowText(etcInfo->alpha.hValue, pText);

    SendMessage(etcInfo->hEditTool, PETM_SETALPHA, (WPARAM)nPos, 0);
}

static HANINT CreateGrayscaleWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY)
{
    HWND hPictureEditToolConsole = etcInfo->hSelf;
    HINSTANCE hInst = etcInfo->hInst;
    HANINT nWinX;
    HANINT nWinY = nWinStartY;
    HANINT nWinW;
    HANINT nWinH;

    nWinX = PICTURE_WINDOW_DX;
    nWinY += PICTURE_WINDOW_DY;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_BUTTON_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->grayscale.hButton = CreateWindow(WC_BUTTON, TEXT("灰度"),
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_GRAYSCALE_BUTTON, hInst, NULL);
    nWinY += nWinH;
    
    SendMessage(etcInfo->grayscale.hButton, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->grayscale.hButton, BM_SETCHECK, BST_UNCHECKED, 0);

    return nWinY;
}
static void GrayscaleCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    BOOL bCheck;

    if (BST_CHECKED == SendMessage(etcInfo->grayscale.hButton, BM_GETCHECK, 0, 0)) { bCheck = TRUE; }
    else { bCheck = FALSE; }
    SendMessage(etcInfo->hEditTool, PETM_SETGRAYSCALE, (WPARAM)bCheck, 0);
}

static HANINT CreateGamaWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY)
{
    HWND hPictureEditToolConsole = etcInfo->hSelf;
    HINSTANCE hInst = etcInfo->hInst;
    HANINT nWinX;
    HANINT nWinY = nWinStartY;
    HANINT nWinW;
    HANINT nWinH;

    nWinX = PICTURE_WINDOW_DX;
    nWinY += PICTURE_WINDOW_DY;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_KEY_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->gama.hKey = CreateWindow(WC_STATIC, TEXT("Gama校正："),
        WS_CHILD | WS_VISIBLE,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_KEY, hInst, NULL);
    nWinX = PICTURE_WINDOW_DX;
    nWinY += nWinH;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_WIDTH - HAN_PICTURE_EDIT_TOOL_CONSOLE_VALUE_W - (PICTURE_WINDOW_DX * 3);
    etcInfo->gama.hBar = CreateWindow(TRACKBAR_CLASS, NULL,
        WS_CHILD | WS_VISIBLE | TBS_NOTICKS | TBS_DOWNISLEFT,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_BAR, hInst, NULL);
    nWinX += nWinW;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_VALUE_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->gama.hValue = CreateWindow(WC_EDIT, TEXT("1.00"),
        WS_CHILD | WS_VISIBLE | WS_BORDER,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_VALUE, hInst, NULL);
    nWinY += nWinH;

    SetWindowSubclass(etcInfo->gama.hValue, GamaValueSubClassProc, WID_PICTURE_EDIT_TOOL_CONSOLE_GAMA_VALUE, (DWORD_PTR)etcInfo);

    SendMessage(etcInfo->gama.hKey, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->gama.hValue, WM_SETFONT, (WPARAM)(etcInfo->hFont.hHex), (LPARAM)TRUE);
    SendMessage(etcInfo->gama.hBar, TBM_SETRANGE, TRUE, MAKELPARAM(1, 999));
    SendMessage(etcInfo->gama.hBar, TBM_SETPOS, TRUE, 100);
    HAN_strncpy(etcInfo->gama.pText, TEXT("1.00"), ArrLen(etcInfo->gama.pText));

    return nWinY;
}
static LRESULT GamaValueSubClassProc(HWND hGama, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    (void)uIdSubclass;
    LRESULT lRet = 0;
    PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo = (PPICTUREEDITTOOLCONSOLEWNDEXTRA)dwRefData;

    switch (uMsg) {
        case WM_CHAR: {
            switch (LOWORD(wParam)) {
                case VK_RETURN: {
                    SetFocus(etcInfo->hSelf);
                } break;
                default: { lRet = DefSubclassProc(hGama, uMsg, wParam, lParam); } break;
            }
        } break;
        default: { lRet = DefSubclassProc(hGama, uMsg, wParam, lParam); } break;
    }

    return lRet;
}
static void GamaBarCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    HANDOUBLE nValue = GamaTrackBarGetValue(etcInfo);
    
    GamaUpdateValueWindow(etcInfo, nValue);
    SendMessage(etcInfo->hEditTool, PETM_SETGAMA, 0, (LPARAM)(&nValue));
}
static BOOL GamaValueCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, WORD nCmd)
{
    BOOL bRet = FALSE;

    switch (nCmd)
    {
        case EN_UPDATE: { GamaValueUpdateCallback(etcInfo); } break;
        case EN_KILLFOCUS: { GamaValueKillFocusCallback(etcInfo); } break;
        default: { bRet = TRUE; } break;
    }

    return bRet;
}
static void GamaValueUpdateCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    HANCHAR pText[ArrLen(etcInfo->gama.pText)];
    HANSIZE nLen = GetWindowText(etcInfo->gama.hValue, pText, ArrLen(pText));
    BOOL bOk = TRUE;

    for (HANSIZE iLoop = 0; iLoop < nLen; iLoop++)
    {
        if ((TEXT('-') != pText[iLoop]) &&
            (TEXT('+') != pText[iLoop]) &&
            (TEXT('.') != pText[iLoop]) &&
            (!HAN_isdigit(pText[iLoop])))
        {
            bOk = FALSE;
            break;
        }
    }
    if (FALSE == bOk)
    {
        SetWindowText(etcInfo->gama.hValue, etcInfo->gama.pText);
        MessageBeep(MB_ICONWARNING);
    }
    else  { memcpy(etcInfo->gama.pText, pText, sizeof(pText)); }
}
static void GamaValueKillFocusCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    HANCHAR pText[HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE];
    HANPSTR pEnd;
    HANDOUBLE nValue;
    
    GetWindowText(etcInfo->gama.hValue, pText, ArrLen(pText));
    nValue = HAN_strtod(pText, &pEnd);
    if (pEnd != &pText[HAN_strlen(pText)])
    {
        MessageBox(etcInfo->hSelf, TEXT("输入内容格式错误，已恢复至最后的值"), TEXT("格式错误"), 0);
        GamaUpdateValueWindow(etcInfo, GamaTrackBarGetValue(etcInfo));
    }
    else if (nValue < HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MIN)
    {
        MessageBox(etcInfo->hSelf, TEXT("数值过小，已选择最接近的值"), TEXT("数值过小"), 0);
        GamaUpdateValueWindow(etcInfo, HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MIN);
        GamaTrackBarSetValue(etcInfo, HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MIN);
    }
    else if (HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MAX < nValue)
    {
        MessageBox(etcInfo->hSelf, TEXT("数值过大，已选择最接近的值"), TEXT("数值过大"), 0);
        GamaUpdateValueWindow(etcInfo, HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MAX);
        GamaTrackBarSetValue(etcInfo, HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MAX);
    }
    else { GamaTrackBarSetValue(etcInfo, nValue); }
}
static HANDOUBLE GamaTrackBarGetValue(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    return (((HANDOUBLE)((uint32_t)SendMessage(etcInfo->gama.hBar, TBM_GETPOS, 0, 0))) / 100.0);
}
static void GamaTrackBarSetValue(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANDOUBLE nValue)
{
    uint32_t nPos = (uint32_t)(nValue * 100 + 0.5);
    SendMessage(etcInfo->gama.hBar, TBM_SETPOS, TRUE, (LPARAM)nPos);
    SendMessage(etcInfo->hEditTool, PETM_SETGAMA, 0, (LPARAM)(&nValue));
}
static void GamaUpdateValueWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANDOUBLE nValue)
{
    HAN_snprintf(etcInfo->gama.pText, ArrLen(etcInfo->gama.pText), TEXT("%.2lf"), nValue);
    SetWindowText(etcInfo->gama.hValue, etcInfo->gama.pText);
}

static HANINT CreateInvertWindow(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo, HANINT nWinStartY)
{
    HWND hPictureEditToolConsole = etcInfo->hSelf;
    HINSTANCE hInst = etcInfo->hInst;
    HANINT nWinX;
    HANINT nWinY = nWinStartY;
    HANINT nWinW;
    HANINT nWinH;

    nWinX = PICTURE_WINDOW_DX;
    nWinY += PICTURE_WINDOW_DY;
    nWinW = HAN_PICTURE_EDIT_TOOL_CONSOLE_BUTTON_W;
    nWinH = HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H;
    etcInfo->invert.hButton = CreateWindow(WC_BUTTON, TEXT("反相："),
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        nWinX, nWinY, nWinW, nWinH,
        hPictureEditToolConsole, (HMENU)WID_PICTURE_EDIT_TOOL_CONSOLE_INVERT_BUTTON, hInst, NULL);
    nWinY += nWinH;
    
    SendMessage(etcInfo->invert.hButton, WM_SETFONT, (WPARAM)(etcInfo->hFont.hSys), (LPARAM)TRUE);
    SendMessage(etcInfo->invert.hButton, BM_SETCHECK, BST_UNCHECKED, 0);

    return nWinY;
}
static void InvertCallback(PPICTUREEDITTOOLCONSOLEWNDEXTRA etcInfo)
{
    BOOL bCheck;

    if (BST_CHECKED == SendMessage(etcInfo->invert.hButton, BM_GETCHECK, 0, 0)) { bCheck = TRUE; }
    else { bCheck = FALSE; }
    SendMessage(etcInfo->hEditTool, PETM_SETINVERT, (WPARAM)bCheck, 0);
}
