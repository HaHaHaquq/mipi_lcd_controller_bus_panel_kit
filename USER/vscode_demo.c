#include "vscode_demo.h"
#include <stdio.h>
#include <string.h>

#include "vscode_font.inc"

#define SCREEN_W 466
#define SCREEN_H 466
#define TILE_H   16
#define APP_X   54
#define APP_Y   86
#define APP_W   358
#define APP_H   294
#define EDIT_X  158
#define EDIT_W  254
#define CODE_X  190
#define CODE_Y  144
#define CELL_W  7
#define CELL_H  14
#define TERM_Y  306
#define STATUS_Y 362

#define RGB565(r,g,b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define C_EDITOR RGB565(30,30,30)
#define C_SIDE   RGB565(37,37,38)
#define C_BAR    RGB565(51,51,51)
#define C_TITLE  RGB565(60,60,60)
#define C_TEXT   RGB565(212,212,212)
#define C_MUTED  RGB565(143,143,143)
#define C_BLUE   RGB565(86,156,214)
#define C_CYAN   RGB565(156,220,254)
#define C_PURPLE RGB565(197,134,192)
#define C_ORANGE RGB565(206,145,120)
#define C_GREEN  RGB565(106,153,85)
#define C_NUMBER RGB565(181,206,168)
#define C_YELLOW RGB565(220,220,170)
#define C_ACCENT RGB565(0,122,204)
#define C_OK     RGB565(137,209,133)

static const char *const s_code[] = {
    "#include \"lcd_if.h\"",
    "",
    "void draw_frame(void)",
    "{",
    "    lcd_fill_rect(lcd,",
    "        0, 0, 466, 466,",
    "        0x001F);",
    "    frame++;",
    "}",
    "",
    "// CO5300 | QSPI x4"
};
#define CODE_ROWS (sizeof(s_code) / sizeof(s_code[0]))

typedef enum { DEMO_READY, DEMO_TYPING, DEMO_BUILDING, DEMO_DONE } demo_phase_t;

typedef struct {
    lcd_panel_t *lcd;
    demo_phase_t phase;
    uint16_t visible[CODE_ROWS];
    uint16_t row;
    uint16_t phase_ms;
    uint16_t type_ms;
    uint16_t blink_ms;
    uint8_t cursor;
    uint8_t dots;
} demo_state_t;

static demo_state_t s_demo;
static uint8_t s_pixels[SCREEN_W * TILE_H * 2];
static int s_tile_x, s_tile_y, s_tile_w, s_tile_h;

/* The buffer is already in the big-endian byte order expected by the panel. */
static void put_pixel(int x, int y, uint16_t color)
{
    unsigned p;
    if (x < s_tile_x || y < s_tile_y ||
        x >= s_tile_x + s_tile_w || y >= s_tile_y + s_tile_h) return;
    p = ((unsigned)(y - s_tile_y) * s_tile_w + (unsigned)(x - s_tile_x)) * 2;
    s_pixels[p] = (uint8_t)(color >> 8);
    s_pixels[p + 1] = (uint8_t)color;
}

static void fill_rect(int x, int y, int w, int h, uint16_t color)
{
    int x1 = x + w, y1 = y + h;
    if (x < s_tile_x) x = s_tile_x;
    if (y < s_tile_y) y = s_tile_y;
    if (x1 > s_tile_x + s_tile_w) x1 = s_tile_x + s_tile_w;
    if (y1 > s_tile_y + s_tile_h) y1 = s_tile_y + s_tile_h;
    for (int yy = y; yy < y1; ++yy)
        for (int xx = x; xx < x1; ++xx) put_pixel(xx, yy, color);
}

static void line(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, error = dx + dy;
    for (;;) {
        int twice;
        put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        twice = 2 * error;
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}

static void ring(int cx, int cy, int radius, uint16_t color)
{
    int x = radius, y = 0, error = 1 - radius;
    while (x >= y) {
        put_pixel(cx+x,cy+y,color); put_pixel(cx+y,cy+x,color);
        put_pixel(cx-y,cy+x,color); put_pixel(cx-x,cy+y,color);
        put_pixel(cx-x,cy-y,color); put_pixel(cx-y,cy-x,color);
        put_pixel(cx+y,cy-x,color); put_pixel(cx+x,cy-y,color);
        ++y;
        if (error < 0) error += 2 * y + 1;
        else { --x; error += 2 * (y - x) + 1; }
    }
}

static void blend_pixel(int x, int y, uint16_t color, unsigned alpha)
{
    unsigned p, old, r, g, b;
    if (!alpha || x < s_tile_x || y < s_tile_y ||
        x >= s_tile_x + s_tile_w || y >= s_tile_y + s_tile_h) return;
    p = ((unsigned)(y - s_tile_y) * s_tile_w + (unsigned)(x - s_tile_x)) * 2;
    old = ((unsigned)s_pixels[p] << 8) | s_pixels[p + 1];
    r = (((color >> 11) * alpha) + ((old >> 11) * (15 - alpha)) + 7) / 15;
    g = ((((color >> 5) & 63) * alpha) + (((old >> 5) & 63) * (15 - alpha)) + 7) / 15;
    b = (((color & 31) * alpha) + ((old & 31) * (15 - alpha)) + 7) / 15;
    put_pixel(x, y, (uint16_t)((r << 11) | (g << 5) | b));
}

static void glyph(int x, int y, char ch, uint16_t color)
{
    unsigned glyph_index;
    if (ch < 32 || ch > 126) ch = '?';
    if (x + CELL_W <= s_tile_x || x >= s_tile_x + s_tile_w ||
        y + CELL_H <= s_tile_y || y >= s_tile_y + s_tile_h) return;
    glyph_index = (unsigned)(ch - 32) * VSCODE_FONT_BYTES;
    for (unsigned p = 0; p < CELL_W * CELL_H; ++p) {
        unsigned packed = s_vscode_font[glyph_index + (p >> 1)];
        unsigned alpha = (p & 1) ? (packed & 15) : (packed >> 4);
        blend_pixel(x + p % CELL_W, y + p / CELL_W, color, alpha);
    }
}

static void text(int x, int y, const char *value, uint16_t color)
{
    for (; *value; ++value, x += CELL_W) glyph(x, y, *value, color);
}

static int identifier(char ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' ||
           (ch >= '0' && ch <= '9');
}

static uint16_t code_color(const char *value, unsigned col)
{
    unsigned first = col, last = col, quoted = 0;
    if (value[0] == '/' && value[1] == '/') return C_GREEN;
    for (unsigned i = 0; i <= col; ++i) {
        if (value[i] == '"') {
            if (i == col) return C_ORANGE;
            quoted ^= 1;
        }
    }
    if (quoted) return C_ORANGE;
    if (value[0] == '#') return C_PURPLE;
    if (!identifier(value[col])) return C_TEXT;
    while (first && identifier(value[first - 1])) --first;
    while (identifier(value[last])) ++last;
    if (value[first] >= '0' && value[first] <= '9') return C_NUMBER;
    if (last - first == 4 && !strncmp(value + first, "void", 4)) return C_BLUE;
    if (value[last] == '(') return C_YELLOW;
    return C_CYAN;
}

static void file_icon(int x, int y, uint16_t color)
{
    line(x,y,x+8,y,color); line(x,y,x,y+10,color);
    line(x,y+10,x+8,y+10,color); line(x+8,y,x+8,y+10,color);
    line(x+2,y+3,x+6,y+3,color); line(x+2,y+6,x+6,y+6,color);
}

static void background(void)
{
    for (int y = s_tile_y; y < s_tile_y + s_tile_h; ++y) {
        for (int x = s_tile_x; x < s_tile_x + s_tile_w; ++x) {
            int dx = x - 233, dy = y - 233, distance = dx * dx + dy * dy;
            int glow = 15 - distance / 3500;
            if (glow < 0) glow = 0;
            put_pixel(x, y, distance > 233 * 233 ? 0 : RGB565(6+glow/2,10+glow,18+glow));
        }
    }
    ring(233,233,224,RGB565(25,44,61));
    ring(233,233,222,RGB565(13,26,39));
    fill_rect(174,53,4,4,C_OK);
    text(186,48,"LIVE CODING",RGB565(140,171,193));
    text(156,402,"C / RGB565 / QSPI x4",RGB565(119,151,175));
    text(177,420,"MH2427 + CO5300",RGB565(73,104,128));
}

static void chrome(void)
{
    fill_rect(APP_X-1,APP_Y-1,APP_W+2,APP_H+2,RGB565(66,75,87));
    fill_rect(APP_X,APP_Y,APP_W,APP_H,C_EDITOR);
    fill_rect(APP_X,APP_Y,APP_W,22,C_TITLE);
    /* Small blue editor mark. */
    line(64,92,73,99,C_ACCENT); line(64,100,73,93,C_ACCENT);
    line(73,93,76,91,C_ACCENT); line(76,91,76,102,C_ACCENT);
    text(84,90,"lcd_demo - Visual Studio Code",C_TEXT);
    line(374,98,380,98,C_TEXT); line(394,94,400,100,C_TEXT);
    line(394,100,400,94,C_TEXT);

    fill_rect(APP_X,108,26,254,C_BAR);
    fill_rect(80,108,78,254,C_SIDE);
    fill_rect(54,110,2,30,C_ACCENT);
    file_icon(62,122,C_TEXT); file_icon(65,119,C_TEXT);
    ring(67,164,5,C_MUTED); line(71,168,76,173,C_MUTED);
    ring(64,202,2,C_MUTED); ring(72,210,2,C_MUTED);
    line(64,204,64,213,C_MUTED); line(64,213,72,213,C_MUTED);
    line(72,213,72,212,C_MUTED);
    line(63,241,73,246,C_MUTED); line(73,246,63,251,C_MUTED);
    line(63,251,63,241,C_MUTED);
    ring(67,344,6,C_MUTED); ring(67,344,2,C_MUTED);
    text(84,114,"EXPLORER",C_TEXT);
    text(84,138,"> USER",C_TEXT);
    fill_rect(80,156,78,18,RGB565(55,55,61));
    text(88,158,"C",C_BLUE); text(102,158,"main.c",C_TEXT);
    text(88,178,"C",C_BLUE); text(102,178,"board.c",C_MUTED);
    text(88,198,"H",C_PURPLE); text(102,198,"lcd_if.h",C_MUTED);
    text(84,226,"> SYSTEM",C_TEXT);
    text(98,246,"lcd",C_MUTED);
    text(84,310,"> OUTLINE",C_MUTED);
    text(84,332,"> HISTORY",C_MUTED);

    fill_rect(EDIT_X,108,EDIT_W,24,RGB565(45,45,45));
    fill_rect(EDIT_X,108,100,24,C_EDITOR);
    fill_rect(EDIT_X,108,100,2,C_ACCENT);
    text(166,114,"C",C_BLUE); text(180,114,"main.c",C_TEXT);
    if (s_demo.phase != DEMO_DONE && s_demo.visible[0]) fill_rect(242,120,4,4,C_TEXT);
    else { line(242,118,247,123,C_MUTED); line(242,123,247,118,C_MUTED); }
    text(166,132,"USER > main.c",C_MUTED);
    fill_rect(404,146,7,152,RGB565(35,35,35));
    fill_rect(405,149,5,68,RGB565(66,66,66));
}

static void editor(void)
{
    char number[4];
    for (unsigned row = 0; row < CODE_ROWS; ++row) {
        int y = CODE_Y + row * CELL_H;
        if (row == s_demo.row) fill_rect(EDIT_X,y,245,CELL_H,RGB565(40,43,46));
        snprintf(number,sizeof(number),"%2u",row+1);
        text(166,y,number,row == s_demo.row ? C_TEXT : RGB565(104,104,104));
        for (unsigned col = 0; col < s_demo.visible[row]; ++col)
            glyph(CODE_X+col*CELL_W,y,s_code[row][col],code_color(s_code[row],col));
    }
    if (s_demo.cursor) {
        int x = CODE_X + s_demo.visible[s_demo.row] * CELL_W;
        fill_rect(x,CODE_Y+s_demo.row*CELL_H+1,2,CELL_H-2,C_TEXT);
    }
}

static void terminal(void)
{
    char output[32];
    fill_rect(EDIT_X,TERM_Y,EDIT_W,STATUS_Y-TERM_Y,C_EDITOR);
    fill_rect(EDIT_X,TERM_Y,EDIT_W,1,RGB565(64,64,64));
    text(166,310,"TERMINAL",C_TEXT);
    fill_rect(166,324,56,1,C_ACCENT);
    text(166,328,"$ build lcd_demo",C_MUTED);
    if (s_demo.phase == DEMO_BUILDING) {
        snprintf(output,sizeof(output),"Compiling%.*s",s_demo.dots+1,"...");
        text(166,344,output,C_YELLOW);
    } else if (s_demo.phase == DEMO_DONE) {
        text(166,344,"Build succeeded  0.18s",C_OK);
    } else {
        text(166,344,"Ready",RGB565(93,120,139));
    }
}

static void status(void)
{
    char position[28];
    fill_rect(APP_X,STATUS_Y,APP_W,18,C_ACCENT);
    text(64,364,"main",RGB565(255,255,255));
    text(106,364,s_demo.phase == DEMO_DONE ? "OK" : "0 !",C_TEXT);
    snprintf(position,sizeof(position),"Ln %u, Col %u",s_demo.row+1,s_demo.visible[s_demo.row]+1);
    text(238,364,position,RGB565(255,255,255));
    text(394,364,"C",RGB565(255,255,255));
}

static void render(void)
{
    background();
    chrome();
    editor();
    terminal();
    status();
}

/* CO5300 windows use even starts and extents. The last tile is two rows. */
static lcd_err_t redraw(int x, int y, int w, int h)
{
    int x1 = (x + w + 1) & ~1, y1 = (y + h + 1) & ~1;
    x &= ~1; y &= ~1;
    if (x < 0 || y < 0 || x1 > SCREEN_W || y1 > SCREEN_H || x1 <= x || y1 <= y)
        return LCD_ERR_INVALID_ARG;
    for (int top = y; top < y1; top += TILE_H) {
        lcd_err_t err;
        s_tile_x = x; s_tile_y = top; s_tile_w = x1 - x;
        s_tile_h = y1 - top < TILE_H ? y1 - top : TILE_H;
        render();
        err = lcd_draw_bitmap(s_demo.lcd,x,top,s_tile_w,s_tile_h,s_pixels);
        if (err != LCD_OK) return err;
    }
    return LCD_OK;
}

lcd_err_t vscode_demo_start(lcd_panel_t *lcd)
{
    if (!lcd || !lcd->info || lcd->info->width != SCREEN_W ||
        lcd->info->height != SCREEN_H || lcd->info->bpp != 16) return LCD_ERR_INVALID_ARG;
    memset(&s_demo,0,sizeof(s_demo));
    s_demo.lcd = lcd;
    s_demo.cursor = 1;
    return redraw(0,0,SCREEN_W,SCREEN_H);
}

lcd_err_t vscode_demo_tick(uint16_t elapsed_ms)
{
    unsigned old_row, old_cursor;
    bool editor_dirty = false, terminal_dirty = false, status_dirty = false, tab_dirty = false;
    lcd_err_t err;
    if (!s_demo.lcd) return LCD_ERR_INVALID_ARG;
    /* Bound accumulated time so a delayed caller does not overflow timers. */
    if (elapsed_ms > 1000) elapsed_ms = 1000;
    old_row = s_demo.row; old_cursor = s_demo.cursor;
    s_demo.phase_ms += elapsed_ms;
    s_demo.blink_ms += elapsed_ms;
    if (s_demo.blink_ms >= 400) {
        s_demo.blink_ms -= 400;
        s_demo.cursor ^= 1;
    }
    if (s_demo.phase == DEMO_READY) {
        if (s_demo.phase_ms >= 600) {
            s_demo.phase = DEMO_TYPING;
            s_demo.phase_ms = 0;
        }
    } else if (s_demo.phase == DEMO_TYPING) {
        s_demo.type_ms += elapsed_ms;
        if (s_demo.type_ms >= 55) {
            unsigned length = strlen(s_code[s_demo.row]);
            s_demo.type_ms -= 55;
            if (s_demo.visible[s_demo.row] < length) {
                unsigned column = s_demo.visible[s_demo.row]++;
                /* Indentation appears as one editor tab. */
                if (s_code[s_demo.row][column] == ' ' &&
                    (column == 0 || s_code[s_demo.row][column-1] == ' ')) {
                    while (s_code[s_demo.row][s_demo.visible[s_demo.row]] == ' ')
                        s_demo.visible[s_demo.row]++;
                }
                tab_dirty = s_demo.row == 0 && column == 0;
            } else if (s_demo.row + 1U < CODE_ROWS) {
                s_demo.row++;
                s_demo.type_ms = 0;
            } else {
                s_demo.phase = DEMO_BUILDING;
                s_demo.phase_ms = 0;
                terminal_dirty = true;
            }
            s_demo.cursor = 1; s_demo.blink_ms = 0;
            editor_dirty = true; status_dirty = true;
        }
    } else if (s_demo.phase == DEMO_BUILDING) {
        unsigned dots = (s_demo.phase_ms / 200) % 3;
        if (dots != s_demo.dots) { s_demo.dots = dots; terminal_dirty = true; }
        if (s_demo.phase_ms >= 1000) {
            s_demo.phase = DEMO_DONE;
            s_demo.phase_ms = 0;
            terminal_dirty = status_dirty = tab_dirty = true;
        }
    } else if (s_demo.phase_ms >= 2600) {
        memset(s_demo.visible,0,sizeof(s_demo.visible));
        s_demo.row = 0; s_demo.phase = DEMO_READY;
        s_demo.phase_ms = s_demo.type_ms = s_demo.blink_ms = s_demo.dots = 0;
        s_demo.cursor = 1;
        /* Only the editor and its status change on the next loop. */
        err = redraw(EDIT_X,108,EDIT_W,STATUS_Y+18-108);
        if (err != LCD_OK) return err;
        return redraw(APP_X,STATUS_Y,APP_W,18);
    }
    if (editor_dirty || old_cursor != s_demo.cursor) {
        unsigned top = old_row < s_demo.row ? old_row : s_demo.row;
        unsigned bottom = old_row > s_demo.row ? old_row : s_demo.row;
        err = redraw(EDIT_X,CODE_Y+top*CELL_H,EDIT_W,(bottom-top+1)*CELL_H);
        if (err != LCD_OK) return err;
    }
    if (terminal_dirty) {
        err = redraw(EDIT_X,TERM_Y,EDIT_W,STATUS_Y-TERM_Y);
        if (err != LCD_OK) return err;
    }
    if (status_dirty) {
        err = redraw(APP_X,STATUS_Y,APP_W,18);
        if (err != LCD_OK) return err;
    }
    if (tab_dirty) {
        err = redraw(EDIT_X,108,100,24);
        if (err != LCD_OK) return err;
    }
    return LCD_OK;
}
