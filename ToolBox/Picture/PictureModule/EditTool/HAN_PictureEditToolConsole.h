#ifndef HAN_PICTURE_EDIT_TOOL_CONSOLE_H
#define HAN_PICTURE_EDIT_TOOL_CONSOLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <Windows.h>

#include "..\..\HAN_PictureDef.h"
#include "HAN_PictureEditToolDef.h"

#define HAN_PICTURE_EDIT_TOOL_CONSOLE_CLASS         TEXT("HAN_PictureEditToolConsole")

void RegisterHANPictureEditToolConsole(HINSTANCE hInst);

#ifdef __cplusplus
}
#endif

#endif
