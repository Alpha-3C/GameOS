.section .rodata.pack,"a"
.balign 4
.global pack_start,pack_end
pack_start:
.incbin "build/assets.gpak"
pack_end:
