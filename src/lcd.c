#include "fs.h"
#include "profile.h"
#include "board.h"
#include "draw.h"

enum { WIDTH = 480, HEIGHT = 320 };
#ifdef DOUBLE_BUFFER
static uint32_t buffers[2][HEIGHT][WIDTH] __attribute__((aligned(64)));
static unsigned draw_index=1;
#define screen buffers[draw_index]
#else
static uint32_t screen[HEIGHT][WIDTH] __attribute__((aligned(64)));
#endif

void display_present(void) {
#ifdef DOUBLE_BUFFER
    // 游戏、统计层和通知全部绘制完毕才发布，下一帧写另一页。
    __asm__ volatile("dsb sy" ::: "memory");
    REG32(LCD+0x10)=(uintptr_t)screen;
    draw_index^=1;
#endif
}

void display_init(void) {
    REG32(LCD) = ((WIDTH / 16) - 1) << 2;
    REG32(LCD + 4) = HEIGHT - 1;
#ifdef DOUBLE_BUFFER
    REG32(LCD+0x10)=(uintptr_t)buffers[0];
#else
    REG32(LCD + 0x10) = (uintptr_t)screen;
#endif
    // 24-bit TFT in 32-bit words, red in the low byte.
    REG32(LCD + 0x18) = (1u << 11) | (1u << 5) | (5u << 1) | 1;
}

void display_gba(const uint32_t *pixels) {
    // 统计层独占矩形；逐行刷新游戏时不能先覆盖 HUD 再重画。
    bool hud=hud_visible();
    for (unsigned y=0;y<HEIGHT;y++) {
        unsigned edge=hud && y>=5 && y<60 ? 5 : WIDTH;
        const uint32_t *row=pixels+y/2*240;
        for(unsigned x=0;x<edge;x++) screen[y][x]=row[x/2];
        if(edge!=WIDTH)
            for(unsigned x=475;x<WIDTH;x++) screen[y][x]=row[x/2];
    }
}

// 暂停时从原始帧重画暗色背景，保留存档像素，避免反复变暗。
void dim_game(const uint32_t *pixels) {
    for (int y=0; y<HEIGHT; ++y)
        for (int x=0; x<WIDTH; ++x)
            screen[y][x]=(pixels[(y/2)*240+x/2] & 0xfcfcfc) >> 2;
}

void rect(int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0 || x >= WIDTH || y >= HEIGHT) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > WIDTH - x) w = WIDTH - x;
    if (h > HEIGHT - y) h = HEIGHT - y;
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            screen[j][i] = color;
}

// 每个字母用七行、每行五位记录，供内核诊断界面显示。
void label(int x, int y, const char *s, int scale, uint32_t color) {
#ifdef LIVE
    const uint8_t (*font)[7]=(const uint8_t (*)[7])lookup("font.bin").data;
#else
    static const uint8_t font[26][7]={
#include "../resources/font.inc"
    };
#endif
    for (; *s; s++, x += 6 * scale) {
        if (*s < 'A' || *s > 'Z') continue;
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (font[*s - 'A'][row] & (16 >> col))
                    rect(x + col * scale, y + row * scale, scale, scale, color);
    }
}

#ifdef COLOR_TEST
void probe(void) {
    display_init();
    static const uint32_t bars[] = {0xff, 0xff00, 0xff0000, 0xffffff};
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            screen[y][x] = bars[x / (WIDTH / 4)];
    log_line("LCD: bars ready");
}
#endif
