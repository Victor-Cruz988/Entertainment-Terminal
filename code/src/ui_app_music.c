#include "include.h"

music_player_t g_music_player = {0};
lv_obj_t *g_music_screen = NULL;
lv_obj_t *g_play_pause_btn = NULL;
lv_obj_t *g_progress_bar = NULL;
lv_obj_t *g_time_label = NULL;
lv_obj_t *g_song_name_label = NULL;
lv_obj_t *g_vinyl_img = NULL;
lv_timer_t *g_update_timer = NULL;

lv_obj_t *g_volume_slider = NULL;
lv_obj_t *g_volume_label = NULL;
bool g_volume_visible = false;

lv_obj_t *g_music_lists = NULL;
bool g_lists_visible = false;

// 函数声明
static void next_song_event_cb(lv_event_t *e);
static void prev_song_event_cb(lv_event_t *e);
static void play_pause_event_cb(lv_event_t *e);
static void minimize_event_cb(lv_event_t *e);
static void close_event_cb(lv_event_t *e);
static void progress_bar_event_cb(lv_event_t *e);
static void song_list_event_cb(lv_event_t *e);

// 音乐文件列表 - 需要根据实际路径修改
static const char *music_files[] = {
    "/home/e_terminal/data/music/huluwa.mp3",
    "/home/e_terminal/data/music/lanjingling.mp3",
    "/home/e_terminal/data/music/liangzhilaohu.mp3",
    "/home/e_terminal/data/music/qifengle.mp3",
    "/home/e_terminal/data/music/xiaoxingyun.mp3",
    "/home/e_terminal/data/music/birdsofafeather.mp3",
    "/home/e_terminal/data/music/pink+white.mp3",
    // 添加更多音乐文件
};

static const char *song_names[] = {
    "葫芦娃",
    "蓝精灵",
    "两只老虎",
    "起风了",
    "小幸运",
    "Birds of a Feather",
    "Pink + White",
    // 对应的歌曲名称
};

// 创建管道文件
static int create_fifo(void)
{
    // 生成唯一的管道文件名
    snprintf(g_music_player.fifo_path, sizeof(g_music_player.fifo_path),
             "/tmp/music_player_fifo_%d", getpid());

    // 删除可能存在的旧管道文件
    unlink(g_music_player.fifo_path);

    // 创建命名管道
    if (mkfifo(g_music_player.fifo_path, 0666) != 0)
    {
        printf("创建管道文件失败: %s\n", strerror(errno));
        return -1;
    }

    printf("管道文件创建成功: %s\n", g_music_player.fifo_path);
    return 0;
}

// 向管道发送命令
static void send_mplayer_command(const char *command)
{
    if (g_music_player.fifo_fd <= 0)
    {
        printf("管道文件未打开\n");
        return;
    }

    printf("发送命令到mplayer: %s\n", command);

    // 写入命令到管道
    write(g_music_player.fifo_fd, command, strlen(command));
    write(g_music_player.fifo_fd, "\n", 1);
    fsync(g_music_player.fifo_fd);
}

// 停止音乐播放
static void stop_music_playback(void)
{
    if (g_music_player.mplayer_pid > 0)
    {
        // 发送退出命令
        send_mplayer_command("quit");

        // 等待进程结束
        sleep(1);

        // 强制终止如果还在运行
        if (kill(g_music_player.mplayer_pid, 0) == 0)
        {
            kill(g_music_player.mplayer_pid, SIGTERM);
            waitpid(g_music_player.mplayer_pid, NULL, 0);
        }

        g_music_player.mplayer_pid = 0;
    }

    // 关闭管道文件描述符
    if (g_music_player.fifo_fd > 0)
    {
        close(g_music_player.fifo_fd);
        g_music_player.fifo_fd = 0;
    }

    g_music_player.is_playing = false;
    printf("音乐播放已停止\n");
}

