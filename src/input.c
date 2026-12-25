#include "board.h"
#include "input.h"
#define KMI 0x10006000u
#define CAP 32
static struct event queue[CAP];
static unsigned head, count, held, dropped;
static bool extended, release;

void input_init(void) {
    REG32(KMI) = 4;
}

// PS/2 扫描码集 2。E0 区分方向键，F0 表示随后是松开码。
static void decode(unsigned byte) {
    static const unsigned keys[256] = {
        [0x76]=MENU, [0x78]=RESTART, [0x07]=REBOOT,
        [0x1a]=A, [0x22]=B, [0x29]=SELECT, [0x5a]=START, [0x3a]=MUSIC,
        [0x0b]=RECORD, [0x83]=STOP_TAPE, [0x0a]=REPLAY, [0x05]=HUD, [0x0c]=DUMP, [0x2d]=REWIND, [0x03]=SAVE, [0x01]=LOAD_SAVE, [0x09]=BENCH, [0x06]=MODE, [0x04]=LOAD, [0x15]=L_KEY, [0x24]=R_KEY
    };
    static const unsigned arrows[256] = {
        [0x74]=RIGHT, [0x6b]=LEFT, [0x75]=UP, [0x72]=DOWN
    };
    if (byte == 0xe0) { extended = true; return; }
    if (byte == 0xf0) { release = true; return; }
    unsigned key = (extended ? arrows : keys)[byte];
    bool down = !release;
    extended = release = false;
    if (!key || !!(held & key) == down) return;
    if (down) held |= key;
    else held &= ~key;
    // 溢出时丢弃最旧事件，独立维护的按键状态仍然准确。
    if (count == CAP) {
        head = (head + 1) % CAP;
        --count;
        ++dropped;
    }
    queue[(head + count++) % CAP] = (struct event){key, down};
}

unsigned input_poll(void) {
    while (REG32(KMI + 4) & 16) decode(REG32(KMI + 8) & 255);
    return held;
}

bool input_next(struct event *event) {
    if (!count) return false;
    *event = queue[head];
    head = (head + 1) % CAP;
    --count;
    return true;
}
unsigned input_dropped(void) { return dropped; }
