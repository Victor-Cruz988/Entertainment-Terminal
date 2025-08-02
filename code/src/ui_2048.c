#include "include.h"

#define GRID_SIZE 4
#define TILE_SIZE 80
#define TILE_MARGIN 10

static int game_board[GRID_SIZE][GRID_SIZE] = { 0 }; // 游戏棋盘
static lv_obj_t* tile_labels[GRID_SIZE][GRID_SIZE] = { NULL }; // 数字标签
static lv_obj_t* score_label = NULL; // 分数标签
static lv_obj_t* top_btn_cont = NULL; // 顶部按钮容器
static lv_obj_t* game_container = NULL; // 游戏容器
static lv_obj_t* game_over_label = NULL; // 游戏结束提示标签
static int current_score = 0; // 当前分数
static bool game_over = false; // 游戏结束标志

// 显示游戏结束提示
static void show_game_over()
{
    if (game_over_label)
    {
        lv_obj_del(game_over_label);
        game_over_label = NULL;
    }

    game_over_label = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(game_over_label, &lv_pingfang_font_30, 0);
    lv_obj_set_style_text_color(game_over_label, lv_color_hex(0xff0000), 0);
    lv_obj_set_style_bg_color(game_over_label, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_bg_opa(game_over_label, LV_OPA_90, 0);
    lv_obj_set_style_pad_all(game_over_label, 15, 0);
    lv_obj_set_style_radius(game_over_label, 10, 0);
    lv_obj_set_style_border_width(game_over_label, 2, 0);
    lv_obj_set_style_border_color(game_over_label, lv_color_hex(0xff0000), 0);
    char msg[64];
    snprintf(msg, sizeof(msg), "Game Over! Score: %d", current_score);
    lv_label_set_text(game_over_label, msg);
    lv_obj_align(game_over_label, LV_ALIGN_CENTER, 0, 0);
}

// 隐藏游戏结束提示
static void hide_game_over()
{
    if (game_over_label)
    {
        lv_obj_del(game_over_label);
        game_over_label = NULL;
    }
}

// 获取数字对应的颜色
static lv_color_t get_tile_color(int value)
{
    switch (value)
    {
        case 0: return lv_color_hex(0xCDC1B4);
        case 2: return lv_color_hex(0xEEE4DA);
        case 4: return lv_color_hex(0xEDE0C8);
        case 8: return lv_color_hex(0xF2B179);
        case 16: return lv_color_hex(0xF59563);
        case 32: return lv_color_hex(0xF67C5F);
        case 64: return lv_color_hex(0xF65E3B);
        case 128: return lv_color_hex(0xEDCF72);
        case 256: return lv_color_hex(0xEDCC61);
        case 512: return lv_color_hex(0xEDC850);
        case 1024: return lv_color_hex(0xEDC53F);
        case 2048: return lv_color_hex(0xEDC22E);
        default: return lv_color_hex(0x3C3A32);
    }
}

// 获取文字颜色
static lv_color_t get_text_color(int value)
{
    if (value <= 4)
    {
        return lv_color_hex(0x776E65);
    }
    else
    {
        return lv_color_white();
    }
}

// 更新分数显示
static void update_score_display()
{
    char score_text[32];
    snprintf(score_text, sizeof(score_text), "Score: %d", current_score);
    lv_label_set_text(score_label, score_text);
}

// 更新棋盘显示
static void update_board_display()
{
    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            int value = game_board[row][col];

            // 更新背景色
            lv_obj_set_style_bg_color(tile_labels[row][col], get_tile_color(value), 0);
            lv_obj_set_style_text_color(tile_labels[row][col], get_text_color(value), 0);

            // 更新文字
            if (value == 0)
            {
                lv_label_set_text(tile_labels[row][col], "");
            }
            else
            {
                char value_text[8];
                snprintf(value_text, sizeof(value_text), "%d", value);
                lv_label_set_text(tile_labels[row][col], value_text);
            }
        }
    }
    update_score_display();
}

