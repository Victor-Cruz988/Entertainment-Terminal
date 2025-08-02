#include "include.h"
#define VIDEO_FIFO_PATH "/tmp/mplayer_video_fifo"

static void play_video_event_cb(lv_event_t* e);
static void prev_video_event_cb(lv_event_t* e);
static void pause_video_event_cb(lv_event_t* e);
static void progress_bar_clicked_cb(lv_event_t* e);
static void volume_slider_event_cb(lv_event_t* e);

static int video_index = 1;
static lv_obj_t* top_btn_cont = NULL; // 顶部按钮容器
static lv_obj_t* video_overlay = NULL; // 视频播放时的黑色遮罩
static lv_obj_t* progress_bar = NULL; // 进度条
static lv_obj_t* pause_btn = NULL; // 暂停按钮
static lv_obj_t* volume_slider = NULL;
static bool volume_slider_visible = false;
pid_t video_pid = -1;  // 视频播放进程 PID

// 视频状态变量
static float video_length = 0.0; // 视频总长度（秒）
static float current_position = 0.0; // 当前播放位置（秒）
static bool is_paused = false; // 是否暂停状态
static int current_video_id = 1; // 当前播放的视频ID

// 获取视频信息的回调函数
static void* video_info_thread(void* arg)
{
    sleep(1); // 等待mplayer启动

    // 通过FIFO获取视频长度
    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        // 请求视频长度信息
        write(fifo_fd, "get_property length\n", 20);
        close(fifo_fd);
    }

    return NULL;
}

// 更新进度条和时间显示
static void update_progress_display()
{
    if (progress_bar && video_length > 0)
    {
        int progress_percent = (int)((current_position / video_length) * 100);
        lv_bar_set_value(progress_bar, progress_percent, LV_ANIM_OFF);
    }

}

// 进度条点击事件处理
static void progress_bar_clicked_cb(lv_event_t* e)
{
    if (video_length <= 0) return;

    lv_obj_t* bar = lv_event_get_target(e);
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);

    // 计算点击位置对应的进度百分比
    lv_coord_t bar_width = lv_obj_get_width(bar);
    lv_coord_t bar_x = lv_obj_get_x(bar);
    int click_percent = ((point.x - bar_x) * 100) / bar_width;

    if (click_percent < 0) click_percent = 0;
    if (click_percent > 100) click_percent = 100;

    // 计算对应的时间位置
    float seek_time = (click_percent * video_length) / 100.0;
    current_position = seek_time;

    printf("跳转到: %.1f秒 (%d%%)\n", seek_time, click_percent);

    // 发送跳转命令给mplayer
    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "seek %.1f 2\n", seek_time);
        write(fifo_fd, cmd, strlen(cmd));
        close(fifo_fd);
    }

    update_progress_display();
}

// 暂停/播放切换
static void pause_video_event_cb(lv_event_t* e)
{
    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        write(fifo_fd, "pause\n", 6);
        close(fifo_fd);

        is_paused = !is_paused;

        // 更新按钮图标
        if (pause_btn)
        {
            lv_obj_t* label = lv_obj_get_child(pause_btn, 0);
            if (is_paused)
            {
                lv_label_set_text(label, LV_SYMBOL_PLAY);
                printf("视频已暂停\n");
            }
            else
            {
                lv_label_set_text(label, LV_SYMBOL_PAUSE);
                printf("视频继续播放\n");
            }
        }
    }
}

// 上一个视频
static void prev_video_event_cb(lv_event_t* e)
{
    if (current_video_id > 1)
    {
        current_video_id--;
        printf("播放上一个视频: %d\n", current_video_id);

        // 创建一个模拟的事件来播放上一个视频
        lv_event_t fake_event;
        fake_event.user_data = (void*)(intptr_t)current_video_id;
        play_video_event_cb(&fake_event);
    }
    else
    {
        printf("已经是第一个视频\n");
    }
}

// 下一个视频
static void next_video_event_cb(lv_event_t* e)
{
    if (current_video_id < 4) // 假设总共有4个视频
    {
        current_video_id++;
        printf("播放下一个视频: %d\n", current_video_id);

        // 创建一个模拟的事件来播放下一个视频
        lv_event_t fake_event;
        fake_event.user_data = (void*)(intptr_t)current_video_id;
        play_video_event_cb(&fake_event);
    }
    else
    {
        printf("已经是最后一个视频\n");
    }
}

