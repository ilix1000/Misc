ESP32-S3 multiboot launcher — stage 1 (UNTESTED on hardware)

FILES
  launcher_flash_0x0.bin    flash this at 0x0 (bootloader+table+launcher)
  flipper_thormini_APP.bin  copy to SD card root; install into a slot from the menu

FLASH THE LAUNCHER (once):
  esptool.py --chip esp32s3 -b 460800 write_flash 0x0 launcher_flash_0x0.bin

USE:
  1. Put flipper_thormini_APP.bin (and any other compatible S3 app .bin) on the SD.
  2. Power on -> "FIRMWARE CHANGER" menu.
     UP=GPIO4 DOWN=GPIO5 OK=GPIO6 BACK=GPIO47
  3. "Install -> A (SD)" -> pick the .bin -> it writes into slot A.
  4. "Run A" -> boots it. Reset/power-cycle returns to this menu.

PINOUT (same as the Flipper thormini build):
  OLED SSD1306 I2C : SDA=GPIO8 SCL=GPIO9 0x3C
  Buttons to GND   : UP=4 DOWN=5 OK=6 LEFT=7 RIGHT=15 BACK=47
  SD card (SPI3)   : CS=42 SCK=21 MOSI=1 MISO=2

GUEST FIRMWARE RULES:
  - Must be an ESP32-S3 *app* image (like furi_esp32.bin), NOT a merged bin
    (merged bins contain a bootloader+table and will not boot from a slot).
  - Must be built for / compatible with this partition table.
  - A guest that calls esp_ota_mark_app_valid will "stick" and stop the
    auto-return to the menu; most standalone firmwares do not.