// 在空位置随机生成数字(2或4)
static void add_random_tile()
{
    // 收集空位置
    int empty_positions[16][2];
    int empty_count = 0;

    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            if (game_board[row][col] == 0)
            {
                empty_positions[empty_count][0] = row;
                empty_positions[empty_count][1] = col;
                empty_count++;
            }
        }
    }

    if (empty_count > 0)
    {
        int random_index = rand() % empty_count;
        int row = empty_positions[random_index][0];
        int col = empty_positions[random_index][1];
        game_board[row][col] = (rand() % 10 < 9) ? 2 : 4; // 90%概率生成2，10%概率生成4
    }
}

// 检查游戏是否结束
static bool check_game_over()
{
    // 检查是否还有空位
    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            if (game_board[row][col] == 0)
            {
                return false;
            }
        }
    }

    // 检查是否还能合并
    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            int current = game_board[row][col];
            if ((col < GRID_SIZE - 1 && current == game_board[row][col + 1]) ||
                (row < GRID_SIZE - 1 && current == game_board[row + 1][col]))
            {
                return false;
            }
        }
    }

    return true;
}

// 向左移动
static bool move_left()
{
    bool moved = false;

    for (int row = 0; row < GRID_SIZE; row++)
    {
        int write_pos = 0;
        bool merged[GRID_SIZE] = { false };

        for (int col = 0; col < GRID_SIZE; col++)
        {
            if (game_board[row][col] != 0)
            {
                if (write_pos > 0 &&
                    game_board[row][write_pos - 1] == game_board[row][col] &&
                    !merged[write_pos - 1])
                {
                    // 合并
                    game_board[row][write_pos - 1] *= 2;
                    current_score += game_board[row][write_pos - 1];
                    merged[write_pos - 1] = true;
                    game_board[row][col] = 0;
                    moved = true;
                }
                else
                {
                    // 移动
                    if (write_pos != col)
                    {
                        game_board[row][write_pos] = game_board[row][col];
                        game_board[row][col] = 0;
                        moved = true;
                    }
                    write_pos++;
                }
            }
        }
    }

    return moved;
}

// 向右移动
static bool move_right()
{
    bool moved = false;

    for (int row = 0; row < GRID_SIZE; row++)
    {
        int write_pos = GRID_SIZE - 1;
        bool merged[GRID_SIZE] = { false };

        for (int col = GRID_SIZE - 1; col >= 0; col--)
        {
            if (game_board[row][col] != 0)
            {
                if (write_pos < GRID_SIZE - 1 &&
                    game_board[row][write_pos + 1] == game_board[row][col] &&
                    !merged[write_pos + 1])
                {
                    // 合并
                    game_board[row][write_pos + 1] *= 2;
                    current_score += game_board[row][write_pos + 1];
                    merged[write_pos + 1] = true;
                    game_board[row][col] = 0;
                    moved = true;
                }
                else
                {
                    // 移动
                    if (write_pos != col)
                    {
                        game_board[row][write_pos] = game_board[row][col];
                        game_board[row][col] = 0;
                        moved = true;
                    }
                    write_pos--;
                }
            }
        }
    }

    return moved;
}

// 向上移动
static bool move_up()
{
    bool moved = false;

    for (int col = 0; col < GRID_SIZE; col++)
    {
        int write_pos = 0;
        bool merged[GRID_SIZE] = { false };

        for (int row = 0; row < GRID_SIZE; row++)
        {
            if (game_board[row][col] != 0)
            {
                if (write_pos > 0 &&
                    game_board[write_pos - 1][col] == game_board[row][col] &&
                    !merged[write_pos - 1])
                {
                    // 合并
                    game_board[write_pos - 1][col] *= 2;
                    current_score += game_board[write_pos - 1][col];
                    merged[write_pos - 1] = true;
                    game_board[row][col] = 0;
                    moved = true;
                }
                else
                {
                    // 移动
                    if (write_pos != row)
                    {
                        game_board[write_pos][col] = game_board[row][col];
                        game_board[row][col] = 0;
                        moved = true;
                    }
                    write_pos++;
                }
            }
        }
    }

    return moved;
}

// 向下移动
static bool move_down()
{
    bool moved = false;

    for (int col = 0; col < GRID_SIZE; col++)
    {
        int write_pos = GRID_SIZE - 1;
        bool merged[GRID_SIZE] = { false };

        for (int row = GRID_SIZE - 1; row >= 0; row--)
        {
            if (game_board[row][col] != 0)
            {
                if (write_pos < GRID_SIZE - 1 &&
                    game_board[write_pos + 1][col] == game_board[row][col] &&
                    !merged[write_pos + 1])
                {
                    // 合并
                    game_board[write_pos + 1][col] *= 2;
                    current_score += game_board[write_pos + 1][col];
                    merged[write_pos + 1] = true;
                    game_board[row][col] = 0;
                    moved = true;
                }
                else
                {
                    // 移动
                    if (write_pos != row)
                    {
                        game_board[write_pos][col] = game_board[row][col];
                        game_board[row][col] = 0;
                        moved = true;
                    }
                    write_pos--;
                }
            }
        }
    }

    return moved;
}

// 手势处理变量
static lv_point_t gesture_start_point;
static bool gesture_started = false;

// 触摸开始事件处理
static void touch_start_event_cb(lv_event_t* e)
{
    if (game_over) return;

    lv_indev_t* indev = lv_indev_get_act();
    lv_indev_get_point(indev, &gesture_start_point);
    gesture_started = true;

    printf("触摸开始: x=%d, y=%d\n", gesture_start_point.x, gesture_start_point.y);
}

// 触摸结束事件处理
static void touch_end_event_cb(lv_event_t* e)
{
    if (game_over || !gesture_started) return;

    lv_point_t end_point;
    lv_indev_t* indev = lv_indev_get_act();
    lv_indev_get_point(indev, &end_point);

    int dx = end_point.x - gesture_start_point.x;
    int dy = end_point.y - gesture_start_point.y;

    printf("触摸结束: dx=%d, dy=%d\n", dx, dy);

    // 判断滑动方向，最小滑动距离为30像素
    bool moved = false;
    if (abs(dx) > abs(dy) && abs(dx) > 30)
    {
        // 水平滑动
        if (dx > 0)
        {
            printf("向右滑动\n");
            moved = move_right();
        }
        else
        {
            printf("向左滑动\n");
            moved = move_left();
        }
    }
    else if (abs(dy) > abs(dx) && abs(dy) > 30)
    {
        // 垂直滑动
        if (dy > 0)
        {
            printf("向下滑动\n");
            moved = move_down();
        }
        else
        {
            printf("向上滑动\n");
            moved = move_up();
        }
    }

    gesture_started = false;

    if (moved)
    {
        add_random_tile();
        update_board_display();

        if (check_game_over())
        {
            game_over = true;
            printf("游戏结束！最终分数: %d\n", current_score);
            show_game_over();
        }
    }
}

// 键盘事件处理（保留键盘支持）
static void key_event_cb(lv_event_t* e)
{
    if (game_over) return;

    uint32_t key = lv_event_get_key(e);
    bool moved = false;

    switch (key)
    {
        case LV_KEY_LEFT:
            moved = move_left();
            break;
        case LV_KEY_RIGHT:
            moved = move_right();
            break;
        case LV_KEY_UP:
            moved = move_up();
            break;
        case LV_KEY_DOWN:
            moved = move_down();
            break;
        default:
            return;
    }

    if (moved)
    {
        add_random_tile();
        update_board_display();

        if (check_game_over())
        {
            game_over = true;
            printf("游戏结束！最终分数: %d\n", current_score);
            show_game_over();
        }
    }
}

// 初始化游戏
static void init_game()
{
    // 隐藏游戏结束提示
    hide_game_over();

    // 清空棋盘
    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            game_board[row][col] = 0;
        }
    }

    current_score = 0;
    game_over = false;

    // 随机生成两个初始数字
    add_random_tile();
    add_random_tile();
}

// 重新开始游戏事件处理
static void restart_event_cb(lv_event_t* e)
{
    printf("重新开始2048游戏\n");
    init_game();
    update_board_display();
}

