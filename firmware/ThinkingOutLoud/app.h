#pragma once
// Shared state and the small API between the pendant's parts.
#include <Arduino.h>

enum Mode { M_IDLE, M_REC, M_SAVED, M_SEND, M_DAY, M_LOW, M_NOCARD, M_BYE };

struct DaySummary {
  bool valid;
  char date[11];          // yyyy-mm-dd
  int thoughts, tasks, ideas, questions;
  char line[200];         // the one idea worth keeping (UTF-8)
};

extern volatile bool g_recording;      // true while a thought is being recorded to the card
extern volatile bool g_sending;        // uploader is sending files
extern volatile int  g_sendDone, g_sendTotal;
extern DaySummary    g_day;            // written by the uploader, read by the screen
extern volatile bool g_dayNew;

// recorder.cpp — microphone → WAV file in /queue on the microSD card
bool     rec_init();
bool     rec_start();
uint32_t rec_stop();                   // returns the length in ms, 0 if too short (file removed)
uint32_t rec_ms();
uint8_t  rec_level();                  // 0..100, loudness for the ring on the screen

// chime.cpp — a short two-note sound on the speaker
void chime_play();

// uploader.cpp — Wi-Fi, sending files to Apps Script, fetching the day summary
void up_start();
void up_kick();                        // try now
bool up_busy();
bool up_due();                         // something is waiting and it is time to try
int  up_queue_count();
void up_note_new();                    // a new recording was saved
void up_time_kick();                   // v1.4: go online just to set the clock

// power_time.cpp — battery, power key, clock
void  pw_init();
int   pw_percent();
float pw_volts();
void  time_from_rtc();
void  time_to_rtc();
bool  time_valid();
bool  local_now(struct tm* t);

// ui.cpp — the round screen
void ui_init();
void ui_show(Mode m);
void ui_tick();                        // called from loop(): clock, timer, ring, progress
void ui_set_touch_cb(void (*cb)());
void ui_active(bool on);               // v1.4: animations run only while the screen is on
void ui_warn();                        // v1.4: "10 seconds left" while recording
