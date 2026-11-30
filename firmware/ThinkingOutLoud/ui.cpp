// The round 412 × 412 screen in the "Brass sky" style (v1.4, 27.11.2026; v1.5 hint "press twice to talk"), drawn with LVGL 8.3.
// Sage sky by day, burgundy in the evening; brass sun, moon, hare, fox, swallow and horse; a constellation
// that the voice draws while you talk; the Doto dot-matrix font.
// Pictures: tol_art.c / tol_art.h, made from the design canvas. Fonts: tol_doto_*.c (Doto, SIL OFL, lv_font_conv).
// One screen, a few shared objects: each mode only moves them, swaps pictures and changes the words.
#include "app.h"
#include "config.h"
#include "LVGL_Driver.h"
#include "tol_art.h"
#include <time.h>
#include <math.h>

#if TOL_LANG_RU
#warning "The Brass sky screens are English only: the Doto font has no Cyrillic letters."
#endif

LV_FONT_DECLARE(tol_doto_72);
LV_FONT_DECLARE(tol_doto_21);
LV_FONT_DECLARE(tol_doto_19);
LV_FONT_DECLARE(tol_doto_15);

#define C_GOLD    lv_color_hex(0xF3D57E)
#define C_CREAM   lv_color_hex(0xFBF1D6)
#define C_MUTED   lv_color_hex(0xEBDDB8)
#define C_RUBY    lv_color_hex(0xC8324A)
#define C_EMBER   lv_color_hex(0xE39B4B)
#define C_BRIGHT  lv_color_hex(0xFFE7A0)
#define C_LINE    lv_color_hex(0xF3DD9A)
#define C_SH_SAGE lv_color_hex(0x16201A)
#define C_SH_BURG lv_color_hex(0x1E0A0D)

#define N_STARS 18
#define N_CON   10
#define N_ORBIT 9

static const char* WHISPER_REC[] = { "go on...", "mm-hm", "tell me more", "I'm listening" };

struct TL { lv_obj_t *s, *f; };                       // a label and its shadow (LVGL 8 has no text shadow)

static lv_obj_t *scr, *bg, *rim, *conLine, *imgBack, *imgMain, *imgAux, *gem;
static lv_obj_t *stars[N_STARS], *conStar[N_CON], *ring[N_ORBIT], *sym[N_ORBIT], *spark[3], *legIcon[3], *shoot[2], *zz[3];
static TL tTop, tTime, tDate, tStatus, tWhisper, tMain, tSmall, tLeg[3];
static lv_timer_t* anim = nullptr;
static Mode cur = M_IDLE;
static bool night = false, warnOn = false, dayLine = false;
static void (*touchCb)() = nullptr;
static uint32_t modeMs = 0, conLastMs = 0;
static int starCount = 0, conN = 0, nOrbit = 0;
static float starPhase[N_STARS], starDur[N_STARS], conLevel = 0, orbitAng[N_ORBIT];
static lv_point_t conPts[N_CON], shootPts[2][2];
static lv_color_t shadowCol;
static uint32_t rndState = 12345;
static float rnd01() { rndState = (rndState * 9301 + 49297) % 233280; return rndState / 233280.0f; }

