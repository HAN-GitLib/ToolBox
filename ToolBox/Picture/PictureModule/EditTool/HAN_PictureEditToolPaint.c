#include <math.h>
#include <float.h>

#include "HAN_PictureEditTool.h"
#include "HAN_PictureEditToolPaint.h"
#include "..\..\HAN_PictureLib.h"

#define HAN_PICTURE_EDIT_TOOL_PAPER_CLASS       TEXT("HAN_PictureEditToolPaper")

#define HAN_PICTURE_EDIT_TOOL_DEFAULT_ZOOM      PICTURE_EDIT_TOOL_ZOOM_010000

typedef enum {
    PETPTM_NOTUSED = PCTM_MODELBASE,    // 不使用的消息值，自定义消息请在下方添加
    PETPTM_REDRAW,                      // 重绘窗口，出于流畅性考虑，绘制图片采用多线程，实际绘图不是用 WM_PAINT 消息而是由线程完成，所以请使用该消息来激活绘图线程
    PETPTM_SETPAINTID,                  // 设置需要绘制的图片 ID（WPARAM：从 0 开始的图片 ID，LPARAM：未使用）
    PETPTM_GETPAINTID,                  // 获取当前激活的图片 ID（WPARAM：未使用，LPARAM：未使用，return：从 0 开始的图片 ID）
    PETPTM_SETALPHA,                    // 设置不透明度（WPARAM：不透明度，0 完全透明，100 完全不透明，LPARAM：未使用，return：未使用）
    PETPTM_SETGRAYSCALE,                // 设置灰度（WPARAM：TRUE 切换至灰度图，FALSE 切换至原图，LPARAM：未使用，return：未使用）
    PETPTM_SETGAMA,                     // 设置gama校正（WPARAM：未使用，LPARAM：HANDOUBLE* 类型的 gama 值的指针，return：未使用）
    PETPTM_SETINVERT,                   // 设置反相（WPARAM：TRUE 切换至灰度图，FALSE 切换至原图，LPARAM：未使用，return：未使用）
} PICTUREEDITTOOLPAINTMESSAGE;

typedef enum {
    PETPPM_NOTUSED = PCTM_MODELBASE,    // 不使用的消息值，自定义消息请在下方添加
    PETPPM_REDRAW,
} PICTUREEDITTOOLPAPERMESSAGE;

typedef struct tagPICTUREEDITTOOLREDRAWBUF {
    RECT                            rcRedraw;
    HANSIZE                         nSize;
    HANPPICTURE                     pPicture;
    PPOINT                          pPicturePos;    // 用于标识屏幕上的像素点对应原图所在的像素位置
    PPICTUREWINPIXEL                pPixel;         // 用于绘制到屏幕上的图片缓存
    uint8_t                         pBuf[];
} PICTUREEDITTOOLREDRAWBUF, * PPICTUREEDITTOOLREDRAWBUF;
typedef struct tagPICTUREEDITTOOLREDRAWPARAM{
    /* 绘图信息 */
    INT                             posVScroll;
    INT                             posHScroll;
    UINT                            pageVScroll;
    UINT                            pageHScroll;
    HANINT                          nZoomId;
    RECT                            rcPaint;
    HANPPICTURE                     pPicture;
    HANDOUBLE                       kAlpha;
    BOOL                            bGrayscale;
    HANDOUBLE                       kGama;
    BOOL                            bInvert;
    PPICTUREEDITTOOLREDRAWBUF       pBuf;
} PICTUREEDITTOOLREDRAWPARAM, * PPICTUREEDITTOOLREDRAWPARAM;

typedef struct tagPICTUREEDITTOOLPAINTWNDEXTRA {
    HANDLE                          hHeap;
    HINSTANCE                       hInst;
    HWND                            hSelf;
    HWND                            hEditTool;
    HWND                            hConsole;
    struct {
        HWND                        hZoom;
        HANINT                      nZoomId;
    } zoom;
    struct {
        HWND                        hPaper;
        HWND                        hVScroll;
        HWND                        hHScroll;
        HANSIZE                     nPaintId;
        HANPPICTUREINFO             pInfo;
        HANPPICTURE                 pPicture;
    } picture;
    HANDOUBLE                       kAlpha;
    BOOL                            bGrayscale;
    HANDOUBLE                       kGama;
    BOOL                            bInvert;
    BOOL                            bPainting;      // 绘图线程在更新时，该标志是 TRUE，此时禁止重新分配内存
    BOOL                            bPending;       // 等待处理的绘图请求，如果正在绘图中（TRUE == bPainting）且发生了绘图请求，将些标志置位，绘图线程在处理完后再次检查该标志并决定是否重绘
    PICTUREEDITTOOLREDRAWPARAM      redrawParam;   // WM_PAINT 管理的图像数据，在绘图线程更新完的时候将 pRedrawParam 里的内容复制过来
    struct {
        HFONT                       hHex;
        HFONT                       hSys;
    } hFont;                        /* 字体 */
    uint8_t                         pBuf[];
} PICTUREEDITTOOLPAINTWNDEXTRA, * PPICTUREEDITTOOLPAINTWNDEXTRA;

typedef struct tagPICTUREEDITTOOLPAPERWNDEXTRA {
    HANDLE                          hHeap;
    HINSTANCE                       hInst;
    HWND                            hSelf;
    PPICTUREEDITTOOLPAINTWNDEXTRA   pPaint;
    HANDLE                          hPaintThread;
    HANDLE                          hPaintEvent;    // 绘图事件，外部触发，启动一次绘图线程
    HANDLE                          hRedrawEvent;   // 调用 RedrawWindow 后的事件，由 WM_PAINT 消息触发告诉线程贴图已完成，可以接收下一个绘图事件
    RECT                            rcClientSize;
    BOOL                            bRedraw;        // 由绘图线程置 TRUE。WM_PAINT 消息如果检测到 TRUE，说明绘图线程已准备好图像，可以按照 rcClientSize 大小贴图，并置成 FALSE
    PPICTUREEDITTOOLREDRAWBUF       pBuf;           // 绘图线程管理的图像数据，重绘新的图片在这里完成，画完后提供给 WM_PAINT 消息，WM_PAINT 需要将内容复制走
} PICTUREEDITTOOLPAPERWNDEXTRA, * PPICTUREEDITTOOLPAPERWNDEXTRA;

typedef struct tagPICTUREEDITTOOLPAINTZOOM {
    HANPCSTR                        pText;
    HANINT                          nZoom;
    void                            (*Callback)(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
} PICTUREEDITTOOLPAINTZOOM;

static void RegisterHANPictureEditToolPaper(HINSTANCE hInst);

static LRESULT CALLBACK PictureEditToolPaintWndProc(HWND hPictureEditToolPaint, UINT message, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK PictureEditToolPaperWndProc(HWND hPictureEditToolPaper, UINT message, WPARAM wParam, LPARAM lParam);

static LRESULT PaintCreateCallback(HWND hPictureEditToolPaint, LPARAM lParam);
static void PaintSizeCallback(HWND hPictureEditToolPaint, PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo);
static LRESULT PaintHScrollCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nReq);
static LRESULT PaintVScrollCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nReq);
static LRESULT PaintMouseWheelCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANINT nUnit, WORD nVK);
static void PaintCommandCallback(HWND hPictureEditToolPaint, PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WPARAM wParam, LPARAM lParam);
static void PaintDestroyCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo);
static void ExternalZoomCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANINT nZoom);
static void PaintRedrawCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo);
static void InitRedrawParam(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo);
static inline void GetPaintClientRect(RECT* pClient, const RECT* pPaint);
static void MovePaintScroll(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, const RECT* pPaintRect);
static void GetPaintPictureResolution(PPICTURERESOLUTION pResolution, HANPCPICTUREINFO pPictureInfo);
static void ZoomCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nCommand);
static void UpdatePaintScroll(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANPPICTURE pPicture, const RECT* pPaintSize, HANINT nZoom);
static HANINT CalcScrollPos(const SCROLLINFO* pOldScroll, const SCROLLINFO* pNewScroll);
static uint32_t GetZoomSize(uint32_t nSize, HANINT nZoom);
static LONG GetRestoreSize(LONG nSize, HANINT nZoom);
static HANPPICTURE GetPaintPicture(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo);
static void UpdatePicturePaint(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo); /* 更新要绘制的内容 */

