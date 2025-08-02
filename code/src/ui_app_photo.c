#include "include.h"

static int photo_index = 1; // 当前图片索引
static lv_obj_t *full_png = NULL; // 全屏显示的图片对象
static lv_obj_t *top_btn_cont = NULL; // 顶部按钮容器

// 关闭应用事件处理
static void close_event_cb()
{
    printf("关闭相册应用\n");
    if(g_music_player.is_playing || g_music_player.mplayer_pid > 0)
    {
        ui_app_music_cleanup_ui(); 
        ui_home_create(); // 返回主界面
    }
    else
    {
        // 直接清理相册界面
        lv_obj_clean(lv_screen_active());
        ui_home_create(); // 返回主界面
    }
   
}

// 最小化事件处理
static void minimize_event_cb()
{
    //关闭最大图片显示
    if (full_png)
    {
        lv_obj_del(full_png);
        full_png = NULL;
    }
    printf("最小化相册应用\n");
}

// 最大化事件处理
static void maximize_event_cb()
{
    printf("DEBUG: 点击最大化按钮，打开第一张大图\n");
    // 直接显示第一张图片
    show_fullscreen_photo(1);
}

// 点击大图事件处理
static void photo_click_event_cb(lv_event_t *e)
{
    //点击缩略图后显示大图
    minimize_event_cb();    ///先把上一张大图删除
    printf("点击大图，显示下一张照片\n");
    printf("当前照片索引: %d\n", photo_index);
    show_fullscreen_photo(photo_index + 1);
}

// 缩略图点击事件处理
static void zoom_out_photo(lv_event_t *e)
{
    int clicked_index = (int)(intptr_t)lv_event_get_user_data(e);
    printf("点击的缩略图索引: %d\n", clicked_index);
    show_fullscreen_photo(clicked_index);
}

// 显示全屏大图
void show_fullscreen_photo(int index)
{
    if (index < 1) index = 11;    // 循环到最后一张
    if (index > 11) index = 1;

    photo_index = index;

    // 从事件用户数据中获取图片索引
    printf("显示大图%d\n", index);
    char image_path[128] = {0};
    sprintf(image_path, "A:/home/e_terminal/data/images/%d.png", index); // 替换为大图图片路径
    
    //使用一个新的屏幕显示大图
    lv_obj_t *scr = lv_screen_active();
    full_png = lv_image_create(scr);
    lv_image_set_src(full_png, image_path);
    lv_obj_set_size(full_png, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_align(full_png, LV_ALIGN_CENTER, 0, 0);

    lv_obj_add_flag(full_png, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(full_png, photo_click_event_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_move_foreground(top_btn_cont);  // 保证按钮在最顶层
}

// 创建相册应用界面
void ui_app_photo_create()
{
    lv_obj_t *scr = lv_obj_create(lv_screen_active());
    lv_obj_set_size(scr, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_align(scr, LV_ALIGN_CENTER, 0, 0);
    //lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    
    // 创建标题
    lv_obj_t *title = lv_label_create(scr);
    lv_obj_set_style_text_font(title, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_label_set_text(title, "Photos");
    lv_obj_set_style_text_font(title, &lv_pingfang_font_60, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
    

    // 左上角按钮容器
    top_btn_cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(top_btn_cont, 180, 50);
    lv_obj_align(top_btn_cont, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_set_style_border_width(top_btn_cont, 0, 0);
    lv_obj_clear_flag(top_btn_cont, LV_OBJ_FLAG_SCROLLABLE);


     // 关闭按钮
    lv_obj_t *close_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(close_btn, 40, 40);
    lv_obj_align(close_btn, LV_ALIGN_LEFT_MID, -5, 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xff0011), 0);
    lv_obj_set_style_radius(close_btn, 20, 0);
    lv_obj_add_event_cb(close_btn, close_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *close_label = lv_label_create(close_btn);
    lv_label_set_text(close_label, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(close_label, lv_color_white(), 0);
    lv_obj_center(close_label);   

    // 最小化按钮
    lv_obj_t *minimize_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(minimize_btn, 40, 40);
    lv_obj_align(minimize_btn, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(minimize_btn, lv_color_hex(0xFFC125), 0);
    lv_obj_set_style_radius(minimize_btn, 20, 0);
    lv_obj_add_event_cb(minimize_btn, minimize_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *minimize_label = lv_label_create(minimize_btn);
    lv_label_set_text(minimize_label, LV_SYMBOL_MINUS);
    lv_obj_set_style_text_font(minimize_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(minimize_label, lv_color_white(), 0);
    lv_obj_center(minimize_label);

    // 扩大按钮
    lv_obj_t *volume_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(volume_btn, 40, 40);
    lv_obj_align(volume_btn, LV_ALIGN_RIGHT_MID, 5, 0);
    lv_obj_set_style_bg_color(volume_btn, lv_color_hex(0x44fd44), 0);
    lv_obj_set_style_radius(volume_btn, 20, 0);
    lv_obj_add_event_cb(volume_btn, maximize_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *volume_label = lv_label_create(volume_btn);
    lv_label_set_text(volume_label, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_font(volume_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(volume_label, lv_color_white(), 0);
    lv_obj_center(volume_label);
    
    // 创建滚动容器
    lv_obj_t *scroll_container = lv_obj_create(scr);
    lv_obj_set_size(scroll_container, 760, 360);
    lv_obj_align(scroll_container, LV_ALIGN_CENTER, 0, 60);
    lv_obj_set_style_border_width(scroll_container, 0, 0);
    lv_obj_set_scroll_dir(scroll_container, LV_DIR_VER);
    lv_obj_set_style_pad_row(scroll_container, 10, 0);
    
    // 显示缩略图网格
    int i = photo_index;
    for(i = 1; i < 12; i++)
    {
        lv_obj_t *img_container = lv_obj_create(scroll_container);
        lv_obj_set_size(img_container, 160, 100);
        lv_obj_set_style_border_width(img_container, 1, 0);
        lv_obj_set_style_border_color(img_container, lv_color_hex(0x7F7F7F), 0);
        lv_obj_set_style_radius(img_container, 10, 0);
        lv_obj_clear_flag(img_container, LV_OBJ_FLAG_SCROLLABLE);
        
        // 计算位置：每行4个
        int row = (i - 1) / 4;
        int col = (i - 1) % 4;
        lv_obj_align(img_container, LV_ALIGN_TOP_LEFT, 15 + col * 180, 20 + row * 120);
        
        // 创建缩略图
        lv_obj_t *img = lv_image_create(img_container);
        char img_path[64];
        snprintf(img_path, sizeof(img_path), "A:/home/e_terminal/data/images/thumbnails/%d.png", i);
        lv_image_set_src(img, img_path);
        lv_obj_set_size(img, 150, 90);
        lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(img, 5, 0);
        
        // 添加点击事件
        lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img, zoom_out_photo, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    }
    
    
}

