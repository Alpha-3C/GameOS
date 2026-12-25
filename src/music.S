.section .rodata.music,"a"
.balign 4
.global song, song_end
song:
.incbin "resources/loop.pcm"
song_end:
