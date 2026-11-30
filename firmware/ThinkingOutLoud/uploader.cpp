// Sends recordings from /queue to Google Apps Script and fetches the evening summary.
// v1.2, 27.11.2026: the Serial Monitor shows what Wi-Fi the pendant sees and why it could not connect.
// v1.3, 27.11.2026: prints free internal memory before sending (HTTPS needs some; see LVGL_BUF_LEN).
// Wi-Fi is on only while it works. A file is deleted from the card only after the script answers {"ok":true}.
#include "app.h"
#include "config.h"
#include "secrets.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "SD_MMC.h"
#include "mbedtls/base64.h"
#include <vector>
#include "esp_heap_caps.h"
#include <algorithm>

static volatile bool kick = false, busy = false, timeKick = false;
static volatile uint32_t lastSync = 0;          // v1.4: millis() of the last good NTP sync
static volatile uint32_t lastTry = 0, lastSumTry = 0;
static char sumDate[11] = "";
static volatile int qCount = 0;            // files waiting on the card (kept here so loop() never has to scan the card)

// ---------------------------------------------------------------- base64 stream over a file on the card
// Apps Script receives text reliably, so the WAV goes as base64 (one third bigger), encoded on the fly.
class B64File : public Stream {
  File& f; size_t rawLeft, encLeft; uint8_t ob[4 * 256 + 4]; size_t oLen = 0, oPos = 0;
  void fill() {
    uint8_t ib[3 * 256]; size_t got = f.read(ib, rawLeft < sizeof(ib) ? rawLeft : sizeof(ib));
    rawLeft = got ? rawLeft - got : 0; size_t olen = 0;
    mbedtls_base64_encode(ob, sizeof(ob), &olen, ib, got); oLen = olen; oPos = 0;
  }
 public:
  explicit B64File(File& file) : f(file) { rawLeft = f.size(); encLeft = encLen(rawLeft); }
  static size_t encLen(size_t n) { return 4 * ((n + 2) / 3); }
  int available() override { return encLeft > 0x7fffffff ? 0x7fffffff : (int)encLeft; }
  int read() override { if (oPos >= oLen) { if (!rawLeft) return -1; fill(); } if (oPos >= oLen) return -1; encLeft--; return ob[oPos++]; }
  int peek() override { if (oPos >= oLen) { if (!rawLeft) return -1; fill(); } return oPos < oLen ? ob[oPos] : -1; }
  size_t readBytes(char* buf, size_t len) override {
    size_t k = 0;
    while (k < len) {
      if (oPos >= oLen) { if (!rawLeft) break; fill(); if (!oLen) break; }
      size_t c = len - k < oLen - oPos ? len - k : oLen - oPos;
      memcpy(buf + k, ob + oPos, c); oPos += c; k += c; encLeft -= c;
    }
    return k;
  }
  size_t write(uint8_t) override { return 0; }
  void flush() override {}
};

// ---------------------------------------------------------------- tiny JSON readers (answers are small and flat)
static int jsonInt(const String& b, const char* key) {
  String k = String("\"") + key + "\":"; int i = b.indexOf(k); return i < 0 ? 0 : b.substring(i + k.length()).toInt();
}
static void jsonStr(const String& b, const char* key, char* out, size_t n) {
  String k = String("\"") + key + "\":\""; int i = b.indexOf(k); size_t o = 0; out[0] = 0;
  if (i < 0) return;
  for (int p = i + k.length(); p < (int)b.length() && o + 1 < n; p++) {
    char c = b[p];
    if (c == '"') break;
    if (c == '\\' && p + 1 < (int)b.length()) { char d = b[++p]; c = d == 'n' ? ' ' : d; }
    out[o++] = c;
  }
  out[o] = 0;
}

// ---------------------------------------------------------------- Wi-Fi
static const char* authName(wifi_auth_mode_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return "open";
    case WIFI_AUTH_WEP: return "WEP (too old)";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "other";
  }
}
static const char* statusName(wl_status_t s) {
  switch (s) {
    case WL_CONNECTED: return "connected";
    case WL_NO_SSID_AVAIL: return "network not found";
    case WL_CONNECT_FAILED: return "connect failed: wrong password?";
    case WL_CONNECTION_LOST: return "connection lost";
    case WL_DISCONNECTED: return "not let in: wrong password or the router refused";
    case WL_IDLE_STATUS: return "still trying";
    default: return "unknown status";
  }
}

static bool wifiOn() {
  const char* ss[2] = { WIFI_SSID_1, WIFI_SSID_2 };
  const char* pw[2] = { WIFI_PASS_1, WIFI_PASS_2 };
  WiFi.mode(WIFI_STA);
  int found = WiFi.scanNetworks();                 // a 2-second look first: no long tries when nothing is around
  Serial.printf("wifi: I can see %d networks (2.4 GHz only)\n", found);
  for (int i = 0; i < found && i < 12; i++)
    Serial.printf("wifi:   \"%s\"  %d dBm  %s\n", WiFi.SSID(i).c_str(), (int)WiFi.RSSI(i), authName(WiFi.encryptionType(i)));
  for (int s = 0; s < 2; s++) {
    if (!strlen(ss[s])) continue;
    int idx = -1;
    for (int i = 0; i < found; i++) if (WiFi.SSID(i) == ss[s]) { idx = i; break; }
    if (idx < 0) { Serial.printf("wifi: \"%s\" from secrets.h is not in the list: check the exact name, or it is 5 GHz only\n", ss[s]); continue; }
    Serial.printf("wifi: joining \"%s\" (%d dBm, %s)\n", ss[s], (int)WiFi.RSSI(idx), authName(WiFi.encryptionType(idx)));
    WiFi.begin(ss[s], pw[s]);
    for (int i = 0; i < 60 && WiFi.status() != WL_CONNECTED; i++) delay(200);
    wl_status_t st = WiFi.status();
    Serial.printf("wifi: \"%s\": %s\n", ss[s], statusName(st));
    if (st == WL_CONNECTED) { Serial.printf("wifi: online, IP %s\n", WiFi.localIP().toString().c_str()); WiFi.scanDelete(); return true; }
    WiFi.disconnect(true);
  }
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
  Serial.println("wifi: no network joined, will try again in 15 min (or now, if you unplug and plug the cable)");
  return false;
}
static void wifiOff() { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }

static void syncTime() {
  configTzTime(TOL_TIMEZONE, "pool.ntp.org", "time.google.com");
  struct tm t;
  if (getLocalTime(&t, 8000)) { time_to_rtc(); lastSync = millis(); Serial.println("clock: set from the internet"); }
}

// ---------------------------------------------------------------- queue
static std::vector<String> queueFiles() {
  std::vector<String> v;
  File d = SD_MMC.open("/queue");
  if (!d) return v;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = f.name();
    if (!f.isDirectory() && n.endsWith(".wav") && !n.startsWith(".")) v.push_back(n);   // skip the Mac's hidden "._" files
  }
  std::sort(v.begin(), v.end());
  return v;
}
int up_queue_count() { return qCount; }
void up_note_new() { qCount = qCount + 1; }

