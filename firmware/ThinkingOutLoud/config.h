#pragma once
// ============================================================================
// "Thinking out loud" pendant — settings you may want to change.
// Wi-Fi names, passwords and the Apps Script address go in secrets.h (copy secrets.h.example).
// ============================================================================

#define TOL_LANG_RU          0        // 1 = Russian screens, 0 = English
#define TOL_TIMEZONE         "GMT0BST,M3.5.0/1,M10.5.0"   // London, with summer time

#define TOL_SCREEN_ON_MS     10000    // the screen goes dark 10 s after the last touch
#define TOL_BRIGHTNESS       60       // backlight, 0..100
#define TOL_MAX_REC_S        120      // one thought is cut at 2 minutes
#define TOL_MIN_REC_MS       700      // shorter recordings are thrown away (an accidental double press)
#define TOL_DOUBLE_PRESS_MS  600      // v1.5: two BOOT presses closer than this start a recording; one press only wakes the screen
#define TOL_TOUCH_WAKE       1        // v1.5: 1 = when the screen goes dark only the light goes off, so a tap on the dark glass
                                      // still wakes it (the touch chip stops listening when the display is off). Costs some
                                      // battery, not measured yet: see /battery.csv. 0 = switch the display off as in v1.4.
#define TOL_WARN_S           10       // v1.4: a soft chime this many seconds before the 2-minute cut
#define TOL_TAPS_TO_RECORD   3        // v1.4: this many quick taps on the screen start a recording (0 = off)
#define TOL_TAP_GAP_MS       700      // v1.4: taps closer than this count as one gesture
#define TOL_BATTERY_LOG_MIN  30       // v1.4: write the battery level to /battery.csv on the card this often
#define TOL_SAMPLE_RATE      16000    // 16 kHz mono WAV: about 1.9 MB a minute
#define TOL_MIC_GAIN         4        // digital gain for the board microphone (1..8)

#define TOL_SEND_AFTER_EACH  0        // 1 = send right after each thought, 0 = in batches
#define TOL_RETRY_MIN        15       // look for Wi-Fi every 15 min while something waits
#define TOL_SUMMARY_HOUR     21       // fetch the day summary after 21:00

#define TOL_CHIME_VOLUME     35       // 0..100
#define TOL_LOW_PCT          15       // below this the screen asks to be charged
#define TOL_REC_MIN_PCT      5        // below this it won't start a recording

#define TOL_LIGHT_SLEEP      1        // 1 = sleep between thoughts (long battery life)