// 播放音乐文件
static void *music_thread_func(void *arg)
{
    int song_index = *(int *)arg;

    if (song_index < 0 || song_index >= sizeof(music_files) / sizeof(music_files[0]))
    {
        printf("无效的歌曲索引: %d\n", song_index);
        return NULL;
    }

    const char *path = music_files[song_index];
    char cmd[1024];

    // 构建mplayer命令，使用管道进行控制
    snprintf(cmd, sizeof(cmd),
             "mplayer -slave -quiet -input file=%s \"%s\" &",
             g_music_player.fifo_path, path);

    printf("播放命令: %s\n", cmd);

    // 使用system命令启动mplayer
    int ret = system(cmd);
    if (ret == 0)
    {
        printf("mplayer启动成功\n");

        // 获取mplayer进程ID（这里简化处理，实际可能需要更复杂的方法）
        sleep(1); // 等待mplayer启动
        system("pgrep mplayer > /tmp/mplayer_pid.txt");
        FILE *pid_file = fopen("/tmp/mplayer_pid.txt", "r");
        if (pid_file)
        {
            fscanf(pid_file, "%d", &g_music_player.mplayer_pid);
            fclose(pid_file);
            unlink("/tmp/mplayer_pid.txt");
            printf("获取到mplayer PID: %d\n", g_music_player.mplayer_pid);
        }

        // 打开管道用于发送命令
        g_music_player.fifo_fd = open(g_music_player.fifo_path, O_WRONLY | O_NONBLOCK);
        if (g_music_player.fifo_fd > 0)
        {
            printf("管道打开成功，可以发送控制命令\n");
            g_music_player.is_playing = true;
        }
        else
        {
            printf("打开管道失败: %s\n", strerror(errno));
        }
    }
    else
    {
        printf("启动mplayer失败\n");
    }

    return NULL;
}

// 获取音乐文件的时间长度
static int get_music_duration(const char *file_path)
{
    char cmd[512];
    int duration = 111; // 默认0

    // 使用mplayer的identify模式获取文件信息
    snprintf(cmd, sizeof(cmd),
             "mplayer -identify -frames 0 \"%s\" 2>/dev/null | grep ID_LENGTH | cut -d= -f2",
             file_path);

    FILE *fp = popen(cmd, "r");
    if (fp)
    {
        char result[64];
        if (fgets(result, sizeof(result), fp))
        {
            float length = atof(result);
            if (length > 0)
            {
                duration = (int)length;
                printf("获取到歌曲 %s 的长度: %d 秒\n", file_path, duration);
            }
        }
        pclose(fp);
    }

    return duration;
}

// 开始播放音乐
static void start_music_playback(int song_index)
{
    // 先停止当前播放
    stop_music_playback();

    // 创建管道文件
    if (create_fifo() != 0)
    {
        printf("创建管道失败，无法播放音乐\n");
        return;
    }

    g_music_player.current_song = song_index;
    strncpy(g_music_player.current_song_name, song_names[song_index],
            sizeof(g_music_player.current_song_name) - 1);
    g_music_player.current_time = 0;

    // 获取真实的歌曲长度
    g_music_player.total_time = get_music_duration(music_files[song_index]);

    printf("播放曲目: %s (长度: %d秒)\n", g_music_player.current_song_name, g_music_player.total_time);

    // 创建播放线程
    static int current_song_index;
    current_song_index = song_index;

    if (pthread_create(&g_music_player.music_thread, NULL,
                       music_thread_func, &current_song_index) == 0)
    {
        printf("播放线程已启动\n");

        // 等待一下让mplayer启动
        sleep(1);
    }
    else
    {
        printf("播放线程创建失败\n");
        unlink(g_music_player.fifo_path);
    }
}

// 暂停播放
static void pause_music_playback(void)
{
    if (g_music_player.is_playing)
    {
        send_mplayer_command("pause");
        g_music_player.is_playing = false;
        printf("音乐已暂停\n");
    }
}

// 恢复播放
static void resume_music_playback(void)
{
    if (!g_music_player.is_playing && g_music_player.mplayer_pid > 0)
    {
        send_mplayer_command("pause");
        g_music_player.is_playing = true;
        printf("音乐已恢复播放\n");
    }
}

// 跳转到指定位置（秒）
static void seek_music_position(int seconds)
{
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "seek %d 2", seconds);
    send_mplayer_command(cmd);
    g_music_player.current_time = seconds;
    printf("跳转到 %d 秒\n", seconds);
}

