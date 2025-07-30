#ifndef UI_APP_MUSIC_H
#define UI_APP_MUSIC_H

// 音乐播放器状态
typedef struct
{
    bool is_playing;
    bool is_minimized;
    int current_song;
    int total_songs;
    int current_time;
    int total_time;
    pthread_t music_thread;
    pid_t mplayer_pid;
    char current_song_name[256];
    char fifo_path[256]; // 管道文件路径
    int fifo_fd;         // 管道文件描述符
} music_player_t;

extern music_player_t g_music_player;
extern lv_obj_t *g_music_screen;
extern void ui_app_music_cleanup_ui(void);

void ui_app_music_create();

#endif // UI_APP_MUSIC_H