static LRESULT PaperCreateCallback(HWND hPictureEditToolPaper, LPARAM lParam);
static void PaperPaintCallback(HDC hDC, PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo);
static void PaperMouseMoveCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, PPOINT pPos);
static void PaperDestroyCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo);
static void PaperRedrawCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo);

static DWORD PaperRedrawThread(void* pParam);
static PPICTUREEDITTOOLREDRAWBUF AllocPaintPixelInfo(PPICTUREEDITTOOLREDRAWBUF pBuf, HANDLE hHeap, RECT* pPaintSize);
static void PaperPaintBackground(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaper);

static void PaintCallbackZoom001250(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom002500(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom005000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom010000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom020000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom030000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom040000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom050000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);
static void PaintCallbackZoom100000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize);

static void PaintCallbackZoomOut(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize, LONG nZoom);
static void PaintCallbackZoomIn(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize, LONG nZoom);

static void GetPaintPaperRect(HANPCPICTURE pPicture, const RECT* pPaintSize, RECT* pPaperSize, LONG nZoom);
static void GetPaintPictureRect(PPICTUREEDITTOOLREDRAWPARAM pRedrawParam, RECT* pPictureSize);
static inline PICTURERGBA UpdateRGBA(PICTURERGBA rgbaFore, PICTURERGBA rgbaBack, PPICTUREEDITTOOLREDRAWPARAM pRedrawParam);
static inline void UpdateAlpha(PPICTURERGBA pRGBA, HANDOUBLE kAlpha);
static inline PICTURERGBA UpdateGrayscale(PICTURERGBA rgbaPixel);
static inline PICTURERGBA UpdateGama(PICTURERGBA rgbaPixel, HANDOUBLE kGama);
static inline PICTURERGBA UpdateInvert(PICTURERGBA rgbaPixel);

static const PICTURERGBA sg_pAlphaColor[2] = {
    [0] = {
        .r = 0xFF,
        .g = 0xFF,
        .b = 0xFF,
        .a = 0xFF,
    },
    [1] = {
        .r = 0xCC,
        .g = 0xCC,
        .b = 0xCC,
        .a = 0xFF,
    },
};
PICTUREEDITTOOLPAINTZOOM sg_pZoom[PICTURE_EDIT_TOOL_ZOOM_CNT] = {
    [PICTURE_EDIT_TOOL_ZOOM_001250] = {
        .pText = TEXT("12.5%"),
        .nZoom = -8,
        .Callback = PaintCallbackZoom001250,
    },
    [PICTURE_EDIT_TOOL_ZOOM_002500] = {
        .pText = TEXT("25%"),
        .nZoom = -4,
        .Callback = PaintCallbackZoom002500,
    },
    [PICTURE_EDIT_TOOL_ZOOM_005000] = {
        .pText = TEXT("50%"),
        .nZoom = -2,
        .Callback = PaintCallbackZoom005000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_010000] = {
        .pText = TEXT("100%"),
        .nZoom = 1,
        .Callback = PaintCallbackZoom010000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_020000] = {
        .pText = TEXT("200%"),
        .nZoom = 2,
        .Callback = PaintCallbackZoom020000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_030000] = {
        .pText = TEXT("300%"),
        .nZoom = 3,
        .Callback = PaintCallbackZoom030000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_040000] = {
        .pText = TEXT("400%"),
        .nZoom = 4,
        .Callback = PaintCallbackZoom040000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_050000] = {
        .pText = TEXT("500%"),
        .nZoom = 5,
        .Callback = PaintCallbackZoom050000,
    },
    [PICTURE_EDIT_TOOL_ZOOM_100000] = {
        .pText = TEXT("1000%"),
        .nZoom = 10,
        .Callback = PaintCallbackZoom100000,
    },
};

void RegisterHANPictureEditToolPaint(HINSTANCE hInst, HBRUSH hBackground)
{
    WNDCLASSEX wcex = {
        .cbSize         = sizeof(WNDCLASSEX),
        .style          = 0,
        .lpfnWndProc    = PictureEditToolPaintWndProc,
        .cbClsExtra     = 0,
        .cbWndExtra     = 0,
        .hInstance      = hInst,
        .hIcon          = LoadIcon(NULL, IDI_APPLICATION),
        .hCursor        = LoadCursor(NULL, IDC_ARROW),
        .hbrBackground  = hBackground,
        .lpszMenuName   = NULL,
        .lpszClassName  = HAN_PICTURE_EDIT_TOOL_PAINT_CLASS,
        .hIconSm        = NULL,
    };
    RegisterClassEx(&wcex);

    RegisterHANPictureEditToolPaper(hInst);
}

void PictureEditToolPaintSetPaintId(HWND hEditToolPaint, HANSIZE nId)
{
    SendMessage(hEditToolPaint, PETPTM_SETPAINTID, (WPARAM)nId, (LPARAM)0);
}
HANSIZE PictureEditToolPaintGetPaintId(HWND hEditToolPaint)
{
    return SendMessage(hEditToolPaint, PETPTM_GETPAINTID, (WPARAM)0, (LPARAM)0);
}

void PictureEditToolPaintRedraw(HWND hEditToolPaint)
{
    SendMessage(hEditToolPaint, PETPTM_REDRAW, 0, 0);
}
void PictureEditToolPaintSetAlpha(HWND hEditToolPaint, uint32_t nAlpha, BOOL bRedraw)
{
    SendMessage(hEditToolPaint, PETPTM_SETALPHA, nAlpha, 0);
    if (TRUE == bRedraw) { SendMessage(hEditToolPaint, PETPTM_REDRAW, 0, 0); }
}
void PictureEditToolPaintSetGrayscale(HWND hEditToolPaint, BOOL bGrayscale, BOOL bRedraw)
{
    SendMessage(hEditToolPaint, PETPTM_SETGRAYSCALE, bGrayscale, 0);
    if (TRUE == bRedraw) { SendMessage(hEditToolPaint, PETPTM_REDRAW, 0, 0); }
}
void PictureEditToolPaintSetGama(HWND hEditToolPaint, HANDOUBLE* pGama, BOOL bRedraw)
{
    SendMessage(hEditToolPaint, PETPTM_SETGAMA, 0, (LPARAM)pGama);
    if (TRUE == bRedraw) { SendMessage(hEditToolPaint, PETPTM_REDRAW, 0, 0); }
}
void PictureEditToolPaintSetInvert(HWND hEditToolPaint, BOOL bInvert, BOOL bRedraw)
{
    SendMessage(hEditToolPaint, PETPTM_SETINVERT, bInvert, 0);
    if (TRUE == bRedraw) { SendMessage(hEditToolPaint, PETPTM_REDRAW, 0, 0); }
}

static void RegisterHANPictureEditToolPaper(HINSTANCE hInst)
{
    WNDCLASSEX wcex = {
        .cbSize         = sizeof(WNDCLASSEX),
        .style          = 0,
        .lpfnWndProc    = PictureEditToolPaperWndProc,
        .cbClsExtra     = 0,
        .cbWndExtra     = 0,
        .hInstance      = hInst,
        .hIcon          = LoadIcon(NULL, IDI_APPLICATION),
        .hCursor        = LoadCursor(NULL, IDC_ARROW),
        .hbrBackground  = GetStockObject(NULL_BRUSH),
        .lpszMenuName   = NULL,
        .lpszClassName  = HAN_PICTURE_EDIT_TOOL_PAPER_CLASS,
        .hIconSm        = NULL,
    };
    RegisterClassEx(&wcex);
}

