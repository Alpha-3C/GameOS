.section .rodata.rom,"a"
.balign 4
.global rom_start, rom_end
rom_start:
.incbin "cache/game.gba"
rom_end:
