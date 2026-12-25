#pragma once
#include <stdbool.h>
// 低十位直接对应 GBA 键位，音乐键只交给系统。
enum key { A=1, B=2, SELECT=4, START=8, RIGHT=16, LEFT=32, UP=64,
           DOWN=128, R_KEY=256, L_KEY=512, MUSIC=1024, MODE=2048, LOAD=4096, HUD=8192, DUMP=16384, BENCH=32768, RECORD=65536, STOP_TAPE=131072, REPLAY=262144, SAVE=524288, LOAD_SAVE=1048576, REWIND=2097152,
           MENU=1u<<22, RESTART=1u<<23, REBOOT=1u<<24 };
struct event { unsigned key; bool down; };
void input_init(void);
unsigned input_poll(void);
bool input_next(struct event *event);
unsigned input_dropped(void);