static bool postFile(const String& name) {
  String path = "/queue/" + name;
  File f = SD_MMC.open(path, FILE_READ);
  if (!f) return false;
  size_t raw = f.size();
  if (raw <= 44) { f.close(); SD_MMC.remove(path); return true; }
  uint32_t secs = (raw - 44) / (TOL_SAMPLE_RATE * 2);
  String url = String(APPS_URL) + "?action=audio&secret=" + SHARED_SECRET + "&name=" + name + "&sec=" + secs +
               "&bat=" + pw_percent() + "&lang=" + (TOL_LANG_RU ? "ru" : "en");
  WiFiClientSecure cl; cl.setInsecure();           // see README: pin Google's root certificate for extra safety
  HTTPClient http;
  http.setTimeout(60000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(cl, url)) { f.close(); return false; }
  http.addHeader("Content-Type", "text/plain");
  const char* keys[] = { "Location" };
  http.collectHeaders(keys, 1);
  B64File body(f);
  int code = http.sendRequest("POST", &body, B64File::encLen(raw));
  String answer;
  if (code == 301 || code == 302 || code == 303 || code == 307) {   // Apps Script runs doPost, then redirects to the answer
    String loc = http.header("Location"); http.end();
    WiFiClientSecure c2; c2.setInsecure(); HTTPClient g;
    if (g.begin(c2, loc)) { code = g.GET(); answer = g.getString(); g.end(); }
  } else { answer = http.getString(); http.end(); }
  f.close();
  bool ok = code == 200 && answer.indexOf("\"ok\":true") >= 0;
  Serial.printf("upload %s: HTTP %d %s\n", name.c_str(), code, answer.substring(0, 120).c_str());
  if (ok) SD_MMC.remove(path);
  return ok;
}

static bool fetchSummary() {
  String url = String(APPS_URL) + "?action=summary&secret=" + SHARED_SECRET + "&lang=" + (TOL_LANG_RU ? "ru" : "en");
  WiFiClientSecure cl; cl.setInsecure(); HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(cl, url)) return false;
  int code = http.GET(); String b = http.getString(); http.end();
  if (code != 200 || b.indexOf("\"ok\":true") < 0) return false;
  DaySummary d = {};
  jsonStr(b, "date", d.date, sizeof(d.date));
  d.thoughts = jsonInt(b, "thoughts"); d.tasks = jsonInt(b, "tasks"); d.ideas = jsonInt(b, "ideas"); d.questions = jsonInt(b, "questions");
  jsonStr(b, "line", d.line, sizeof(d.line));
  d.valid = true; g_day = d; g_dayNew = true;
  return true;
}

// ---------------------------------------------------------------- when to work
static bool summaryDue() {
  struct tm t; if (!local_now(&t) || t.tm_hour < TOL_SUMMARY_HOUR) return false;
  char today[11]; strftime(today, sizeof(today), "%Y-%m-%d", &t);
  if (!strcmp(today, sumDate)) return false;
  return lastSumTry == 0 || millis() - lastSumTry > TOL_RETRY_MIN * 60000UL;
}
bool up_due() {
  if (g_recording) return false;
  if (kick) return true;
  if (summaryDue()) return true;
  // v1.4: the clock. After a full power cut the board has no time, and once a day it is corrected.
  bool clockDue = timeKick || !time_valid() || lastSync == 0 || millis() - lastSync > 24UL * 3600000UL;
  if (clockDue && (lastTry == 0 || millis() - lastTry > TOL_RETRY_MIN * 60000UL || timeKick)) return true;
  if (lastTry != 0 && millis() - lastTry < TOL_RETRY_MIN * 60000UL) return false;
  return qCount > 0;
}
bool up_busy() { return busy; }
void up_kick() { kick = true; }
void up_time_kick() { timeKick = true; }

static void upLoop(void*) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (!up_due()) continue;
    bool wantSum = summaryDue();
    busy = true; kick = false; timeKick = false; lastTry = millis(); if (wantSum) lastSumTry = millis();
    if (wifiOn()) {
      syncTime();
      Serial.printf("mem: internal free %u, biggest DMA block %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
      std::vector<String> q = queueFiles();
      if (!q.empty()) {
        g_sendTotal = q.size(); g_sendDone = 0; g_sending = true;
        for (auto& n : q) { if (g_recording || !postFile(n)) break; g_sendDone = g_sendDone + 1; }
        g_sending = false;
      }
      qCount = (int)queueFiles().size();
      if (wantSum && fetchSummary()) { struct tm t; if (local_now(&t)) strftime(sumDate, sizeof(sumDate), "%Y-%m-%d", &t); }
      wifiOff();
    }
    busy = false;
  }
}

void up_start() { qCount = (int)queueFiles().size(); xTaskCreatePinnedToCore(upLoop, "upload", 12288, nullptr, 3, nullptr, 0); }
