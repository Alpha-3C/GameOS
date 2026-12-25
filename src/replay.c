#include "replay.h"
#include "input.h"
#include "board.h"
#include "fs.h"
#include "policy.h"
#include <stddef.h>
static Tape tape;
static unsigned game_id, cursor, keys, frame, hashes[MAX_FRAMES/STRIDE], first;
static enum { OFF, RECORDING, PLAYBACK } mode;

bool valid_tape(const Tape *t,unsigned bytes,unsigned rom) {
    if(!t || bytes<offsetof(Tape,events) || t->rom!=rom || !t->frames ||
       t->frames>MAX_FRAMES || t->count>MAX_CHANGES ||
       bytes!=offsetof(Tape,events)+t->count*sizeof(Change)) return false;
    for(unsigned i=0;i<t->count;i++) {
        Change e=t->events[i];
        if(e.keys>1023 || e.frame>=t->frames ||
           (i && e.frame<=t->events[i-1].frame)) return false;
    }
    return true;
}
bool replay_active(void) { return mode!=OFF; }
void replay_init(unsigned rom) { game_id=rom; }

bool replay_key(unsigned key) {
    if(key==STOP_TAPE) {
        if(mode==RECORDING) {
            log_number("recorded=",tape.frames);
            log_number("changes=",tape.count);
        }
        mode=OFF;
        log_line("TAPE stop");
        return false;
    }
    if(key==RECORD) {
        tape.rom=game_id;
        tape.count=tape.frames=0;
        mode=RECORDING;
        log_number("rom_id=",game_id);
        log_line("TAPE record");
    } else if(key==REPLAY && mode!=RECORDING) {
        if(!valid_tape(&tape,offsetof(Tape,events)+tape.count*sizeof(Change),game_id)) {
            log_line("TAPE rejected");
            return false;
        }
        mode=PLAYBACK;
        log_line("TAPE play");
    } else return false;
    frame=cursor=keys=first=0;
    metrics_reset();
    return true;
}

// 只记录按键变化，回放期间完全忽略现场 GBA 输入。
unsigned replay_input(unsigned live) {
    if(mode==OFF) return live;
    if(mode==RECORDING && keys!=live) {
        if(tape.count==MAX_CHANGES) {
            mode=OFF;
            log_line("TAPE full");
            return live;
        }
        tape.events[tape.count++]=(Change){frame,live};
        log_number("input_frame=",frame);
        log_number("input_mask=",live);
        keys=live;
    }
    if(mode==PLAYBACK && cursor<tape.count && tape.events[cursor].frame==frame)
        keys=tape.events[cursor++].keys;
    return keys;
}

void replay_end_frame(const uint32_t *pixels) {
    if(mode==OFF) return;
    ++frame;
    if(mode==RECORDING) tape.frames=frame;
    if(frame%STRIDE==0) {
        // 摘要取自原生像素，排除 HUD 和 2 倍放大。
        unsigned h=digest(pixels,240*160*4),i=frame/STRIDE-1;
        if(mode==RECORDING) hashes[i]=h;
        else if(!first && hashes[i]!=h) first=frame;
        log_number("checkpoint=",frame);
        log_number("pixels=",h);
    }
    if(mode==PLAYBACK && frame==tape.frames) {
        metrics_report();
        log_number("first_diff=",first);
        mode=OFF;
        log_line("TAPE end");
    } else if(mode==RECORDING && frame==MAX_FRAMES) replay_key(STOP_TAPE);
}