static LRESULT CALLBACK PictureEditToolPaintWndProc(HWND hPictureEditToolPaint, UINT message, WPARAM wParam, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;

    // 读取属性
    PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo = (PPICTUREEDITTOOLPAINTWNDEXTRA)GetWindowLongPtr(hPictureEditToolPaint, GWLP_USERDATA);

    switch (message) {
        case WM_CREATE: {
            lWndProcRet = PaintCreateCallback(hPictureEditToolPaint, lParam);
        } break;
        case WM_SIZE: {
            PaintSizeCallback(hPictureEditToolPaint, etpInfo);
        } break;
        case WM_HSCROLL: {
            lWndProcRet = PaintHScrollCallback(etpInfo, LOWORD(wParam));
        } break;
        case WM_VSCROLL: {
            lWndProcRet = PaintVScrollCallback(etpInfo, LOWORD(wParam));
        } break;
        case WM_MOUSEWHEEL: {
            PaintMouseWheelCallback(etpInfo, GET_WHEEL_DELTA_WPARAM(wParam), GET_KEYSTATE_WPARAM(wParam));
        } break;
        case WM_COMMAND: {
            PaintCommandCallback(hPictureEditToolPaint, etpInfo, wParam, lParam);
        } break;
        case WM_DESTROY: {
            PaintDestroyCallback(etpInfo);
            lWndProcRet = DefWindowProc(hPictureEditToolPaint, message, wParam, lParam);
        } break;

        case PCTM_ZOOM: {
            ExternalZoomCallback(etpInfo, (HANINT)wParam);
        } break;
        case PETPTM_SETPAINTID: {
            etpInfo->picture.nPaintId = (HANSIZE)wParam;
            UpdatePicturePaint(etpInfo);
        } break;
        case PETPTM_GETPAINTID: {
            lWndProcRet = (LRESULT)(etpInfo->picture.nPaintId);
        } break;
        case PETPTM_REDRAW: {
            PaintRedrawCallback(etpInfo);
        } break;
        case PETPTM_SETALPHA: {
            etpInfo->kAlpha = ((HANDOUBLE)wParam) / 100.0;
        } break;
        case PETPTM_SETGRAYSCALE: {
            etpInfo->bGrayscale = (BOOL)wParam;
        } break;
        case PETPTM_SETGAMA: {
            etpInfo->kGama = *((HANDOUBLE*)lParam);
        } break;
        case PETPTM_SETINVERT: {
            etpInfo->bInvert = (BOOL)wParam;
        } break;

        default: {
            lWndProcRet = DefWindowProc(hPictureEditToolPaint, message, wParam, lParam);
        } break;
    }

    return lWndProcRet;
}
static LRESULT CALLBACK PictureEditToolPaperWndProc(HWND hPictureEditToolPaper, UINT message, WPARAM wParam, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;

    // 读取属性
    PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo = (PPICTUREEDITTOOLPAPERWNDEXTRA)GetWindowLongPtr(hPictureEditToolPaper, GWLP_USERDATA);

    switch (message) {
        case WM_CREATE: {
            lWndProcRet = PaperCreateCallback(hPictureEditToolPaper, lParam);
        } break;
        case WM_ERASEBKGND: {
            lWndProcRet = (LRESULT)TRUE;
        } break;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            /* 开始绘图 */
            HDC hDC = BeginPaint(hPictureEditToolPaper, &ps);
            /* 绘制内容 */
            PaperPaintCallback(hDC, paperInfo);
            /* 结束绘图 */
            EndPaint(hPictureEditToolPaper, &ps);
            /* 释放绘图线程 */
            SetEvent(paperInfo->hRedrawEvent);
        } break;
        case WM_MOUSEMOVE: {
            POINT ptPos = {
                .x = LOWORD(lParam),
                .y = HIWORD(lParam),
            };
            PaperMouseMoveCallback(paperInfo, &ptPos);
        } break;
        case WM_DESTROY: {
            PaperDestroyCallback(paperInfo);
            lWndProcRet = DefWindowProc(hPictureEditToolPaper, message, wParam, lParam);
        } break;

        case PETPPM_REDRAW: {
            PaperRedrawCallback(paperInfo);
        } break;

        default: {
            lWndProcRet = DefWindowProc(hPictureEditToolPaper, message, wParam, lParam);
        } break;
    }

    return lWndProcRet;
}

