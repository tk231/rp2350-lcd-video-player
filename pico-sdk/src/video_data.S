// Embeds video.bin into flash (read in place through XIP, no copy to RAM).
    .section .rodata.video_bin, "a"
    .balign 4
    .global video_bin_start
video_bin_start:
    .incbin VIDEO_BIN_PATH
    .global video_bin_end
video_bin_end:
    .balign 4
