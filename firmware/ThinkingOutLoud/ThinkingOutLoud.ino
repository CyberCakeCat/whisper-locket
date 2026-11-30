/*
  "Thinking out loud" pendant — firmware v1.5 (27.11.2026)
  Board: Waveshare ESP32-S3-Touch-LCD-1.46 (round 412 × 412 screen, microphone, speaker, microSD, RTC).

  v1.5: one press of BOOT only wakes the screen; press BOOT twice quickly (or tap the screen 3 times) and talk;
  press BOOT once more (or tap once) to stop → the thought is saved
  to the microSD card as a WAV file, a chime plays. A soft chime 10 s before the 2-minute cut.
  v1.4: "Brass sky" screens, start/stop recording by a press, the clock is set from the internet at power-on
  and once a day, the battery level goes to /battery.csv on the card every 30 min, each touch is printed in the Serial Monitor.
  When a known Wi-Fi network is around, files go to your Google Apps Script one by one and are deleted
  from the card only after the script confirms. After 21:00 the pendant fetches the day summary.
  Tap the screen to see the time; in the evening, tap again for the day summary. Hold PWR for 2 s to switch off.

  Arduino IDE: board "ESP32S3 Dev Module", core esp32 3.1.1, see README.md for every setting and library.
  The display, touch, IO expander, SD, battery and clock files come from Waveshare's own demo for this board.
*/
#include "app.h"
#include "config.h"
#include "Display_SPD2010.h"
#include "LVGL_Driver.h"
#include "TCA9554PWR.h"
#include "I2C_Driver.h"
#include "SD_Card.h"
#include "BAT_Driver.h"
#include "PWR_Key.h"
#include "RTC_PCF85063.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_ops.h"
#include "HWCDC.h"            // v1.2: tells whether a computer is on the USB cable

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy secrets.h.example to secrets.h and fill in your Wi-Fi and Apps Script address"
#endif

#define BOOT_PIN   0          // record button
#define TOUCH_INT  4          // touch controller interrupt, wakes the board

extern esp_lcd_panel_handle_t panel_handle;   // from Display_SPD2010.cpp

volatile bool g_recording = false, g_sending = false, g_dayNew = false;
volatile int  g_sendDone = 0, g_sendTotal = 0;
DaySummary    g_day = {};

static Mode mode = M_IDLE;
static uint32_t modeAt = 0, lastTouch = 0, bootDownAt = 0, pwrDownAt = 0, lastTick = 0;
static bool screenOn = false, bootDown = false, pwrDown = false, cardOk = false;
static bool warned = false;                               // v1.4
static uint32_t bootUpAt = 0, lastClickAt = 0;            // v1.5: double press on BOOT
static uint8_t taps = 0;                                  // v1.4: quick taps on the screen
static uint32_t tapAt = 0, lastBatLog = 0;
static volatile bool touchWoke = false;                   // v1.4: the screen was touched while the board slept

// ---------------------------------------------------------------- screen on / off
static void screen(bool on) {
  if (on == screenOn) return;
  screenOn = on;
#if TOL_TOUCH_WAKE
  esp_lcd_panel_disp_on_off(panel_handle, true);          // v1.5: the touch chip listens only while the display runs,
#else                                                     // so in the dark only the light goes off
  esp_lcd_panel_disp_on_off(panel_handle, on);
#endif
  Set_Backlight(on ? TOL_BRIGHTNESS : 0);
  ui_active(on);                                          // v1.4: no animations behind a dark screen
}
static void show(Mode m) { mode = m; modeAt = millis(); ui_show(m); lv_timer_handler(); }

static bool evening() { struct tm t; return local_now(&t) && t.tm_hour >= 18; }
static bool dayReady() {
  struct tm t; char today[11];
  if (!g_day.valid || !local_now(&t)) return false;
  strftime(today, sizeof(today), "%Y-%m-%d", &t);
  return !strcmp(today, g_day.date);
}

static void wake() {
  lastTouch = millis();
  if (!screenOn) {
    screen(true);
    if (pw_percent() < TOL_LOW_PCT) show(M_LOW);
    else if (evening() && dayReady()) show(M_DAY);
    else show(M_IDLE);
    return;
  }
  if (mode == M_IDLE && dayReady()) show(M_DAY);          // a second tap flips between the clock and the day
  else if (mode == M_DAY || mode == M_LOW) show(M_IDLE);
}