static LRESULT PaintCreateCallback(HWND hPictureEditToolPaint, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;
    PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo = NULL;
    HINSTANCE hInst = ((LPCREATESTRUCT)lParam)->hInstance;
    HANPPICTUREINFO pPictureInfo = ((LPCREATESTRUCT)lParam)->lpCreateParams;
    RECT rcClientSize;
    RECT rcPaperSize;
    PICTURERESOLUTION pxResolution;
    HANSIZE nPaintPictureSize;

    HANINT nWinX;
    HANINT nWinY;
    HANINT nWinW;
    HANINT nWinH;

    HANDLE hHeap = GetProcessHeap();
    if (NULL == hHeap) { lWndProcRet = -1; }
    if (-1 != lWndProcRet)
    {
        GetClientRect(hPictureEditToolPaint, &rcClientSize);
        GetPaintPictureResolution(&pxResolution, pPictureInfo);
        nPaintPictureSize = GetPictureMemSize(&pxResolution);
        etpInfo = (PPICTUREEDITTOOLPAINTWNDEXTRA)HANWinHeapAlloc(hHeap, NULL, sizeof(PICTUREEDITTOOLPAINTWNDEXTRA) + nPaintPictureSize);
        if (NULL == etpInfo) { lWndProcRet = -1; }
    }
    /* 初始化以及首次分配绘图缓存 */
    if (-1 != lWndProcRet)
    {
        SetWindowLongPtr(hPictureEditToolPaint, GWLP_USERDATA, (LONG_PTR)etpInfo);

        etpInfo->hHeap = hHeap;
        etpInfo->hInst = hInst;
        etpInfo->hSelf = hPictureEditToolPaint;
        etpInfo->hEditTool =((LPCREATESTRUCT)lParam)->hwndParent;
        etpInfo->hConsole = NULL;
        etpInfo->picture.nPaintId = 0;
        etpInfo->picture.pInfo = pPictureInfo;
        etpInfo->picture.pPicture = (HANPPICTURE)(etpInfo->pBuf);
        etpInfo->bPainting = FALSE;
        etpInfo->bPending = FALSE;
        /* 这里还没创建线程，可以安全分配内存 */
        etpInfo->redrawParam.pBuf = AllocPaintPixelInfo(NULL, etpInfo->hHeap, &rcClientSize);
        if (NULL == etpInfo->redrawParam.pBuf)
        {
            HANWinHeapFree(hHeap, 0, etpInfo);
            lWndProcRet = -1;
        }
    }
    /* 创建窗口 */
    if ((NULL != etpInfo) && (NULL != etpInfo->redrawParam.pBuf))
    {
        InitRedrawParam(etpInfo);

        etpInfo->hFont.hHex = CreateFontIndirect(&g_lfHexFont);
        etpInfo->hFont.hSys = CreateFontIndirect(&g_lfSysFont);

        UpdatePictureMap(etpInfo->picture.pPicture, &pxResolution);
        UpdatePicturePaint(etpInfo);

        GetPaintPaperRect(pPictureInfo->pPicture[0], &rcClientSize, &rcPaperSize, sg_pZoom[HAN_PICTURE_EDIT_TOOL_DEFAULT_ZOOM].nZoom);
        etpInfo->picture.hPaper = CreateWindow(HAN_PICTURE_EDIT_TOOL_PAPER_CLASS, NULL,
            WS_CHILD | WS_VISIBLE,
            rcPaperSize.left, rcPaperSize.top, GetRectW(&rcPaperSize), GetRectH(&rcPaperSize),
            hPictureEditToolPaint, (HMENU)WID_PICTURE_EDIT_TOOL_PAINT_PAPER, hInst, etpInfo
        );
        nWinX = rcClientSize.right - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
        nWinY = 0;
        nWinW = HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
        nWinH = GetRectH(&rcClientSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_HEIGHT + 1;
        etpInfo->picture.hVScroll = CreateWindow(TEXT("scrollbar"), NULL,
            WS_CHILD | WS_VISIBLE | SBS_VERT,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolPaint, (HMENU)WID_PICTURE_EDIT_TOOL_PAINT_VSCROLL, hInst, NULL
        );
        nWinX = 0;
        nWinY = rcClientSize.bottom - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
        nWinW = GetRectW(&rcClientSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH + 1;
        nWinH = HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
        etpInfo->picture.hHScroll = CreateWindow(TEXT("scrollbar"), NULL,
            WS_CHILD | WS_VISIBLE | SBS_HORZ,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolPaint, (HMENU)WID_PICTURE_EDIT_TOOL_PAINT_HSCROLL, hInst, NULL
        );

        nWinX = GetRectW(&rcClientSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH + 1;
        nWinY = GetRectH(&rcClientSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_HEIGHT + 1;
        nWinW = HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH;
        nWinH = HAN_PICTURE_EDIT_TOOL_ZOOM_OPTION_HEIGHT * PICTURE_EDIT_TOOL_ZOOM_CNT;
        etpInfo->zoom.hZoom = CreateWindow(TEXT("combobox"), NULL,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST,
            nWinX, nWinY, nWinW, nWinH,
            hPictureEditToolPaint, (HMENU)WID_PICTURE_EDIT_TOOL_PAINT_ZOOM, hInst, NULL
        );

        SendMessage(etpInfo->zoom.hZoom, WM_SETFONT, (WPARAM)(etpInfo->hFont.hSys), (LPARAM)TRUE);

        etpInfo->zoom.nZoomId = HAN_PICTURE_EDIT_TOOL_DEFAULT_ZOOM;
        ComboBoxAddStringStructArr(etpInfo->zoom.hZoom, sg_pZoom, sizeof(PICTUREEDITTOOLPAINTZOOM), StructMemberOffset(PICTUREEDITTOOLPAINTZOOM, pText), ArrLen(sg_pZoom));
        ComboBoxSetCursel(etpInfo->zoom.hZoom, etpInfo->zoom.nZoomId);
        UpdatePaintScroll(etpInfo, GetPaintPicture(etpInfo), &rcClientSize, sg_pZoom[etpInfo->zoom.nZoomId].nZoom);
    }

    return lWndProcRet;
}
static void PaintSizeCallback(HWND hPictureEditToolPaint, PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    HANPPICTURE pPicture = GetPaintPicture(etpInfo);
    RECT rcPaintSize;
    RECT rcPaintClientSize;
    RECT rcPaperSize;

    HANINT nWinX;
    HANINT nWinY;
    HANINT nWinW;
    HANINT nWinH;

    GetClientRect(hPictureEditToolPaint, &rcPaintSize);
    GetPaintClientRect(&rcPaintClientSize, &rcPaintSize);

    GetPaintPaperRect(pPicture, &rcPaintClientSize, &rcPaperSize, sg_pZoom[ComboBoxGetCursel(etpInfo->zoom.hZoom)].nZoom);
    nWinX = rcPaperSize.left;
    nWinY = rcPaperSize.top;
    nWinW = GetRectW(&rcPaperSize);
    nWinH = GetRectH(&rcPaperSize);
    SetWindowPos(etpInfo->picture.hPaper, HWND_BOTTOM, nWinX, nWinY, nWinW, nWinH, 0);

    nWinX = GetRectW(&rcPaintSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH + 1;
    nWinY = GetRectH(&rcPaintSize) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_HEIGHT + 1;
    nWinW = HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH;
    nWinH = HAN_PICTURE_EDIT_TOOL_ZOOM_OPTION_HEIGHT * PICTURE_EDIT_TOOL_ZOOM_CNT;
    SetWindowPos(etpInfo->zoom.hZoom, HWND_TOP, nWinX, nWinY, nWinW, nWinH, 0);
    
    MovePaintScroll(etpInfo, &rcPaintSize);
    UpdatePaintScroll(etpInfo, pPicture, &rcPaintClientSize, sg_pZoom[etpInfo->zoom.nZoomId].nZoom);
}
static LRESULT PaintHScrollCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nReq)
{
    LRESULT lRet = (LRESULT)FALSE;
    HANINT nPos = 0;
    SCROLLINFO siScroll = { .cbSize = sizeof(SCROLLINFO), };

    switch (nReq) {
        case SB_THUMBTRACK: {
            siScroll.fMask = SIF_TRACKPOS;
            GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
            nPos = siScroll.nTrackPos;
        } break;
        case SB_LINELEFT: {
            siScroll.fMask = SIF_POS | SIF_RANGE;
            GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_UNIT;
        } break;
        case SB_LINERIGHT: {
            siScroll.fMask = SIF_POS | SIF_RANGE;
            GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos + HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_UNIT;
        } break;
        case SB_PAGELEFT: {
            siScroll.fMask = SIF_POS | SIF_RANGE | SIF_PAGE;
            GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos - (HANINT)(siScroll.nPage);
        } break;
        case SB_PAGERIGHT: {
            siScroll.fMask = SIF_POS | SIF_RANGE | SIF_PAGE;
            GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos + (HANINT)(siScroll.nPage);
        } break;

        default: {
            lRet = (LRESULT)TRUE;
        } break;
    }

    if ((LRESULT)FALSE == lRet)
    {
        siScroll.fMask = SIF_POS;
        siScroll.nPos = nPos;
        SetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll, TRUE);
        PictureEditToolPaintRedraw(etpInfo->hSelf);
    }

    return lRet;
}
static LRESULT PaintVScrollCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nReq)
{
    LRESULT lRet = (LRESULT)FALSE;
    HANINT nPos = 0;
    SCROLLINFO siScroll = { .cbSize = sizeof(SCROLLINFO), };

    switch (nReq) {
        case SB_THUMBTRACK: {
            siScroll.fMask = SIF_TRACKPOS;
            GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
            nPos = siScroll.nTrackPos;
        } break;
        case SB_LINEUP: {
            siScroll.fMask = SIF_POS | SIF_RANGE;
            GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_UNIT;
        } break;
        case SB_LINEDOWN: {
            siScroll.fMask = SIF_POS | SIF_RANGE | SIF_PAGE;
            GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos + HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_UNIT;
        } break;
        case SB_PAGEUP: {
            siScroll.fMask = SIF_POS | SIF_RANGE | SIF_PAGE;
            GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos - (HANINT)(siScroll.nPage);
        } break;
        case SB_PAGEDOWN: {
            siScroll.fMask = SIF_POS | SIF_RANGE | SIF_PAGE;
            GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
            nPos = siScroll.nPos + (HANINT)(siScroll.nPage);
        } break;

        default: {
            lRet = (LRESULT)TRUE;
        } break;
    }

    if ((LRESULT)FALSE == lRet)
    {
        siScroll.fMask = SIF_POS;
        siScroll.nPos = nPos;
        SetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll, TRUE);
        PictureEditToolPaintRedraw(etpInfo->hSelf);
    }

    return lRet;
}
static LRESULT PaintMouseWheelCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANINT nUnit, WORD nVK)
{
    LRESULT lRet = FALSE;
    HANINT nStep = nUnit / WHEEL_DELTA;
    WORD nReq;

    switch (nVK) {
        case 0: {
            if (nStep < 0)
            {
                nStep = -nStep;
                nReq = SB_LINEDOWN;
            }
            else { nReq = SB_LINEUP; }
            for (HANINT iLoop = 0; iLoop < nStep; iLoop++) { PaintVScrollCallback(etpInfo, nReq); }
        } break;
        case MK_CONTROL: {
            if (nStep < 0)
            {
                nStep = -nStep;
                nReq = SB_LINERIGHT;
            }
            else { nReq = SB_LINELEFT; }
            for (HANINT iLoop = 0; iLoop < nStep; iLoop++) { PaintHScrollCallback(etpInfo, nReq); }
        } break;
        default: { lRet = TRUE; } break;
    }

    return lRet;
}
static void PaintCommandCallback(HWND hPictureEditToolPaint, PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WPARAM wParam, LPARAM lParam)
{
    (void)hPictureEditToolPaint;
    (void)lParam;
    
    switch (LOWORD(wParam)) {
        case WID_PICTURE_EDIT_TOOL_PAINT_ZOOM: {
            ZoomCallback(etpInfo, HIWORD(wParam));
        } break;

        default: { } break;
    }
}
static void PaintDestroyCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    HANWinHeapFree(etpInfo->hHeap, 0, etpInfo->redrawParam.pBuf);
    HANWinHeapFree(etpInfo->hHeap, 0, etpInfo);
}
static void ExternalZoomCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANINT nZoom)
{
    HANINT nCurrentZoom = ComboBoxGetCursel(etpInfo->zoom.hZoom);
    HANINT nTargetZoom;
    
    nTargetZoom = nCurrentZoom + nZoom;

    if (nTargetZoom < 0) { nTargetZoom = 0; }
    if (PICTURE_EDIT_TOOL_ZOOM_CNT <= nTargetZoom) { nTargetZoom = PICTURE_EDIT_TOOL_ZOOM_CNT - 1; }

    if (nTargetZoom != nCurrentZoom)
    {
        ComboBoxSetCursel(etpInfo->zoom.hZoom, nTargetZoom);
        ZoomCallback(etpInfo, CBN_SELCHANGE);
    }
}
static void PaintRedrawCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    PPICTUREEDITTOOLREDRAWPARAM pRedrawParam = &(etpInfo->redrawParam);
    SCROLLINFO siScroll = {
        .cbSize = sizeof(SCROLLINFO),
        .fMask = SIF_PAGE | SIF_POS,
    };

    if (FALSE == etpInfo->bPainting)
    {
        GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siScroll);
        pRedrawParam->posVScroll = siScroll.nPos;
        pRedrawParam->pageVScroll = siScroll.nPage;
        GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siScroll);
        pRedrawParam->posHScroll = siScroll.nPos;
        pRedrawParam->pageHScroll = siScroll.nPage;
        pRedrawParam->nZoomId = ComboBoxGetCursel(etpInfo->zoom.hZoom);
        GetClientRect(etpInfo->hSelf, &(pRedrawParam->rcPaint));
        GetClientRect(etpInfo->picture.hPaper, &(pRedrawParam->pBuf->rcRedraw));
        pRedrawParam->pPicture = GetPaintPicture(etpInfo);
        pRedrawParam->kAlpha = etpInfo->kAlpha;
        pRedrawParam->bGrayscale = etpInfo->bGrayscale;
        pRedrawParam->kGama = etpInfo->kGama;
        pRedrawParam->bInvert = etpInfo->bInvert;

        etpInfo->bPending = FALSE;
        etpInfo->bPainting = TRUE;
        SendMessage(etpInfo->picture.hPaper, PETPPM_REDRAW, 0, 0);
    }
    else { etpInfo->bPending = TRUE; }
}
static void InitRedrawParam(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    etpInfo->kAlpha = 1.0;
    etpInfo->bGrayscale = FALSE;
    etpInfo->kGama = 1.0;
    etpInfo->bInvert = FALSE;
}
static inline void GetPaintClientRect(RECT* pClient, const RECT* pPaint)
{
    pClient->left = pPaint->left;
    pClient->top = pPaint->top;
    pClient->right = pPaint->right - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
    pClient->bottom = pPaint->bottom - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
}
static void MovePaintScroll(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, const RECT* pPaintRect)
{
    HANINT nX;
    HANINT nY;
    HANINT nW;
    HANINT nH;
    /* 垂直 */
    nX = pPaintRect->right - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
    nY = 0;
    nW = HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
    nH = GetRectH(pPaintRect) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_HEIGHT + 1;
    MoveWindow(etpInfo->picture.hVScroll, nX, nY, nW, nH, FALSE);
    /* 水平 */
    nX = 0;
    nY = pPaintRect->bottom - HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
    nW = GetRectW(pPaintRect) - HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH + 1;
    nH = HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH;
    MoveWindow(etpInfo->picture.hHScroll, nX, nY, nW, nH, FALSE);
}
static void GetPaintPictureResolution(PPICTURERESOLUTION pResolution, HANPCPICTUREINFO pPictureInfo)
{
    *pResolution = pPictureInfo->pPicture[0]->pxResolution;
    for (HANSIZE iLoop = 1; iLoop < pPictureInfo->nCnt; iLoop++)
    {
        if (pResolution->pxWidth < pPictureInfo->pPicture[iLoop]->pxResolution.pxWidth) { pResolution->pxWidth = pPictureInfo->pPicture[iLoop]->pxResolution.pxWidth; }
        if (pResolution->pxHeight < pPictureInfo->pPicture[iLoop]->pxResolution.pxHeight) { pResolution->pxHeight = pPictureInfo->pPicture[iLoop]->pxResolution.pxHeight; }
    }
}
static void ZoomCallback(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, WORD nCommand)
{
    RECT rcPaintSize;
    RECT rcPaintClientSize;
    RECT rcPaperSize;
    HANINT nZoomId;
    HANINT nZoom;
    HANPPICTURE pPicture = GetPaintPicture(etpInfo);

    if (CBN_SELCHANGE == nCommand)
    {
        nZoomId = ComboBoxGetCursel(etpInfo->zoom.hZoom);
        if (nZoomId != etpInfo->zoom.nZoomId)
        {
            nZoom = sg_pZoom[nZoomId].nZoom;
            etpInfo->zoom.nZoomId = nZoomId;
            GetClientRect(etpInfo->hSelf, &rcPaintSize);
            GetPaintClientRect(&rcPaintClientSize, &rcPaintSize);
            GetPaintPaperRect(pPicture, &rcPaintClientSize, &rcPaperSize, nZoom);
            SetWindowPos(etpInfo->picture.hPaper, HWND_BOTTOM, rcPaperSize.left, rcPaperSize.top, GetRectW(&rcPaperSize), GetRectH(&rcPaperSize), 0);
            UpdatePaintScroll(etpInfo, pPicture, &rcPaintClientSize, nZoom);
        }
    }
}
static void UpdatePaintScroll(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo, HANPPICTURE pPicture, const RECT* pPaintSize, HANINT nZoom)
{
    PPICTURERESOLUTION pResolution = &(pPicture->pxResolution);
    UINT nPaintW = (UINT)GetRectW(pPaintSize);
    UINT nPaintH = (UINT)GetRectH(pPaintSize);
    HANINT nPictureZoomW = GetZoomSize(pResolution->pxWidth, nZoom);
    HANINT nPictureZoomH = GetZoomSize(pResolution->pxHeight, nZoom);
    SCROLLINFO siOldScroll = {
        .cbSize = sizeof(SCROLLINFO),
        .fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
        .nMin = 0,
    };
    SCROLLINFO siNewScroll = {
        .cbSize = sizeof(SCROLLINFO),
        .fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
        .nMin = 0,
    };
    
    /* 更新垂直滚动条 */
    GetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siOldScroll);
    siNewScroll.nMax = nPictureZoomH - 1;
    siNewScroll.nPage = nPaintH;
    siNewScroll.nPos = CalcScrollPos(&siOldScroll, &siNewScroll);
    SetScrollInfo(etpInfo->picture.hVScroll, SB_CTL, &siNewScroll, FALSE);
    /* 更新水平滚动条 */
    GetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siOldScroll);
    siNewScroll.nMax = nPictureZoomW - 1;
    siNewScroll.nPage = nPaintW;
    siNewScroll.nPos = CalcScrollPos(&siOldScroll, &siNewScroll);
    SetScrollInfo(etpInfo->picture.hHScroll, SB_CTL, &siNewScroll, FALSE);

    PictureEditToolPaintRedraw(etpInfo->hSelf);
    RedrawWindow(etpInfo->picture.hHScroll, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
    RedrawWindow(etpInfo->picture.hVScroll, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
}
static HANINT CalcScrollPos(const SCROLLINFO* pOldScroll, const SCROLLINFO* pNewScroll)
{
    HANDOUBLE nOldHalfPage = (HANDOUBLE)(pOldScroll->nPage) / (HANDOUBLE)2;
    HANDOUBLE nNewHalfPage = (HANDOUBLE)(pNewScroll->nPage) / (HANDOUBLE)2;
    HANDOUBLE kZoom = (HANDOUBLE)(pNewScroll->nMax + 1) / (HANDOUBLE)(pOldScroll->nMax + 1);
    
    return (HANINT)((pOldScroll->nPos + nOldHalfPage) * kZoom - nNewHalfPage);
}
static uint32_t GetZoomSize(uint32_t nSize, HANINT nZoom)
{
    uint32_t nRet;

    if (0 < nZoom) { nRet = nSize * nZoom; }
    else { nRet = nSize / (-nZoom); }

    return nRet;
}
static LONG GetRestoreSize(LONG nSize, HANINT nZoom)
{
    LONG nRet;

    if (0 < nZoom) { nRet = nSize / nZoom; }
    else { nRet = nSize * (-nZoom); }

    return nRet;
}
static HANPPICTURE GetPaintPicture(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    return etpInfo->picture.pInfo->pPicture[etpInfo->picture.nPaintId];
}
static void UpdatePicturePaint(PPICTUREEDITTOOLPAINTWNDEXTRA etpInfo)
{
    HANPPICTURE pPicture = GetPaintPicture(etpInfo);
    PPICTURERGBA* pSrc = pPicture->pPictureMap;
    PPICTURERGBA* pDest = etpInfo->picture.pPicture->pPictureMap;
    HANSIZE nOffset;

    nOffset = 0;
    for (uint32_t nRow = 0; nRow < pPicture->pxResolution.pxHeight; nRow++)
    {
        for (uint32_t nCol = 0; nCol < pPicture->pxResolution.pxWidth; nCol++)
        {
            pDest[nRow][nCol] = pSrc[nRow][nCol];
            nOffset++;
        }
    }
}

static LRESULT PaperCreateCallback(HWND hPictureEditToolPaper, LPARAM lParam)
{
    LRESULT lWndProcRet = 0;
    PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo;
    HINSTANCE hInst = ((LPCREATESTRUCT)lParam)->hInstance;
    PPICTUREEDITTOOLPAINTWNDEXTRA pParent = ((LPCREATESTRUCT)lParam)->lpCreateParams;
    RECT rcClientSize;

    HANDLE hHeap = GetProcessHeap();
    if (NULL == hHeap) { lWndProcRet = -1; }
    if (-1 != lWndProcRet)
    {
        paperInfo = (PPICTUREEDITTOOLPAPERWNDEXTRA)HANWinHeapAlloc(hHeap, NULL, sizeof(PICTUREEDITTOOLPAPERWNDEXTRA));
        if (NULL == paperInfo) { lWndProcRet = -1; }
    }
    /* 创建窗口 */
    if (-1 != lWndProcRet)
    {
        SetWindowLongPtr(hPictureEditToolPaper, GWLP_USERDATA, (LONG_PTR)paperInfo);

        GetClientRect(hPictureEditToolPaper, &rcClientSize);

        paperInfo->hHeap = hHeap;
        paperInfo->hInst = hInst;
        paperInfo->hSelf = hPictureEditToolPaper;
        paperInfo->pPaint = pParent;
        paperInfo->bRedraw = FALSE;
        /* 这里还没接收过 WM_PAINT 消息，可以安全分配内存 */
        paperInfo->pBuf = AllocPaintPixelInfo(NULL, paperInfo->hHeap, &rcClientSize);
        if (NULL == paperInfo->pBuf)
        {
            HANWinHeapFree(hHeap, 0, paperInfo);
            lWndProcRet = -1;
        }
    }
    if (-1 != lWndProcRet)
    {
        paperInfo->hPaintThread = CreateThread(NULL, 0, PaperRedrawThread, paperInfo, 0, NULL);
        /* 由于需要支持多窗口，因此事件不能有名称，否则不同窗口创建同一名称的事件会导致 BUG */
        paperInfo->hPaintEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
        paperInfo->hRedrawEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
        if ((NULL == paperInfo->hPaintThread) || (NULL == paperInfo->hPaintEvent) || (NULL == paperInfo->hRedrawEvent)) { lWndProcRet = -1; }
    }

    return lWndProcRet;
}
static void PaperPaintCallback(HDC hDC, PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo)
{
    BITMAPINFO bmiPaint;
    PPICTUREEDITTOOLREDRAWBUF pBuf = paperInfo->pBuf;
    LONG nWinW;
    LONG nWinH;

    if (TRUE == paperInfo->bRedraw)
    {
        /* 重新分配画布自己的内存 */
        pBuf = AllocPaintPixelInfo(pBuf, paperInfo->hHeap, &(paperInfo->pPaint->redrawParam.pBuf->rcRedraw));

        if (NULL != pBuf)
        {
            paperInfo->pBuf = pBuf;

            pBuf->rcRedraw = paperInfo->pPaint->redrawParam.pBuf->rcRedraw;
            pBuf->pPicture = paperInfo->pPaint->redrawParam.pBuf->pPicture;
            nWinW = GetRectW(&(pBuf->rcRedraw));
            nWinH = GetRectH(&(pBuf->rcRedraw));
            memcpy(pBuf->pPixel, paperInfo->pPaint->redrawParam.pBuf->pPixel, nWinW * nWinH * sizeof(PICTUREWINPIXEL));
            memcpy(pBuf->pPicturePos, paperInfo->pPaint->redrawParam.pBuf->pPicturePos, nWinW * nWinH * sizeof(POINT));

            paperInfo->bRedraw = FALSE;
            paperInfo->pPaint->bPainting = FALSE;
            if (TRUE == paperInfo->pPaint->bPending) { SendMessage(paperInfo->pPaint->hSelf, PETPTM_REDRAW, 0, 0); }
        }
        else { pBuf = paperInfo->pBuf; }
    }
    
    nWinW = GetRectW(&(pBuf->rcRedraw));
    nWinH = GetRectH(&(pBuf->rcRedraw));
    ZeroMemory(&bmiPaint, sizeof(bmiPaint));
    bmiPaint.bmiHeader.biSize = sizeof(BITMAPINFO);
    bmiPaint.bmiHeader.biWidth = nWinW;
    bmiPaint.bmiHeader.biHeight = -nWinH;
    bmiPaint.bmiHeader.biPlanes = 1;
    bmiPaint.bmiHeader.biBitCount = 32;
    bmiPaint.bmiHeader.biCompression = BI_RGB;
    bmiPaint.bmiHeader.biSizeImage = (DWORD)(pBuf->nSize);
    StretchDIBits(hDC, 0, 0, nWinW, nWinH, 0, 0, nWinW, nWinH, pBuf->pPixel, (BITMAPINFO*)&bmiPaint.bmiHeader, DIB_RGB_COLORS, SRCCOPY);
    /* 图片窗口和缩放列表窗口有部分重叠，重绘图片会导致缩放窗口被部分绘制，视觉上就是图片遮住了缩放按钮，所以在绘制完图片后需要重绘缩放窗口 */
    RedrawWindow(paperInfo->pPaint->zoom.hZoom, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
}
static void PaperMouseMoveCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, PPOINT pPos)
{
    PPOINT pPixelPos = paperInfo->pBuf->pPicturePos;
    HANPPICTURE pPicture = paperInfo->pBuf->pPicture;
    PPICTURERGBA* pPictureMap = pPicture->pPictureMap;
    HANCHAR pText[HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE];
    PPICTURERGBA pRGBA;
    RECT rcPaperSize;
    HANSIZE nOffset;

    GetClientRect(paperInfo->hSelf, &rcPaperSize);
    nOffset = pPos->y * GetRectW(&rcPaperSize) + pPos->x;
    pPixelPos = &pPixelPos[nOffset];
    pRGBA = &(pPictureMap[pPixelPos->y][pPixelPos->x]);

    HAN_snprintf(pText, HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE, TEXT("位置（%ld, %ld）  颜色（R:%d, G:%d, B:%d, A:%d）"),
        pPixelPos->x, pPixelPos->y,
        pRGBA->r, pRGBA->g, pRGBA->b, pRGBA->a
    );
    PictureEditToolSetPixelInfo(paperInfo->pPaint->hEditTool, pText);
}
static void PaperDestroyCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo)
{
    HANWinHeapFree(paperInfo->hHeap, 0, paperInfo->pBuf);
    HANWinHeapFree(paperInfo->hHeap, 0, paperInfo);
}
static void PaperRedrawCallback(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo)
{
    GetClientRect(paperInfo->hSelf, &(paperInfo->rcClientSize));
    SetEvent(paperInfo->hPaintEvent);
}

