# RP2350-Touch-LCD-3.5 video player (Arduino IDE)

1. Arduino IDE -> Boards Manager: install **Raspberry Pi Pico/RP2040/RP2350** by Earle F. Philhower, III
   (add https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
   under Preferences -> Additional boards manager URLs if it isn't listed).
2. Library Manager: install **JPEGDEC** (Larry Bank).
3. Open `video_player/video_player.ino`. Tools: Board = **Raspberry Pi Pico 2**, Flash Size = **4MB (no FS)**
   (if your board has more flash you can pick a larger size, but the video needs ~3 MB).
4. Pins are set from Waveshare's `DEV_Config.h` (SPI0: SCK 18, MOSI 19, CS 21, DC 20, RST 23, BL 22). The LCD
   controller isn't named there; the sketch assumes an ST7796.
5. Hold BOOTSEL while plugging in USB, then Upload. The first compile is slow (11 MB header).

Different video: `python3 tools/make_video_bin.py my.mp4 video.bin` (needs ffmpeg, opencv-python, numpy),
then `python3 bin_to_header.py video.bin video_player/video_data.h`.
