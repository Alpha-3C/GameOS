#include "fs.h"
#include "menu.h"
#include "snapshot.h"
#include "draw.h"
#include "replay.h"
#include "profile.h"
#include "board.h"
#include "irq.h"
#include "pace.h"
#include "input.h"
#include "thread.h"
#include "music.h"
#include "policy.h"
#include <mgba/core/core.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>

extern const uint8_t rom_start[], rom_end[];
static color_t pixels[240 * 160];
_Static_assert(sizeof(color_t) == 4, "Expected 32-bit mGBA pixels");

void probe(void) {
    unsigned target_fps=60;
#ifdef LIVE
    if(!mount_pack(pack_start,(uintptr_t)pack_end-(uintptr_t)pack_start)) {
        log_line("FAIL: GPAK"); return;
    }
    File game=lookup("game.gba");
    if(!game.data || lookup("font.bin").size!=182 ||
       !read_at(lookup("fps"),0,&target_fps,4) || !target_fps || target_fps>120) {
        log_line("FAIL: assets"); return;
    }
    log_line("GPAK: mounted 4");
#endif
    display_init();
    struct mCore *core = GBACoreCreate();
    if (!core) {
        log_line("FAIL: create");
        return;
    }
    mCoreInitConfig(core, NULL);
    if (!core->init(core)) {
        log_line("FAIL: init");
        return;
    }
    core->setVideoBuffer(core, pixels, 240);
#ifdef LIVE
    struct VFile *rom=VFileFromConstMemory(game.data,game.size);
#else
    struct VFile *rom = VFileFromConstMemory(rom_start, rom_end - rom_start);
#endif
    if (!rom || !core->loadROM(core, rom)) {
        log_line("FAIL: ROM");
        return;
    }
#ifdef LIVE
    core->rtc.override=RTC_FIXED;
    core->rtc.value=0;
    replay_init(digest(game.data,game.size));
#endif
    core->reset(core);
#ifdef LIVE
    // 固定复位快照，保留模拟器初始内存和伪随机状态。
    static uint32_t initial[256*1024];
    if(core->stateSize(core)>sizeof(initial) || !core->saveState(core,initial)) {
        log_line("FAIL: baseline"); return;
    }
#endif
#ifdef LIVE
    if(!snapshots_init(core,pixels,digest(game.data,game.size))) {
        log_line("FAIL: snapshots"); return;
    }
#endif
    log_line("GBA: reset");
#ifdef INTERACTIVE
    input_init();
#ifdef LIVE
    if (!music_start() || !thread_create(stress)) { log_line("FAIL: music"); return; }
#endif
    log_line("PLAY: ready");
    FrameClock clock;
    pace_reset(&clock);
    uint64_t report = clock.next;
    unsigned fps=0, frames = 0, worst = 0;
#ifdef LIVE
    unsigned loops = 0, suppress = 0;
#endif
    for (;;) {
        unsigned keys = input_poll();
#ifdef LIVE
        suppress &= keys;
#endif
        bool restored=false;
        struct event e;
        while (input_next(&e)) {
            log_number(e.down ? "down=" : "up=", e.key);
            // 即使按下和松开发生在同一帧内，也保留一次按下。
            if (e.down) keys |= e.key;
#ifdef LIVE
            // 同一批里的按下和松开仍算一次点击，菜单键保持屏蔽到下一轮。
            if (!e.down) continue;
            suppress &= ~e.key;
            bool paused = menu_open();
            unsigned action = menu_key(e.key);
            if (paused || menu_open()) suppress |= keys & (1023u | REWIND);
            if (paused != menu_open()) {
                log_number(menu_open() ? "menu_open=" : "menu_closed=", core->frameCounter(core));
                pace_reset(&clock);
                report=clock.next;
                frames=worst=0;
            }
            if (!action) continue;
            if (snapshot_key(action)) restored=true;
            if (action == RESTART && replay_active()) replay_key(STOP_TAPE);
            if (action == RESTART || replay_key(action)) {
                history_clear();
                restored=false;
                if(!core->loadState(core,initial)) { log_line("FAIL: restore"); return; }
                if (action == RESTART) {
                    suppress |= keys & (1023u | REWIND);
                    log_number("restarted=",core->frameCounter(core));
                }
                pace_reset(&clock);
                report=clock.next;
                frames=worst=0;
            }
            policy_key(action);
            profile_key(action);
            if (action == MUSIC) {
                music_toggle();
                log_number("pause=", music_paused());
            }
#endif
        }
#ifdef LIVE
        // 暂停期间不推进模拟、回放和回溯，音乐线程继续由定时器调度。
        if (menu_open()) {
            menu_draw(pixels);
            sleep_ms(16);
            continue;
        }
        keys &= ~suppress;
        bool back=rewind_step(!restored && (keys & REWIND));
        if(back) restored=true;
        if(restored) {
            pace_reset(&clock);
            report=clock.next;
            frames=worst=0;
        }
        keys=replay_input(keys & 1023);
        if (music_loops() != loops) log_number("loops=", ++loops);
#endif
        uint64_t start = uptime_ms();
        core->setKeys(core, keys & 1023);
        if(!restored) core->runFrame(core);
        display_gba(pixels);
        trace_event(FRAME,0);
        overlay(fps);
#ifdef LIVE
        if(!restored) snapshot_frame();
        const char *notice=snapshot_notice();
        if(notice) {
            rect(10,250,152,22,0x29170e);
            label(16,254,notice,2,0xc3ed55);
        }
#endif
        display_present();
        uint64_t now = uptime_ms();
        sample_frame(now-start);
#ifdef LIVE
        if(back) { sleep_ms(12); continue; }
        replay_end_frame(pixels);
#endif
        if (now - start > worst) worst = now - start;
        ++frames;
        if (now - report >= 1000) {
            log_number("frame=", core->frameCounter(core));
            fps=frames * 1000 / (now-report);
            log_number("fps=",fps);
            log_number("max_ms=", worst);
            report = now;
            frames = worst = 0;
        }
        pace_wait(&clock,target_fps);
    }
#else
    // Scripted Start/A pulses exercise the emulator, not the PL050 keyboard.
    for (unsigned frame = 1; frame <= 600; ++frame) {
        unsigned keys = 0;
        if (frame >= 240 && frame % 60 < 4)
            keys = (frame / 60) % 2 ? 1u : 8u;
        core->setKeys(core, keys);
        core->runFrame(core);
        display_gba(pixels);
        if (frame == 1 || frame % 30 == 0) {
            log_number("GBA: frame=", core->frameCounter(core));
        }
    }
    log_line("GBA: finished");
#endif
}