static DWORD PaperRedrawThread(void* pParam)
{
    DWORD nRet = 0;
    PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo = (PPICTUREEDITTOOLPAPERWNDEXTRA)pParam;
    PPICTUREEDITTOOLREDRAWPARAM pRedrawParam = &(paperInfo->pPaint->redrawParam);       // 在 Paint 窗口的绘图参数里生成像素
    PPICTUREEDITTOOLREDRAWBUF pBuf;
    RECT rcPictureSize;

    while (TRUE)
    {
        WaitForSingleObject(paperInfo->hPaintEvent, INFINITE);

        pBuf = AllocPaintPixelInfo(pRedrawParam->pBuf, paperInfo->hHeap, &(pRedrawParam->rcPaint));
        if (NULL != pBuf)
        {
            pRedrawParam->pBuf = pBuf;
            
            pBuf->pPicture = pRedrawParam->pPicture;
            GetPaintPictureRect(pRedrawParam, &rcPictureSize);

            PaperPaintBackground(paperInfo, &(pBuf->rcRedraw));
            sg_pZoom[pRedrawParam->nZoomId].Callback(paperInfo, &(pBuf->rcRedraw), &rcPictureSize);

            paperInfo->bRedraw = TRUE;
            RedrawWindow(paperInfo->hSelf, NULL, NULL, RDW_INVALIDATE | RDW_NOERASE);   // 重绘窗口
            WaitForSingleObject(paperInfo->hRedrawEvent, INFINITE);                     // 等待重绘完成
        }
        else
        {
            /* 啥都不做，回滚指针，万一下次就分配成功了 */
            pBuf = pRedrawParam->pBuf;
        }
    }

    return nRet;
}
static PPICTUREEDITTOOLREDRAWBUF AllocPaintPixelInfo(PPICTUREEDITTOOLREDRAWBUF pBuf, HANDLE hHeap, RECT* pPaintSize)
{
    PPICTUREEDITTOOLREDRAWBUF pRet;
    HANSIZE nPaintSize;
    HANSIZE nPixelSize;
    HANSIZE nPicturePosSize;
    HANSIZE nPaintPixelInfoSize;
    HANSIZE nOffset;

    nPaintSize = GetRectW(pPaintSize) * GetRectH(pPaintSize);
    nPixelSize = nPaintSize * sizeof(PICTUREWINPIXEL);
    nPicturePosSize = nPaintSize * sizeof(POINT);
    nPaintPixelInfoSize = sizeof(PICTUREEDITTOOLREDRAWBUF) + nPixelSize + nPicturePosSize;
    if ((NULL == pBuf) || (pBuf->nSize < nPaintPixelInfoSize))
    {
        pRet = (PPICTUREEDITTOOLREDRAWBUF)HANWinHeapAlloc(hHeap, pBuf, nPaintPixelInfoSize);
        if (NULL != pRet)
        {
            nOffset = 0;
            pRet->pPixel = (PPICTUREWINPIXEL) & (pRet->pBuf[nOffset]); nOffset += nPixelSize;
            pRet->pPicturePos = (PPOINT) & (pRet->pBuf[nOffset]); nOffset += nPicturePosSize;
            pRet->nSize = nPaintPixelInfoSize;
        }
    }
    else { pRet = pBuf; }

    return pRet;
}
static void PaperPaintBackground(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaper)
{
    PICTUREWINPIXEL* pPixel = paperInfo->pPaint->redrawParam.pBuf->pPixel;
    HANSIZE nAlphaStartIdH;
    HANSIZE nAlphaStartIdV;
    HANSIZE nAlphaStartOffsetIdH;
    HANSIZE nAlphaStartOffsetIdV;
    HANSIZE nAlphaIdH;
    HANSIZE nAlphaIdV;
    HANSIZE nCntH;
    HANSIZE nCntV;
    HANSIZE nOffset;
    INT posV = paperInfo->pPaint->redrawParam.posVScroll;
    INT posH = paperInfo->pPaint->redrawParam.posHScroll;

    nAlphaStartIdV = (posV / HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE) % ArrLen(sg_pAlphaColor);
    nAlphaStartIdH = (posH / HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE) % ArrLen(sg_pAlphaColor);
    nAlphaStartOffsetIdV = posV % HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE;
    nAlphaStartOffsetIdH = posH % HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE;

    nOffset = 0;
    nAlphaIdV = nAlphaStartIdV;
    nCntV = nAlphaStartOffsetIdV;
    for (LONG iLoop = pPaper->top; iLoop < pPaper->bottom; iLoop++)
    {
        nCntH = nAlphaStartOffsetIdH;
        nAlphaIdH = (nAlphaIdV + nAlphaStartIdH) % ArrLen(sg_pAlphaColor);
        for (LONG jLoop = pPaper->left; jLoop < pPaper->right; jLoop++)
        {
            pPixel[nOffset].ptRGBA = sg_pAlphaColor[nAlphaIdH];
            nCntH++;
            if (HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE <= nCntH)
            {
                nCntH = 0;
                nAlphaIdH++;
                if (ArrLen(sg_pAlphaColor) <= nAlphaIdH) { nAlphaIdH = 0; }
            }
            nOffset++;
        }
        nCntV++;
        if (HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE <= nCntV)
        {
            nCntV = 0;
            nAlphaIdV++;
            if (ArrLen(sg_pAlphaColor) <= nAlphaIdV) { nAlphaIdV = 0; }
        }
    }
}