// 关闭应用事件处理
static void close_event_cb(lv_event_t* e)
{
    printf("关闭2048游戏\n");
    if (g_music_player.is_playing || g_music_player.mplayer_pid > 0)
    {
        ui_app_music_cleanup_ui();
        ui_home_create(); // 返回主界面
    }
    else
    {
        // 直接清理游戏界面
        lv_obj_clean(lv_screen_active());
        ui_home_create(); // 返回主界面
    }
}

// 最小化事件处理
static void minimize_event_cb(lv_event_t* e)
{
    printf("最小化2048游戏\n");
    // 可以在这里添加最小化逻辑
}

// 暂停/继续事件处理
static void pause_event_cb(lv_event_t* e)
{
    game_over = !game_over;
    printf("游戏%s\n", game_over ? "暂停" : "继续");
}

// 创建2048游戏界面
void ui_2048_create()
{
    lv_obj_t* scr = lv_obj_create(lv_screen_active());
    lv_obj_set_size(scr, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_align(scr, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0xFAF8EF), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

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

    // 重来按钮
    lv_obj_t *volume_btn = lv_button_create(top_btn_cont);
    lv_obj_set_size(volume_btn, 40, 40);
    lv_obj_align(volume_btn, LV_ALIGN_RIGHT_MID, 5, 0);
    lv_obj_set_style_bg_color(volume_btn, lv_color_hex(0x44fd44), 0);
    lv_obj_set_style_radius(volume_btn, 20, 0);
    lv_obj_add_event_cb(volume_btn, restart_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *volume_label = lv_label_create(volume_btn);
    lv_label_set_text(volume_label, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(volume_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(volume_label, lv_color_white(), 0);
    lv_obj_center(volume_label);


    // 分数显示
    score_label = lv_label_create(scr);
    lv_obj_set_style_text_font(score_label, &lv_font_montserrat_34, 0);
    lv_obj_set_style_text_color(score_label, lv_color_hex(0x776E65), 0);
    lv_label_set_text(score_label, "Score: 0");
    lv_obj_align(score_label, LV_ALIGN_TOP_MID, 0, -5);

    // 游戏网格容器
    game_container = lv_obj_create(scr);
    int grid_total_size = GRID_SIZE * TILE_SIZE + (GRID_SIZE - 1) * TILE_MARGIN;
    lv_obj_set_size(game_container, grid_total_size + 60, grid_total_size + 60);
    lv_obj_align(game_container, LV_ALIGN_CENTER, 0, 20);
    lv_obj_set_style_bg_color(game_container, lv_color_hex(0xBBADA0), 0);
    lv_obj_set_style_radius(game_container, 10, 0);
    lv_obj_clear_flag(game_container, LV_OBJ_FLAG_SCROLLABLE);

    // 创建游戏网格
    for (int row = 0; row < GRID_SIZE; row++)
    {
        for (int col = 0; col < GRID_SIZE; col++)
        {
            lv_obj_t* tile = lv_label_create(game_container);
            lv_obj_set_size(tile, TILE_SIZE, TILE_SIZE);

            int x = 10 + col * (TILE_SIZE + TILE_MARGIN);
            int y = 10 + row * (TILE_SIZE + TILE_MARGIN);
            lv_obj_set_pos(tile, x, y);

            lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(tile, 5, 0);
            lv_obj_set_style_text_align(tile, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(tile, &lv_font_montserrat_44, 0);  // 增大字体
            lv_label_set_text(tile, "");

            tile_labels[row][col] = tile;
        }
    }

    // 添加触摸事件监听到游戏容器
    lv_obj_add_event_cb(game_container, touch_start_event_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(game_container, touch_end_event_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_flag(game_container, LV_OBJ_FLAG_CLICKABLE);

    // 添加键盘事件监听（保留键盘支持）
    lv_obj_add_event_cb(scr, key_event_cb, LV_EVENT_KEY, NULL);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_group_add_obj(lv_group_get_default(), scr);

    // 初始化游戏
    init_game();
    update_board_display();

    printf("2048游戏已创建\n");
}