// 更新播放进度
static void update_progress_task(lv_timer_t *timer)
{
    if (!g_music_player.is_playing)
    {
        return;
    }

    // 简单的时间计数（实际应该从mplayer获取真实进度）
    g_music_player.current_time++;
    if (g_music_player.current_time > g_music_player.total_time)
    {
        // 歌曲播放完毕，自动播放下一首
        printf("当前歌曲播放完毕，播放下一首\n");

        // 先停止当前播放，避免进程冲突
        stop_music_playback();

        // 切换到下一首
        int total = sizeof(music_files) / sizeof(music_files[0]);
        g_music_player.current_song = (g_music_player.current_song + 1) % total;

        // 开始播放下一首
        start_music_playback(g_music_player.current_song);

        // 更新播放按钮状态
        if (g_play_pause_btn)
        {
            lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
        }

        return;
    }

    printf("当前播放进度: %d / %d 秒\n",
           g_music_player.current_time, g_music_player.total_time);

    // 只有在界面可见时才更新UI元素
    if (!g_music_player.is_minimized)
    {
        // 更新进度条
        if (g_progress_bar && g_music_player.total_time > 0)
        {
            int progress = (g_music_player.current_time * 100) / g_music_player.total_time;
            lv_bar_set_value(g_progress_bar, progress, LV_ANIM_OFF);
        }

        // 更新时间显示
        if (g_time_label)
        {
            int cur_min = g_music_player.current_time / 60;
            int cur_sec = g_music_player.current_time % 60;
            int total_min = g_music_player.total_time / 60;
            int total_sec = g_music_player.total_time % 60;

            lv_label_set_text_fmt(g_time_label, "%02d:%02d / %02d:%02d",
                                  cur_min, cur_sec, total_min, total_sec);
        }

        // 更新歌曲名称
        if (g_song_name_label)
        {
            lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
        }
    }
    else
    {
        // 即使最小化也要同步内部状态，为恢复界面做准备
        // 这里不更新UI，只更新内部数据
    }
}

// 进度条点击事件（跳转播放位置）
static void progress_bar_event_cb(lv_event_t *e)
{
    if (e->code == LV_EVENT_CLICKED && g_music_player.mplayer_pid > 0)
    {
        lv_point_t point;
        lv_indev_get_point(lv_indev_active(), &point);

        lv_obj_t *bar = lv_event_get_target(e);
        lv_area_t bar_area;
        lv_obj_get_coords(bar, &bar_area);

        int bar_width = bar_area.x2 - bar_area.x1;
        int click_pos = point.x - bar_area.x1;

        if (click_pos >= 0 && click_pos <= bar_width)
        {
            int new_time = (click_pos * g_music_player.total_time) / bar_width;
            seek_music_position(new_time);
        }
    }
}

// 播放/暂停按钮事件
static void play_pause_event_cb(lv_event_t *e)
{
    printf("播放/暂停按钮被点击\n");

    if (g_music_player.mplayer_pid > 0 && g_music_player.is_playing)
    {
        // 暂停播放
        pause_music_playback();
        lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PLAY);
        printf("已暂停播放\n");
    }
    else if (g_music_player.mplayer_pid > 0)
    {
        // 恢复播放
        resume_music_playback();
        lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
        printf("恢复播放\n");
    }
    else
    {
        // 开始播放
        start_music_playback(g_music_player.current_song);
        lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
        printf("开始播放\n");
    }
}

// 歌曲列表项点击事件
static void song_list_event_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);

    // 查找按钮在列表中的索引
    int song_index = -1;
    for (int i = 0; i < g_music_player.total_songs; i++)
    {
        lv_obj_t *list_btn = lv_obj_get_child(g_music_lists, i);
        if (list_btn == btn)
        {
            song_index = i;
            break;
        }
    }

    if (song_index >= 0 && song_index < g_music_player.total_songs)
    {
        printf("点击了歌曲: %s (索引: %d)\n", song_names[song_index], song_index);

        // 切换到选中的歌曲
        g_music_player.current_song = song_index;

        // 如果当前有播放，则开始播放新歌曲
        bool was_playing = g_music_player.is_playing || g_music_player.mplayer_pid > 0;

        if (was_playing)
        {
            start_music_playback(song_index);
            if (g_play_pause_btn)
            {
                lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
            }
        }
        else
        {
            // 只更新显示，不开始播放
            strncpy(g_music_player.current_song_name, song_names[song_index],
                    sizeof(g_music_player.current_song_name) - 1);
            if (g_song_name_label)
            {
                lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
            }
        }
    }
}

