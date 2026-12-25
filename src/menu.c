#include "menu.h"
#include "board.h"
#include "draw.h"
#include "input.h"
#include "music.h"
#include "snapshot.h"

enum { CONTINUE, NEW_GAME, WRITE_SLOT, READ_SLOT, SOUND, EXIT, ITEMS };
static bool opened, confirm;
static unsigned cursor;

bool menu_open(void) { return opened; }

// VExpress 主板 SYS_CFGCTRL：启动写事务，功能 8 关机、9 重启。
static void power(bool reboot) {
    log_line(reboot ? "SYSTEM reboot" : "SYSTEM shutdown");
    REG32(0x100000a4u) = (3u << 30) | ((reboot ? 9u : 8u) << 20);
    for (;;) __asm__ volatile("wfi");
}

// 返回要交给游戏主循环的动作。菜单消费掉导航键，避免 Enter 传给 GBA。
unsigned menu_key(unsigned key) {
    if (key == REBOOT) power(true);
    if (key == RESTART) {
        opened = confirm = false;
        return RESTART;
    }
    if (key == MENU) {
        if (confirm) confirm = false;
        else { opened = !opened; cursor = CONTINUE; }
        return 0;
    }
    if (!opened) return key;
    if (confirm) {
        if (key == START) power(false);
        return 0;
    }
    if (key == UP) cursor = (cursor + ITEMS - 1) % ITEMS;
    if (key == DOWN) cursor = (cursor + 1) % ITEMS;
    if (key == MUSIC || key == SAVE || key == LOAD_SAVE) return key;
    if (key == START) {
        switch (cursor) {
        case CONTINUE: opened = false; break;
        case NEW_GAME: opened = false; return RESTART;
        case WRITE_SLOT: return SAVE;
        case READ_SLOT: return LOAD_SAVE;
        case SOUND: return MUSIC;
        case EXIT: confirm = true; log_line("MENU confirm"); break;
        }
    }
    return 0;
}

void menu_draw(const uint32_t *pixels) {
    const unsigned ink=0x29190e, mint=0xc3ed55, pale=0xfaf6ec, grey=0xd5b59c;
    dim_game(pixels);
    rect(91,21,310,288,0x130b06);
    rect(85,15,310,288,ink);
    rect(85,15,310,4,mint);
    rect(104,34,5,18,mint);
    rect(113,34,5,18,mint);
    label(131,33,"GAMEOS",3,pale);
    label(306,37,"PAUSED",2,mint);
    rect(103,65,274,1,0x513928);
    if (confirm) {
        label(132,99,"EXIT GAMEOS",3,0x76aeff);
        label(120,149,"RAM SAVE WILL BE LOST",2,pale);
        label(145,202,"ENTER TO EXIT",2,mint);
        label(145,232,"ESC TO CANCEL",2,grey);
    } else {
        const char *items[ITEMS]={"RESUME","RESTART GAME","SAVE GAME","LOAD GAME","MUSIC","EXIT SYSTEM"};
        for (unsigned i=0; i<ITEMS; ++i) {
            int y=75+i*30;
            bool active=i==cursor;
            if (active) rect(102,y,276,27,mint);
            unsigned color=active ? ink : (i==EXIT ? 0x76aeff : pale);
            if (active) rect(113,y+10,6,6,ink);
            label(130,y+7,items[i],2,color);
            if (i==SOUND) label(324,y+7,music_paused()?"OFF":"ON",2,active?ink:mint);
        }
        rect(103,263,274,1,0x513928);
        const char *notice=snapshot_notice();
        label(107,276,notice ? notice : "ENTER SELECT  ESC BACK",2,notice?mint:grey);
    }
    display_present();
}