// ---------------------------------------------------------------- small helpers
static void hide(lv_obj_t* o) { lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
static void unhide(lv_obj_t* o) { lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); }
static lv_opa_t clampOpa(int v) { return (lv_opa_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
// Fade only the pixels of each kind of object. The whole-object "opa" style draws through a layer, and with
// this display setup (LV_COLOR_SCREEN_TRANSP 0) that layer shows up as a pale box.
static void opa(lv_obj_t* o, int v) { lv_obj_set_style_img_opa(o, clampOpa(v), 0); }              // pictures
static void lineOpa(lv_obj_t* o, int v) { lv_obj_set_style_line_opa(o, clampOpa(v), 0); }

static lv_obj_t* img() {
  lv_obj_t* o = lv_img_create(scr);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  hide(o);
  return o;
}
// put a picture so that its box (as drawn on the canvas) starts at bx, by
static void place(lv_obj_t* o, const lv_img_dsc_t* d, int bx, int by, int ox, int oy) {
  lv_img_set_src(o, d); lv_obj_set_pos(o, bx + ox, by + oy); opa(o, 255); unhide(o);
}
static void centerAt(lv_obj_t* o, const lv_img_dsc_t* d, int cx, int cy) {
  lv_img_set_src(o, d); lv_obj_set_pos(o, cx - d->header.w / 2, cy - d->header.h / 2); unhide(o);
}
static TL mk(const lv_font_t* f) {
  TL t; t.s = lv_label_create(scr); t.f = lv_label_create(scr);
  lv_obj_t* both[2] = { t.s, t.f };
  for (lv_obj_t* o : both) {
    lv_obj_set_width(o, 412); lv_obj_set_style_text_align(o, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(o, f, 0); lv_label_set_text(o, ""); hide(o);
  }
  lv_obj_set_style_text_opa(t.s, 200, 0);
  return t;
}
static void topa(TL& t, int v);
static void tset(TL& t, const char* s) { lv_label_set_text(t.s, s); lv_label_set_text(t.f, s); }
static void tshow(TL& t, const char* s, int cy, lv_color_t c, int dx = 0) {
  if (s) tset(t, s);
  const lv_font_t* f = lv_obj_get_style_text_font(t.f, 0);
  int y = cy - lv_font_get_line_height(f) / 2;
  lv_obj_set_pos(t.f, dx, y); lv_obj_set_pos(t.s, dx, y + 2);
  lv_obj_set_style_text_color(t.f, c, 0); lv_obj_set_style_text_color(t.s, shadowCol, 0);
  topa(t, 255); unhide(t.f); unhide(t.s);
}
static void thide(TL& t) { hide(t.f); hide(t.s); }
static void tfont(TL& t, const lv_font_t* f) { lv_obj_set_style_text_font(t.f, f, 0); lv_obj_set_style_text_font(t.s, f, 0); }
static void topa(TL& t, int v) { lv_obj_set_style_text_opa(t.f, clampOpa(v), 0); lv_obj_set_style_text_opa(t.s, clampOpa(v * 200 / 255), 0); }
static int textW(const char* s, const lv_font_t* f) { lv_point_t p; lv_txt_get_size(&p, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); return p.x; }

static void rimShow(lv_color_t c, int permille) {
  lv_obj_set_style_arc_color(rim, c, LV_PART_INDICATOR);
  lv_arc_set_value(rim, permille < 4 ? 4 : permille > 1000 ? 1000 : permille);
  lv_obj_set_style_arc_opa(rim, LV_OPA_COVER, LV_PART_INDICATOR); unhide(rim);
}

// ---------------------------------------------------------------- sky: stars around the rim
static void starField(int count, int clear, uint32_t seed) {
  rndState = seed * 7919 + 17;
  float px[N_STARS], py[N_STARS];
  int n = 0, tries = 0;
  while (n < count && n < N_STARS && tries < 500) {
    tries++;
    float a = rnd01() * 6.2832f, r = clear + rnd01() * (182 - clear);
    float x = 206 + r * cosf(a), y = 206 + r * sinf(a);
    bool ok = !(y > 284 && y < 374 && fabsf(x - 206) < 140) && !(y > 60 && y < 122 && fabsf(x - 206) < 115);   // keep words clear
    for (int k = 0; k < n; k++) if (hypotf(px[k] - x, py[k] - y) < 32) ok = false;
    if (!ok) continue;
    float big = rnd01() * rnd01();
    const lv_img_dsc_t* d = rnd01() < 0.3f ? (big > 0.3f ? &art_star8_l : &art_star8_m)
                                           : (big > 0.45f ? &art_star4_l : big > 0.15f ? &art_star4_m : &art_star4_s);
    centerAt(stars[n], d, (int)x, (int)y);
    px[n] = x; py[n] = y; starPhase[n] = rnd01(); starDur[n] = 2.4f + rnd01() * 2.4f;
    n++;
  }
  for (int k = n; k < N_STARS; k++) hide(stars[k]);
  starCount = n;
}

// ---------------------------------------------------------------- the constellation the voice draws
static void conReset() {
  conN = 0; conLevel = 0;
  for (int i = 0; i < N_CON; i++) hide(conStar[i]);
  hide(conLine);
}
static void conAdd(float loud) {                                    // loud 0..1: louder = further out and bigger
  if (conN >= N_CON) return;
  if (loud > 1) loud = 1;
  float t = conN / (float)(N_CON - 1);
  float ang = (-120.0f + 240.0f * t + (rnd01() - 0.5f) * 12.0f) * 3.14159f / 180.0f;
  float rad = 118 + 61 * loud;
  int x = 206 + (int)(rad * sinf(ang)), y = 206 - (int)(rad * cosf(ang));
  const lv_img_dsc_t* d = loud > 0.66f ? &art_star4_l : loud > 0.33f ? &art_star4_m : &art_star4_s;
  centerAt(conStar[conN], d, x, y); opa(conStar[conN], 255);
  conPts[conN].x = x; conPts[conN].y = y;
  conN++;
  if (conN >= 2) { lv_line_set_points(conLine, conPts, conN); unhide(conLine); }
}

// ---------------------------------------------------------------- day summary: one orbit per thought
static void orbits() {
  int n[3] = { g_day.thoughts, g_day.tasks, g_day.ideas };
  int total = n[0] + n[1] + n[2];
  nOrbit = total > N_ORBIT ? N_ORBIT : total;
  int left[3] = { n[0], n[1], n[2] };
  const lv_img_dsc_t* pic[3] = { &art_star4_m, &art_sym_sun, &art_sym_moon };
  rndState = 4;
  for (int i = 0; i < N_ORBIT; i++) {
    if (i >= nOrbit) { hide(ring[i]); hide(sym[i]); continue; }
    int k = i % 3, guard = 0;                                       // take the types in turn while they last
    while (left[k] == 0 && guard++ < 3) k = (k + 1) % 3;
    left[k]--;
    int r = nOrbit <= 7 ? 64 + 17 * i : 64 + 102 * i / (nOrbit - 1);
    lv_obj_set_size(ring[i], 2 * r, 2 * r); lv_obj_set_pos(ring[i], 206 - r, 206 - r); unhide(ring[i]);
    lv_img_set_src(sym[i], pic[k]); unhide(sym[i]);
    lv_obj_set_user_data(sym[i], (void*)(intptr_t)r);
    orbitAng[i] = rnd01() * 6.2832f;
  }
}

// ---------------------------------------------------------------- everything that moves, every 80 ms
static void animCb(lv_timer_t*) {
  uint32_t now = millis();
  float t = (now - modeMs) / 1000.0f;
  const float TAU = 6.2832f;

  for (int i = 0; i < starCount; i++)                                // twinkle
    opa(stars[i], cur == M_BYE ? (int)(255 - 200 * fminf(1, t / 2.5f)) : 150 + (int)(105 * (0.5f + 0.5f * sinf(TAU * (t / starDur[i] + starPhase[i])))));

  if (cur == M_IDLE) {
    if (!night) {
      bool blink = fmodf(t, 5.0f) > 4.85f;
      place(imgMain, blink ? &art_sun_calm_blink : &art_sun_calm, 154, 34, ART_SUN_CALM_X, ART_SUN_CALM_Y);
      float ph = TAU * t / 5.4f;                                     // the horse trots back and forth
      int dx = (int)(18 * sinf(ph)), dy = (int)(-3 * fabsf(sinf(2 * ph)));
      place(imgAux, ((now / 450) % 2) ? &art_horse_a : &art_horse_b, 160 + dx, 318 + dy, ART_HORSE_A_X, ART_HORSE_A_Y);
    } else {
      bool blink = fmodf(t, 6.0f) > 5.85f;
      int dy = (int)(3 * sinf(TAU * t / 8));
      place(imgMain, blink ? &art_moon_calm_blink : &art_moon_calm, 150, 22 + dy, ART_MOON_CALM_X, ART_MOON_CALM_Y);
    }
    for (int k = 0; k < (night ? 2 : 1); k++) {                      // shooting stars
      float period = night ? 6.0f : 7.0f, p = fmodf(t + k * 3.1f, period) / period;
      if (p < 0.78f) { hide(shoot[k]); continue; }
      float q = (p - 0.78f) / 0.22f;
      int x0 = (k ? 250 : 310) - (int)(260 * q), y0 = (k ? 50 : 96) + (int)(140 * q);
      shootPts[k][0].x = x0; shootPts[k][0].y = y0;
      shootPts[k][1].x = x0 + 62; shootPts[k][1].y = y0 - 33;
      lv_line_set_points(shoot[k], shootPts[k], 2);
      lineOpa(shoot[k], (int)(255 * (q < 0.2f ? q / 0.2f : 1 - (q - 0.2f) / 0.8f)));
      unhide(shoot[k]);
    }
    if (night && dayLine) for (int k = 0; k < 2; k++) opa(spark[k], 140 + (int)(115 * sinf(TAU * (t / 1.6f + k * 0.5f))));
  } else if (cur == M_REC) {
    float lv = rec_level();
    conLevel = lv > conLevel ? lv : conLevel * 0.82f;
    int f = conLevel < 22 ? 0 : conLevel < 55 ? 1 : 2;               // the hare's ears follow the voice
    const lv_img_dsc_t* ears[3] = { &art_hare_ears0, &art_hare_ears1, &art_hare_ears2 };
    const int ex[3] = { ART_HARE_EARS0_X, ART_HARE_EARS1_X, ART_HARE_EARS2_X }, ey[3] = { ART_HARE_EARS0_Y, ART_HARE_EARS1_Y, ART_HARE_EARS2_Y };
    place(imgBack, ears[f], 118, 108, ex[f], ey[f]);
    if (lv > 30 && now - conLastMs > 650) { conAdd(lv / 90.0f); conLastMs = now; }      // a new star on each loud word
    else if (now - conLastMs > 3000) { conAdd(0.15f); conLastMs = now; }
    lv_obj_set_style_bg_opa(gem, clampOpa(140 + (int)(115 * sinf(TAU * t / 1.2f))), 0);
    if (!warnOn) {
      int w = ((int)(t / 3)) % 4;
      float p = fmodf(t, 3.0f) / 3.0f;
      tset(tWhisper, WHISPER_REC[w]);
      topa(tWhisper, (int)(255 * (p < 0.15f ? p / 0.15f : p > 0.85f ? (1 - p) / 0.15f : 1)));
    } else lv_obj_set_style_arc_opa(rim, clampOpa(140 + (int)(115 * sinf(TAU * t / 0.8f))), LV_PART_INDICATOR);
  } else if (cur == M_SAVED) {
    float p = 0.5f + 0.5f * sinf(TAU * t / 1.8f);                    // the fox leaps for the star
    place(imgMain, &art_fox, 92 - 16 + (int)(20 * p), 124 + 14 - (int)(20 * p), ART_FOX_X, ART_FOX_Y);
    opa(spark[2], 150 + (int)(105 * sinf(TAU * t / 1.6f)));
    for (int k = 0; k < 2; k++) opa(spark[k], 130 + (int)(125 * sinf(TAU * (t / 1.6f + k * 0.5f))));
    int g = 200 + (int)(55 * sinf(TAU * t / 2.6f));
    for (int i = 0; i < conN; i++) opa(conStar[i], g);
  } else if (cur == M_SEND) {
    int dx = (int)(4 * sinf(TAU * t / 2.8f)), dy = (int)(7 * sinf(TAU * t / 2.8f + 1.2f));
    place(imgMain, ((now / 210) % 2) ? &art_swallow_a : &art_swallow_b, 110 + dx, 115 + dy, ART_SWALLOW_A_X, ART_SWALLOW_A_Y);
    const int sx[3] = { 146, 156, 138 }, sy[3] = { 202, 192, 212 };
    for (int k = 0; k < 3; k++) {                                    // a sparkly trail behind the tail
      float q = fmodf(t + k * 0.6f, 1.8f) / 1.8f;
      centerAt(spark[k], &art_star4_s, sx[k] - (int)(46 * q) + dx, sy[k] + (int)(30 * q) + dy);
      opa(spark[k], (int)(230 * (1 - q)));
    }
  } else if (cur == M_DAY) {
    for (int i = 0; i < nOrbit; i++) {                               // each thought on its own orbit
      int r = (int)(intptr_t)lv_obj_get_user_data(sym[i]);
      float a = orbitAng[i] + (i % 2 ? -1 : 1) * TAU * t / (36 + i * 14);
      const lv_img_dsc_t* d = (const lv_img_dsc_t*)lv_img_get_src(sym[i]);
      lv_obj_set_pos(sym[i], 206 + (int)(r * cosf(a)) - d->header.w / 2, 206 + (int)(r * sinf(a)) - d->header.h / 2);
    }
  } else if (cur == M_LOW) {
    int dy = (int)(4 * sinf(TAU * t / 6));
    place(imgMain, &art_moon_sleepy, 122, 46 + dy, ART_MOON_SLEEPY_X, ART_MOON_SLEEPY_Y);
    const int zx[3] = { 264, 276, 270 }, zy[3] = { 96, 84, 104 };
    for (int k = 0; k < 3; k++) {                                    // z z z
      float q = fmodf(t + k * 1.2f, 3.6f) / 3.6f;
      lv_obj_set_pos(zz[k], zx[k] + (int)(22 * q), zy[k] - (int)(46 * q));
      lv_obj_set_style_text_opa(zz[k], clampOpa((int)(255 * (q < 0.25f ? q / 0.25f : (1 - q) / 0.75f))), 0);
    }
    lv_obj_set_style_arc_opa(rim, clampOpa(120 + (int)(135 * (0.5f + 0.5f * sinf(TAU * t / 2.4f)))), LV_PART_INDICATOR);
  } else if (cur == M_NOCARD) {
    int dx = (int)(5 * sinf(TAU * t / 1.8f)), dy = (int)(-3 * fabsf(sinf(TAU * t / 1.8f)));
    place(imgMain, &art_card, 167 + dx, 104 + dy, ART_CARD_X, ART_CARD_Y);
  } else if (cur == M_BYE) {
    float q = fminf(1, t / 2.5f);
    place(imgMain, &art_moon_sleepy, 126, 47 + (int)(36 * q), ART_MOON_SLEEPY_X, ART_MOON_SLEEPY_Y);
    opa(imgMain, 255 - (int)(190 * q));
  }
}

// ---------------------------------------------------------------- set-up
static void onPress(lv_event_t*) { if (touchCb) touchCb(); }
void ui_set_touch_cb(void (*cb)()) { touchCb = cb; }

void ui_init() {
  scr = lv_scr_act();
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(scr, onPress, LV_EVENT_PRESSED, NULL);

  bg = img(); lv_img_set_src(bg, &art_bg_sage); lv_obj_set_pos(bg, 0, 0); unhide(bg);
  for (int i = 0; i < N_STARS; i++) stars[i] = img();

  rim = lv_arc_create(scr);                                          // progress on the brass rim
  lv_obj_set_size(rim, 411, 411); lv_obj_center(rim);
  lv_arc_set_rotation(rim, 270); lv_arc_set_bg_angles(rim, 0, 360); lv_arc_set_range(rim, 0, 1000);
  lv_obj_remove_style(rim, NULL, LV_PART_KNOB); lv_obj_clear_flag(rim, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(rim, LV_OPA_TRANSP, 0); lv_obj_set_style_pad_all(rim, 0, 0);
  lv_obj_set_style_arc_opa(rim, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(rim, 4, LV_PART_INDICATOR); lv_obj_set_style_arc_rounded(rim, true, LV_PART_INDICATOR);
  hide(rim);

  for (int i = 0; i < N_ORBIT; i++) {
    ring[i] = lv_obj_create(scr); lv_obj_remove_style_all(ring[i]);
    lv_obj_set_style_radius(ring[i], LV_RADIUS_CIRCLE, 0); lv_obj_set_style_border_width(ring[i], 1, 0);
    lv_obj_set_style_border_color(ring[i], lv_color_hex(0xE2C779), 0); lv_obj_set_style_border_opa(ring[i], 110, 0);
    lv_obj_clear_flag(ring[i], LV_OBJ_FLAG_CLICKABLE); hide(ring[i]);
  }
  for (int i = 0; i < N_ORBIT; i++) sym[i] = img();

  conLine = lv_line_create(scr);
  lv_obj_set_pos(conLine, 0, 0);
  lv_obj_set_style_line_width(conLine, 2, 0); lv_obj_set_style_line_color(conLine, C_LINE, 0);
  lv_obj_set_style_line_opa(conLine, 220, 0); lv_obj_set_style_line_rounded(conLine, true, 0);
  hide(conLine);
  for (int i = 0; i < N_CON; i++) conStar[i] = img();
  for (int k = 0; k < 2; k++) {
    shoot[k] = lv_line_create(scr); lv_obj_set_pos(shoot[k], 0, 0);
    lv_obj_set_style_line_width(shoot[k], 2, 0); lv_obj_set_style_line_color(shoot[k], lv_color_hex(0xFFF6D2), 0);
    lv_obj_set_style_line_rounded(shoot[k], true, 0); hide(shoot[k]);
  }

  imgBack = img(); imgMain = img(); imgAux = img();
  for (int k = 0; k < 3; k++) spark[k] = img();

  gem = lv_obj_create(scr); lv_obj_remove_style_all(gem);                         // the ruby REC dot
  lv_obj_set_size(gem, 11, 11); lv_obj_set_style_radius(gem, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(gem, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(gem, C_RUBY, 0);
  lv_obj_set_style_border_width(gem, 1, 0); lv_obj_set_style_border_color(gem, lv_color_hex(0xE2C06A), 0);
  lv_obj_clear_flag(gem, LV_OBJ_FLAG_CLICKABLE); hide(gem);

  tTop = mk(&tol_doto_19); tTime = mk(&tol_doto_72); tDate = mk(&tol_doto_19); tStatus = mk(&tol_doto_15);
  tWhisper = mk(&tol_doto_19); tMain = mk(&tol_doto_21); tSmall = mk(&tol_doto_15);
  for (int k = 0; k < 3; k++) {
    tLeg[k] = mk(&tol_doto_15); lv_obj_set_width(tLeg[k].f, LV_SIZE_CONTENT); lv_obj_set_width(tLeg[k].s, LV_SIZE_CONTENT);
    legIcon[k] = img();
    zz[k] = lv_label_create(scr); lv_obj_set_style_text_font(zz[k], &tol_doto_21, 0);
    lv_obj_set_style_text_color(zz[k], C_GOLD, 0); lv_label_set_text(zz[k], "z"); hide(zz[k]);
  }

  anim = lv_timer_create(animCb, 80, NULL);
  ui_show(M_IDLE);
}

void ui_active(bool on) { if (!anim) return; if (on) lv_timer_resume(anim); else lv_timer_pause(anim); }
void ui_warn() { warnOn = true; if (cur == M_REC) tshow(tWhisper, "10 seconds left", 281, C_GOLD); }

static bool isNight() { struct tm t; return local_now(&t) && (t.tm_hour >= 18 || t.tm_hour < 6); }
static bool dayIsReady() {
  struct tm t; char today[11];
  if (!g_day.valid || !local_now(&t)) return false;
  strftime(today, sizeof(today), "%Y-%m-%d", &t);
  return !strcmp(today, g_day.date);
}

void ui_show(Mode m) {
  Mode prev = cur;
  cur = m; modeMs = millis();
  night = (m == M_IDLE && isNight());
  bool burg = night || m == M_DAY || m == M_LOW || m == M_BYE;
  lv_img_set_src(bg, burg ? &art_bg_burg : &art_bg_sage);
  shadowCol = burg ? C_SH_BURG : C_SH_SAGE;

  hide(rim); hide(gem); hide(imgBack); hide(imgMain); hide(imgAux);
  for (int k = 0; k < 2; k++) hide(shoot[k]);
  for (int k = 0; k < 3; k++) { hide(spark[k]); hide(zz[k]); hide(legIcon[k]); thide(tLeg[k]); }
  for (int i = 0; i < N_ORBIT; i++) { hide(ring[i]); hide(sym[i]); }
  TL* all[] = { &tTop, &tTime, &tDate, &tStatus, &tWhisper, &tMain, &tSmall };
  for (TL* t : all) thide(*t);
  tfont(tTop, m == M_REC ? &tol_doto_15 : m == M_DAY ? &tol_doto_21 : &tol_doto_19);
  bool keepCon = (m == M_SAVED && prev == M_REC);
  if (!keepCon) conReset();

  switch (m) {
    case M_IDLE:
      starField(night ? 17 : 13, night ? 135 : 140, night ? 8 : 3);
      tshow(tTime, NULL, 182, C_GOLD); tshow(tDate, NULL, 237, C_CREAM);
      tshow(tMain, "press twice to talk", 298, C_GOLD);
      dayLine = night && dayIsReady();
      if (dayLine) {
        const char* s = "your day is ready";
        tshow(tStatus, s, 262, C_GOLD);
        int w = textW(s, &tol_doto_15);
        centerAt(spark[0], &art_star4_s, 206 - w / 2 - 12, 262); centerAt(spark[1], &art_star4_s, 206 + w / 2 + 12, 262);
      } else tshow(tStatus, NULL, 260, C_MUTED);
      break;
    case M_REC:
      warnOn = false;
      starField(6, 168, 5);
      place(imgMain, &art_hare_body, 118, 108, ART_HARE_BODY_X, ART_HARE_BODY_Y);
      place(imgBack, &art_hare_ears1, 118, 108, ART_HARE_EARS1_X, ART_HARE_EARS1_Y);
      conLastMs = millis(); rndState = millis();
      tshow(tWhisper, WHISPER_REC[0], 281, C_CREAM);
      tshow(tMain, "recording a thought", 320, C_GOLD);
      tshow(tSmall, "press to stop", 357, C_MUTED);
      rimShow(C_RUBY, 0);
      break;
    case M_SAVED:
      starField(6, 168, 5);
      if (conN == 0) { rndState = 7; for (int i = 0; i < 7; i++) conAdd(rnd01()); }
      { const char* s = "caught it"; tshow(tTop, s, 103, C_GOLD);
        int w = textW(s, &tol_doto_19);
        centerAt(spark[0], &art_star4_s, 206 - w / 2 - 14, 103); centerAt(spark[1], &art_star4_s, 206 + w / 2 + 14, 103); }
      centerAt(spark[2], &art_star4_l, 303, 163);
      tshow(tWhisper, "a new star in your sky", 279, C_CREAM);
      tshow(tMain, "thought saved", 320, C_GOLD);
      tshow(tSmall, NULL, 357, C_MUTED);
      break;
    case M_SEND:
      starField(12, 150, 11);
      tshow(tWhisper, "off to the sky", 81, C_CREAM);
      tshow(tMain, "sending", 320, C_GOLD);
      tshow(tSmall, NULL, 357, C_MUTED);
      rimShow(C_BRIGHT, 0);
      break;
    case M_DAY: {
      starField(5, 176, 7);
      place(imgMain, &art_sun_happy, 150, 150, ART_SUN_HAPPY_X, ART_SUN_HAPPY_Y);
      orbits();
      tshow(tTop, "TODAY", 35, C_GOLD);
      int total = g_day.thoughts + g_day.tasks + g_day.ideas;
      tshow(tWhisper, total ? "a full sky today" : "a quiet day", 275, C_CREAM);
      const lv_img_dsc_t* ic[3] = { &art_star4_m, &art_sym_sun, &art_sym_moon };
      int v[3] = { g_day.thoughts, g_day.tasks, g_day.ideas };
      const char* one[3] = { "thought", "task", "idea" };
      const char* many[3] = { "thoughts", "tasks", "ideas" };
      static char buf[3][20];
      int wsum = 0, wk[3];
      for (int k = 0; k < 3; k++) {
        snprintf(buf[k], sizeof(buf[k]), "%d %s", v[k], v[k] == 1 ? one[k] : many[k]);
        wk[k] = ic[k]->header.w + 5 + textW(buf[k], &tol_doto_15);
        wsum += wk[k];
      }
      int x = 206 - (wsum + 2 * 14) / 2;
      for (int k = 0; k < 3; k++) {
        lv_img_set_src(legIcon[k], ic[k]); lv_obj_set_pos(legIcon[k], x, 319 - ic[k]->header.h / 2); unhide(legIcon[k]);
        tset(tLeg[k], buf[k]);
        int y = 319 - lv_font_get_line_height(&tol_doto_15) / 2, tx = x + ic[k]->header.w + 5;
        lv_obj_set_pos(tLeg[k].f, tx, y); lv_obj_set_pos(tLeg[k].s, tx, y + 2);
        lv_obj_set_style_text_color(tLeg[k].f, C_CREAM, 0); lv_obj_set_style_text_color(tLeg[k].s, shadowCol, 0);
        unhide(tLeg[k].f); unhide(tLeg[k].s);
        x += wk[k] + 14;
      }
      break; }
    case M_LOW:
      starField(10, 160, 12);
      for (int k = 0; k < 3; k++) unhide(zz[k]);
      tshow(tWhisper, "I'm getting sleepy...", 251, C_CREAM);
      tshow(tMain, "charge me", 312, C_GOLD);
      tshow(tSmall, NULL, 349, C_EMBER);
      rimShow(C_EMBER, 0);
      break;
    case M_NOCARD:
      starField(12, 150, 9);
      tshow(tWhisper, "where did it go?", 244, C_CREAM);
      tshow(tMain, "no microSD card", 312, C_GOLD);
      tshow(tSmall, "check the card slot", 349, C_MUTED);
      break;
    case M_BYE:
      starField(18, 130, 14);
      tshow(tWhisper, "sweet dreams", 245, C_CREAM);
      tshow(tMain, "see you", 312, C_GOLD);
      break;
  }
  animCb(nullptr);
  ui_tick();
}

// ---------------------------------------------------------------- numbers that change (every 250 ms from loop)
void ui_tick() {
  char buf[48];
  if (cur == M_IDLE) {
    struct tm t;
    if (!local_now(&t)) { tset(tTime, "--:--"); tset(tDate, "the clock is waiting for Wi-Fi"); }
    else {
      strftime(buf, sizeof(buf), "%H:%M", &t); tset(tTime, buf);
      char wd[12], mo[12]; strftime(wd, sizeof(wd), "%A", &t); strftime(mo, sizeof(mo), "%B", &t);
      snprintf(buf, sizeof(buf), "%s, %d %s", wd, t.tm_mday, mo); tset(tDate, buf);
    }
    if (!dayLine) {
      int q = up_queue_count(), p = pw_percent();
      if (q > 0) snprintf(buf, sizeof(buf), "%d waiting \xC2\xB7 %d%%", q, p); else snprintf(buf, sizeof(buf), "%d%%", p);
      tset(tStatus, buf);
    }
  } else if (cur == M_REC) {
    uint32_t s = rec_ms() / 1000;
    snprintf(buf, sizeof(buf), "REC %lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    int w = textW(buf, &tol_doto_15), total = 11 + 7 + w, gx = 206 - total / 2;
    lv_obj_set_pos(gem, gx, 98 - 5); unhide(gem);
    tshow(tTop, buf, 98, C_CREAM, gx + 18 + w / 2 - 206);
    rimShow(C_RUBY, (int)(rec_ms() / TOL_MAX_REC_S));
  } else if (cur == M_SAVED) {
    int q = up_queue_count();
    if (q > 0) snprintf(buf, sizeof(buf), "%d waiting", q); else snprintf(buf, sizeof(buf), "waits for Wi-Fi");
    tset(tSmall, buf);
  } else if (cur == M_SEND) {
    int t = g_sendTotal > 0 ? g_sendTotal : 1, d = g_sendDone;
    snprintf(buf, sizeof(buf), "%d of %d", d + 1 > t ? t : d + 1, t); tset(tSmall, buf);
    rimShow(C_BRIGHT, d * 1000 / t);
  } else if (cur == M_LOW) {
    int p = pw_percent(); snprintf(buf, sizeof(buf), "%d%%", p); tset(tSmall, buf);
    lv_arc_set_value(rim, p * 10 < 4 ? 4 : p * 10);
  }
}
