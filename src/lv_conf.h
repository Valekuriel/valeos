#ifndef LV_CONF_H
#define LV_CONF_H
#define LV_COLOR_DEPTH 32
#define LV_COLOR_16_SWAP 0
#define LV_MEM_CUSTOM 1
#define LV_MEM_SIZE (256U * 1024U)
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 10
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE <time.h>
#define LV_TICK_CUSTOM_SYS_TIME_EXPR ((uint32_t)(({ struct timespec _vt; clock_gettime(CLOCK_MONOTONIC, &_vt); (uint32_t)(_vt.tv_sec * 1000u + _vt.tv_nsec / 1000000u); })))
#define LV_DPI_DEF 130
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 0
#define LV_USE_ASSERT_MALLOC 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_DEFAULT &lv_font_montserrat_16
#define LV_USE_BTN 1
#define LV_USE_LABEL 1
#define LV_USE_TEXTAREA 1
#define LV_USE_KEYBOARD 0
#define LV_USE_LINE 1
#define LV_USE_BAR 1
#define LV_USE_CONT 1
#define LV_USE_MSGBOX 0
#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1
#define LV_THEME_DEFAULT_GROW 0
#define LV_USE_FLEX 1
#define LV_USE_GRID 1
#endif
