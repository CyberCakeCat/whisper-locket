# Third-party files in this sketch

These files are not mine and are **not** covered by this repo's GPL-3.0 license. They are included so the sketch builds as it is.

| Files | Author | Notes |
| --- | --- | --- |
| `BAT_Driver.*`, `Display_SPD2010.*`, `I2C_Driver.*`, `LVGL_Driver.*`, `PWR_Key.*`, `RTC_PCF85063.*`, `SD_Card.*`, `TCA9554PWR.*`, `Touch_SPD2010.*` | [Waveshare](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46) | From Waveshare's Arduino demo for the ESP32-S3-Touch-LCD-1.46. One change: `LVGL_BUF_LEN` in `LVGL_Driver.h` is half the size, so HTTPS has enough memory. |
| `esp_lcd_spd2010.c`, `esp_lcd_spd2010.h` | Espressif Systems | Apache-2.0, see the header of each file. |
| `tol_doto_15.c`, `tol_doto_19.c`, `tol_doto_21.c`, `tol_doto_72.c` | Doto by Óliver Lalan | SIL Open Font License 1.1. Converted with LVGL's font converter (lv_font_conv). |
| `tol_ui_22.c`, `tol_ui_30.c`, `tol_clock_100.c` | Inter Tight by The Inter Tight Project Authors | SIL Open Font License 1.1. Converted with lv_font_conv. |

The OFL text: https://openfontlicense.org/open-font-license-official-text/
If you are Waveshare and want these files removed or credited differently, open an issue and I'll fix it.