// 创建视频播放界面
static void ui_video_playing_create()
{
    // 创建黑色遮罩背景
    video_overlay = lv_obj_create(lv_screen_active());
    lv_obj_set_size(video_overlay, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_align(video_overlay, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(video_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(video_overlay, LV_OPA_COVER, 0);
    lv_obj_clear_flag(video_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(top_btn_cont); // 确保按钮容器在最上层

    // 音量滑块
    volume_slider = lv_slider_create(video_overlay);
    lv_obj_set_size(volume_slider, 200, 20);
    lv_obj_align(volume_slider, LV_ALIGN_TOP_MID, -20, 0);
    lv_slider_set_range(volume_slider, 0, 100);
    lv_slider_set_value(volume_slider, 50, LV_ANIM_OFF); // 默认音量50%
    lv_obj_set_style_bg_color(volume_slider, lv_color_hex(0x555555), 0);
    lv_obj_set_style_bg_color(volume_slider, lv_color_hex(0x1f0cFF), LV_PART_INDICATOR);
    lv_obj_add_event_cb(volume_slider, volume_slider_event_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_flag(volume_slider, LV_OBJ_FLAG_HIDDEN); // 初始隐藏

    // 创建进度条
    progress_bar = lv_bar_create(video_overlay);
    lv_obj_set_size(progress_bar, 600, 20);
    lv_obj_align(progress_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_bar_set_value(progress_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x555555), 0);
    lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x1f0cFF), LV_PART_INDICATOR);
    lv_obj_add_flag(progress_bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(progress_bar, progress_bar_clicked_cb, LV_EVENT_CLICKED, NULL);

    // 上一个视频按钮
    lv_obj_t* prev_btn = lv_button_create(video_overlay);
    lv_obj_set_size(prev_btn, 50, 50);
    lv_obj_align(prev_btn, LV_ALIGN_RIGHT_MID, -15, -50);
    lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x888888), 0);
    lv_obj_set_style_radius(prev_btn, 25, 0);
    lv_obj_add_event_cb(prev_btn, prev_video_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* prev_label = lv_label_create(prev_btn);
    lv_label_set_text(prev_label, LV_SYMBOL_PREV);
    lv_obj_set_style_text_font(prev_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(prev_label, lv_color_white(), 0);
    lv_obj_center(prev_label);

    // 暂停/播放按钮
    pause_btn = lv_button_create(video_overlay);
    lv_obj_set_size(pause_btn, 50, 50);
    lv_obj_align_to(pause_btn, prev_btn, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    lv_obj_set_style_bg_color(pause_btn, lv_color_hex(0xFF6B35), 0);
    lv_obj_set_style_radius(pause_btn, 25, 0);
    lv_obj_add_event_cb(pause_btn, pause_video_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* pause_label = lv_label_create(pause_btn);
    lv_label_set_text(pause_label, LV_SYMBOL_PAUSE);
    lv_obj_set_style_text_font(pause_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(pause_label, lv_color_white(), 0);
    lv_obj_center(pause_label);

    // 下一个视频按钮
    lv_obj_t* next_btn = lv_button_create(video_overlay);
    lv_obj_set_size(next_btn, 50, 50);
    lv_obj_align_to(next_btn, pause_btn, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x44fd44), 0);
    lv_obj_set_style_radius(next_btn, 25, 0);
    lv_obj_add_event_cb(next_btn, next_video_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* next_label = lv_label_create(next_btn);
    lv_label_set_text(next_label, LV_SYMBOL_NEXT);
    lv_obj_set_style_text_font(next_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(next_label, lv_color_white(), 0);
    lv_obj_center(next_label);
}

// 播放视频事件处理
static void play_video_event_cb(lv_event_t* e)
{
    // 如果视频正在播放,则删除正在播放的界面
    if (video_pid > 0)
    {
        printf("正在播放视频，先关闭当前视频界面\n");
        // 给 mplayer 发送 quit 命令
        int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
        if (fifo_fd >= 0)
        {
            write(fifo_fd, "quit\n", 5);
            close(fifo_fd);
        }
        if (video_pid > 0)
        {
            waitpid(video_pid, NULL, 0);  // 等待播放进程退出
            video_pid = -1;
        }
    }

    int video_id = (int)(intptr_t)lv_event_get_user_data(e);
    current_video_id = video_id;

    // 重置状态
    video_length = 0.0;
    current_position = 0.0;
    is_paused = false;

    ui_video_playing_create();

    char video_path[128];
    snprintf(video_path, sizeof(video_path), "/home/e_terminal/data/video/%d.mp4", video_id);

    printf("播放视频: %s\n", video_path);

    // 若 FIFO 已存在，先删除
    unlink(VIDEO_FIFO_PATH);
    if (mkfifo(VIDEO_FIFO_PATH, 0666) == -1)
    {
        perror("创建 FIFO 失败");
        return;
    }

    pid_t pid = fork();
    if (pid == 0)
    {
        // 子进程，执行 mplayer
        execlp("mplayer", "mplayer",
            "-slave",
            "-quiet",
            "-input", "file=" VIDEO_FIFO_PATH,
            "-geometry", "600x360+100+60",  // 居中播放（800x400 中）
            video_path,
            (char*)NULL);
        perror("mplayer 启动失败");
        exit(1);
    }
    else if (pid > 0)
    {
        video_pid = pid;  // 父进程记录 pid

        // 启动线程获取视频信息
        pthread_t info_thread;
        pthread_create(&info_thread, NULL, video_info_thread, NULL);
        pthread_detach(info_thread);

        // 模拟视频长度（实际应用中应该从mplayer获取）
        video_length = 60.0; // 假设1分钟
        update_progress_display();
    }
    else
    {
        perror("fork 播放进程失败");
    }
}

// 音量滑块事件处理
static void volume_toggle_event_cb(lv_event_t* e)
{
    volume_slider_visible = !volume_slider_visible;

    if (volume_slider)
    {
        if (volume_slider_visible)
            lv_obj_clear_flag(volume_slider, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(volume_slider, LV_OBJ_FLAG_HIDDEN);
    }

    if (volume_slider)
    {
        if (volume_slider_visible)
            lv_obj_clear_flag(volume_slider, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(volume_slider, LV_OBJ_FLAG_HIDDEN);
    }

    printf("音量滑块已%s\n", volume_slider_visible ? "显示" : "隐藏");
}

// 音量滑块事件
static void volume_slider_event_cb(lv_event_t* e)
{
    lv_obj_t* slider = lv_event_get_target(e);
    int vol = lv_slider_get_value(slider); // 获取音量值（0-100）

    char cmd[64];
    snprintf(cmd, sizeof(cmd), "volume %d 1", vol);
    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        write(fifo_fd, cmd, strlen(cmd));
        write(fifo_fd, "\n", 1);
        fsync(fifo_fd);
        close(fifo_fd);
    }

    printf("音量设置为: %d%%\n", vol);
}

// 关闭视频播放界面
static void close_event_cb()
{
    printf("关闭视频播放界面\n");

    // 给 mplayer 发送 quit 命令
    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        write(fifo_fd, "quit\n", 5);
        close(fifo_fd);
    }

    if (video_pid > 0)
    {
        waitpid(video_pid, NULL, 0);  // 等待播放进程退出
        video_pid = -1;
    }

    // 删除黑色遮罩
    if (video_overlay != NULL)
    {
        lv_obj_del(video_overlay);
        video_overlay = NULL;
    }
    if (volume_slider != NULL)
    {
        lv_obj_del(volume_slider);
        volume_slider = NULL;
        volume_slider_visible = false;
    }

    // 重置相关指针
    progress_bar = NULL;
    pause_btn = NULL;

    lv_obj_clean(lv_screen_active());
    ui_home_create();
}

// 最小化事件处理
static void minimize_event_cb()
{
    printf("最小化/退出视频播放\n");

    int fifo_fd = open(VIDEO_FIFO_PATH, O_WRONLY | O_NONBLOCK);
    if (fifo_fd >= 0)
    {
        write(fifo_fd, "quit\n", 5);
        close(fifo_fd);
    }

    if (video_pid > 0)
    {
        waitpid(video_pid, NULL, 0);
        video_pid = -1;
    }

    // 删除黑色遮罩
    if (video_overlay != NULL)
    {
        lv_obj_del(video_overlay);
        video_overlay = NULL;
    }

    if (volume_slider != NULL)
    {
        lv_obj_del(volume_slider);
        volume_slider = NULL;
        volume_slider_visible = false;
    }

    // 重置相关指针
    progress_bar = NULL;
    pause_btn = NULL;

    lv_obj_clean(lv_screen_active());
    ui_app_video_create();  // 返回视频界面
}

// 创建主界面
void ui_app_video_create()
{
    //kill后台音乐进程
    // 关闭后台音乐播放
    if (g_music_player.is_playing || g_music_player.mplayer_pid > 0)
    {
        printf("检测到音乐正在播放，终止音乐进程...\n");
        if (g_music_player.mplayer_pid > 0)
        {
            kill(g_music_player.mplayer_pid, SIGTERM);  // 或 SIGKILL
            waitpid(g_music_player.mplayer_pid, NULL, 0);  // 等待子进程回收
            g_music_player.mplayer_pid = -1;
        }

        g_music_player.is_playing = false;

        // 1. 删除音乐播放器界面
        if (g_music_screen)
        {
            lv_obj_del(g_music_screen);
            g_music_screen = NULL;
        }
        // 2. 关闭并清空 FIFO
        if (g_music_player.fifo_fd > 0)
        {
            close(g_music_player.fifo_fd);
            g_music_player.fifo_fd = -1;
        }
        // 3. 清理线程
        if (g_music_player.music_thread)
        {
            pthread_cancel(g_music_player.music_thread);
            pthread_join(g_music_player.music_thread, NULL);
            g_music_player.music_thread = 0;
        }
        // 4. 重置状态
        memset(&g_music_player, 0, sizeof(g_music_player));

    }

    lv_obj_t* scr = lv_obj_create(lv_screen_active());
    lv_obj_set_size(scr, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_align(scr, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // 创建标题
    lv_obj_t* title = lv_label_create(scr);
    lv_obj_set_style_text_font(title, &lv_pingfang_font_20, 0);
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_label_set_text(title, "Videos");
    lv_obj_set_style_text_font(title, &lv_pingfang_font_60, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);


    // 左上角按钮容器
    top_btn_cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(top_btn_cont, 180, 50);
    lv_obj_align(top_btn_cont, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_set_style_border_width(top_btn_cont, 0, 0);
    lv_obj_clear_flag(top_btn_cont, LV_OBJ_FLAG_SCROLLABLE);


    // 关闭按钮
    lv_obj_t* close_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(close_btn, 40, 40);
    lv_obj_align(close_btn, LV_ALIGN_LEFT_MID, -5, 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xff0011), 0);
    lv_obj_set_style_radius(close_btn, 20, 0);
    lv_obj_add_event_cb(close_btn, close_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* close_label = lv_label_create(close_btn);
    lv_label_set_text(close_label, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(close_label, lv_color_white(), 0);
    lv_obj_center(close_label);

    // 最小化按钮
    lv_obj_t* minimize_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(minimize_btn, 40, 40);
    lv_obj_align(minimize_btn, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(minimize_btn, lv_color_hex(0xFFC125), 0);
    lv_obj_set_style_radius(minimize_btn, 20, 0);
    lv_obj_add_event_cb(minimize_btn, minimize_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* minimize_label = lv_label_create(minimize_btn);
    lv_label_set_text(minimize_label, LV_SYMBOL_MINUS);
    lv_obj_set_style_text_font(minimize_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(minimize_label, lv_color_white(), 0);
    lv_obj_center(minimize_label);

    // 音量按钮
    lv_obj_t* volume_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(volume_btn, 40, 40);
    lv_obj_align(volume_btn, LV_ALIGN_RIGHT_MID, 5, 0);
    lv_obj_set_style_bg_color(volume_btn, lv_color_hex(0x44fd44), 0);
    lv_obj_set_style_radius(volume_btn, 20, 0);
    lv_obj_add_event_cb(volume_btn, volume_toggle_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* volume_label = lv_label_create(volume_btn);
    lv_label_set_text(volume_label, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(volume_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(volume_label, lv_color_white(), 0);
    lv_obj_center(volume_label);



    // 创建滚动容器
    lv_obj_t* scroll_container = lv_obj_create(scr);
    lv_obj_set_size(scroll_container, 760, 360);
    lv_obj_align(scroll_container, LV_ALIGN_CENTER, 0, 60);
    lv_obj_set_style_border_width(scroll_container, 0, 0);
    lv_obj_set_scroll_dir(scroll_container, LV_DIR_VER);
    lv_obj_set_style_pad_row(scroll_container, 10, 0);

    // 显示缩略图网格
    for (int i = 1; i <= 4; i++)
    {
        lv_obj_t* img_container = lv_obj_create(scroll_container);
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
        lv_obj_t* img = lv_image_create(img_container);
        char img_path[64];
        snprintf(img_path, sizeof(img_path), "A:/home/e_terminal/data/video/thumbnails/%d.png", i);
        lv_image_set_src(img, img_path);

        lv_obj_set_size(img, 150, 90);
        lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(img, 5, 0);

        // 添加点击事件
        lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img, play_video_event_cb, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    }
}