// v1.4: every press on the screen comes here. Quick taps are counted here and decided in tapsDecide() below.
static void onTouch() {
  lv_point_t p; lv_indev_t* in = lv_indev_get_act();
  if (in) { lv_indev_get_point(in, &p); Serial.printf("touch %d,%d\n", p.x, p.y); }
  uint32_t now = millis();
  lastTouch = now;
  if (g_recording) { taps = 0; return; }                  // tapsDecide() stops the recording: one tap is enough
  if (!screenOn) { wake(); taps = 1; tapAt = now; return; }   // the first touch wakes the screen and counts as tap 1
  if (now - tapAt > TOL_TAP_GAP_MS) taps = 0;
  taps++; tapAt = now;
}

// ---------------------------------------------------------------- recording
static void startRecording() {
  if (!cardOk) { screen(true); show(M_NOCARD); lastTouch = millis(); return; }
  if (pw_percent() < TOL_REC_MIN_PCT) { screen(true); show(M_LOW); lastTouch = millis(); return; }
  if (!rec_start()) { screen(true); show(M_NOCARD); lastTouch = millis(); return; }
  warned = false;
  screen(true); show(M_REC);
}
static void stopRecording() {
  uint32_t ms = rec_stop();
  lastTouch = millis();
  if (!ms) { show(M_IDLE); return; }                      // too short: a pocket press
  show(M_SAVED);
  chime_play();
  up_note_new();
  if (TOL_SEND_AFTER_EACH) up_kick();
}

// ---------------------------------------------------------------- buttons
static void tapsDecide(uint32_t now) {
  if (g_recording && lastTouch > modeAt + 300 && mode == M_REC) { stopRecording(); taps = 0; return; }   // one tap stops
  if (taps == 0) return;
  if (TOL_TAPS_TO_RECORD > 0 && taps >= TOL_TAPS_TO_RECORD) { taps = 0; Serial.println("touch: 3 taps, recording"); startRecording(); return; }
  if (now - tapAt < TOL_TAP_GAP_MS) return;               // wait: more taps may come
  if (taps == 2) { if (mode == M_IDLE && dayReady()) show(M_DAY); else if (mode == M_DAY || mode == M_LOW) show(M_IDLE); }
  taps = 0;
}

static void buttons() {
  uint32_t now = millis();
  // v1.5: one press wakes the screen, two quick presses start a recording, one press during a recording stops it.
  bool b = digitalRead(BOOT_PIN) == LOW;
  if (b && !bootDown && now - bootUpAt > 40) {            // a new press (40 ms against contact bounce)
    bootDown = true; bootDownAt = now;
    if (g_recording) { if (now - modeAt > 400) stopRecording(); }
    else if (lastClickAt && now - lastClickAt < TOL_DOUBLE_PRESS_MS) { lastClickAt = 0; Serial.println("boot: double press, recording"); startRecording(); }
    else { lastClickAt = now; if (!screenOn) wake(); else lastTouch = now; }
  }
  if (!b && bootDown) { bootDown = false; bootUpAt = now; }
  tapsDecide(now);
  if (g_recording && !warned && rec_ms() > (TOL_MAX_REC_S - TOL_WARN_S) * 1000UL) { warned = true; ui_warn(); chime_play(); }
  if (mode == M_REC && rec_ms() > TOL_MAX_REC_S * 1000UL) stopRecording();

  bool p = digitalRead(PWR_KEY_Input_PIN) == LOW;
  if (p && !pwrDown) { pwrDown = true; pwrDownAt = now; }
  if (!p) pwrDown = false;
  if (pwrDown && now - pwrDownAt > 2000 && !g_recording) {
    screen(true); show(M_BYE); delay(900);
    Shutdown();                                            // releases the power latch (on battery the board switches off)
    screen(false); delay(500);
  }
}