// 上一首按钮事件
static void prev_song_event_cb(lv_event_t *e)
{
    int total = sizeof(music_files) / sizeof(music_files[0]);
    g_music_player.current_song = (g_music_player.current_song - 1 + total) % total;

    bool was_playing = g_music_player.is_playing || g_music_player.mplayer_pid > 0;

    if (was_playing)
    {
        start_music_playback(g_music_player.current_song);
        if (g_play_pause_btn)
        {
            lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
        }
    }
    else
    {
        // 只更新显示，不开始播放
        strncpy(g_music_player.current_song_name, song_names[g_music_player.current_song],
                sizeof(g_music_player.current_song_name) - 1);
        if (g_song_name_label)
        {
            lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
        }
    }

    printf("切换到上一首: %s\n", song_names[g_music_player.current_song]);
}

// 下一首按钮事件
static void next_song_event_cb(lv_event_t *e)
{
    int total = sizeof(music_files) / sizeof(music_files[0]);
    g_music_player.current_song = (g_music_player.current_song + 1) % total;

    bool was_playing = g_music_player.is_playing || g_music_player.mplayer_pid > 0;

    if (was_playing)
    {
        start_music_playback(g_music_player.current_song);
        if (g_play_pause_btn)
        {
            lv_label_set_text(lv_obj_get_child(g_play_pause_btn, 0), LV_SYMBOL_PAUSE);
        }
    }
    else
    {
        // 只更新显示，不开始播放
        strncpy(g_music_player.current_song_name, song_names[g_music_player.current_song],
                sizeof(g_music_player.current_song_name) - 1);
        if (g_song_name_label)
        {
            lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
        }
    }

    printf("切换到下一首: %s\n", song_names[g_music_player.current_song]);
}

// 最小化按钮事件
static void minimize_event_cb(lv_event_t *e)
{
    printf("最小化音乐播放器，音乐继续在后台播放\n");

    g_music_player.is_minimized = true;

    // 隐藏音乐界面但不清理UI对象
    if (g_music_screen)
    {
        lv_obj_add_flag(g_music_screen, LV_OBJ_FLAG_HIDDEN);
    }

    // 返回主界面但音乐继续播放
    // 注意：这里假设ui_home_create不会清理当前屏幕
    ui_home_create();
}

