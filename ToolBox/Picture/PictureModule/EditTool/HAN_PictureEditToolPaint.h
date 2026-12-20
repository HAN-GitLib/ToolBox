#ifndef HAN_PICTURE_EDIT_TOOL_PAINT_H
#define HAN_PICTURE_EDIT_TOOL_PAINT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <Windows.h>

#include "..\..\HAN_PictureDef.h"
#include "HAN_PictureEditToolDef.h"

#define HAN_PICTURE_EDIT_TOOL_PAINT_CLASS           TEXT("HAN_PictureEditToolPaint")

void RegisterHANPictureEditToolPaint(HINSTANCE hInst, HBRUSH hBackground);

void PictureEditToolPaintSetPaintId(HWND hEditToolPaint, HANSIZE nId);
HANSIZE PictureEditToolPaintGetPaintId(HWND hEditToolPaint);

void PictureEditToolPaintRedraw(HWND hEditToolPaint);
void PictureEditToolPaintSetAlpha(HWND hEditToolPaint, uint32_t nAlpha, BOOL bRedraw);
void PictureEditToolPaintSetGrayscale(HWND hEditToolPaint, BOOL bGrayscale, BOOL bRedraw);
void PictureEditToolPaintSetGama(HWND hEditToolPaint, HANDOUBLE* pGama, BOOL bRedraw);
void PictureEditToolPaintSetInvert(HWND hEditToolPaint, BOOL bInvert, BOOL bRedraw);

#ifdef __cplusplus
}
#endif

#endif
