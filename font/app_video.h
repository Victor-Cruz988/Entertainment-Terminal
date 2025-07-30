#ifndef APP_VIDEO_H
#define APP_VIDEO_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __has_include
    #if __has_include("lvgl.h")
        #ifndef LV_LVGL_H_INCLUDE_SIMPLE
            #define LV_LVGL_H_INCLUDE_SIMPLE
        #endif
    #endif
#endif

#if defined(LV_LVGL_H_INCLUDE_SIMPLE)
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#ifndef LV_ATTRIBUTE_MEM_ALIGN
#define LV_ATTRIBUTE_MEM_ALIGN
#endif

#ifndef LV_ATTRIBUTE_IMAGE_APP_VIDEO
#define LV_ATTRIBUTE_IMAGE_APP_VIDEO
#endif

extern const lv_image_dsc_t app_video;

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*APP_VIDEO_H*/