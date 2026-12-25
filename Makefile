CC = arm-none-eabi-gcc
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -O2 -g -ffreestanding -ffunction-sections -fdata-sections
CORE = $(CFLAGS) -D_GNU_SOURCE -DMINIMAL_CORE=2 -DDISABLE_THREADING -DMGBA_STANDALONE -DM_CORE_GBA -DBUILD_STATIC
LDFLAGS = -nostdlib -T src/kernel.ld -Wl,--gc-sections,-Map=$@.map
COMMON = src/start.S src/main.c src/board.h src/kernel.ld src/memory.c src/memory.h src/irq.c src/irq.h
COMMON += src/pace.c src/pace.h
COMMON += src/profile.c src/profile.h
COMMON += src/policy.c src/policy.h
COMMON += src/sync.c src/sync.h
COMMON += src/thread.c src/thread.h
CHECKS = PAGE HEAP IRQ FAULT SCHED
UI = src/input.c src/input.h src/lcd.c src/draw.h
SONG = src/music.c src/music.h src/music.S resources/loop.pcm
GAME = src/gba.c src/runtime.c build/libmgba.a cache/game.gba

.PHONY: all test prepare boot run record
all: build/kernel.elf build/lcd.elf build/audio.elf build/gba.elf build/KEYS.elf $(CHECKS:%=build/%.elf)
build/SYNC.elf: $(COMMON) tests/sync.c | build
	$(CC) $(CFLAGS) -Wall -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
all: build/SYNC.elf build/MUSIC.elf build/PLAY.elf build/LIVE.elf
build/KEYS.elf: $(COMMON) $(UI) tests/keys.c | build
	$(CC) $(CFLAGS) -Wall -Wextra -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
build/MUSIC.elf: $(COMMON) $(UI) $(SONG) tests/music.c | build
	$(CC) $(CFLAGS) -Wall -Wextra -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
PACK = src/fs.c src/fs.h src/pack.S build/assets.gpak
build/assets.gpak: scripts/pack.py resources/font.inc resources/fps.txt resources/loop.pcm cache/game.gba | build
	python3 scripts/pack.py
build/FS.elf: $(COMMON) $(PACK) tests/fs.c | build
	$(CC) $(CFLAGS) -Wall -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
all: build/FS.elf
build/PLAY.elf: src/rom.S
build/REJECT.elf: $(COMMON) src/replay.c src/replay.h tests/replay.c | build
	$(CC) $(CFLAGS) -Wall -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
all: build/SAVE-002.elf build/REJECT.elf
build/SAVE-002.elf: CFLAGS += -DFAULT_INJECTION
build/LIVE.elf build/SAVE-002.elf: src/menu.c src/menu.h src/snapshot.c src/snapshot.h src/replay.c src/replay.h $(PACK) src/music.c src/music.h
build/lcd.elf build/KEYS.elf build/MUSIC.elf build/PLAY.elf build/gba.elf: resources/font.inc src/fs.h
build/PLAY.elf build/LIVE.elf build/SAVE-002.elf: build/%.elf: $(COMMON) $(UI) $(GAME) | build
	$(CC) $(CORE) -DDOUBLE_BUFFER -DINTERACTIVE -D$(if $(filter PLAY,$*),PLAY,LIVE) -Ibuild/include $(LDFLAGS) $(filter %.S %.c,$^) -Wl,--start-group build/libmgba.a -lm -lc -lgcc -lnosys -Wl,--end-group -o $@
$(CHECKS:%=build/%.elf): build/%.elf: $(COMMON) tests/kernel.c | build
	$(CC) $(CFLAGS) -Wall -Wextra -Werror -iquote src -DTEST_$* $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
prepare:
	bash scripts/assets.sh
build:
	mkdir -p build
all: build/PACE-001.elf
build/PACE-001.elf: $(COMMON) src/lcd.c src/draw.h resources/font.inc tests/pace.c | build
	$(CC) $(CFLAGS) -Wall -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
all: build/PRESENT-001.elf build/PRESENT-002.elf
build/PRESENT-002.elf: CFLAGS += -DDOUBLE_BUFFER
build/PRESENT-001.elf build/PRESENT-002.elf: $(COMMON) src/lcd.c src/draw.h resources/font.inc tests/present.c | build
	$(CC) $(CFLAGS) -Wall -Werror -iquote src $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
build/kernel.elf: $(COMMON) src/boot.c | build
	$(CC) $(CFLAGS) $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
build/lcd.elf: $(COMMON) src/lcd.c | build
	$(CC) $(CFLAGS) $(LDFLAGS) -DCOLOR_TEST $(filter %.S %.c,$^) -lgcc -o $@
build/audio.elf: $(COMMON) src/audio.c src/audio.S cache/probe.wav | build
	python3 -c "import wave; w=wave.open('cache/probe.wav'); open('build/probe.raw','wb').write(w.readframes(w.getnframes()))"
	$(CC) $(CFLAGS) $(LDFLAGS) $(filter %.S %.c,$^) -lgcc -o $@
build/libmgba.a: scripts/mgba.sh cache/mgba.tar.gz | build
	bash scripts/mgba.sh "$(CORE)" >build/mgba.log 2>&1 || { tail -40 build/mgba.log; exit 1; }
build/gba.elf: $(COMMON) src/gba.c src/lcd.c src/rom.S src/runtime.c build/libmgba.a cache/game.gba
	$(CC) $(CORE) -Ibuild/include $(LDFLAGS) $(filter %.S %.c,$^) -Wl,--start-group build/libmgba.a -lm -lc -lgcc -lnosys -Wl,--end-group -o $@
boot: build/kernel.elf
	python3 scripts/probes.py --case BOOT
# 逻辑用例按所需镜像分组，单测只构建对应目标。
IMAGE_BOOT = kernel
IMAGE_LCD = lcd
IMAGE_AUDIO = audio
IMAGE_GBA = gba
IMAGE = $(or $(IMAGE_$(CASE)),$(CASE))
ifneq ($(filter FS-%,$(CASE)),)
IMAGE = FS
else ifneq ($(filter REPLAY-002 REPLAY-003,$(CASE)),)
IMAGE = REJECT
else ifneq ($(filter MENU-% RESCUE REWIND-% SAVE-001 SAVE-003 REPLAY-001 COMPARE PROF-% SCHED-003,$(CASE)),)
IMAGE = LIVE
endif
test: $(if $(CASE),build/$(IMAGE).elf,all)
	python3 scripts/probes.py $(if $(CASE),--case $(CASE))
record: build/LIVE.elf
	python3 scripts/probes.py --case LIVE --record
run: all
	python3 scripts/probes.py --gui --case $(or $(CASE),LIVE)
