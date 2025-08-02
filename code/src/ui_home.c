#include "include.h"

static void music_app_event_handler(lv_event_t *e)
{
    ui_app_music_create();
}

static void video_app_event_handler(lv_event_t *e)
{
    ui_app_video_create();
}

static void photo_app_event_handler(lv_event_t *e)
{
    ui_app_photo_create();
}

static void ui_2048_event_handler(lv_event_t *e)
{
    ui_2048_create();
}

void ui_home_create()
{
    lv_obj_t *scr = lv_screen_active();
    //lv_obj_clean(scr);

    lv_obj_t *bg_img = lv_image_create(scr);
    lv_image_set_src(bg_img, "A:/home/e_terminal/data/images/home_bg.png");
    lv_obj_set_size(bg_img, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_align(bg_img, LV_ALIGN_CENTER);

    lv_obj_t *app1_img = lv_image_create(bg_img);
    lv_image_set_src(app1_img, &app_photo);
    lv_obj_set_size(app1_img, 100, 100);
    lv_obj_align(app1_img, LV_ALIGN_TOP_LEFT, 50, 50);
    lv_obj_add_flag(app1_img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(app1_img, photo_app_event_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_t *app1_label = lv_label_create(bg_img);
    lv_obj_set_style_text_font(app1_label, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(app1_label, lv_color_white(), 0);
    lv_label_set_text(app1_label, "Photos");
    lv_obj_align_to(app1_label, app1_img, LV_ALIGN_OUT_BOTTOM_MID, 0, -5);

    lv_obj_t *app2_img = lv_image_create(bg_img);
    lv_image_set_src(app2_img, &app_music);
    lv_obj_set_size(app2_img, 100, 100);
    lv_obj_align_to(app2_img, app1_img, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(app2_img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(app2_img, music_app_event_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_t *app2_label = lv_label_create(bg_img);
    lv_obj_set_style_text_font(app2_label, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(app2_label, lv_color_white(), 0);
    lv_label_set_text(app2_label, "Music");
    lv_obj_align_to(app2_label, app2_img, LV_ALIGN_OUT_BOTTOM_MID, 0, -5);

    lv_obj_t *app3_img = lv_image_create(bg_img);
    lv_image_set_src(app3_img, &app_video);
    lv_obj_set_size(app3_img, 100, 100);
    lv_obj_align_to(app3_img, app2_img, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(app3_img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(app3_img, video_app_event_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_t *app3_label = lv_label_create(bg_img);
    lv_obj_set_style_text_font(app3_label, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(app3_label, lv_color_white(), 0);
    lv_label_set_text(app3_label, "Video");
    lv_obj_align_to(app3_label, app3_img, LV_ALIGN_OUT_BOTTOM_MID, 0, -5);

    lv_obj_t *game_2048 = lv_image_create(bg_img);
    lv_image_set_src(game_2048, &logo_2048);
    lv_obj_set_size(game_2048, 100, 100);
    lv_obj_align_to(game_2048, app3_img, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(game_2048, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(game_2048, ui_2048_event_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_t *game_2048_label = lv_label_create(bg_img);
    lv_obj_set_style_text_font(game_2048_label, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(game_2048_label, lv_color_white(), 0);
    lv_label_set_text(game_2048_label, "2048");
    lv_obj_align_to(game_2048_label, game_2048, LV_ALIGN_OUT_BOTTOM_MID, 0, -5);
}