static void PaintCallbackZoom001250(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomOut(paperInfo, pPaperSize, pPictureSize, 8);
}
static void PaintCallbackZoom002500(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomOut(paperInfo, pPaperSize, pPictureSize, 4);
}
static void PaintCallbackZoom005000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomOut(paperInfo, pPaperSize, pPictureSize, 2);
}
static void PaintCallbackZoom010000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    (void)pPaperSize;
    PaintCallbackZoomOut(paperInfo, pPaperSize, pPictureSize, 1);
}
static void PaintCallbackZoom020000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomIn(paperInfo, pPaperSize, pPictureSize, 2);
}
static void PaintCallbackZoom030000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomIn(paperInfo, pPaperSize, pPictureSize, 3);
}
static void PaintCallbackZoom040000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomIn(paperInfo, pPaperSize, pPictureSize, 4);
}
static void PaintCallbackZoom050000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomIn(paperInfo, pPaperSize, pPictureSize, 5);
}
static void PaintCallbackZoom100000(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize)
{
    PaintCallbackZoomIn(paperInfo, pPaperSize, pPictureSize, 10);
}

static void PaintCallbackZoomOut(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize, LONG nZoom)
{
    PPICTUREEDITTOOLREDRAWPARAM pRedrawParam = &(paperInfo->pPaint->redrawParam);
    PPICTUREEDITTOOLREDRAWBUF pBuf = pRedrawParam->pBuf;
    HANPPICTURE pPicture = pBuf->pPicture;
    PPOINT pPicturePos = pBuf->pPicturePos;
    PICTUREWINPIXEL* pPixel = pBuf->pPixel;
    PPICTURERGBA* pRGBA = pPicture->pPictureMap;
    HANSIZE nOffset = 0;
    HANSIZE nRow;
    HANSIZE nCol;

    nRow = pPictureSize->top;
    for (LONG iLoop = pPaperSize->top; iLoop < pPaperSize->bottom; iLoop++)
    {
        nCol = pPictureSize->left;
        for (LONG jLoop = pPaperSize->left; jLoop < pPaperSize->right; jLoop++)
        {
            pPicturePos[nOffset].x = (LONG)nCol;
            pPicturePos[nOffset].y = (LONG)nRow;
            pPixel[nOffset].ptRGBA = UpdateRGBA(pRGBA[nRow][nCol], pPixel[nOffset].ptRGBA, pRedrawParam);
            nCol += nZoom;
            nOffset++;
        }
        nRow += nZoom;
    }
}
static void PaintCallbackZoomIn(PPICTUREEDITTOOLPAPERWNDEXTRA paperInfo, const RECT* pPaperSize, const RECT* pPictureSize, LONG nZoom)
{
    PPICTUREEDITTOOLREDRAWPARAM pRedrawParam = &(paperInfo->pPaint->redrawParam);
    PPICTUREEDITTOOLREDRAWBUF pBuf = pRedrawParam->pBuf;
    HANPPICTURE pPicture = pBuf->pPicture;
    PPOINT pPicturePos = pBuf->pPicturePos;
    PICTUREWINPIXEL* pPixel = pBuf->pPixel;
    PPICTURERGBA* pRGBA = pPicture->pPictureMap;
    HANSIZE nOffset = 0;
    HANSIZE nRow;
    HANSIZE nCol;
    LONG nStartX;
    LONG nStartY;
    LONG nCntX;
    LONG nCntY;

    nStartX = pRedrawParam->posHScroll % nZoom;
    nStartY = pRedrawParam->posVScroll % nZoom;

    nCntY = nStartY;
    nRow = pPictureSize->top;
    for (LONG iLoop = pPaperSize->top; iLoop < pPaperSize->bottom; iLoop++)
    {
        nCntX = nStartX;
        nCol = pPictureSize->left;
        for (LONG jLoop = pPaperSize->left; jLoop < pPaperSize->right; jLoop++)
        {
            pPicturePos[nOffset].x = (LONG)nCol;
            pPicturePos[nOffset].y = (LONG)nRow;
            pPixel[nOffset].ptRGBA = UpdateRGBA(pRGBA[nRow][nCol], pPixel[nOffset].ptRGBA, pRedrawParam);
            nCntX++;
            if (nZoom <= nCntX)
            {
                nCntX = 0;
                nCol++;
            }
            nOffset++;
        }
        nCntY++;
        if (nZoom <= nCntY)
        {
            nCntY = 0;
            nRow++;
        }
    }
}

