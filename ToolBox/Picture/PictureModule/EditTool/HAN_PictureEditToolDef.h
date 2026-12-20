#ifndef HAN_PICTURE_EDIT_TOOL_DEF_H
#define HAN_PICTURE_EDIT_TOOL_DEF_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <Windows.h>

#include "..\..\HAN_PictureDef.h"

#define HAN_PICTURE_EDIT_TOOL_TEXT_BUF_SIZE             1024

#define HAN_PICTURE_EDIT_TOOL_PAINT_MIN_W               1000
#define HAN_PICTURE_EDIT_TOOL_PAINT_MIN_H               500

#define HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_WIDTH        15
#define HAN_PICTURE_EDIT_TOOL_PAINT_SCROLL_UNIT         2

#define HAN_PICTURE_EDIT_TOOL_CONSOLE_WIDTH             300

#define HAN_PICTURE_EDIT_TOOL_MIN_W                     (HAN_PICTURE_EDIT_TOOL_PAINT_MIN_W + PICTURE_WINDOW_DX + HAN_PICTURE_EDIT_TOOL_CONSOLE_WIDTH)
#define HAN_PICTURE_EDIT_TOOL_MIN_H                     (HAN_PICTURE_EDIT_TOOL_PAINT_MIN_H)

#define HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_WIDTH           100
#define HAN_PICTURE_EDIT_TOOL_ZOOM_EDIT_HEIGHT          25
#define HAN_PICTURE_EDIT_TOOL_ZOOM_OPTION_HEIGHT        25

#define HAN_PICTURE_EDIT_TOOL_BACKGROUND_COLOR          RGB(0x40, 0x40, 0x40)

#define HAN_PICTURE_EDIT_TOOL_ALPHA_BG_SIZE             8

#define HAN_PICTURE_EDIT_TOOL_CONSOLE_BK_BRUSH          WHITE_BRUSH

#define HAN_PICTURE_EDIT_TOOL_CONSOLE_SETTING_TEXT_H    18
#define HAN_PICTURE_EDIT_TOOL_CONSOLE_KEY_W             90
#define HAN_PICTURE_EDIT_TOOL_CONSOLE_BAR_H             20
#define HAN_PICTURE_EDIT_TOOL_CONSOLE_VALUE_W           50
#define HAN_PICTURE_EDIT_TOOL_CONSOLE_BUTTON_W          50

#define HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MIN            ((HANDOUBLE)0.01)
#define HAN_PICTURE_EDIT_TOOL_GAMA_VALUE_MAX            ((HANDOUBLE)9.99)

typedef enum {
    PETM_NOTUSED = PCTM_MODELBASE,      // 不使用的消息值，自定义消息请在下方添加
    PETM_SETPAINTID,                    // 设置需要绘制的图片 ID（WPARAM：从 0 开始的图片 ID，LPARAM：未使用，return：是否成功）
    PETM_GETPAINTID,                    // 获取当前激活的图片 ID（WPARAM：未使用，LPARAM：未使用，return：从 0 开始的图片 ID）
    PETM_SETPIXELINFO,                  // 更新状态栏的像素信息 ID（WPARAM：PPOINT 类型的像素坐标，LPARAM：PCPICTURERGBA 类型的颜色，return：未使用）
    PETM_REDRAW,                        // 重绘图片（WPARAM：未使用，LPARAM：未使用，return：未使用）
    PETM_SETALPHA,                      // 设置不透明度（WPARAM：不透明度，0 完全透明，100 完全不透明，LPARAM：未使用，return：未使用）
    PETM_SETGRAYSCALE,                  // 设置灰度（WPARAM：TRUE 切换至灰度图，FALSE 切换至原图，LPARAM：未使用，return：未使用）
    PETM_SETGAMA,                       // 设置gama校正（WPARAM：未使用，LPARAM：HANDOUBLE* 类型的 gama 值的指针，return：未使用）
    PETM_SETINVERT,                     // 设置反相（WPARAM：TRUE 切换至灰度图，FALSE 切换至原图，LPARAM：未使用，return：未使用）
} PICTUREEDITTOOLMESSAGE;

typedef enum {
    PICTURE_EDIT_TOOL_ZOOM_001250,
    PICTURE_EDIT_TOOL_ZOOM_002500,
    PICTURE_EDIT_TOOL_ZOOM_005000,
    PICTURE_EDIT_TOOL_ZOOM_010000,
    PICTURE_EDIT_TOOL_ZOOM_020000,
    PICTURE_EDIT_TOOL_ZOOM_030000,
    PICTURE_EDIT_TOOL_ZOOM_040000,
    PICTURE_EDIT_TOOL_ZOOM_050000,
    PICTURE_EDIT_TOOL_ZOOM_100000,
    PICTURE_EDIT_TOOL_ZOOM_CNT,
} PICTUREEDITTOOLZOOM;

#ifdef __cplusplus
}
#endif

#endif
