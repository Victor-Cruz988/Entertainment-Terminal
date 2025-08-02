#ifndef LOGO_2048_H
#define LOGO_2048_H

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

#ifndef LV_ATTRIBUTE_IMAGE_LOGO_2048
#define LV_ATTRIBUTE_IMAGE_LOGO_2048
#endif
extern const lv_image_dsc_t logo_2048;


#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*APP_VIDEO_H*/