static void GetPaintPaperRect(HANPCPICTURE pPicture, const RECT* pPaintSize, RECT* pPaperSize, LONG nZoom)
{
    LONG nPaintW = GetRectW(pPaintSize);
    LONG nPaintH = GetRectH(pPaintSize);
    LONG nPaperW = pPicture->pxResolution.pxWidth;
    LONG nPaperH = pPicture->pxResolution.pxHeight;
    POINT ptCenter = {
        .x = nPaintW / 2,
        .y = nPaintH / 2,
    };

    if (0 < nZoom)
    {
        nPaperW *= nZoom;
        nPaperH *= nZoom;
    }
    else
    {
        nPaperW /= (-nZoom);
        nPaperH /= (-nZoom);
    }

    pPaperSize->left = ptCenter.x - (nPaperW / 2);
    pPaperSize->top = ptCenter.y - (nPaperH / 2);
    pPaperSize->right = pPaperSize->left + nPaperW;
    pPaperSize->bottom = pPaperSize->top + nPaperH;

    if (pPaperSize->left < pPaintSize->left) { pPaperSize->left = pPaintSize->left; }
    if (pPaperSize->top < pPaintSize->top) { pPaperSize->top = pPaintSize->top; }
    if (pPaintSize->right < pPaperSize->right) { pPaperSize->right = pPaintSize->right; }
    if (pPaintSize->bottom < pPaperSize->bottom) { pPaperSize->bottom = pPaintSize->bottom; }
}
static void GetPaintPictureRect(PPICTUREEDITTOOLREDRAWPARAM pRedrawParam, RECT* pPictureSize)
{
    /* 滚动条的范围是缩放后的图片大小，Page是显示的窗口大小 */
    HANPCPICTURE pPicture = pRedrawParam->pPicture;
    LONG nPictureW = pPicture->pxResolution.pxWidth;
    LONG nPictureH = pPicture->pxResolution.pxHeight;
    HANINT nZoom = sg_pZoom[pRedrawParam->nZoomId].nZoom;

    pPictureSize->left = pRedrawParam->posHScroll;
    pPictureSize->top = pRedrawParam->posVScroll;
    pPictureSize->right = pPictureSize->left + pRedrawParam->pageHScroll;
    pPictureSize->bottom = pPictureSize->top + pRedrawParam->pageVScroll;

    pPictureSize->left = GetRestoreSize(pPictureSize->left, nZoom);
    pPictureSize->top = GetRestoreSize(pPictureSize->top, nZoom);
    pPictureSize->right = GetRestoreSize(pPictureSize->right, nZoom);
    pPictureSize->bottom = GetRestoreSize(pPictureSize->bottom, nZoom);

    if (pPictureSize->left < 0) { pPictureSize->left = 0; }
    if (pPictureSize->top < 0) { pPictureSize->top = 0; }
    if (nPictureW < pPictureSize->right) { pPictureSize->right = nPictureW; }
    if (nPictureH < pPictureSize->bottom) { pPictureSize->bottom = nPictureH; }
}
static inline PICTURERGBA UpdateRGBA(PICTURERGBA rgbaFore, PICTURERGBA rgbaBack, PPICTUREEDITTOOLREDRAWPARAM pRedrawParam)
{
    PICTURERGBA rgbaRet = rgbaFore;

    if (pRedrawParam->kAlpha < 1.0) { UpdateAlpha(&rgbaRet, pRedrawParam->kAlpha); }
    if (TRUE == pRedrawParam->bGrayscale) { rgbaRet = UpdateGrayscale(rgbaRet); }
    if (1.0 != pRedrawParam->kGama) { rgbaRet = UpdateGama(rgbaRet, pRedrawParam->kGama); }
    if (TRUE == pRedrawParam->bInvert) { rgbaRet = UpdateInvert(rgbaRet); }

    rgbaRet = BlendRGBA(rgbaRet, rgbaBack);

    return rgbaRet;
}
static inline void UpdateAlpha(PPICTURERGBA pRGBA, HANDOUBLE kAlpha)
{
    pRGBA->a = (uint8_t)(pRGBA->a * kAlpha + 0.5);
}
static inline PICTURERGBA UpdateGrayscale(PICTURERGBA rgbaPixel)
{
    HANDOUBLE fLuma = (0.299 * rgbaPixel.r) + (0.587 * rgbaPixel.g) + (0.114 * rgbaPixel.b);
    uint16_t nLuma = (uint16_t)(fLuma + 0.5);
    PICTURERGBA rgbaRet;

    if (255 < nLuma) { nLuma = 255; }
    rgbaRet.r = (uint8_t)nLuma;
    rgbaRet.g = (uint8_t)nLuma;
    rgbaRet.b = (uint8_t)nLuma;
    rgbaRet.a = rgbaPixel.a;

    return rgbaRet;
}
static inline PICTURERGBA UpdateGama(PICTURERGBA rgbaPixel, HANDOUBLE kGama)
{
    PICTURERGBA rgbaRet = {
        .r = (uint8_t)(255.0 * pow(rgbaPixel.r / 255.0, kGama) + 0.5),
        .g = (uint8_t)(255.0 * pow(rgbaPixel.g / 255.0, kGama) + 0.5),
        .b = (uint8_t)(255.0 * pow(rgbaPixel.b / 255.0, kGama) + 0.5),
        .a = rgbaPixel.a,
    };

    return rgbaRet;
}
static inline PICTURERGBA UpdateInvert(PICTURERGBA rgbaPixel)
{
    PICTURERGBA rgbaRet = {
        .r = 255 - rgbaPixel.r,
        .g = 255 - rgbaPixel.g,
        .b = 255 - rgbaPixel.b,
        .a = rgbaPixel.a,
    };

    return rgbaRet;
}