// 音量点击事件
static void volume_toggle_event_cb(lv_event_t *e)
{
    g_volume_visible = !g_volume_visible;

    if (g_volume_slider)
    {
        if (g_volume_visible)
            lv_obj_clear_flag(g_volume_slider, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(g_volume_slider, LV_OBJ_FLAG_HIDDEN);
    }

    if (g_volume_label)
    {
        if (g_volume_visible)
            lv_obj_clear_flag(g_volume_label, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(g_volume_label, LV_OBJ_FLAG_HIDDEN);
    }

    printf("音量滑块已%s\n", g_volume_visible ? "显示" : "隐藏");
}

// 同步UI状态
static void sync_ui_state(void)
{
    if (g_music_player.is_minimized)
    {
        return; // 最小化状态不更新UI
    }

    // 同步歌曲名称
    if (g_song_name_label)
    {
        lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
    }

    // 同步播放/暂停按钮状态
    if (g_play_pause_btn)
    {
        lv_obj_t *label = lv_obj_get_child(g_play_pause_btn, 0);
        if (label)
        {
            if (g_music_player.is_playing)
            {
                lv_label_set_text(label, LV_SYMBOL_PAUSE);
            }
            else
            {
                lv_label_set_text(label, LV_SYMBOL_PLAY);
            }
        }
    }

    // 同步进度条
    if (g_progress_bar && g_music_player.total_time > 0)
    {
        int progress = (g_music_player.current_time * 100) / g_music_player.total_time;
        lv_bar_set_value(g_progress_bar, progress, LV_ANIM_OFF);
    }

    // 同步时间显示
    if (g_time_label)
    {
        int cur_min = g_music_player.current_time / 60;
        int cur_sec = g_music_player.current_time % 60;
        int total_min = g_music_player.total_time / 60;
        int total_sec = g_music_player.total_time % 60;

        lv_label_set_text_fmt(g_time_label, "%02d:%02d / %02d:%02d",
                              cur_min, cur_sec, total_min, total_sec);
    }

    printf("UI状态已同步: %s, %s, %d/%d秒\n",
           g_music_player.current_song_name,
           g_music_player.is_playing ? "播放中" : "暂停",
           g_music_player.current_time, g_music_player.total_time);
}

// 关闭按钮事件
static void close_event_cb(lv_event_t *e)
{
    // 停止音乐播放
    stop_music_playback();

    // 清理定时器
    if (g_update_timer)
    {
        lv_timer_delete(g_update_timer);
        g_update_timer = NULL;
    }

    // 删除管道文件
    if (strlen(g_music_player.fifo_path) > 0)
    {
        unlink(g_music_player.fifo_path);
    }

    // 清理全局变量
    g_music_screen = NULL;
    g_play_pause_btn = NULL;
    g_progress_bar = NULL;
    g_time_label = NULL;
    g_song_name_label = NULL;
    g_vinyl_img = NULL;
    g_volume_slider = NULL;
    g_volume_label = NULL;
    g_volume_visible = false;
    g_music_lists = NULL;
    g_lists_visible = false;

    memset(&g_music_player, 0, sizeof(g_music_player));

    // 返回主界面
    ui_home_create();
}

// 音量滑块事件
static void volume_slider_event_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int vol = lv_slider_get_value(slider); // 获取音量值（0-100）

    char cmd[64];
    snprintf(cmd, sizeof(cmd), "volume %d 1", vol);
    send_mplayer_command(cmd);

    printf("音量设置为: %d%%\n", vol);
}

// 点击列表事件
static void list_songs_event(lv_event_t *e)
{
    g_lists_visible = !g_lists_visible;
    if (g_music_lists)
    {
        if (g_lists_visible)
            lv_obj_clear_flag(g_music_lists, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(g_music_lists, LV_OBJ_FLAG_HIDDEN);
    }
    printf("歌单已%s\n", g_lists_visible ? "显示" : "隐藏");
}

// 恢复音乐界面（可以在主界面添加按钮调用此函数）
void ui_app_music_restore(void)
{
    if (g_music_screen && g_music_player.is_minimized)
    {
        printf("恢复音乐播放器界面\n");

        g_music_player.is_minimized = false;

        // 显示音乐界面
        lv_obj_clear_flag(g_music_screen, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(g_music_screen);

        // 同步UI状态
        sync_ui_state();
    }
}

// 注意：此函数不会停止音乐播放
void ui_app_music_cleanup_ui(void)
{
    printf("清理音乐播放器UI对象\n");

    // 标记为最小化状态，这样音乐可以继续播放
    if (g_music_player.is_playing || g_music_player.mplayer_pid > 0) 
    {
        g_music_player.is_minimized = true;
        printf("音乐播放器已最小化，音乐继续在后台播放\n");
    }
}

// 创建音乐播放器界面
void ui_app_music_create(void)
{
    if (g_music_screen && g_music_player.is_minimized)
    {
        ui_app_music_restore();
        return;
    }

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);

    // 创建深色背景
    lv_obj_t *bg = lv_obj_create(scr);
    lv_obj_set_style_bg_color(bg, lv_color_hex(0x1a1a1a), 0);
    lv_obj_set_size(bg, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_style_border_width(bg, 0, 0);
    lv_obj_set_style_pad_all(bg, 0, 0);

    g_music_screen = bg;

    // 左上角按钮容器
    lv_obj_t *top_btn_cont = lv_obj_create(bg);
    lv_obj_set_size(top_btn_cont, 150, 50);
    lv_obj_align(top_btn_cont, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_set_style_bg_opa(top_btn_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_btn_cont, 0, 0);
    lv_obj_set_style_pad_all(top_btn_cont, 0, 0);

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

    // 音量按钮
    lv_obj_t *volume_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(volume_btn, 40, 40);
    lv_obj_align(volume_btn, LV_ALIGN_RIGHT_MID, -5, 0);
    lv_obj_set_style_bg_color(volume_btn, lv_color_hex(0x44fd44), 0);
    lv_obj_set_style_radius(volume_btn, 20, 0);
    lv_obj_add_event_cb(volume_btn, volume_toggle_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *volume_label = lv_label_create(volume_btn);
    lv_label_set_text(volume_label, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_font(volume_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(volume_label, lv_color_white(), 0);
    lv_obj_center(volume_label);

    // 关闭按钮
    lv_obj_t *close_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(close_btn, 40, 40);
    lv_obj_align(close_btn, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xff0011), 0);
    lv_obj_set_style_radius(close_btn, 20, 0);
    lv_obj_add_event_cb(close_btn, close_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *close_label = lv_label_create(close_btn);
    lv_label_set_text(close_label, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(close_label, lv_color_white(), 0);
    lv_obj_center(close_label);

    lv_obj_move_foreground(minimize_btn);
    lv_obj_move_foreground(volume_btn);
    lv_obj_move_foreground(close_btn);

    // 创建音量滑块（垂直方向）
    g_volume_slider = lv_slider_create(bg);
    lv_obj_set_size(g_volume_slider, 15, 200);
    lv_obj_align_to(g_volume_slider, volume_btn, LV_ALIGN_OUT_BOTTOM_MID, 0, 40);
    lv_slider_set_range(g_volume_slider, 0, 100);
    lv_slider_set_value(g_volume_slider, 50, LV_ANIM_OFF);
    lv_obj_add_event_cb(g_volume_slider, volume_slider_event_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_flag(g_volume_slider, LV_OBJ_FLAG_HIDDEN); // 初始隐藏

    // 标签"音量"
    g_volume_label = lv_label_create(bg);
    lv_label_set_text(g_volume_label, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_color(g_volume_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_volume_label, &lv_font_montserrat_20, 0);
    lv_obj_align_to(g_volume_label, g_volume_slider, LV_ALIGN_OUT_TOP_MID, 0, -10);
    lv_obj_add_flag(g_volume_label, LV_OBJ_FLAG_HIDDEN); // 初始隐藏

    // 歌曲名称标签
    g_song_name_label = lv_label_create(bg);
    lv_obj_align(g_song_name_label, LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_set_style_text_font(g_song_name_label, &lv_pingfang_font_30, 0);
    lv_obj_set_style_text_color(g_song_name_label, lv_color_white(), 0);
    lv_label_set_text(g_song_name_label, "No Song Selected");

    // 黑胶唱片
    lv_obj_t *vinyl_record = lv_img_create(bg);
    lv_img_set_src(vinyl_record, "A:/home/e_terminal/data/images/player.png");
    lv_obj_set_size(vinyl_record, 400, 400);
    lv_obj_align(vinyl_record, LV_ALIGN_CENTER, 0, -50);

    // 进度条
    g_progress_bar = lv_bar_create(bg);
    lv_obj_set_size(g_progress_bar, 300, 10);
    lv_obj_align(g_progress_bar, LV_ALIGN_CENTER, 0, 120);
    lv_obj_set_style_bg_color(g_progress_bar, lv_color_hex(0x333333), 0);
    lv_obj_set_style_bg_color(g_progress_bar, lv_color_hex(0x8B0000), LV_PART_INDICATOR); // 暗红色
    lv_obj_set_style_radius(g_progress_bar, 5, 0);
    lv_bar_set_range(g_progress_bar, 0, 100);
    lv_bar_set_value(g_progress_bar, 0, LV_ANIM_OFF);
    // 添加进度条点击事件
    lv_obj_add_event_cb(g_progress_bar, progress_bar_event_cb, LV_EVENT_CLICKED, NULL);

    // 时间标签
    g_time_label = lv_label_create(bg);
    lv_obj_align(g_time_label, LV_ALIGN_CENTER, 0, 105);
    lv_obj_set_style_text_font(g_time_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(g_time_label, lv_color_hex(0xaaaaaa), 0);
    lv_label_set_text(g_time_label, "00:00 / 01:51");

    // 控制按钮容器
    lv_obj_t *control_cont = lv_obj_create(bg);
    lv_obj_set_size(control_cont, 250, 80);
    lv_obj_align(control_cont, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_opa(control_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(control_cont, 0, 0);
    lv_obj_set_style_pad_all(control_cont, 0, 0);

    // 上一首按钮
    lv_obj_t *prev_btn = lv_button_create(control_cont);
    lv_obj_set_size(prev_btn, 55, 55);
    lv_obj_align(prev_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x444444), 0);
    lv_obj_set_style_radius(prev_btn, 35, 0);
    lv_obj_add_event_cb(prev_btn, prev_song_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *prev_label = lv_label_create(prev_btn);
    lv_label_set_text(prev_label, LV_SYMBOL_PREV);
    lv_obj_set_style_text_font(prev_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(prev_label, lv_color_white(), 0);
    lv_obj_center(prev_label);

    lv_obj_t *ramdom_label = lv_label_create(bg);
    lv_obj_align_to(ramdom_label, prev_btn, LV_ALIGN_OUT_LEFT_MID, -10, 0);
    lv_label_set_text(ramdom_label, LV_SYMBOL_SHUFFLE);
    lv_obj_set_style_text_font(ramdom_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ramdom_label, lv_color_white(), 0);

    // 播放/暂停按钮
    g_play_pause_btn = lv_button_create(control_cont);
    lv_obj_set_size(g_play_pause_btn, 75, 75);
    lv_obj_center(g_play_pause_btn);
    lv_obj_set_style_bg_color(g_play_pause_btn, lv_color_hex(0x8B0000), 0); // 暗红色
    lv_obj_set_style_radius(g_play_pause_btn, 50, 0);
    lv_obj_add_event_cb(g_play_pause_btn, play_pause_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *play_pause_label = lv_label_create(g_play_pause_btn);
    lv_label_set_text(play_pause_label, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_color(play_pause_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(play_pause_label, &lv_font_montserrat_26, 0);
    lv_obj_center(play_pause_label);

    // 下一首按钮
    lv_obj_t *next_btn = lv_button_create(control_cont);
    lv_obj_set_size(next_btn, 55, 55);
    lv_obj_align(next_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x444444), 0);
    lv_obj_set_style_radius(next_btn, 35, 0);
    lv_obj_add_event_cb(next_btn, next_song_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *next_label = lv_label_create(next_btn);
    lv_label_set_text(next_label, LV_SYMBOL_NEXT);
    lv_obj_set_style_text_color(next_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(next_label, &lv_font_montserrat_20, 0);
    lv_obj_center(next_label);

    // 列表按钮
    lv_obj_t *list_label = lv_label_create(bg);
    lv_obj_align_to(list_label, next_btn, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_label_set_text(list_label, LV_SYMBOL_LIST);
    lv_obj_set_style_text_font(list_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(list_label, lv_color_white(), 0);
    lv_obj_add_flag(list_label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(list_label, list_songs_event, LV_EVENT_CLICKED, NULL);

    // 初始化音乐播放器状态 - 先初始化状态再创建列表
    g_music_player.current_song = 0;
    g_music_player.total_songs = sizeof(music_files) / sizeof(music_files[0]);
    g_music_player.current_time = 0;
    g_music_player.total_time = 180; // 模拟3分钟
    g_music_player.is_playing = false;
    g_music_player.is_minimized = false;
    g_music_player.mplayer_pid = 0;
    g_music_player.fifo_fd = 0;
    memset(g_music_player.fifo_path, 0, sizeof(g_music_player.fifo_path));

    // 创建歌曲列表 - 修改：使用bg作为父对象，而不是lv_screen_active()
    g_music_lists = lv_list_create(bg);
    lv_obj_set_size(g_music_lists, 200, 400);
    lv_obj_align(g_music_lists, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_set_style_bg_color(g_music_lists, lv_color_hex(0x1a1a1a), 0);
    lv_obj_set_style_border_width(g_music_lists, 3, 0);
    lv_obj_set_style_border_color(g_music_lists, lv_color_hex(0x8B0000), 0);
    lv_obj_set_scroll_dir(g_music_lists, LV_DIR_VER);
    //取消内边距
    lv_obj_set_style_pad_all(g_music_lists, 0, 0);

    // 添加歌曲到列表
    for (int i = 0; i < g_music_player.total_songs; i++)
    {
        lv_obj_t *btn = lv_list_add_btn(g_music_lists, NULL, song_names[i]); // 显示偏右
        lv_obj_set_size(btn, 200, 35);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x1a1a1a), 0);
        lv_obj_set_style_pad_all(btn, 5, 0);    // 设置按钮内边距
        lv_obj_set_style_margin_all(btn, 2, 0); // 设置按钮外边距
        lv_obj_set_scroll_dir(btn, LV_DIR_VER);

        // 获取按钮上的标签子对象
        lv_obj_t *label = lv_obj_get_child(btn, 0); // 第一个子对象就是label
        lv_obj_set_style_text_font(label, &lv_pingfang_font_20, 0);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

        // 为每个歌曲按钮添加点击事件
        lv_obj_add_event_cb(btn, song_list_event_cb, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_add_flag(g_music_lists, LV_OBJ_FLAG_HIDDEN);

    // 设置初始歌曲名称
    if (g_music_player.total_songs > 0)
    {
        strncpy(g_music_player.current_song_name, song_names[0],
                sizeof(g_music_player.current_song_name) - 1);
        lv_label_set_text(g_song_name_label, g_music_player.current_song_name);
        lv_obj_align(g_song_name_label, LV_ALIGN_TOP_MID, 0, 20);
    }

    // 启动更新定时器
    g_update_timer = lv_timer_create(update_progress_task, 1000, NULL);
    sync_ui_state();
}