// ---------------------------------------------------------------- sleep between thoughts
static void sleepNow() {
#if TOL_LIGHT_SLEEP
  gpio_wakeup_enable((gpio_num_t)BOOT_PIN, GPIO_INTR_LOW_LEVEL);
  gpio_wakeup_enable((gpio_num_t)TOUCH_INT, GPIO_INTR_LOW_LEVEL);
  gpio_wakeup_enable((gpio_num_t)PWR_KEY_Input_PIN, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);       // look at the clock once a minute (uploads, summary)
  Serial.flush();
  esp_light_sleep_start();
  gpio_wakeup_disable((gpio_num_t)BOOT_PIN); gpio_wakeup_disable((gpio_num_t)TOUCH_INT); gpio_wakeup_disable((gpio_num_t)PWR_KEY_Input_PIN);
  gpio_set_intr_type((gpio_num_t)TOUCH_INT, GPIO_INTR_NEGEDGE);   // back to the touch driver's own interrupt
  // v1.4: a finger on the glass woke us. The tap is usually over before the screen driver looks, so count it here.
  // Count it only if the touch chip really reports a finger, so a stray signal can't keep switching the screen on.
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO && digitalRead(BOOT_PIN) == HIGH && digitalRead(PWR_KEY_Input_PIN) == HIGH) {
    uint16_t x = 0, y = 0; uint8_t n = 0;
    bool finger = digitalRead(TOUCH_INT) == LOW || (Touch_Get_xy(&x, &y, NULL, &n, 1) && n > 0);
    if (finger) touchWoke = true; else Serial.println("touch: woke, but no finger found");
  }
#else
  delay(50);
#endif
}

// v1.4: one line every 30 min in /battery.csv on the card, so a day of wearing shows how long the battery lasts
static void batteryLog() {
  if (!cardOk || g_recording) return;
  char line[64]; struct tm t;
  if (local_now(&t)) strftime(line, sizeof(line), "%Y-%m-%d %H:%M", &t); else snprintf(line, sizeof(line), "t+%lus", (unsigned long)(millis() / 1000));
  File f = SD_MMC.open("/battery.csv", FILE_APPEND);
  if (!f) return;
  if (f.size() == 0) f.println("time,volts,percent,on_cable");
  f.printf("%s,%.3f,%d,%d\n", line, pw_volts(), pw_percent(), HWCDC::isPlugged() ? 1 : 0);
  f.close();
  Serial.printf("battery: %.2f V, %d %%\n", pw_volts(), pw_percent());
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  PWR_Init();                    // Waveshare: keeps the board powered on battery
  pw_init();
  I2C_Init();
  TCA9554PWR_Init(0x00);
  Backlight_Init(); Set_Backlight(0);
  PCF85063_Init();
  time_from_rtc();
  SD_Init();
  LCD_Init();                    // display + touch
  Lvgl_Init();
  ui_init();
  ui_set_touch_cb(onTouch);
  pinMode(BOOT_PIN, INPUT_PULLUP);
  cardOk = rec_init();
  up_start();
  screenOn = true; screen(false); screen(true);
  show(cardOk ? M_IDLE : M_NOCARD);
  lastTouch = millis();
  Serial.printf("Thinking out loud v1.5: card %s, %d waiting, battery %d %% (%.2f V), clock %s\n", cardOk ? "ok" : "MISSING",
                up_queue_count(), pw_percent(), pw_volts(), time_valid() ? "set" : "not set yet");
}

void loop() {
  Lvgl_Loop();
  if (touchWoke) {                                        // v1.4: that waking touch is the first tap
    touchWoke = false; Serial.println("touch: woke the board");
    if (!screenOn) wake();
    taps = 1; tapAt = millis(); lastTouch = millis();
  }
  buttons();
  uint32_t now = millis();

  if (mode == M_SAVED && now - modeAt > 3500) show(M_IDLE);
  if (now - lastBatLog > TOL_BATTERY_LOG_MIN * 60000UL || lastBatLog == 0) { lastBatLog = now; batteryLog(); }
  if (g_sending && screenOn && mode == M_IDLE) show(M_SEND);
  if (!g_sending && mode == M_SEND) show(M_IDLE);
  if (g_dayNew) { g_dayNew = false; if (screenOn && mode == M_IDLE) show(M_DAY); }
  if (now - lastTick > 250) { lastTick = now; ui_tick(); }

  bool quiet = mode != M_REC && mode != M_SAVED && mode != M_SEND;
  if (screenOn && quiet && now - lastTouch > TOL_SCREEN_ON_MS) { screen(false); show(M_IDLE); }
  // v1.2, 27.11.2026: no sleep while a computer is on the cable, so uploads and the Serial Monitor work without BOOT.
  // On a power bank or a charger there is no computer, and the pendant sleeps between thoughts as before.
  if (!screenOn && !g_recording && !bootDown && !pwrDown && taps == 0 && !up_busy() && !up_due() && !HWCDC::isPlugged()) sleepNow();
  delay(5);
}
