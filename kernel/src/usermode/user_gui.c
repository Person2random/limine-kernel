#include "user_syscall.h"

typedef unsigned char u8;
typedef signed char i8;
typedef unsigned int u32;
typedef signed int i32;
typedef unsigned long long u64;

#define LOG_ROWS 48
#define MAX_COLUMNS 160
#define MAX_INPUT 128

#define APP_COUNT 14
#define APP_SEARCH_MAX 64
#define APP_CARD_HEIGHT 88
#define APP_WINDOW_MAX 5
#define APP_WINDOW_WIDTH 480
#define APP_WINDOW_HEIGHT 340
#define APP_WINDOW_TITLE_HEIGHT 32
#define SNAKE_CAPACITY 512
#define EDITOR_CAPACITY 512

enum snake_direction {
    SNAKE_UP,
    SNAKE_RIGHT,
    SNAKE_DOWN,
    SNAKE_LEFT
};

struct app_window {
    u32 app_id;
    u32 x;
    u32 y;
    u32 width;
    u32 height;
    u32 visible;
    u32 angle;
    u32 paused;
    u32 snake_x[SNAKE_CAPACITY];
    u32 snake_y[SNAKE_CAPACITY];
    u32 snake_columns;
    u32 snake_rows;
    u32 snake_length;
    u32 snake_head;
    u32 snake_food_x;
    u32 snake_food_y;
    u32 snake_direction;
    u32 snake_started;
    u32 snake_game_over;
    u64 random_state;
    u64 next_update;
    char editor[EDITOR_CAPACITY];
    u32 editor_length;
};

struct theme_palette {
    u32 text;
    u32 accent;
    u32 desktop;
    u32 dock;
    u32 window;
    u32 title;
    u32 border;
    u32 icon;
    u32 close;
    u32 selected;
};

struct app_info {
    u32 id;
    u32 color;
    const char *name;
};

static const struct app_info apps[APP_COUNT] = {
    {USER_APP_TERMINAL, 0x477CA6, "Terminal"},
    {USER_APP_SNAKE, 0x3D9B6D, "Snake"},
    {USER_APP_PONG, 0x4389C1, "Pong"},
    {USER_APP_TETRIS, 0xB45B7A, "Tetris"},
    {USER_APP_3D, 0x8B6AC4, "3D Demo"},
    {USER_APP_KEYBOARD, 0x4C8C8A, "Keyboard"},
    {USER_APP_EDITOR, 0xB18C46, "Editor"},
    {USER_APP_FASTFETCH, 0x5886A8, "Fastfetch"},
    {USER_APP_PARTICLE, 0x50A8D8, "Particle Sim"},
    {USER_APP_LIFE, 0x61B56E, "Game of Life"},
    {USER_APP_PHYSICS, 0xD18B4E, "Physics Sandbox"},
    {USER_APP_CALCULATOR, 0x8C70C0, "Calculator"},
    {USER_APP_THEMES, 0xA96892, "Themes"},
    {USER_APP_DOOM, 0xA34C45, "Doom"},
};

static const struct theme_palette dark_theme = {
    0xFFFFFF, 0x7CFC9A, 0x101A28, 0x233349, 0x0B1119,
    0x29435D, 0x58718A, 0x477CA6, 0xA04450, 0x29435D};
static const struct theme_palette light_theme = {
    0x17202A, 0x126B40, 0xDCE7F0, 0xB7C7D8, 0xF5F8FC,
    0xB5CDE3, 0x71879B, 0x5486B0, 0xBD4A54, 0xCBDCF0};
static u32 saved_theme_mode;
static u32 saved_theme_seed = 0x7A4D21;

static inline u64 syscall6(u64 number, u64 arg1, u64 arg2, u64 arg3,
                           u64 arg4, u64 arg5, u64 arg6) {
    register u64 rax __asm__("rax") = number;
    register u64 rdi __asm__("rdi") = arg1;
    register u64 rsi __asm__("rsi") = arg2;
    register u64 rdx __asm__("rdx") = arg3;
    register u64 rcx __asm__("rcx") = arg4;
    register u64 r8 __asm__("r8") = arg5;
    register u64 r9 __asm__("r9") = arg6;
    __asm__ volatile("int $0x80"
                     : "+a"(rax), "+d"(rdx)
                     : "D"(rdi), "S"(rsi), "c"(rcx), "r"(r8), "r"(r9)
                     : "memory", "cc");
    return rax;
}

static inline void syscall_exit(void) {
    (void)syscall6(USER_SYSCALL_EXIT, 0, 0, 0, 0, 0, 0);
    for (;;) {
        __asm__ volatile("pause");
    }
}

static void fill_rect(u32 x, u32 y, u32 width, u32 height, u32 color) {
    (void)syscall6(USER_SYSCALL_FILL_RECT, x, y, width, height, color, 0);
}

static void draw_text(u32 x, u32 y, const char *text, u32 length, u32 color,
                      u32 background) {
    (void)syscall6(USER_SYSCALL_DRAW_TEXT, x, y, (u64)text, length, color,
                   background);
}

static void show_cursor(i32 x, i32 y) {
    (void)syscall6(USER_SYSCALL_CURSOR_SHOW, (u32)x, (u32)y, 0, 0, 0, 0);
}

static void hide_cursor(void) {
    (void)syscall6(USER_SYSCALL_CURSOR_HIDE, 0, 0, 0, 0, 0, 0);
}

static void present_frame(void) {
    (void)syscall6(USER_SYSCALL_FPS_FRAME, 0, 0, 0, 0, 0, 0);
}

static u64 uptime_milliseconds(void) {
    return syscall6(USER_SYSCALL_GET_TIME, 0, 0, 0, 0, 0, 0);
}

static u32 input_equals(const char *input, const char *value) {
    u32 index = 0;
    while (value[index] && input[index] == value[index]) {
        index++;
    }
    return value[index] == '\0' && input[index] == '\0';
}

static char lowercase_ascii(char value) {
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

static u32 app_matches(u32 app_index, const char *query, u32 query_length) {
    if (query_length == 0) {
        return 1;
    }
    const char *name = apps[app_index].name;
    for (u32 start = 0; name[start]; start++) {
        u32 offset = 0;
        while (offset < query_length && name[start + offset] &&
               lowercase_ascii(name[start + offset]) ==
                   lowercase_ascii(query[offset])) {
            offset++;
        }
        if (offset == query_length) {
            return 1;
        }
    }
    return 0;
}

static u32 filtered_app_count(const char *query, u32 query_length) {
    u32 count = 0;
    for (u32 index = 0; index < APP_COUNT; index++) {
        count += app_matches(index, query, query_length);
    }
    return count;
}

static u32 filtered_app_at(const char *query, u32 query_length,
                           u32 position) {
    for (u32 index = 0; index < APP_COUNT; index++) {
        if (app_matches(index, query, query_length)) {
            if (position == 0) {
                return index;
            }
            position--;
        }
    }
    return APP_COUNT;
}

static u32 next_random(u32 *state) {
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static void select_theme(struct theme_palette *theme, u32 mode, u32 seed) {
    saved_theme_mode = mode;
    saved_theme_seed = seed;
    if (mode == 0) {
        *theme = dark_theme;
    } else if (mode == 1) {
        *theme = light_theme;
    } else {
        if (seed == 0) seed = 0xA341316C;
        theme->desktop = next_random(&seed) & 0xFFFFFF;
        theme->dock = next_random(&seed) & 0xFFFFFF;
        theme->window = next_random(&seed) & 0xFFFFFF;
        theme->title = next_random(&seed) & 0xFFFFFF;
        theme->border = next_random(&seed) & 0xFFFFFF;
        theme->icon = next_random(&seed) & 0xFFFFFF;
        theme->accent = next_random(&seed) & 0xFFFFFF;
        theme->close = next_random(&seed) & 0xFFFFFF;
        theme->selected = next_random(&seed) & 0xFFFFFF;
        theme->text = next_random(&seed) & 0xFFFFFF;
    }
}

static u32 app_is_windowed(u32 app_id) {
    return app_id == USER_APP_SNAKE || app_id == USER_APP_3D ||
           app_id == USER_APP_EDITOR || app_id == USER_APP_FASTFETCH;
}

static u32 select_app(u32 position, const char *query, u32 query_length) {
    u32 app_index = filtered_app_at(query, query_length, position);
    if (app_index >= APP_COUNT) {
        return APP_COUNT;
    }
    return apps[app_index].id;
}

static void clear_log(char log[LOG_ROWS][MAX_COLUMNS], u32 *line_count,
                      u32 *column) {
    for (u32 row = 0; row < LOG_ROWS; row++) {
        for (u32 col = 0; col < MAX_COLUMNS; col++) {
            log[row][col] = '\0';
        }
    }
    *line_count = 1;
    *column = 0;
}

static void append_char(char log[LOG_ROWS][MAX_COLUMNS], u32 *line_count,
                        u32 *column, char character) {
    if (character == '\r') {
        return;
    }
    if (character == '\n') {
        if (*line_count < LOG_ROWS) {
            (*line_count)++;
        } else {
            for (u32 row = 1; row < LOG_ROWS; row++) {
                for (u32 col = 0; col < MAX_COLUMNS; col++) {
                    log[row - 1][col] = log[row][col];
                }
            }
            for (u32 col = 0; col < MAX_COLUMNS; col++) {
                log[LOG_ROWS - 1][col] = '\0';
            }
        }
        *column = 0;
        return;
    }
    if (*column + 1 >= MAX_COLUMNS) {
        append_char(log, line_count, column, '\n');
    }
    log[*line_count - 1][(*column)++] = character;
    log[*line_count - 1][*column] = '\0';
}

static void append_text(char log[LOG_ROWS][MAX_COLUMNS], u32 *line_count,
                        u32 *column, const char *text, u32 length) {
    for (u32 index = 0; index < length; index++) {
        append_char(log, line_count, column, text[index]);
    }
}

struct drawer_geometry {
    u32 x;
    u32 y;
    u32 width;
    u32 height;
    u32 columns;
    u32 first_row;
    u32 visible_rows;
    u32 results_y;
    u32 card_width;
};

static u32 min_u32(u32 left, u32 right) {
    return left < right ? left : right;
}

static struct drawer_geometry get_drawer_geometry(u32 screen_width,
                                                   u32 screen_height,
                                                   u32 dock_height,
                                                   u32 selected,
                                                   u32 result_count) {
    struct drawer_geometry geometry;
    geometry.width = min_u32(screen_width - 32, 560);
    geometry.height = min_u32(screen_height - dock_height - 32, 680);
    geometry.x = (screen_width - geometry.width) / 2;
    geometry.y = 16;
    geometry.columns = (geometry.width - 24) / 146;
    if (geometry.columns == 0) {
        geometry.columns = 1;
    }
    if (geometry.columns > 3) {
        geometry.columns = 3;
    }
    geometry.card_width = (geometry.width - 24) / geometry.columns;
    geometry.results_y = geometry.y + 78;
    geometry.visible_rows = (geometry.height - 86) / APP_CARD_HEIGHT;
    if (geometry.visible_rows == 0) {
        geometry.visible_rows = 1;
    }

    u32 total_rows = (result_count + geometry.columns - 1) / geometry.columns;
    u32 selected_row = selected / geometry.columns;
    geometry.first_row = 0;
    if (total_rows > geometry.visible_rows &&
        selected_row >= geometry.visible_rows) {
        geometry.first_row = selected_row - geometry.visible_rows + 1;
    }
    if (geometry.first_row + geometry.visible_rows > total_rows &&
        total_rows > geometry.visible_rows) {
        geometry.first_row = total_rows - geometry.visible_rows;
    }
    return geometry;
}

static void draw_app_icon(const struct theme_palette *theme, u32 app_id,
                          u32 x, u32 y, u32 size, u32 color) {
    fill_rect(x, y, size, size, color);
    u32 unit = size / 8;
    if (unit == 0) unit = 1;
    if (app_id == USER_APP_TERMINAL) {
        fill_rect(x + unit, y + unit, size - 2 * unit, size - 2 * unit,
                  theme->window);
        draw_text(x + 2 * unit, y + 3 * unit, ">_", 2, theme->accent,
                  theme->window);
    } else if (app_id == USER_APP_SNAKE) {
        fill_rect(x + unit, y + 3 * unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 3 * unit, y + 3 * unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 5 * unit, y + 3 * unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 6 * unit, y + 3 * unit, unit, unit, color);
    } else if (app_id == USER_APP_PONG) {
        fill_rect(x + 2 * unit, y + unit, unit, 6 * unit, theme->text);
        fill_rect(x + 5 * unit, y + 4 * unit, unit, unit, theme->text);
        fill_rect(x + 6 * unit, y + unit, unit, 6 * unit, theme->text);
    } else if (app_id == USER_APP_TETRIS) {
        fill_rect(x + 2 * unit, y + unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 4 * unit, y + 3 * unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 2 * unit, y + 5 * unit, 2 * unit, 2 * unit, theme->text);
    } else if (app_id == USER_APP_3D) {
        fill_rect(x + 2 * unit, y + 2 * unit, 4 * unit, 4 * unit,
                  theme->window);
        fill_rect(x + unit, y + unit, 4 * unit, unit, theme->text);
        fill_rect(x + unit, y + unit, unit, 4 * unit, theme->text);
        fill_rect(x + 5 * unit, y + 2 * unit, unit, 4 * unit, theme->text);
        fill_rect(x + 2 * unit, y + 6 * unit, 4 * unit, unit, theme->text);
    } else if (app_id == USER_APP_KEYBOARD) {
        for (u32 row = 0; row < 3; row++) {
            for (u32 column = 0; column < 4; column++) {
                fill_rect(x + unit + column * 2 * unit,
                          y + 2 * unit + row * 2 * unit, unit, unit,
                          theme->text);
            }
        }
    } else if (app_id == USER_APP_EDITOR) {
        fill_rect(x + 2 * unit, y + unit, 4 * unit, 6 * unit, theme->window);
        for (u32 row = 0; row < 4; row++) {
            fill_rect(x + 3 * unit, y + 2 * unit + row * unit, 2 * unit, 1,
                      theme->text);
        }
    } else if (app_id == USER_APP_PARTICLE) {
        fill_rect(x + unit, y + 5 * unit, unit, unit, theme->text);
        fill_rect(x + 3 * unit, y + 3 * unit, unit, unit, theme->text);
        fill_rect(x + 5 * unit, y + unit, unit, unit, theme->text);
    } else if (app_id == USER_APP_LIFE) {
        for (u32 row = 2; row < 6; row++) {
            for (u32 column = 2; column < 6; column++) {
                if ((row + column) % 2 == 0) {
                    fill_rect(x + row * unit, y + column * unit, unit, unit,
                              theme->text);
                }
            }
        }
    } else if (app_id == USER_APP_PHYSICS) {
        fill_rect(x + 2 * unit, y + unit, 2 * unit, 2 * unit, theme->text);
        fill_rect(x + 4 * unit, y + 4 * unit, 2 * unit, 2 * unit, theme->text);
    } else if (app_id == USER_APP_CALCULATOR) {
        draw_text(x + 2 * unit, y + 2 * unit, "+", 1, theme->text, color);
    } else if (app_id == USER_APP_THEMES) {
        fill_rect(x + unit, y + 2 * unit, 2 * unit, 4 * unit, theme->text);
        fill_rect(x + 3 * unit, y + 2 * unit, 2 * unit, 4 * unit,
                  theme->accent);
        fill_rect(x + 5 * unit, y + 2 * unit, 2 * unit, 4 * unit,
                  theme->border);
    } else if (app_id == USER_APP_DOOM) {
        fill_rect(x + unit, y + unit, 6 * unit, 6 * unit, theme->window);
        fill_rect(x + 2 * unit, y + 2 * unit, unit, unit, theme->close);
        fill_rect(x + 5 * unit, y + 2 * unit, unit, unit, theme->close);
        fill_rect(x + 3 * unit, y + 5 * unit, 2 * unit, unit, theme->accent);
    } else {
        draw_text(x + 2 * unit, y + 2 * unit, "F", 1, theme->text, color);
    }
}

static void draw_app_drawer(const struct theme_palette *theme,
                            u32 screen_width, u32 screen_height,
                            u32 dock_height, const char *query,
                            u32 query_length, u32 selected) {
    u32 result_count = filtered_app_count(query, query_length);
    struct drawer_geometry geometry =
        get_drawer_geometry(screen_width, screen_height, dock_height,
                            selected, result_count);
    fill_rect(geometry.x - 2, geometry.y - 2, geometry.width + 4,
              geometry.height + 4, theme->border);
    fill_rect(geometry.x, geometry.y, geometry.width, geometry.height,
              theme->window);
    draw_text(geometry.x + 12, geometry.y + 10, "Applications", 12,
              theme->text, theme->window);

    u32 search_x = geometry.x + 8;
    u32 search_y = geometry.y + 36;
    u32 search_width = geometry.width - 16;
    fill_rect(search_x, search_y, search_width, 28, theme->title);
    if (query_length == 0) {
        draw_text(search_x + 8, search_y + 6, "Search apps...", 13,
                  theme->text, theme->title);
    } else {
        draw_text(search_x + 8, search_y + 6, query, query_length, theme->text,
                  theme->title);
        draw_text(search_x + 8 + query_length * 8, search_y + 6, "_", 1,
                  theme->accent, theme->title);
    }

    if (result_count == 0) {
        draw_text(geometry.x + 12, geometry.results_y + 12,
                  "No matching apps", 16, theme->text, theme->window);
        return;
    }

    for (u32 row = 0; row < geometry.visible_rows; row++) {
        for (u32 column = 0; column < geometry.columns; column++) {
            u32 row_index = geometry.first_row + row;
            u32 position = row_index * geometry.columns + column;
            if (position >= result_count) {
                break;
            }
            u32 app_index = filtered_app_at(query, query_length, position);
            if (app_index >= APP_COUNT) {
                continue;
            }
            u32 card_x = geometry.x + 8 + column * geometry.card_width;
            u32 card_y = geometry.results_y + row * APP_CARD_HEIGHT;
            u32 card_width = geometry.card_width - 4;
            if (position == selected) {
                fill_rect(card_x, card_y, card_width, APP_CARD_HEIGHT - 4,
                          theme->selected);
            }
            u32 icon_size = 40;
            draw_app_icon(theme, apps[app_index].id,
                          card_x + (card_width - icon_size) / 2, card_y + 4,
                          icon_size, apps[app_index].color);
            u32 name_length = 0;
            while (apps[app_index].name[name_length]) {
                name_length++;
            }
            u32 text_x = card_x + (card_width - name_length * 8) / 2;
            draw_text(text_x, card_y + 52, apps[app_index].name, name_length,
                      theme->text, position == selected ? theme->selected
                                                        : theme->window);
        }
    }
}

static void draw_terminal_window(
    const struct theme_palette *theme, u32 title_height, u32 window_x,
    u32 window_y, u32 window_width, u32 window_height,
    char log[LOG_ROWS][MAX_COLUMNS], u32 line_count, const char *input,
    u32 input_length) {
    fill_rect(window_x - 2, window_y - 2, window_width + 4, window_height + 4,
              theme->border);
    fill_rect(window_x, window_y, window_width, window_height, theme->window);
    fill_rect(window_x, window_y, window_width, title_height, theme->title);
    draw_text(window_x + 12, window_y + 8, "Terminal", 8, theme->text,
              theme->title);

    u32 button_y = window_y + 6;
    u32 minimize_x = window_x + window_width - 56;
    u32 close_x = window_x + window_width - 30;
    fill_rect(minimize_x, button_y, 22, 20, theme->icon);
    fill_rect(close_x, button_y, 22, 20, theme->close);
    fill_rect(minimize_x + 6, button_y + 14, 10, 2, theme->text);
    for (u32 offset = 0; offset < 8; offset++) {
        fill_rect(close_x + 7 + offset, button_y + 5 + offset, 2, 2,
                  theme->text);
        fill_rect(close_x + 7 + offset, button_y + 12 - offset, 2, 2,
                  theme->text);
    }

    u32 columns = (window_width - 24) / 8;
    if (columns > MAX_COLUMNS - 1) {
        columns = MAX_COLUMNS - 1;
    }
    u32 rows = (window_height - title_height - 24) / 16;
    if (rows > LOG_ROWS) {
        rows = LOG_ROWS;
    }
    u32 content_x = window_x + 12;
    u32 content_y = window_y + title_height + 8;
    u32 visible_lines = line_count < rows ? line_count : rows;
    u32 first = line_count - visible_lines;
    for (u32 line = 0; line < visible_lines; line++) {
        u32 length = 0;
        while (length < columns && log[first + line][length]) {
            length++;
        }
        draw_text(content_x, content_y + line * 16, log[first + line], length,
                  theme->text, theme->window);
    }

    u32 prompt_y = content_y + visible_lines * 16;
    if (visible_lines >= rows) {
        prompt_y = content_y + (rows - 1) * 16;
    }
    draw_text(content_x, prompt_y, ">", 1, theme->accent, theme->window);
    draw_text(content_x + 16, prompt_y, input, input_length, theme->text,
              theme->window);
    if (input_length + 2 < columns) {
        draw_text(content_x + (input_length + 2) * 8, prompt_y, "_", 1,
                  theme->accent, theme->window);
    }
}

static void draw_drag_outline(const struct theme_palette *theme,
                              u32 title_height, u32 window_x, u32 window_y,
                              u32 window_width, u32 window_height) {
    u32 frame_x = window_x > 2 ? window_x - 2 : 0;
    u32 frame_y = window_y > 2 ? window_y - 2 : 0;
    u32 frame_right = window_x + window_width + 2;
    u32 frame_bottom = window_y + window_height + 2;
    fill_rect(frame_x, frame_y, frame_right - frame_x, 2, theme->border);
    fill_rect(frame_x, frame_y, 2, frame_bottom - frame_y, theme->border);
    fill_rect(frame_right - 2, frame_y, 2, frame_bottom - frame_y,
              theme->border);
    fill_rect(frame_x, frame_bottom - 2, frame_right - frame_x, 2,
              theme->border);
    fill_rect(window_x, window_y, window_width, title_height, theme->title);
    draw_text(window_x + 12, window_y + 8, "Terminal", 8, theme->text,
              theme->title);
}

static const char *app_window_title(u32 app_id, u32 *length) {
    for (u32 index = 0; index < APP_COUNT; index++) {
        if (apps[index].id == app_id) {
            *length = 0;
            while (apps[index].name[*length]) {
                (*length)++;
            }
            return apps[index].name;
        }
    }
    *length = 0;
    return "App";
}

static void draw_app_pixel(const struct app_window *window, u32 x, u32 y,
                           u32 color) {
    u32 left = window->x + 12;
    u32 top = window->y + APP_WINDOW_TITLE_HEIGHT + 48;
    if (x < window->width - 24 && y < window->height - 64) {
        fill_rect(left + x, top + y, 1, 1, color);
    }
}

static i32 app_sine(u32 degrees) {
    degrees %= 360;
    i32 sign = 1;
    if (degrees > 180) {
        degrees = 360 - degrees;
        sign = -1;
    }
    i32 product = (i32)degrees * (180 - (i32)degrees);
    return sign * (4 * product * 1000) / (40500 - product);
}

static void draw_app_line(const struct app_window *window, i32 x0, i32 y0,
                          i32 x1, i32 y1, u32 color) {
    i32 dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    i32 sx = x0 < x1 ? 1 : -1;
    i32 dy = y1 >= y0 ? y0 - y1 : y1 - y0;
    i32 sy = y0 < y1 ? 1 : -1;
    i32 error = dx + dy;
    for (;;) {
        if (x0 >= 0 && y0 >= 0) {
            draw_app_pixel(window, (u32)x0, (u32)y0, color);
        }
        if (x0 == x1 && y0 == y1) {
            break;
        }
        i32 twice_error = 2 * error;
        if (twice_error >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice_error <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

static u32 snake_random(struct app_window *window, u32 limit) {
    u64 value = window->random_state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    window->random_state = value;
    return limit == 0 ? 0 : (u32)(value % limit);
}

static u32 snake_cell_occupied(const struct app_window *window, u32 x,
                               u32 y) {
    for (u32 segment = 0; segment < window->snake_length; segment++) {
        u32 index =
            (window->snake_head + SNAKE_CAPACITY - segment) % SNAKE_CAPACITY;
        if (window->snake_x[index] == x && window->snake_y[index] == y) {
            return 1;
        }
    }
    return 0;
}

static void snake_place_food(struct app_window *window) {
    u32 cells = window->snake_columns * window->snake_rows;
    u32 start = snake_random(window, cells);
    for (u32 offset = 0; offset < cells; offset++) {
        u32 candidate = (start + offset) % cells;
        u32 x = candidate % window->snake_columns;
        u32 y = candidate / window->snake_columns;
        if (!snake_cell_occupied(window, x, y)) {
            window->snake_food_x = x;
            window->snake_food_y = y;
            return;
        }
    }
    window->snake_game_over = 1;
}

static void reset_snake_window(struct app_window *window) {
    window->snake_head = 2;
    window->snake_length = 3;
    window->snake_direction = SNAKE_RIGHT;
    window->snake_game_over = 0;
    window->snake_x[2] = window->snake_columns / 2;
    window->snake_y[2] = window->snake_rows / 2;
    window->snake_x[1] = window->snake_x[2] - 1;
    window->snake_y[1] = window->snake_y[2];
    window->snake_x[0] = window->snake_x[2] - 2;
    window->snake_y[0] = window->snake_y[2];
    snake_place_food(window);
    window->next_update = uptime_milliseconds() + 120;
}

static void copy_app_window(struct app_window *destination,
                            const struct app_window *source) {
    u8 *destination_bytes = (u8 *)destination;
    const u8 *source_bytes = (const u8 *)source;
    for (u32 index = 0; index < sizeof(*destination); index++) {
        destination_bytes[index] = source_bytes[index];
    }
}

static void initialize_app_window(struct app_window *window, u32 app_id,
                                  u32 x, u32 y, u32 width, u32 height) {
    u8 *bytes = (u8 *)window;
    for (u32 index = 0; index < sizeof(*window); index++) {
        bytes[index] = 0;
    }
    window->app_id = app_id;
    window->x = x;
    window->y = y;
    window->width = width;
    window->height = height;
    window->visible = 1;
    window->random_state = uptime_milliseconds() ^ (u64)(x * 65537 + y + 1);
    if (window->random_state == 0) {
        window->random_state = 1;
    }
    if (app_id == USER_APP_SNAKE) {
        window->snake_columns = (width - 40) / 12;
        window->snake_rows = (height - 100) / 12;
        if (window->snake_columns > 32) window->snake_columns = 32;
        if (window->snake_rows > 16) window->snake_rows = 16;
        window->snake_started = 0;
        reset_snake_window(window);
    }
}

static i32 open_app_window(struct app_window windows[APP_WINDOW_MAX],
                           u32 *window_count, u32 app_id,
                           u32 screen_width, u32 screen_height,
                           u32 dock_height) {
    if (!app_is_windowed(app_id)) {
        return -1;
    }
    for (u32 index = 0; index < *window_count; index++) {
        if (windows[index].app_id == app_id) {
            struct app_window selected;
            copy_app_window(&selected, &windows[index]);
            selected.visible = 1;
            for (u32 move = index; move + 1 < *window_count; move++) {
                copy_app_window(&windows[move], &windows[move + 1]);
            }
            copy_app_window(&windows[*window_count - 1], &selected);
            return (i32)(*window_count - 1);
        }
    }
    if (*window_count >= APP_WINDOW_MAX) {
        return -1;
    }

    u32 width = screen_width < APP_WINDOW_WIDTH + 32
                    ? screen_width - 32
                    : APP_WINDOW_WIDTH;
    u32 available_height = screen_height - dock_height - 24;
    u32 height = available_height < APP_WINDOW_HEIGHT
                     ? available_height
                     : APP_WINDOW_HEIGHT;
    if (width < 240 || height < 180) {
        return -1;
    }
    u32 max_x = screen_width - width;
    u32 max_y = screen_height - dock_height - height - 8;
    u32 x = 24 + (*window_count * 32);
    u32 y = 24 + (*window_count * 28);
    if (x > max_x) x = max_x;
    if (y > max_y) y = max_y;
    initialize_app_window(&windows[*window_count], app_id, x, y, width,
                          height);
    (*window_count)++;
    return (i32)(*window_count - 1);
}

static void draw_snake_window(const struct theme_palette *theme,
                              const struct app_window *window) {
    u32 left = window->x + 12;
    u32 top = window->y + APP_WINDOW_TITLE_HEIGHT + 48;
    u32 cell_size = 12;
    u32 board_width = window->snake_columns * cell_size;
    u32 board_height = window->snake_rows * cell_size;
    fill_rect(left, top, board_width, board_height, 0x182830);
    for (u32 x = 0; x <= window->snake_columns; x++) {
        fill_rect(left + x * cell_size, top, 1, board_height, 0x243640);
    }
    for (u32 y = 0; y <= window->snake_rows; y++) {
        fill_rect(left, top + y * cell_size, board_width, 1, 0x243640);
    }
    for (u32 segment = 0; segment < window->snake_length; segment++) {
        u32 index =
            (window->snake_head + SNAKE_CAPACITY - segment) % SNAKE_CAPACITY;
        fill_rect(left + window->snake_x[index] * cell_size + 1,
                  top + window->snake_y[index] * cell_size + 1,
                  cell_size - 1, cell_size - 1,
                  segment == 0 ? 0x7CFC9A : 0x32CD72);
    }
    fill_rect(left + window->snake_food_x * cell_size + 3,
              top + window->snake_food_y * cell_size + 3, cell_size - 4,
              cell_size - 4, 0xFF5C5C);
    if (!window->snake_started) {
        draw_text(window->x + 12, window->y + 40, "Enter starts; arrows/WASD move",
                  29, theme->text, theme->window);
    } else if (window->snake_game_over) {
        draw_text(window->x + 12, window->y + 40,
                  "Game over - press R to restart", 30, theme->close,
                  theme->window);
    } else {
        draw_text(window->x + 12, window->y + 40,
                  "Arrows/WASD move; eat the red food", 35, theme->text,
                  theme->window);
    }
}

static void draw_3d_window(const struct theme_palette *theme,
                           const struct app_window *window) {
    static const i32 vertices[8][3] = {
        {-70, -70, -70}, {70, -70, -70}, {70, 70, -70}, {-70, 70, -70},
        {-70, -70, 70},  {70, -70, 70},  {70, 70, 70},  {-70, 70, 70}};
    static const u8 edges[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
        {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    i32 px[8];
    i32 py[8];
    i32 angle = (i32)window->angle;
    i32 sx = app_sine((u32)angle);
    i32 cx = app_sine((u32)(angle + 90));
    i32 sy = app_sine((u32)(angle * 2));
    i32 cy = app_sine((u32)(angle * 2 + 90));
    i32 sz = app_sine((u32)(angle / 2));
    i32 cz = app_sine((u32)(angle / 2 + 90));
    i32 view_width = (i32)window->width - 24;
    i32 view_height = (i32)window->height - 64;
    i32 center_x = view_width / 2;
    i32 center_y = view_height / 2;
    i32 focal = center_x < center_y ? center_x : center_y;
    focal = focal * 3 / 2;

    fill_rect(window->x + 12, window->y + APP_WINDOW_TITLE_HEIGHT + 48,
              (u32)view_width, (u32)view_height, 0x101820);
    draw_text(window->x + 12, window->y + 40,
              "Rotating cube - Space pauses", 28, theme->text, theme->window);
    for (u32 index = 0; index < 8; index++) {
        i32 x = vertices[index][0];
        i32 y = vertices[index][1];
        i32 z = vertices[index][2];
        i32 ry = (y * cx - z * sx) / 1000;
        i32 rz = (y * sx + z * cx) / 1000;
        i32 rx = (x * cy + rz * sy) / 1000;
        rz = (-x * sy + rz * cy) / 1000;
        i32 fx = (rx * cz - ry * sz) / 1000;
        i32 fy = (rx * sz + ry * cz) / 1000;
        i32 depth = rz + 320;
        px[index] = center_x + fx * focal / depth;
        py[index] = center_y - fy * focal / depth;
    }
    for (u32 edge = 0; edge < 12; edge++) {
        draw_app_line(window, px[edges[edge][0]], py[edges[edge][0]],
                      px[edges[edge][1]], py[edges[edge][1]], theme->accent);
    }
}

static void draw_editor_window(const struct theme_palette *theme,
                               const struct app_window *window,
                               u32 focused) {
    u32 left = window->x + 12;
    u32 top = window->y + APP_WINDOW_TITLE_HEIGHT + 48;
    u32 columns = (window->width - 28) / 8;
    u32 rows = (window->height - 72) / 16;
    u32 line = 0;
    u32 column = 0;
    u32 cursor_x = 0;
    u32 cursor_y = 0;
    fill_rect(left, top, window->width - 24, window->height - 64,
              theme->window);
    draw_text(window->x + 12, window->y + 40,
              "Scratch editor - text is not saved", 34, theme->text,
              theme->window);
    for (u32 index = 0; index < window->editor_length; index++) {
        if (line >= rows) break;
        if (column >= columns || window->editor[index] == '\n') {
            line++;
            column = 0;
            if (window->editor[index] == '\n') continue;
        }
        if (index + 1 == window->editor_length) {
            cursor_x = column + 1;
            cursor_y = line;
        }
        draw_text(left + column * 8, top + line * 16,
                  &window->editor[index], 1, theme->text, theme->window);
        column++;
    }
    if (window->editor_length == 0) {
        cursor_x = 0;
        cursor_y = 0;
    }
    if (focused && line < rows && cursor_y < rows && cursor_x < columns) {
        draw_text(left + cursor_x * 8, top + cursor_y * 16, "_", 1,
                  theme->accent, theme->window);
    }
}

static void draw_fastfetch_window(const struct theme_palette *theme,
                                 const struct app_window *window) {
    u32 x = window->x + 16;
    u32 y = window->y + APP_WINDOW_TITLE_HEIGHT + 54;
    draw_text(x, y, "TTL OS", 6, theme->accent, theme->window);
    draw_text(x, y + 32, "OS: Tung Tung Larp OS", 21, theme->text,
              theme->window);
    draw_text(x, y + 56, "Kernel: ttlOS-0.1", 17, theme->text,
              theme->window);
    draw_text(x, y + 80, "Architecture: x86_64", 20, theme->text,
              theme->window);
    draw_text(x, y + 104, "UI: Ring-3 desktop", 18, theme->text,
              theme->window);
}

static void draw_app_window(const struct theme_palette *theme,
                            const struct app_window *window,
                            u32 focused) {
    u32 title_length;
    const char *title = app_window_title(window->app_id, &title_length);
    fill_rect(window->x - 2, window->y - 2, window->width + 4,
              window->height + 4, theme->border);
    fill_rect(window->x, window->y, window->width, window->height,
              theme->window);
    fill_rect(window->x, window->y, window->width, APP_WINDOW_TITLE_HEIGHT,
              theme->title);
    draw_app_icon(theme, window->app_id, window->x + 6, window->y + 5, 22,
                  theme->icon);
    draw_text(window->x + 34, window->y + 8, title, title_length, theme->text,
              theme->title);
    u32 button_y = window->y + 6;
    u32 minimize_x = window->x + window->width - 56;
    u32 close_x = window->x + window->width - 30;
    fill_rect(minimize_x, button_y, 22, 20, theme->icon);
    fill_rect(close_x, button_y, 22, 20, theme->close);
    fill_rect(minimize_x + 6, button_y + 14, 10, 2, theme->text);
    for (u32 offset = 0; offset < 8; offset++) {
        fill_rect(close_x + 7 + offset, button_y + 5 + offset, 2, 2,
                  theme->text);
        fill_rect(close_x + 7 + offset, button_y + 12 - offset, 2, 2,
                  theme->text);
    }

    if (window->app_id == USER_APP_SNAKE) {
        draw_snake_window(theme, window);
    } else if (window->app_id == USER_APP_3D) {
        draw_3d_window(theme, window);
    } else if (window->app_id == USER_APP_EDITOR) {
        draw_editor_window(theme, window, focused);
    } else if (window->app_id == USER_APP_FASTFETCH) {
        draw_fastfetch_window(theme, window);
    }
}

static u32 update_app_windows(struct app_window windows[APP_WINDOW_MAX],
                              u32 window_count, i32 focused_window,
                              u32 scancode, char character, u32 key_pressed,
                              u32 key_extended) {
    u32 redraw = 0;
    u64 now = uptime_milliseconds();
    for (u32 index = 0; index < window_count; index++) {
        struct app_window *window = &windows[index];
        if (!window->visible) continue;
        if (window->app_id == USER_APP_3D) {
            if ((i32)index == focused_window && key_pressed &&
                character == ' ') {
                window->paused = !window->paused;
                redraw = 1;
            }
            if (!window->paused && now >= window->next_update) {
                window->angle = (window->angle + 3) % 360;
                window->next_update = now + 40;
                redraw = 1;
            }
        } else if (window->app_id == USER_APP_SNAKE) {
            if ((i32)index == focused_window && key_pressed) {
                u32 requested = window->snake_direction;
                if (window->snake_started && key_extended) {
                    if (scancode == 0x48) requested = SNAKE_UP;
                    if (scancode == 0x4D) requested = SNAKE_RIGHT;
                    if (scancode == 0x50) requested = SNAKE_DOWN;
                    if (scancode == 0x4B) requested = SNAKE_LEFT;
                } else if (window->snake_started) {
                    if (character == 'w' || character == 'W') requested = SNAKE_UP;
                    if (character == 'd' || character == 'D') requested = SNAKE_RIGHT;
                    if (character == 's' || character == 'S') requested = SNAKE_DOWN;
                    if (character == 'a' || character == 'A') requested = SNAKE_LEFT;
                }
                if (requested != (window->snake_direction + 2) % 4) {
                    window->snake_direction = requested;
                }
                if ((character == '\n' || character == '\r') &&
                    !window->snake_started) {
                    window->snake_started = 1;
                    window->next_update = now + 120;
                    redraw = 1;
                } else if ((character == 'r' || character == 'R') &&
                           window->snake_game_over) {
                    reset_snake_window(window);
                    redraw = 1;
                }
            }
            if (window->snake_started && !window->snake_game_over &&
                now >= window->next_update) {
                window->next_update = now + 120;
                u32 head = window->snake_head;
                u32 x = window->snake_x[head];
                u32 y = window->snake_y[head];
                if (window->snake_direction == SNAKE_UP) {
                    if (y == 0) window->snake_game_over = 1;
                    else y--;
                } else if (window->snake_direction == SNAKE_RIGHT) {
                    if (++x >= window->snake_columns) window->snake_game_over = 1;
                } else if (window->snake_direction == SNAKE_DOWN) {
                    if (++y >= window->snake_rows) window->snake_game_over = 1;
                } else {
                    if (x == 0) window->snake_game_over = 1;
                    else x--;
                }
                if (!window->snake_game_over) {
                    u32 eating = x == window->snake_food_x &&
                                 y == window->snake_food_y;
                    u32 limit = window->snake_length - (eating ? 0 : 1);
                    for (u32 segment = 0; segment < limit; segment++) {
                        u32 position = (head + SNAKE_CAPACITY - segment) %
                                       SNAKE_CAPACITY;
                        if (window->snake_x[position] == x &&
                            window->snake_y[position] == y) {
                            window->snake_game_over = 1;
                            break;
                        }
                    }
                    if (!window->snake_game_over) {
                        window->snake_head = (head + 1) % SNAKE_CAPACITY;
                        window->snake_x[window->snake_head] = x;
                        window->snake_y[window->snake_head] = y;
                        if (eating && window->snake_length < SNAKE_CAPACITY) {
                            window->snake_length++;
                            snake_place_food(window);
                        }
                    }
                }
                redraw = 1;
            }
        } else if (window->app_id == USER_APP_EDITOR &&
                   (i32)index == focused_window && key_pressed &&
                   window->editor_length + 1 < EDITOR_CAPACITY) {
            if (character == '\b' && window->editor_length != 0) {
                window->editor[--window->editor_length] = '\0';
                redraw = 1;
            } else if ((character == '\n' || character == '\r') &&
                       window->editor_length != 0) {
                window->editor[window->editor_length++] = '\n';
                window->editor[window->editor_length] = '\0';
                redraw = 1;
            } else if (character >= 32 && character <= 126) {
                window->editor[window->editor_length++] = character;
                window->editor[window->editor_length] = '\0';
                redraw = 1;
            }
        }
    }
    return redraw;
}

static i32 focus_app_window(struct app_window windows[APP_WINDOW_MAX],
                            u32 window_count, u32 index) {
    if (index >= window_count) return -1;
    struct app_window selected;
    copy_app_window(&selected, &windows[index]);
    selected.visible = 1;
    for (u32 move = index; move + 1 < window_count; move++) {
        copy_app_window(&windows[move], &windows[move + 1]);
    }
    copy_app_window(&windows[window_count - 1], &selected);
    return (i32)(window_count - 1);
}

static void close_app_window(struct app_window windows[APP_WINDOW_MAX],
                             u32 *window_count, u32 index) {
    if (index >= *window_count) return;
    for (u32 move = index; move + 1 < *window_count; move++) {
        copy_app_window(&windows[move], &windows[move + 1]);
    }
    (*window_count)--;
}

static i32 top_visible_window(const struct app_window *windows,
                              u32 window_count, u32 terminal_visible) {
    for (u32 index = window_count; index != 0; index--) {
        if (windows[index - 1].visible) return (i32)(index - 1);
    }
    return terminal_visible ? -1 : -2;
}

static void dock_metrics(u32 screen_width, u32 window_count,
                         u32 *dock_x, u32 *dock_width) {
    u32 width = (window_count + 2) * 48 + 16;
    u32 max_width = screen_width - 16;
    if (width > max_width) width = max_width;
    *dock_width = width;
    *dock_x = (screen_width - width) / 2;
}

static void draw_desktop(u32 screen_width, u32 screen_height, u32 dock_height,
                         u32 title_height, u32 window_x, u32 window_y,
                         const struct theme_palette *theme,
                         u32 window_width, u32 window_height, u32 window_open,
                         u32 window_visible, struct app_window *app_windows,
                         u32 app_window_count, i32 focused_window,
                         u32 drawer_open,
                         u32 theme_picker_open,
                         const char *query, u32 query_length, u32 selected,
                         char log[LOG_ROWS][MAX_COLUMNS], u32 line_count,
                         const char *input, u32 input_length) {
    fill_rect(0, 0, screen_width, screen_height, theme->desktop);

    u32 dock_y = screen_height - dock_height;
    u32 dock_width;
    u32 dock_x;
    dock_metrics(screen_width, app_window_count, &dock_x, &dock_width);
    fill_rect(dock_x, dock_y, dock_width, dock_height - 8, theme->dock);

    u32 icon_y = dock_y + 4;
    u32 terminal_x = dock_x + 8;
    draw_app_icon(theme, USER_APP_TERMINAL, terminal_x, icon_y, 36,
                  theme->icon);
    if (window_open && window_visible) {
        fill_rect(terminal_x + 17, dock_y + 43, 4, 4, theme->accent);
    }
    for (u32 index = 0; index < app_window_count; index++) {
        u32 icon_x = dock_x + 8 + (index + 1) * 48;
        draw_app_icon(theme, app_windows[index].app_id, icon_x, icon_y, 36,
                      theme->icon);
        fill_rect(icon_x + 16, dock_y + 43, 4, 4,
                  app_windows[index].visible ? theme->accent : theme->border);
    }
    u32 drawer_x = dock_x + 8 + (app_window_count + 1) * 48;
    fill_rect(drawer_x, icon_y, 36, 36, theme->title);
    for (u32 row = 0; row < 2; row++) {
        for (u32 column = 0; column < 2; column++) {
            fill_rect(drawer_x + 8 + column * 11, icon_y + 8 + row * 11, 7, 7,
                      theme->text);
        }
    }

    if (focused_window >= 0) {
        if (window_open && window_visible) {
            draw_terminal_window(theme, title_height, window_x, window_y,
                                 window_width, window_height, log, line_count,
                                 input, input_length);
        }
        for (u32 index = 0; index < app_window_count; index++) {
            if (app_windows[index].visible) {
                draw_app_window(theme, &app_windows[index],
                                (i32)index == focused_window);
            }
        }
    } else {
        for (u32 index = 0; index < app_window_count; index++) {
            if (app_windows[index].visible) {
                draw_app_window(theme, &app_windows[index], 0);
            }
        }
        if (window_open && window_visible) {
            draw_terminal_window(theme, title_height, window_x, window_y,
                                 window_width, window_height, log, line_count,
                                 input, input_length);
        }
    }

    if (drawer_open) {
        draw_app_drawer(theme, screen_width, screen_height, dock_height,
                        query, query_length, selected);
    }

    if (theme_picker_open) {
        u32 panel_x = (screen_width - 360) / 2;
        u32 panel_y = (screen_height - 220) / 2;
        if (panel_x < 4) panel_x = 4;
        if (panel_y < 16) panel_y = 16;
        fill_rect(panel_x - 2, panel_y - 2, 364, 224, theme->border);
        fill_rect(panel_x, panel_y, 360, 220, theme->window);
        draw_text(panel_x + 16, panel_y + 16, "Choose a theme", 14,
                  theme->text, theme->window);
        fill_rect(panel_x + 16, panel_y + 56, 328, 32, theme->title);
        draw_text(panel_x + 24, panel_y + 64, "1  Dark", 7, theme->text,
                  theme->title);
        fill_rect(panel_x + 16, panel_y + 100, 328, 32, theme->title);
        draw_text(panel_x + 24, panel_y + 108, "2  Light", 8, theme->text,
                  theme->title);
        fill_rect(panel_x + 16, panel_y + 144, 328, 32, theme->title);
        draw_text(panel_x + 24, panel_y + 152, "3  Stupid theme", 15,
                  theme->text, theme->title);
        draw_text(panel_x + 16, panel_y + 190, "Esc closes this panel", 21,
                  theme->text, theme->window);
    }
}

__attribute__((noreturn, section(".text.start")))
void user_gui_main(void) {
    u32 screen_width = 0;
    u32 screen_height = 0;
    register u64 screen_rax __asm__("rax") = USER_SYSCALL_SCREEN;
    register u64 screen_rdx __asm__("rdx") = 0;
    __asm__ volatile("int $0x80"
                     : "+a"(screen_rax), "+d"(screen_rdx)
                     :
                     : "rcx", "r11", "memory", "cc");
    screen_width = (u32)screen_rax;
    screen_height = (u32)screen_rdx;

    if (screen_width < 360 || screen_height < 260) {
        static const char message[] = "Screen is too small to open the GUI.\n";
        (void)syscall6(USER_SYSCALL_WRITE, (u64)message,
                       sizeof(message) - 1, 0, 0, 0, 0);
        syscall_exit();
    }

    u32 dock_height = screen_height < 480 ? 48 : 64;
    u32 title_height = 32;
    u32 window_width = screen_width < 1160 ? screen_width - 48 : 1112;
    u32 window_height =
        screen_height < 800 ? screen_height - dock_height - 64 : 720;
    if (window_width < 200 || window_height < 128) {
        static const char message[] = "Screen is too small to open the GUI.\n";
        (void)syscall6(USER_SYSCALL_WRITE, (u64)message,
                       sizeof(message) - 1, 0, 0, 0, 0);
        syscall_exit();
    }

    u32 window_x = (screen_width - window_width) / 2;
    u32 window_y =
        (screen_height - dock_height - window_height) / 2;
    char log[LOG_ROWS][MAX_COLUMNS];
    char input[MAX_INPUT];
    char response[1024];
    u32 line_count;
    u32 log_column;
    u32 input_length = 0;
    clear_log(log, &line_count, &log_column);
    for (u32 index = 0; index < MAX_INPUT; index++) {
        input[index] = '\0';
    }
    static const char greeting[] =
        "GUI runs in ring 3. Type help for commands.\n"
        "Press Tab or click Apps to find an app.\n";
    append_text(log, &line_count, &log_column, greeting,
                sizeof(greeting) - 1);

    u32 window_open = 1;
    u32 window_visible = 1;
    u32 drawer_open = 0;
    u32 theme_picker_open = 0;
    struct app_window app_windows[APP_WINDOW_MAX];
    u32 app_window_count = 0;
    i32 focused_window = -1;
    i32 drag_target = -2;
    u32 theme_mode = saved_theme_mode;
    u32 theme_seed = saved_theme_seed;
    struct theme_palette theme;
    select_theme(&theme, theme_mode, theme_seed);
    char query[APP_SEARCH_MAX];
    u32 query_length = 0;
    u32 selected_app = 0;
    for (u32 index = 0; index < APP_SEARCH_MAX; index++) {
        query[index] = '\0';
    }
    i32 mouse_x = (i32)(screen_width / 2);
    i32 mouse_y = (i32)(screen_height / 2);
    u32 left_button_down = 0;
    u32 dragging = 0;
    i32 drag_offset_x = 0;
    i32 drag_offset_y = 0;
    draw_desktop(screen_width, screen_height, dock_height, title_height,
                 window_x, window_y, &theme, window_width, window_height,
                 window_open, window_visible, app_windows, app_window_count,
                 focused_window, drawer_open, theme_picker_open, query,
                 query_length, selected_app, log, line_count, input,
                 input_length);
    show_cursor(mouse_x, mouse_y);
    present_frame();

    for (;;) {
        u32 redraw = 0;
        u32 cursor_moved = 0;
        u32 window_moved = 0;
        u32 drag_finished = 0;
        u32 previous_window_x = window_x;
        u32 previous_window_y = window_y;
        u64 mouse = syscall6(USER_SYSCALL_MOUSE_EVENT, 0, 0, 0, 0, 0, 0);
        if (mouse & USER_EVENT_AVAILABLE) {
            i8 dx = (i8)(mouse & 0xFF);
            i8 dy = (i8)((mouse >> 8) & 0xFF);
            cursor_moved = dx != 0 || dy != 0;
            mouse_x += dx;
            mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if ((u32)mouse_x >= screen_width) {
                mouse_x = (i32)screen_width - 1;
            }
            if ((u32)mouse_y >= screen_height) {
                mouse_y = (i32)screen_height - 1;
            }

            u32 button_down = (mouse >> 16) & 1;
            u32 clicked = button_down && !left_button_down;
            u32 dock_y = screen_height - dock_height;
            if (clicked && theme_picker_open) {
                u32 panel_x = (screen_width - 360) / 2;
                u32 panel_y = (screen_height - 220) / 2;
                if (panel_x < 4) panel_x = 4;
                if (panel_y < 16) panel_y = 16;
                if (mouse_x >= (i32)(panel_x + 16) &&
                    mouse_x < (i32)(panel_x + 344)) {
                    if (mouse_y >= (i32)(panel_y + 56) &&
                        mouse_y < (i32)(panel_y + 88)) {
                        theme_mode = 0;
                        select_theme(&theme, theme_mode, theme_seed);
                    } else if (mouse_y >= (i32)(panel_y + 100) &&
                               mouse_y < (i32)(panel_y + 132)) {
                        theme_mode = 1;
                        select_theme(&theme, theme_mode, theme_seed);
                    } else if (mouse_y >= (i32)(panel_y + 144) &&
                               mouse_y < (i32)(panel_y + 176)) {
                        theme_mode = 2;
                        theme_seed = theme_seed * 1664525 + 1013904223 +
                                     (u32)uptime_milliseconds();
                        select_theme(&theme, theme_mode, theme_seed);
                    }
                }
                theme_picker_open = 0;
                redraw = 1;
                dragging = 0;
            } else if (clicked && drawer_open) {
                u32 result_count = filtered_app_count(query, query_length);
                struct drawer_geometry geometry = get_drawer_geometry(
                    screen_width, screen_height, dock_height, selected_app,
                    result_count);
                if (mouse_x >= (i32)geometry.x &&
                    mouse_x < (i32)(geometry.x + geometry.width) &&
                    mouse_y >= (i32)geometry.results_y) {
                    u32 offset_x = (u32)mouse_x - (geometry.x + 8);
                    u32 offset_y = (u32)mouse_y - geometry.results_y;
                    u32 column = offset_x / geometry.card_width;
                    u32 row = offset_y / APP_CARD_HEIGHT;
                    u32 position =
                        (geometry.first_row + row) * geometry.columns + column;
                    if ((u32)mouse_x >= geometry.x + 8 &&
                        column < geometry.columns &&
                        row < geometry.visible_rows &&
                        position < result_count) {
                        selected_app = position;
                        u32 app_id =
                            select_app(selected_app, query, query_length);
                        if (app_id == USER_APP_TERMINAL) {
                            window_open = 1;
                            window_visible = 1;
                            focused_window = -1;
                            drawer_open = 0;
                        } else if (app_id == USER_APP_THEMES) {
                            theme_picker_open = 1;
                            drawer_open = 0;
                        } else if (app_is_windowed(app_id)) {
                            i32 opened = open_app_window(
                                app_windows, &app_window_count, app_id,
                                screen_width, screen_height, dock_height);
                            if (opened >= 0) {
                                focused_window = opened;
                                drawer_open = 0;
                            } else {
                                static const char message[] =
                                    "Could not open another app window.\n";
                                append_text(log, &line_count, &log_column,
                                            message, sizeof(message) - 1);
                            }
                        } else if (app_id < APP_COUNT) {
                            static const char message[] =
                                "That app is not windowed in this prototype.\n";
                            append_text(log, &line_count, &log_column, message,
                                        sizeof(message) - 1);
                            drawer_open = 0;
                        }
                    }
                }
                if (mouse_x < (i32)geometry.x ||
                    mouse_x >= (i32)(geometry.x + geometry.width) ||
                    mouse_y < (i32)geometry.y ||
                    mouse_y >= (i32)(geometry.y + geometry.height)) {
                    drawer_open = 0;
                }
                dragging = 0;
                redraw = 1;
            } else if (clicked && mouse_y >= (i32)dock_y) {
                u32 dock_x;
                u32 dock_width;
                dock_metrics(screen_width, app_window_count, &dock_x,
                             &dock_width);
                (void)dock_width;
                u32 terminal_x = dock_x + 8;
                u32 drawer_x =
                    dock_x + 8 + (app_window_count + 1) * 48;
                if (mouse_x >= (i32)terminal_x &&
                    mouse_x < (i32)(terminal_x + 36)) {
                    window_open = 1;
                    window_visible = 1;
                    focused_window = -1;
                } else if (mouse_x >= (i32)drawer_x &&
                           mouse_x < (i32)(drawer_x + 36)) {
                    drawer_open = 1;
                    query_length = 0;
                    query[0] = '\0';
                    selected_app = 0;
                } else {
                    for (u32 index = 0; index < app_window_count; index++) {
                        u32 icon_x = dock_x + 8 + (index + 1) * 48;
                        if (mouse_x >= (i32)icon_x &&
                            mouse_x < (i32)(icon_x + 36)) {
                            focused_window = focus_app_window(
                                app_windows, app_window_count, index);
                            break;
                        }
                    }
                }
                dragging = 0;
                drag_target = -2;
                redraw = 1;
            } else if (clicked) {
                i32 hit_window = -1;
                for (i32 index = (i32)app_window_count - 1; index >= 0;
                     index--) {
                    struct app_window *window = &app_windows[index];
                    if (window->visible &&
                        !(focused_window < 0 && window_open &&
                          window_visible && mouse_x >= (i32)window_x &&
                          mouse_x < (i32)(window_x + window_width) &&
                          mouse_y >= (i32)window_y &&
                          mouse_y < (i32)(window_y + window_height)) &&
                        mouse_x >= (i32)window->x &&
                        mouse_x < (i32)(window->x + window->width) &&
                        mouse_y >= (i32)window->y &&
                        mouse_y < (i32)(window->y + window->height)) {
                        hit_window = index;
                        break;
                    }
                }
                if (hit_window >= 0) {
                    focused_window = focus_app_window(
                        app_windows, app_window_count, (u32)hit_window);
                    struct app_window *window =
                        &app_windows[focused_window];
                    u32 minimize_x = window->x + window->width - 56;
                    u32 close_x = window->x + window->width - 30;
                    u32 button_y = window->y + 6;
                    if ((u32)mouse_y >= button_y &&
                        (u32)mouse_y < button_y + 20 &&
                        (u32)mouse_x >= close_x &&
                        (u32)mouse_x < close_x + 22) {
                        close_app_window(app_windows, &app_window_count,
                                         (u32)focused_window);
                        focused_window = top_visible_window(
                            app_windows, app_window_count,
                            window_open && window_visible);
                    } else if ((u32)mouse_y >= button_y &&
                               (u32)mouse_y < button_y + 20 &&
                               (u32)mouse_x >= minimize_x &&
                               (u32)mouse_x < minimize_x + 22) {
                        window->visible = 0;
                        focused_window = top_visible_window(
                            app_windows, app_window_count,
                            window_open && window_visible);
                    } else if (mouse_y <
                               (i32)(window->y + APP_WINDOW_TITLE_HEIGHT)) {
                        dragging = 1;
                        drag_target = focused_window;
                        drag_offset_x = mouse_x - (i32)window->x;
                        drag_offset_y = mouse_y - (i32)window->y;
                    }
                    redraw = 1;
                } else if (window_open && window_visible &&
                           mouse_x >= (i32)window_x &&
                           mouse_x < (i32)(window_x + window_width) &&
                           mouse_y >= (i32)window_y &&
                           mouse_y < (i32)(window_y + window_height)) {
                    focused_window = -1;
                    if (mouse_y < (i32)(window_y + title_height)) {
                        u32 button_y = window_y + 6;
                        u32 minimize_x = window_x + window_width - 56;
                        u32 close_x = window_x + window_width - 30;
                        if ((u32)mouse_y >= button_y &&
                            (u32)mouse_y < button_y + 20 &&
                            (u32)mouse_x >= close_x &&
                            (u32)mouse_x < close_x + 22) {
                            window_open = 0;
                            window_visible = 0;
                            focused_window = top_visible_window(
                                app_windows, app_window_count, 0);
                        } else if ((u32)mouse_y >= button_y &&
                                   (u32)mouse_y < button_y + 20 &&
                                   (u32)mouse_x >= minimize_x &&
                                   (u32)mouse_x < minimize_x + 22) {
                            window_visible = 0;
                            focused_window = top_visible_window(
                                app_windows, app_window_count, 0);
                        } else {
                            dragging = 1;
                            drag_target = -1;
                            drag_offset_x = mouse_x - (i32)window_x;
                            drag_offset_y = mouse_y - (i32)window_y;
                        }
                    }
                    redraw = 1;
                } else {
                    dragging = 0;
                    drag_target = -2;
                }
            }

            if (dragging && button_down) {
                i32 next_x = mouse_x - drag_offset_x;
                i32 next_y = mouse_y - drag_offset_y;
                u32 target_width = window_width;
                u32 target_height = window_height;
                u32 *target_x = &window_x;
                u32 *target_y = &window_y;
                if (drag_target >= 0 &&
                    (u32)drag_target < app_window_count) {
                    target_width = app_windows[drag_target].width;
                    target_height = app_windows[drag_target].height;
                    target_x = &app_windows[drag_target].x;
                    target_y = &app_windows[drag_target].y;
                }
                i32 max_x = (i32)(screen_width - target_width);
                i32 max_y = (i32)(screen_height - dock_height -
                                  target_height - 8);
                if (next_x < 0) next_x = 0;
                if (next_x > max_x) next_x = max_x;
                if (next_y < 0) next_y = 0;
                if (next_y > max_y) next_y = max_y;
                if ((u32)next_x != *target_x || (u32)next_y != *target_y) {
                    *target_x = (u32)next_x;
                    *target_y = (u32)next_y;
                    window_moved = 1;
                    redraw = 1;
                }
            }
            if (!button_down) {
                drag_finished = dragging;
                if (dragging && drag_target >= 0) {
                    redraw = 1;
                }
                dragging = 0;
                drag_target = -2;
            }
            left_button_down = button_down;
        }

        u64 key = syscall6(USER_SYSCALL_KEY_EVENT, 0, 0, 0, 0, 0, 0);
        u32 key_pressed = (key & USER_EVENT_AVAILABLE) &&
                          (key & USER_KEY_PRESSED);
        char character = (char)((key >> 16) & 0xFF);
        u32 scancode = (u32)(key >> USER_KEY_SCANCODE_SHIFT) & 0xFF;
        u32 key_extended = (key & USER_KEY_EXTENDED) != 0;
        if (update_app_windows(
                app_windows, app_window_count, focused_window, scancode,
                character, key_pressed && !drawer_open && !theme_picker_open,
                key_extended)) {
            redraw = 1;
        }
        if (key_pressed) {
            if (theme_picker_open) {
                if (character == '1') {
                    theme_mode = 0;
                    select_theme(&theme, theme_mode, theme_seed);
                    theme_picker_open = 0;
                    redraw = 1;
                } else if (character == '2') {
                    theme_mode = 1;
                    select_theme(&theme, theme_mode, theme_seed);
                    theme_picker_open = 0;
                    redraw = 1;
                } else if (character == '3') {
                    theme_mode = 2;
                    theme_seed = theme_seed * 1664525 + 1013904223 +
                                 (u32)uptime_milliseconds();
                    select_theme(&theme, theme_mode, theme_seed);
                    theme_picker_open = 0;
                    redraw = 1;
                } else if (scancode == 0x01 || character == 27) {
                    theme_picker_open = 0;
                    redraw = 1;
                }
            } else if (drawer_open) {
                if (character == 27) {
                    drawer_open = 0;
                    redraw = 1;
                } else if (character == '\n') {
                    u32 app_id =
                        select_app(selected_app, query, query_length);
                    if (app_id == USER_APP_TERMINAL) {
                        window_open = 1;
                        window_visible = 1;
                        focused_window = -1;
                        drawer_open = 0;
                    } else if (app_id == USER_APP_THEMES) {
                        theme_picker_open = 1;
                        drawer_open = 0;
                    } else if (app_is_windowed(app_id)) {
                        i32 opened = open_app_window(
                            app_windows, &app_window_count, app_id,
                            screen_width, screen_height, dock_height);
                        if (opened >= 0) {
                            focused_window = opened;
                            drawer_open = 0;
                        } else {
                            static const char message[] =
                                "Could not open another app window.\n";
                            append_text(log, &line_count, &log_column,
                                        message, sizeof(message) - 1);
                        }
                    } else if (app_id < APP_COUNT) {
                        static const char message[] =
                            "That app is not windowed in this prototype.\n";
                        append_text(log, &line_count, &log_column, message,
                                    sizeof(message) - 1);
                        drawer_open = 0;
                    }
                    redraw = 1;
                } else if (character == '\b' && query_length != 0) {
                    query[--query_length] = '\0';
                    selected_app = 0;
                    redraw = 1;
                } else if (character >= 32 && character <= 126 &&
                           query_length + 1 < APP_SEARCH_MAX) {
                    query[query_length++] = character;
                    query[query_length] = '\0';
                    selected_app = 0;
                    redraw = 1;
                } else if (key & USER_KEY_EXTENDED) {
                    u32 result_count = filtered_app_count(query, query_length);
                    u32 columns =
                        (min_u32(screen_width - 32, 560) - 24) / 146;
                    if (columns == 0) {
                        columns = 1;
                    }
                    if (columns > 3) {
                        columns = 3;
                    }
                    if (result_count != 0 && scancode == 0x48) {
                        if (selected_app >= columns) {
                            selected_app -= columns;
                        } else {
                            while (selected_app + columns < result_count) {
                                selected_app += columns;
                            }
                        }
                        redraw = 1;
                    } else if (result_count != 0 && scancode == 0x50) {
                        selected_app = (selected_app + columns) % result_count;
                        redraw = 1;
                    } else if (result_count != 0 && scancode == 0x4B) {
                        selected_app = selected_app == 0
                                           ? result_count - 1
                                           : selected_app - 1;
                        redraw = 1;
                    } else if (result_count != 0 && scancode == 0x4D) {
                        selected_app = (selected_app + 1) % result_count;
                        redraw = 1;
                    }
                }
            } else if (character == '\t') {
                drawer_open = 1;
                query_length = 0;
                query[0] = '\0';
                selected_app = 0;
                redraw = 1;
            } else if (focused_window >= 0 && character == 27) {
                close_app_window(app_windows, &app_window_count,
                                 (u32)focused_window);
                focused_window = top_visible_window(
                    app_windows, app_window_count,
                    window_open && window_visible);
                redraw = 1;
            } else if (focused_window == -1 &&
                       !(key & USER_KEY_EXTENDED) && window_open &&
                       window_visible && character == '\n') {
                append_text(log, &line_count, &log_column, "> ", 2);
                append_text(log, &line_count, &log_column, input,
                            input_length);
                append_char(log, &line_count, &log_column, '\n');
                input[input_length] = '\0';
                if (input_length == 5 && input[0] == 'c' &&
                    input[1] == 'l' && input[2] == 'e' &&
                    input[3] == 'a' && input[4] == 'r') {
                    clear_log(log, &line_count, &log_column);
                } else if (input_length == 3 && input[0] == 'g' &&
                           input[1] == 'u' && input[2] == 'i') {
                    static const char message[] =
                        "The GUI is already running.\n";
                    append_text(log, &line_count, &log_column, message,
                                sizeof(message) - 1);
                } else if (input_equals(input, "theme dark")) {
                    theme_mode = 0;
                    select_theme(&theme, theme_mode, theme_seed);
                    static const char message[] = "Theme: dark.\n";
                    append_text(log, &line_count, &log_column, message,
                                sizeof(message) - 1);
                } else if (input_equals(input, "theme light")) {
                    theme_mode = 1;
                    select_theme(&theme, theme_mode, theme_seed);
                    static const char message[] = "Theme: light.\n";
                    append_text(log, &line_count, &log_column, message,
                                sizeof(message) - 1);
                } else if (input_equals(input, "theme stupid")) {
                    theme_mode = 2;
                    theme_seed = theme_seed * 1664525 + 1013904223 +
                                 (u32)uptime_milliseconds();
                    select_theme(&theme, theme_mode, theme_seed);
                    static const char message[] =
                        "Theme: stupid (random colors).\n";
                    append_text(log, &line_count, &log_column, message,
                                sizeof(message) - 1);
                } else if (input_equals(input, "theme")) {
                    static const char message[] =
                        "Usage: theme dark|light|stupid\n";
                    append_text(log, &line_count, &log_column, message,
                                sizeof(message) - 1);
                } else if (input_length != 0) {
                    for (u32 index = 0; index < sizeof(response); index++) {
                        response[index] = '\0';
                    }
                    u64 output_length = syscall6(
                        USER_SYSCALL_SHELL_COMMAND, (u64)input,
                        (u64)response, sizeof(response), 0, 0, 0);
                    if (output_length == (u64)-1) {
                        static const char message[] =
                            "Command failed.\n";
                        append_text(log, &line_count, &log_column, message,
                                    sizeof(message) - 1);
                        output_length = 0;
                    } else if (output_length & USER_GUI_APP_LAUNCH_MARKER) {
                        u32 app_id =
                            (u32)(output_length & ~USER_GUI_APP_LAUNCH_MARKER);
                        if (app_is_windowed(app_id)) {
                            i32 opened = open_app_window(
                                app_windows, &app_window_count, app_id,
                                screen_width, screen_height, dock_height);
                            if (opened >= 0) {
                                focused_window = opened;
                                static const char message[] =
                                    "Launching app in the desktop.\n";
                                append_text(log, &line_count, &log_column,
                                            message, sizeof(message) - 1);
                            } else {
                                static const char message[] =
                                    "Could not open another app window.\n";
                                append_text(log, &line_count, &log_column,
                                            message, sizeof(message) - 1);
                            }
                        } else {
                            static const char message[] =
                                "That app is not windowed in this prototype.\n";
                            append_text(log, &line_count, &log_column, message,
                                        sizeof(message) - 1);
                        }
                        output_length = 0;
                    } else if (output_length > sizeof(response)) {
                        output_length = sizeof(response);
                    }
                    append_text(log, &line_count, &log_column, response,
                                (u32)output_length);
                }
                input_length = 0;
                input[0] = '\0';
                redraw = 1;
            } else if (focused_window == -1 &&
                       !(key & USER_KEY_EXTENDED) && window_open &&
                       window_visible && character == '\b' &&
                       input_length != 0) {
                input[--input_length] = '\0';
                redraw = 1;
            } else if (focused_window == -1 &&
                       !(key & USER_KEY_EXTENDED) && window_open &&
                       window_visible && character >= 32 && character <= 126 &&
                       input_length + 1 < MAX_INPUT) {
                input[input_length++] = character;
                input[input_length] = '\0';
                redraw = 1;
            }
        }

        if (redraw) {
            hide_cursor();
            draw_desktop(screen_width, screen_height, dock_height, title_height,
                         window_x, window_y, &theme, window_width,
                         window_height, window_open, window_visible,
                         app_windows, app_window_count, focused_window,
                         drawer_open, theme_picker_open, query, query_length,
                         selected_app, log, line_count, input, input_length);
        } else if (window_moved || drag_finished) {
            hide_cursor();
            if (window_moved) {
                u32 restore_x =
                    previous_window_x > 2 ? previous_window_x - 2 : 0;
                u32 restore_y =
                    previous_window_y > 2 ? previous_window_y - 2 : 0;
                u32 restore_right = previous_window_x + window_width + 2;
                u32 restore_bottom = previous_window_y + window_height + 2;
                if (restore_right > screen_width) {
                    restore_right = screen_width;
                }
                if (restore_bottom > screen_height) {
                    restore_bottom = screen_height;
                }
                fill_rect(restore_x, restore_y, restore_right - restore_x,
                          restore_bottom - restore_y, theme.desktop);
            }
            if (dragging) {
                draw_drag_outline(&theme, title_height, window_x, window_y,
                                 window_width, window_height);
            } else {
                draw_terminal_window(&theme, title_height, window_x, window_y,
                                    window_width, window_height, log,
                                    line_count, input, input_length);
            }
        }
        if (redraw || window_moved || drag_finished || cursor_moved) {
            show_cursor(mouse_x, mouse_y);
            present_frame();
        }
        __asm__ volatile("pause");
    }
}
