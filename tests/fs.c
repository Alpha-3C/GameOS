#include "fs.h"
#include "board.h"
#define CHECK(x) do { if(!(x)) { log_line("FAIL: " #x); return; } } while(0)
void probe(void) {
    unsigned n=(uintptr_t)pack_end-(uintptr_t)pack_start;
    CHECK(mount_pack(pack_start,n));
    File f=lookup("fps");
    unsigned v=0;
    CHECK(read_at(f,0,&v,4) && v==60 && lookup("font.bin").size==182);
    CHECK(lookup("game.gba").size>1024 && lookup("loop.pcm").size==1536000);
    log_line("FS-001 ok");
    CHECK(!lookup("missing").data && !lookup("game").data && !lookup(0).data);
    log_line("FS-002 ok");
    CHECK(read_at(f,4,&v,0) && !read_at(f,3,&v,2) && !read_at(f,~0u,&v,1));
    log_line("FS-003 ok");
    static unsigned copy[512*1024];
    CHECK(n<=sizeof(copy));
    CHECK(read_at((File){pack_start,n},0,copy,n));
    unsigned fields[]={0,1,2,3,8,9,14};
    for(unsigned i=0;i<7;i++) {
        unsigned *x=&copy[fields[i]], old=*x;
        *x=~0u;
        CHECK(!mount_pack(copy,n));
        *x=old;
    }
    ((uint8_t*)copy)[n-1]^=1;
    CHECK(!mount_pack(copy,n) && !mount_pack(pack_start,n-1) && lookup("fps").data==f.data);
    log_line("FS-004 ok");
}
