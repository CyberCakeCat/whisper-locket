// Host preview of the pendant screens: runs ui.cpp on LVGL 8.3 into a memory frame and saves PNG-ready dumps.
#include "app.h"
#include "lvgl.h"
#include <time.h>
uint32_t fake_ms = 1000;
volatile bool g_recording = false, g_sending = false, g_dayNew = false;
volatile int g_sendDone = 1, g_sendTotal = 3;
DaySummary g_day = { true, "2026-11-27", 4, 2, 1, 0, "" };
int sim_level = 60;
uint32_t sim_rec_ms = 6000;
int sim_hour = 14;
uint32_t rec_ms() { return sim_rec_ms; }
uint8_t rec_level() { return (uint8_t)sim_level; }
int up_queue_count() { return 2; }
int pw_percent() { return 62; }
bool local_now(struct tm* t) { memset(t, 0, sizeof(*t)); t->tm_year = 126; t->tm_mon = 10; t->tm_mday = 27; t->tm_wday = 5; t->tm_hour = sim_hour; t->tm_min = sim_hour == 14 ? 32 : 42; return true; }
static lv_color_t fb[412 * 412];
static lv_color_t buf[412 * 41];
static void flush(lv_disp_drv_t* d, const lv_area_t* a, lv_color_t* c) {
  for (int y = a->y1; y <= a->y2; y++) for (int x = a->x1; x <= a->x2; x++) fb[y * 412 + x] = *c++;
  lv_disp_flush_ready(d);
}
static void dump(const char* name) {
  char p[128]; snprintf(p, sizeof(p), "out/%s.ppm", name);
  FILE* f = fopen(p, "wb"); fprintf(f, "P6\n412 412\n255\n");
  for (int i = 0; i < 412 * 412; i++) { uint16_t v = fb[i].full; uint8_t rgb[3] = { (uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31) }; fwrite(rgb, 1, 3, f); }
  fclose(f);
}
static void run(int ms) { for (int t = 0; t < ms; t += 10) { fake_ms += 10; lv_tick_inc(10); lv_timer_handler(); } }
int main() {
  lv_init();
  static lv_disp_draw_buf_t db; lv_disp_draw_buf_init(&db, buf, NULL, 412 * 41);
  static lv_disp_drv_t dd; lv_disp_drv_init(&dd); dd.hor_res = 412; dd.ver_res = 412; dd.flush_cb = flush; dd.draw_buf = &db; dd.full_refresh = 1;
  lv_disp_drv_register(&dd);
  ui_init(); ui_active(true);
  struct { Mode m; const char* name; int hour; } shots[] = {
    { M_IDLE, "1_idle_day", 14 }, { M_IDLE, "1b_idle_night", 21 }, { M_REC, "2_recording", 14 }, { M_SAVED, "3_saved", 14 },
    { M_SEND, "4_sending", 14 }, { M_DAY, "5_today", 21 }, { M_LOW, "6_charge", 14 }, { M_NOCARD, "7_nocard", 14 }, { M_BYE, "8_bye", 14 } };
  for (int pass = 0; pass < 2; pass++) for (auto& s : shots) {
    sim_hour = s.hour;
    if (s.m == M_REC) { ui_show(M_REC); for (int i = 0; i < 40; i++) { sim_level = (i % 3 == 0) ? 85 : 20; run(250); ui_tick(); } }
    else { ui_show(s.m); run(1200); ui_tick(); }
    run(100);
    dump(s.name);
    lv_mem_monitor_t mon; lv_mem_monitor(&mon);
    printf("%-14s lvgl memory used %u of %u bytes (%d%%), biggest free %u\n", s.name, (unsigned)(mon.total_size - mon.free_size), (unsigned)mon.total_size, mon.used_pct, (unsigned)mon.free_biggest_size);
  }
  return 0;
}
