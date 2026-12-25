#include "replay.h"
#include "board.h"
#include <stddef.h>
void probe(void) {
    static Tape t={123,100,2,{{0,1},{50,0}}};
    unsigned n=offsetof(Tape,events)+2*sizeof(Change);
    if(!valid_tape(&t,n,123) || valid_tape(&t,n,777)) {
        log_line("FAIL: ROM id"); return;
    }
    log_line("REPLAY-002 ok");
    if(valid_tape(&t,n-1,123) || valid_tape(&t,0,123)) {
        log_line("FAIL: truncated"); return;
    }
    t.events[1].frame=0;
    if(valid_tape(&t,n,123)) { log_line("FAIL: order"); return; }
    t.count=MAX_CHANGES+1;
    if(valid_tape(&t,n,123)) { log_line("FAIL: count"); return; }
    log_line("REPLAY-003 ok");
}
