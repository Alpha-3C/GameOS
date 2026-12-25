.section .rodata.pcm,"a"
.balign 4
.global pcm_start, pcm_end
pcm_start:
.incbin "build/probe.raw"
pcm_end:
