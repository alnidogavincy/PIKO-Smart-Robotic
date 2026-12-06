/*
 * ============================================================================
 * PIKO V4.0 - SPOTIFY NOW PLAYING + TELEGRAM SMART IoT DESKTOP ROBOT
 * ESP32-C3 SuperMini + SH1106 128x64 OLED 1.3" + 2x TTP223 + DHT11
 * ============================================================================
 * WIRING PINOUT (ESP32-C3 SuperMini):
 *   OLED SH1106 : SDA -> GPIO 8, SCL -> GPIO 9
 *   TOUCH KIRI  : I/O -> GPIO 0
 *   TOUCH KANAN : I/O -> GPIO 1
 *   DHT11       : OUT -> GPIO 2
 *
 * FITUR BARU PIKO V4.0 (SEMUA FITUR V3.0 + SPOTIFY EDITION):
 *   1. SPOTIFY NOW PLAYING OTOMATIS DI OLED:
 *      - Saat kamu memutar lagu di Spotify (HP / Laptop), PIKO otomatis
 *        menampilkan layar pemutar musik lengkap: Piringan Vinyl Berputar,
 *        Equalizer 5-Bar Beranimasi, Judul & Artis Auto-Scroll (Marquee),
 *        serta Progress Bar & Durasi Live (01:24 / 03:45)!
 *      - Saat balik ke Wajah PIKO sementara lagu masih berputar, PIKO masuk
 *        mode "VIBING" (mata bergoyang mengikuti irama + not balok melayang)!
 *      - Di layar Spotify: 2x Tap Cepat = Next Lagu (khusus Spotify Premium),
 *        1x Tap = pindah halaman.
 *   2. TANPA LIBRARY TAMBAHAN (Zero ArduinoJson / Zero Spotify Library):
 *      - Menggunakan 1 FreeRTOS Background Task terpadu (Telegram + Spotify)
 *        dengan 1 koneksi TLS hemat RAM khusus ESP32-C3 SuperMini sehingga
 *        OLED tetap mulus 50 FPS tanpa patah-patah!
 *   3. TELEGRAM DASHBOARD V4.0:
 *      - Menampilkan lagu Spotify yang sedang diputar langsung di Dashboard
 *        Telegram + tombol kontrol [ 🎵 Spotify ] [ ⏯ Play/Pause ] [ ⏭ Next ]!
 *      - Bonus perintah "/lagu Judul - Artis" di Telegram untuk mencoba/demo
 *        tampilan pemutar musik di OLED kapan saja!
 * ============================================================================
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include "time.h"
#include <math.h>
#include "DHT.h"

// ========================= KONFIGURASI WIFI =================================
const char* WIFI_SSID     = "PULPIS";
const char* WIFI_PASSWORD = "bandaragung";

// ========================= KONFIGURASI TELEGRAM =============================
// Paste Bot Token dari @BotFather (boleh dibiarkan jika belum pakai Telegram)
const char* TELEGRAM_BOT_TOKEN = "ISI_BOT_TOKEN_KAMU_DISINI";
// Biarkan kosong "" agar otomatis terhubung saat kamu ketik /start di bot
const char* TELEGRAM_CHAT_ID   = "";

// ========================= KONFIGURASI SPOTIFY ==============================
// Isi 3 data di bawah dari Spotify Developer Dashboard + skrip get_spotify_token.ps1
const char* SPOTIFY_CLIENT_ID     = "ISI_CLIENT_ID_SPOTIFY";
const char* SPOTIFY_CLIENT_SECRET = "ISI_CLIENT_SECRET_SPOTIFY";
const char* SPOTIFY_REFRESH_TOKEN = "ISI_REFRESH_TOKEN_SPOTIFY";

// ========================= PIN DEFINITIONS ==================================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define SDA_PIN 8
#define SCL_PIN 9
#define TOUCH_0_PIN 0
#define TOUCH_1_PIN 1
#define DHT_PIN 2
#define DHT_TYPE DHT11

// ========================= HARDWARE OBJECTS =================================
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
DHT dht(DHT_PIN, DHT_TYPE);

// ========================= ENUMS & DATA STRUCTURES ==========================
enum SystemState {
  STATE_FACE,
  STATE_SPOTIFY,
  STATE_DASHBOARD,
  STATE_CLOCK,
  STATE_TELEGRAM,
  STATE_SLEEP
};

enum Mood {
  MOOD_NORMAL,
  MOOD_HAPPY,
  MOOD_PLEASED,
  MOOD_WINK_LOVE,
  MOOD_STARRY,
  MOOD_ANNOYED,
  MOOD_SLEEPY
};

enum FaceDirection {
  LOOK_CENTER,
  LOOK_LEFT,
  LOOK_RIGHT
};

enum SleepStage {
  SLEEP_DROWSY,
  SLEEP_CLOSING,
  SLEEPING,
  WAKE_OPENING,
  WAKE_AWAKENING
};

enum RemoteAction {
  ACT_NONE,
  ACT_LOVE,
  ACT_STAR,
  ACT_PLEASED,
  ACT_ANGRY,
  ACT_LOOK_LEFT,
  ACT_LOOK_RIGHT,
  ACT_TOGGLE_SLEEP,
  ACT_PAGE_FACE,
  ACT_PAGE_SPOTIFY,
  ACT_PAGE_DASH,
  ACT_PAGE_CLOCK,
  ACT_PAGE_TG,
  ACT_SHOW_MESSAGE
};

enum SpotifyCtrlCmd {
  SP_CMD_NONE,
  SP_CMD_TOGGLE_PLAY,
  SP_CMD_NEXT
};

struct Eye {
  float x, y, w, h;
  float targetX, targetY, targetW, targetH;
  float pupilX, pupilY, targetPupilX, targetPupilY;
  float velX, velY, velW, velH, pVelX, pVelY;
  float k = 0.20f, d = 0.64f, pk = 0.24f, pd = 0.58f;
  bool blinking = false;
  unsigned long lastBlink = 0, nextBlinkTime = 0;

  void init(float _x, float _y, float _w, float _h) {
    x = targetX = _x;
    y = targetY = _y;
    w = targetW = _w;
    h = targetH = _h;
    pupilX = targetPupilX = 0;
    pupilY = targetPupilY = 0;
    velX = velY = velW = velH = pVelX = pVelY = 0;
    nextBlinkTime = millis() + random(1500, 4000);
  }

  void update() {
    float ax = (targetX - x) * k, ay = (targetY - y) * k;
    float aw = (targetW - w) * k, ah = (targetH - h) * k;
    velX = (velX + ax) * d;
    velY = (velY + ay) * d;
    velW = (velW + aw) * d;
    velH = (velH + ah) * d;
    x += velX;
    y += velY;
    w += velW;
    h += velH;

    float pax = (targetPupilX - pupilX) * pk;
    float pay = (targetPupilY - pupilY) * pk;
    pVelX = (pVelX + pax) * pd;
    pVelY = (pVelY + pay) * pd;
    pupilX += pVelX;
    pupilY += pVelY;
  }
};

struct FloatingParticle {
  float x, y, speedY, phase;
  int size;
  bool active;
};

struct FloatingZ {
  float offset;
};

// ========================= GLOBAL VARIABLES =================================
SystemState currentState = STATE_FACE;
Mood currentMood = MOOD_NORMAL;
FaceDirection lookDirection = LOOK_CENTER;
SleepStage sleepStage = SLEEP_DROWSY;

const float LEFT_EYE_BASE_X = 24.0f;
const float RIGHT_EYE_BASE_X = 72.0f;
const float EYE_BASE_Y = 15.0f;

Eye leftEye, rightEye;
FloatingZ zList[3] = { {0.0f}, {0.33f}, {0.66f} };
FloatingParticle particles[5];

// DHT Data
float humidity = 0.0f;
float temperature = 0.0f;
bool dhtValid = false;
unsigned long lastDHTRead = 0;
const unsigned long DHT_INTERVAL = 4000;

// Timing & Animation Constants
const unsigned long FRAME_INTERVAL = 20;      // ~50 FPS
const unsigned long SLEEP_TIMEOUT = 65000;    // 65 detik tanpa sentuhan -> Tidur
const unsigned long TAP_COMBO_WINDOW = 380;
const unsigned long SWIPE_WINDOW = 1000;
const unsigned long HOLD_DURATION = 750;

unsigned long lastFrame = 0;
unsigned long lastInteraction = 0;
unsigned long reactionStart = 0;
unsigned long reactionDuration = 2800;
bool reactionActive = false;

unsigned long nextIdleAction = 0;
unsigned long lookResetTime = 0;

unsigned long sleepStart = 0;
bool wakingUp = false;

int transitionWipeY = 0;
bool inTransition = false;

// Smart Touch Auto-Calibration & Gesture State
int touch0Idle = LOW;
int touch1Idle = LOW;
unsigned long touch0HighStart = 0;
unsigned long touch1HighStart = 0;

bool previousTouch0 = false, previousTouch1 = false;
unsigned long pressStart0 = 0, pressStart1 = 0;
unsigned long holdStart = 0;
bool holdActive = false;
bool holdHandled = false;

int tapCount = 0;
int lastTappedPin = -1;
unsigned long lastTapTime = 0;

int swipeCount = 0;
int lastSwipedPin = -1;
unsigned long lastSwipeTime = 0;

// WiFi & Time
bool wifiConnected = false;
bool timeSynced = false;

// ========================= SHARED THREAD-SAFE STATE =========================
portMUX_TYPE netMux = portMUX_INITIALIZER_UNLOCKED;

// Telegram state
volatile RemoteAction pendingAction = ACT_NONE;
volatile bool pendingTouchPing = false;
volatile bool tgBotConfigured = false;
volatile bool tgBotOnline = false;
volatile bool tgChatPaired = false;
volatile bool overheatAlertEnabled = true;
volatile unsigned long totalTouchCount = 0;
volatile int tgRxCount = 0;
volatile int tgTxCount = 0;

// Sensor & status snapshot untuk network task
volatile float sharedTemp = 0.0f;
volatile float sharedHum = 0.0f;
volatile bool sharedDhtValid = false;
volatile int sharedState = 0;
volatile int sharedMood = 0;

char incomingPopupText[60] = "";
char lastTelegramPreview[24] = "Belum ada pesan";
String activeChatId = "";

// Spotify shared state
volatile bool spConfigured = false;
volatile bool spOnline = false;
volatile bool spHasTrack = false;
volatile bool spIsPlaying = false;
volatile bool spDemoMode = false;
volatile unsigned long spProgressMs = 0;
volatile unsigned long spDurationMs = 0;
volatile unsigned long spLastSyncMillis = 0;
volatile SpotifyCtrlCmd pendingSpCmd = SP_CMD_NONE;

char spTitle[64] = "";
char spArtist[48] = "";

// Lokal UI Spotify (diakses hanya oleh main loop)
char uiSpTitle[64] = "";
char uiSpArtist[48] = "";
char dismissedTrackTitle[64] = "";
bool prevSpPlayingUI = false;
unsigned long spPausedSince = 0;
unsigned long spTitleScrollStart = 0;
unsigned long spArtistScrollStart = 0;
float vinylAngle = 0.0f;
int eqLevels[5] = { 3, 6, 4, 7, 2 };
unsigned long lastEqUpdate = 0;

// Popup Pesan Masuk & Ping Overlay
bool showingPopup = false;
bool isPingPopup = false;
unsigned long popupStart = 0;
const unsigned long POPUP_DURATION = 5500;
char activePopupText[60] = "";

// ========================= FUNCTION PROTOTYPES ==============================
void setupDisplay();
void calibrateTouchSensors();
void setupEyes();
void initParticles();
void spawnParticles();
void updateAndDrawParticles();
void showCyberBootScreen();
void setupWiFiAnimated();
void showWakeupGreeting();

bool isBotTokenConfigured();
bool isSpotifyConfigured();
String encodeBase64(const String& input);
String sanitizeAscii(const String& raw);

void startNetworkTask();
void networkWorkerTask(void* parameter);

// Spotify API helpers
bool spotifyRefreshAccessToken(WiFiClientSecure& client, String& accessToken, unsigned long& tokenExpiryMs);
int skipJsonValue(const String& src, int pos);
int findKeyInObjectDepth1(const String& src, int objStart, const String& keyName);
void extractArtistsFromArray(const String& src, int arrStart, String& outArtists);
void pollSpotifyCurrentlyPlaying(WiFiClientSecure& client, String& accessToken, unsigned long& tokenExpiryMs);
void executeSpotifyControl(WiFiClientSecure& client, const String& accessToken, SpotifyCtrlCmd cmd);

// Telegram API helpers
String jsonEscape(const String& raw);
String htmlEscape(const String& raw);
String buildDashboardMessage();
String buildDashboardKeyboard();
bool tgSendOrEditDashboard(WiFiClientSecure& client, const String& chatId, long editMsgId);
bool tgSendText(WiFiClientSecure& client, const String& chatId, const String& htmlText, bool withKeyboard);
void tgAnswerCallback(WiFiClientSecure& client, const String& callbackId, const String& toastText);
String extractJsonString(const String& src, const String& key, int startPos);
String extractIdAfterKey(const String& src, const String& key, int startPos);
void queueActionToMain(RemoteAction act, const String& previewLabel);
void pollTelegramUpdates(WiFiClientSecure& client, long long& updateOffset);

void processRemoteAndSpotifyEvents();
void syncSharedState();

bool readCalibratedPin(int pin, int& idleLevel, unsigned long& stuckTimer);
void readTouch();
void registerShortTap(int pin);
void triggerMoodReaction(Mood mood, unsigned long durationMs);
void switchNextPage();

void readDHTData();
void updateFaceBehavior();
void setLook(FaceDirection direction);
void setMood(Mood mood);
void updateEyePhysics();
void updateBlink();

void drawCenteredText(const char* text, int y, int textSize);
void drawCenteredText(const char* text, int y, int textSize, uint16_t color);
void drawCornerBrackets(int x, int y, int w, int h, int len);
void drawWiFiIcon(int x, int y, int bars);
void drawPaperPlaneIcon(int x, int y, uint16_t color);
void drawEnvelopeIcon(int x, int y, uint16_t color);
void drawSpotifyLogo(int x, int y, uint16_t bgColor, uint16_t waveColor);
void drawMusicNote(int x, int y);
void drawHeart(int16_t x, int16_t y, int size);
void drawSparkle(int16_t cx, int16_t cy, int r);
void drawAngryMark(int16_t x, int16_t y);
void drawStarShape(int16_t cx, int16_t cy, int r);

void drawFace();
void drawStyledEye(Eye& e, bool isLeft, int shakeX, int shakeY);
void drawMouth(int shakeX, int shakeY);

void drawSpotifyPage();
void drawSpinningVinyl(int cx, int cy, int r, bool spinning);
void drawMarqueeText(const char* text, int xLeft, int y, int boxWidth, unsigned long& scrollTimer);

void drawDashboardPage();
void drawThermometerIcon(int x, int y, float temp);
void drawDropletIcon(int x, int y, float hum);

void drawClockPage();
void drawMiniPeekPiko(int baseX, int baseY);

void drawTelegramPage();
void drawPopupModal();

void drawFloatingZzz();
void enterSleep();
void updateSleep();
void drawSleep();
void wakeFromSleep();
void resetInteractionTimer();
void applyTransitionOverlay();

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(150);
  randomSeed(micros());

  pinMode(TOUCH_0_PIN, INPUT);
  pinMode(TOUCH_1_PIN, INPUT);

  if (strlen(TELEGRAM_CHAT_ID) > 0) {
    activeChatId = String(TELEGRAM_CHAT_ID);
    tgChatPaired = true;
  }
  tgBotConfigured = isBotTokenConfigured();
  spConfigured = isSpotifyConfigured();

  dht.begin();
  setupDisplay();
  setupEyes();
  initParticles();

  calibrateTouchSensors();
  showCyberBootScreen();
  readDHTData();

  setupWiFiAnimated();
  showWakeupGreeting();

  currentState = STATE_FACE;
  setMood(MOOD_NORMAL);
  setLook(LOOK_CENTER);
  resetInteractionTimer();
  nextIdleAction = millis() + random(5000, 9000);
  syncSharedState();

  // Jalankan 1 background task terpadu (Spotify + Telegram) hemat RAM
  if (tgBotConfigured || spConfigured) {
    startNetworkTask();
  }

  Serial.println("PIKO V4.0 SPOTIFY + TELEGRAM - READY!");
}

// ============================================================================
// MAIN LOOP (50 FPS NON-BLOCKING)
// ============================================================================
void loop() {
  unsigned long now = millis();
  if (now - lastFrame < FRAME_INTERVAL) return;
  lastFrame = now;

  wifiConnected = (WiFi.status() == WL_CONNECTED);

  // Baca sensor suhu secara berkala tanpa mengganggu multi-tap
  unsigned long dhtPeriod = (currentState == STATE_DASHBOARD) ? DHT_INTERVAL : 10000;
  if (!holdActive && tapCount == 0 && (now - lastDHTRead >= dhtPeriod)) {
    readDHTData();
  }

  readTouch();
  processRemoteAndSpotifyEvents();
  syncSharedState();

  // Jika sedang ada Pop-up Pesan Telegram / Ping
  if (showingPopup) {
    if (now - popupStart > POPUP_DURATION) {
      showingPopup = false;
      triggerMoodReaction(MOOD_HAPPY, 1200);
    } else {
      drawPopupModal();
      return;
    }
  }

  switch (currentState) {
    case STATE_FACE:
      updateFaceBehavior();
      updateBlink();
      updateEyePhysics();
      drawFace();
      break;

    case STATE_SPOTIFY:
      // Evaluasi double-tap (Next lagu) vs single-tap (Pindah halaman) di layar Spotify
      if (tapCount > 0 && (now - lastTapTime > TAP_COMBO_WINDOW)) {
        int c = tapCount;
        tapCount = 0;
        if (c >= 2 && spConfigured && spHasTrack) {
          portENTER_CRITICAL(&netMux);
          pendingSpCmd = SP_CMD_NEXT;
          portEXIT_CRITICAL(&netMux);
          strncpy(activePopupText, "Memutar lagu berikutnya >>", sizeof(activePopupText) - 1);
          activePopupText[sizeof(activePopupText) - 1] = '\0';
          showingPopup = true;
          isPingPopup = true;
          popupStart = now;
        } else {
          // 1x Tap: catat judul lagu agar tidak memaksa balik ke layar Spotify
          strncpy(dismissedTrackTitle, uiSpTitle, sizeof(dismissedTrackTitle) - 1);
          dismissedTrackTitle[sizeof(dismissedTrackTitle) - 1] = '\0';
          switchNextPage();
        }
      }
      drawSpotifyPage();
      break;

    case STATE_DASHBOARD:
      drawDashboardPage();
      break;

    case STATE_CLOCK:
      updateBlink();
      updateEyePhysics();
      drawClockPage();
      break;

    case STATE_TELEGRAM:
      drawTelegramPage();
      break;

    case STATE_SLEEP:
      updateSleep();
      drawSleep();
      break;
  }
}

// ============================================================================
// CONFIGURATION & ENCODING UTILITIES
// ============================================================================
bool isBotTokenConfigured() {
  if (strlen(TELEGRAM_BOT_TOKEN) < 20) return false;
  if (strstr(TELEGRAM_BOT_TOKEN, "ISI_BOT_TOKEN") != NULL) return false;
  return true;
}

bool isSpotifyConfigured() {
  if (strlen(SPOTIFY_CLIENT_ID) < 16 || strlen(SPOTIFY_CLIENT_SECRET) < 16 || strlen(SPOTIFY_REFRESH_TOKEN) < 20) {
    return false;
  }
  if (strstr(SPOTIFY_CLIENT_ID, "ISI_") != NULL || strstr(SPOTIFY_REFRESH_TOKEN, "ISI_") != NULL) {
    return false;
  }
  return true;
}

String encodeBase64(const String& input) {
  static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out = "";
  int len = input.length();
  out.reserve(((len + 2) / 3) * 4);

  for (int i = 0; i < len; i += 3) {
    uint32_t octetA = (uint8_t)input[i];
    uint32_t octetB = (i + 1 < len) ? (uint8_t)input[i + 1] : 0;
    uint32_t octetC = (i + 2 < len) ? (uint8_t)input[i + 2] : 0;
    uint32_t triple = (octetA << 16) | (octetB << 8) | octetC;

    out += tbl[(triple >> 18) & 0x3F];
    out += tbl[(triple >> 12) & 0x3F];
    out += (i + 1 < len) ? tbl[(triple >> 6) & 0x3F] : '=';
    out += (i + 2 < len) ? tbl[triple & 0x3F] : '=';
  }
  return out;
}

String sanitizeAscii(const String& raw) {
  // Bersihkan karakter non-ASCII / Unicode agar tampil rapi di font 5x7 OLED
  String out = "";
  out.reserve(raw.length());
  for (unsigned int i = 0; i < raw.length(); i++) {
    unsigned char c = (unsigned char)raw[i];
    if (c >= 32 && c <= 126) {
      out += (char)c;
    } else if (c == 0xE2 && i + 2 < raw.length()) {
      // Tanda kutip miring / dash UTF-8 umum pada judul lagu Spotify
      unsigned char c1 = (unsigned char)raw[i + 1];
      unsigned char c2 = (unsigned char)raw[i + 2];
      if (c1 == 0x80 && (c2 == 0x98 || c2 == 0x99)) out += '\'';
      else if (c1 == 0x80 && (c2 == 0x93 || c2 == 0x94)) out += '-';
      else if (c1 == 0x80 && (c2 == 0x9C || c2 == 0x9D)) out += '\"';
      i += 2;
    }
  }
  out.trim();
  return out;
}

// ============================================================================
// UNIFIED NETWORK WORKER TASK (SPOTIFY + TELEGRAM DALAM 1 TLS SOCKET)
// ============================================================================
void startNetworkTask() {
  xTaskCreate(
    networkWorkerTask,
    "PikoNetTask",
    14336, // Stack 14 KB aman untuk MbedTLS HTTPS (Telegram & Spotify)
    NULL,
    1,
    NULL
  );
}

void syncSharedState() {
  portENTER_CRITICAL(&netMux);
  sharedTemp = temperature;
  sharedHum = humidity;
  sharedDhtValid = dhtValid;
  sharedState = (int)currentState;
  sharedMood = (int)currentMood;
  portEXIT_CRITICAL(&netMux);
}

// ============================================================================
// SPOTIFY WEB API ENGINE (DEPTH-AWARE JSON PARSER, ZERO ARDUINOJSON)
// ============================================================================
bool spotifyRefreshAccessToken(WiFiClientSecure& client, String& accessToken, unsigned long& tokenExpiryMs) {
  if (!spConfigured || WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String authPlain = String(SPOTIFY_CLIENT_ID) + ":" + String(SPOTIFY_CLIENT_SECRET);
  String authHeader = "Basic " + encodeBase64(authPlain);
  String postBody = "grant_type=refresh_token&refresh_token=" + String(SPOTIFY_REFRESH_TOKEN);

  http.setTimeout(7000);
  if (!http.begin(client, "https://accounts.spotify.com/api/token")) return false;
  http.addHeader("Authorization", authHeader);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  int code = http.POST(postBody);
  if (code == 200) {
    String resp = http.getString();
    http.end();

    String newTok = extractJsonString(resp, "access_token", 0);
    String expStr = extractIdAfterKey(resp, "\"expires_in\":", 0);
    unsigned long expSec = (expStr.length() > 0) ? (unsigned long)expStr.toInt() : 3600UL;

    if (newTok.length() > 20) {
      accessToken = newTok;
      // Refresh 90 detik sebelum habis
      unsigned long safeSec = (expSec > 120) ? (expSec - 90) : 60;
      tokenExpiryMs = millis() + (safeSec * 1000UL);
      portENTER_CRITICAL(&netMux);
      spOnline = true;
      portEXIT_CRITICAL(&netMux);
      Serial.println("Spotify Access Token refreshed!");
      return true;
    }
  } else {
    Serial.printf("Spotify Token Refresh gagal! HTTP %d\n", code);
    http.end();
  }
  return false;
}

int skipJsonValue(const String& src, int pos) {
  int len = src.length();
  while (pos < len && (src[pos] == ' ' || src[pos] == '\n' || src[pos] == '\r' || src[pos] == '\t')) pos++;
  if (pos >= len) return len;

  char c = src[pos];
  if (c == '\"') {
    pos++;
    while (pos < len) {
      if (src[pos] == '\\') pos += 2;
      else if (src[pos] == '\"') return pos + 1;
      else pos++;
    }
    return len;
  }
  if (c == '{' || c == '[') {
    char openCh = c;
    char closeCh = (c == '{') ? '}' : ']';
    int depth = 1;
    pos++;
    bool inStr = false;
    while (pos < len && depth > 0) {
      char ch = src[pos];
      if (inStr) {
        if (ch == '\\') { pos += 2; continue; }
        if (ch == '\"') inStr = false;
      } else {
        if (ch == '\"') inStr = true;
        else if (ch == openCh) depth++;
        else if (ch == closeCh) depth--;
      }
      pos++;
    }
    return pos;
  }
  // Primitive (number, true, false, null)
  while (pos < len && src[pos] != ',' && src[pos] != '}' && src[pos] != ']' && src[pos] != ' ' && src[pos] != '\n') {
    pos++;
  }
  return pos;
}

int findKeyInObjectDepth1(const String& src, int objStart, const String& keyName) {
  // Mencari nilai keyName tepat pada level-1 di dalam objek JSON yang diawali '{' pada objStart
  int len = src.length();
  int pos = objStart;
  while (pos < len && src[pos] != '{') pos++;
  if (pos >= len) return -1;
  pos++; // lewati '{'

  while (pos < len) {
    while (pos < len && (src[pos] == ' ' || src[pos] == '\n' || src[pos] == '\r' || src[pos] == '\t' || src[pos] == ',')) pos++;
    if (pos >= len || src[pos] == '}') return -1;

    if (src[pos] != '\"') return -1;
    int keyEnd = skipJsonValue(src, pos);
    String curKey = src.substring(pos + 1, keyEnd - 1);

    pos = keyEnd;
    while (pos < len && (src[pos] == ' ' || src[pos] == '\n' || src[pos] == '\r' || src[pos] == '\t')) pos++;
    if (pos >= len || src[pos] != ':') return -1;
    pos++; // lewati ':'
    while (pos < len && (src[pos] == ' ' || src[pos] == '\n' || src[pos] == '\r' || src[pos] == '\t')) pos++;

    if (curKey == keyName) {
      return pos; // mengembalikan posisi awal value untuk keyName!
    }
    pos = skipJsonValue(src, pos);
  }
  return -1;
}

void extractArtistsFromArray(const String& src, int arrStart, String& outArtists) {
  outArtists = "";
  int arrEnd = skipJsonValue(src, arrStart);
  int searchPos = arrStart;

  while (searchPos < arrEnd) {
    int objIdx = src.indexOf('{', searchPos);
    if (objIdx < 0 || objIdx >= arrEnd) break;
    int objEnd = skipJsonValue(src, objIdx);

    int nameValPos = findKeyInObjectDepth1(src, objIdx, "name");
    if (nameValPos >= 0 && nameValPos < objEnd && src[nameValPos] == '\"') {
      String artistName = extractJsonString(src, "name", objIdx);
      if (artistName.length() > 0) {
        if (outArtists.length() > 0) outArtists += ", ";
        outArtists += artistName;
      }
    }
    searchPos = objEnd;
  }
}

void pollSpotifyCurrentlyPlaying(WiFiClientSecure& client, String& accessToken, unsigned long& tokenExpiryMs) {
  if (!spConfigured || WiFi.status() != WL_CONNECTED) return;

  if (accessToken.length() < 20 || millis() >= tokenExpiryMs) {
    if (!spotifyRefreshAccessToken(client, accessToken, tokenExpiryMs)) {
      return;
    }
  }

  HTTPClient http;
  // Parameter ?market=ID menghilangkan array available_markets (hemat ~18 KB RAM!)
  String url = "https://api.spotify.com/v1/me/player/currently-playing?market=ID";

  http.setTimeout(6000);
  if (!http.begin(client, url)) return;
  http.addHeader("Authorization", "Bearer " + accessToken);

  int code = http.GET();

  if (code == 401) {
    http.end();
    accessToken = ""; // Paksa refresh token pada siklus berikutnya
    return;
  }

  if (code == 204) {
    // Tidak ada perangkat Spotify aktif
    http.end();
    portENTER_CRITICAL(&netMux);
    spOnline = true;
    if (!spDemoMode) {
      spIsPlaying = false;
      spHasTrack = false;
    }
    portEXIT_CRITICAL(&netMux);
    return;
  }

  if (code != 200) {
    http.end();
    return;
  }

  String payload = http.getString();
  http.end();

  int rootStart = payload.indexOf('{');
  if (rootStart < 0) return;

  // 1. Status is_playing & progress_ms pada root level
  int isPlayPos = findKeyInObjectDepth1(payload, rootStart, "is_playing");
  bool playingNow = (isPlayPos >= 0 && payload.substring(isPlayPos, isPlayPos + 4) == "true");

  int progPos = findKeyInObjectDepth1(payload, rootStart, "progress_ms");
  unsigned long progMs = 0;
  if (progPos >= 0 && payload[progPos] >= '0' && payload[progPos] <= '9') {
    progMs = (unsigned long)atoll(payload.substring(progPos, progPos + 12).c_str());
  }

  // 2. Masuk ke objek "item" (Track / Podcast)
  int itemPos = findKeyInObjectDepth1(payload, rootStart, "item");
  if (itemPos < 0 || payload[itemPos] != '{') {
    portENTER_CRITICAL(&netMux);
    spOnline = true;
    if (!spDemoMode) {
      spIsPlaying = false;
      spHasTrack = false;
    }
    portEXIT_CRITICAL(&netMux);
    return;
  }

  // 3. Ambil judul lagu ("name"), durasi ("duration_ms"), dan artis ("artists") tepat di level-1 "item"
  int nameValPos = findKeyInObjectDepth1(payload, itemPos, "name");
  String rawTitle = "";
  if (nameValPos >= 0 && payload[nameValPos] == '\"') {
    int nameEnd = skipJsonValue(payload, nameValPos);
    // Gunakan extractJsonString pada slice kecil agar escape \" dan \\ diproses bersih
    String miniPair = "\"t\":" + payload.substring(nameValPos, nameEnd);
    rawTitle = extractJsonString(miniPair, "t", 0);
  }

  int durValPos = findKeyInObjectDepth1(payload, itemPos, "duration_ms");
  unsigned long durMs = 180000;
  if (durValPos >= 0 && payload[durValPos] >= '0' && payload[durValPos] <= '9') {
    durMs = (unsigned long)atoll(payload.substring(durValPos, durValPos + 12).c_str());
  }

  String rawArtists = "";
  int artArrPos = findKeyInObjectDepth1(payload, itemPos, "artists");
  if (artArrPos >= 0 && payload[artArrPos] == '[') {
    extractArtistsFromArray(payload, artArrPos, rawArtists);
  } else {
    // Fallback jika sedang memutar Podcast (episode) -> ambil nama show
    int showPos = findKeyInObjectDepth1(payload, itemPos, "show");
    if (showPos >= 0 && payload[showPos] == '{') {
      rawArtists = extractJsonString(payload, "name", showPos);
    }
  }

  String cleanTitle = sanitizeAscii(rawTitle);
  String cleanArtist = sanitizeAscii(rawArtists);
  if (cleanTitle.length() == 0) cleanTitle = "Spotify Track";
  if (cleanArtist.length() == 0) cleanArtist = "Spotify";

  portENTER_CRITICAL(&netMux);
  spOnline = true;
  spDemoMode = false;
  spHasTrack = true;
  spIsPlaying = playingNow;
  spProgressMs = progMs;
  spDurationMs = (durMs > 1000) ? durMs : 180000;
  spLastSyncMillis = millis();
  strncpy(spTitle, cleanTitle.c_str(), sizeof(spTitle) - 1);
  spTitle[sizeof(spTitle) - 1] = '\0';
  strncpy(spArtist, cleanArtist.c_str(), sizeof(spArtist) - 1);
  spArtist[sizeof(spArtist) - 1] = '\0';
  portEXIT_CRITICAL(&netMux);
}

void executeSpotifyControl(WiFiClientSecure& client, const String& accessToken, SpotifyCtrlCmd cmd) {
  if (accessToken.length() < 20 || WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.setTimeout(5000);

  if (cmd == SP_CMD_TOGGLE_PLAY) {
    bool currentlyPlaying = spIsPlaying;
    String url = currentlyPlaying ? "https://api.spotify.com/v1/me/player/pause"
                                  : "https://api.spotify.com/v1/me/player/play";
    if (http.begin(client, url)) {
      http.addHeader("Authorization", "Bearer " + accessToken);
      http.addHeader("Content-Length", "0");
      http.PUT("");
      http.end();
    }
  } else if (cmd == SP_CMD_NEXT) {
    if (http.begin(client, "https://api.spotify.com/v1/me/player/next")) {
      http.addHeader("Authorization", "Bearer " + accessToken);
      http.addHeader("Content-Length", "0");
      http.POST("");
      http.end();
    }
  }
}

// ============================================================================
// TELEGRAM BOT ENGINE (DASHBOARD + SPOTIFY CONTROLS + OLED POPUP)
// ============================================================================
String jsonEscape(const String& raw) {
  String out = "";
  out.reserve(raw.length() + 16);
  for (unsigned int i = 0; i < raw.length(); i++) {
    char c = raw[i];
    if (c == '\"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') continue;
    else out += c;
  }
  return out;
}

String htmlEscape(const String& raw) {
  String out = "";
  for (unsigned int i = 0; i < raw.length(); i++) {
    char c = raw[i];
    if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '&') out += "&amp;";
    else out += c;
  }
  return out;
}

String buildDashboardMessage() {
  float t, h;
  bool valid, alertOn, hasTrack, playing;
  int st, md;
  unsigned long touches, pMs, dMs;
  char titleSnap[64], artistSnap[48];

  portENTER_CRITICAL(&netMux);
  t = sharedTemp;
  h = sharedHum;
  valid = sharedDhtValid;
  st = sharedState;
  md = sharedMood;
  touches = totalTouchCount;
  alertOn = overheatAlertEnabled;
  hasTrack = spHasTrack;
  playing = spIsPlaying;
  pMs = spProgressMs;
  dMs = spDurationMs;
  strncpy(titleSnap, spTitle, sizeof(titleSnap) - 1);
  titleSnap[sizeof(titleSnap) - 1] = '\0';
  strncpy(artistSnap, spArtist, sizeof(artistSnap) - 1);
  artistSnap[sizeof(artistSnap) - 1] = '\0';
  portEXIT_CRITICAL(&netMux);

  const char* stateNames[6] = { "Wajah PIKO", "Spotify Player", "Enviro Suhu", "Cyber Clock", "Telegram Hub", "Sedang Tidur" };
  const char* moodNames[7]  = { "Santai :)", "Senang ^w^", "Keenakan :3", "Wink Love <3", "Mata Bintang *", "Ngambek >_<", "Mengantuk Zzz" };

  String comfort = "Membaca sensor...";
  if (valid) {
    if (t >= 32.0f) comfort = "PANAS! Minum Air";
    else if (t >= 29.5f) comfort = "Hangat";
    else if (t < 23.0f) comfort = "Sejuk / Dingin";
    else comfort = "Nyaman Ideal";
  }

  long rssi = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -100;
  unsigned long upSec = millis() / 1000;
  int upH = (upSec / 3600);
  int upM = (upSec % 3600) / 60;

  String msg = "<b>🤖 PIKO V4.0 — SPOTIFY & IoT DASHBOARD</b>\n";
  msg += "━━━━━━━━━━━━━━━━━━━━━━\n";

  // Bagian Spotify Live
  if (hasTrack) {
    int pSec = (int)(pMs / 1000);
    int dSec = (int)(dMs / 1000);
    char durBuf[20];
    snprintf(durBuf, sizeof(durBuf), "%02d:%02d / %02d:%02d", pSec / 60, pSec % 60, dSec / 60, dSec % 60);
    msg += String(playing ? "🎵 <b>Now Playing :</b> " : "⏸ <b>Dijeda      :</b> ");
    msg += htmlEscape(String(titleSnap)) + "\n";
    msg += "🎤 <b>Artis       :</b> " + htmlEscape(String(artistSnap)) + " (<code>" + String(durBuf) + "</code>)\n";
  } else if (spConfigured) {
    msg += "🎵 <b>Spotify     :</b> <i>Tidak ada lagu diputar</i>\n";
  } else {
    msg += "🎵 <b>Spotify     :</b> <i>Belum diisi token (tes: /lagu)</i>\n";
  }

  msg += "━━━━━━━━━━━━━━━━━━━━━━\n";
  if (valid) {
    msg += "🌡 <b>Suhu        :</b> " + String(t, 1) + " °C (<i>" + comfort + "</i>)\n";
    msg += "💧 <b>Kelembapan  :</b> " + String((int)h) + " % RH\n";
  } else {
    msg += "🌡 <b>DHT11       :</b> <i>Sedang membaca...</i>\n";
  }
  msg += "🎭 <b>Mood / Layar:</b> " + String(moodNames[constrain(md, 0, 6)]) + " | " + String(stateNames[constrain(st, 0, 5)]) + "\n";
  msg += "🤲 <b>Sentuhan    :</b> " + String(touches) + "x | 📶 " + String(rssi) + " dBm\n";
  msg += "⏱ <b>Uptime      :</b> " + String(upH) + "j " + String(upM) + "m | 🔥 Alert: " + String(alertOn ? "ON" : "OFF") + "\n";
  msg += "━━━━━━━━━━━━━━━━━━━━━━\n";
  msg += "💬 <i>Ketik pesan untuk OLED, atau /lagu Judul - Artis untuk demo player!</i>";

  return msg;
}

String buildDashboardKeyboard() {
  String kb = "{\"inline_keyboard\":[";
  kb += "[{\"text\":\"🔄 Refresh Dashboard\",\"callback_data\":\"dash_refresh\"}],";
  kb += "[{\"text\":\"🎵 Layar Spotify\",\"callback_data\":\"pg_spot\"},{\"text\":\"⏯ Play/Pause\",\"callback_data\":\"sp_toggle\"},{\"text\":\"⏭ Next\",\"callback_data\":\"sp_next\"}],";
  kb += "[{\"text\":\"😍 Love\",\"callback_data\":\"act_love\"},{\"text\":\"🤩 Bintang\",\"callback_data\":\"act_star\"},{\"text\":\"😺 Elus\",\"callback_data\":\"act_pleased\"},{\"text\":\"😤 Ngambek\",\"callback_data\":\"act_angry\"}],";
  kb += "[{\"text\":\"👈 Kiri\",\"callback_data\":\"act_left\"},{\"text\":\"👉 Kanan\",\"callback_data\":\"act_right\"},{\"text\":\"😴 Tidur/Bangun\",\"callback_data\":\"act_sleep\"}],";
  kb += "[{\"text\":\"🐾 Wajah\",\"callback_data\":\"pg_face\"},{\"text\":\"🌡 Suhu\",\"callback_data\":\"pg_dash\"},{\"text\":\"🕒 Jam\",\"callback_data\":\"pg_clock\"},{\"text\":\"✈️ Info\",\"callback_data\":\"pg_tg\"}]";
  kb += "]}";
  return kb;
}

bool tgSendOrEditDashboard(WiFiClientSecure& client, const String& chatId, long editMsgId) {
  if (chatId.length() == 0 || WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String method = (editMsgId > 0) ? "editMessageText" : "sendMessage";
  String url = "https://api.telegram.org/bot" + String(TELEGRAM_BOT_TOKEN) + "/" + method;

  String body = "{\"chat_id\":\"" + chatId + "\",";
  if (editMsgId > 0) body += "\"message_id\":" + String(editMsgId) + ",";
  body += "\"parse_mode\":\"HTML\",";
  body += "\"text\":\"" + jsonEscape(buildDashboardMessage()) + "\",";
  body += "\"reply_markup\":" + buildDashboardKeyboard() + "}";

  http.setTimeout(6000);
  if (!http.begin(client, url)) return false;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  http.end();

  if (code == 200) {
    portENTER_CRITICAL(&netMux);
    tgTxCount++;
    tgBotOnline = true;
    portEXIT_CRITICAL(&netMux);
    return true;
  }
  return false;
}

bool tgSendText(WiFiClientSecure& client, const String& chatId, const String& htmlText, bool withKeyboard) {
  if (chatId.length() == 0 || WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String url = "https://api.telegram.org/bot" + String(TELEGRAM_BOT_TOKEN) + "/sendMessage";

  String body = "{\"chat_id\":\"" + chatId + "\",\"parse_mode\":\"HTML\",\"text\":\"" + jsonEscape(htmlText) + "\"";
  if (withKeyboard) body += ",\"reply_markup\":" + buildDashboardKeyboard();
  body += "}";

  http.setTimeout(6000);
  if (!http.begin(client, url)) return false;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  http.end();

  if (code == 200) {
    portENTER_CRITICAL(&netMux);
    tgTxCount++;
    tgBotOnline = true;
    portEXIT_CRITICAL(&netMux);
    return true;
  }
  return false;
}

void tgAnswerCallback(WiFiClientSecure& client, const String& callbackId, const String& toastText) {
  if (callbackId.length() == 0 || WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  String url = "https://api.telegram.org/bot" + String(TELEGRAM_BOT_TOKEN) + "/answerCallbackQuery";
  String body = "{\"callback_query_id\":\"" + callbackId + "\",\"text\":\"" + jsonEscape(toastText) + "\"}";

  http.setTimeout(4000);
  if (http.begin(client, url)) {
    http.addHeader("Content-Type", "application/json");
    http.POST(body);
    http.end();
  }
}

String extractJsonString(const String& src, const String& key, int startPos) {
  String pattern = "\"" + key + "\":\"";
  int idx = src.indexOf(pattern, startPos);
  if (idx < 0) return "";
  idx += pattern.length();

  String out = "";
  for (unsigned int i = (unsigned int)idx; i < src.length(); i++) {
    char c = src[i];
    if (c == '\\' && i + 1 < src.length()) {
      char next = src[++i];
      if (next == 'n') out += ' ';
      else if (next == '\"') out += '\"';
      else if (next == '\\') out += '\\';
      else if (next == '/') out += '/';
      else if (next == 'u' && i + 4 < src.length()) {
        // Basic \u00XX decode (misal \u0026 -> '&')
        String hex = src.substring(i + 1, i + 5);
        long codePt = strtol(hex.c_str(), NULL, 16);
        if (codePt >= 32 && codePt <= 126) out += (char)codePt;
        else if (codePt == 0x2019 || codePt == 0x2018) out += '\'';
        else if (codePt == 0x2013 || codePt == 0x2014) out += '-';
        i += 4;
      } else {
        out += next;
      }
    } else if (c == '\"') {
      break;
    } else {
      out += c;
    }
  }
  return out;
}

String extractIdAfterKey(const String& src, const String& key, int startPos) {
  int idx = src.indexOf(key, startPos);
  if (idx < 0) return "";
  idx += key.length();
  while (idx < (int)src.length() && src[idx] == ' ') idx++;

  String num = "";
  for (unsigned int i = (unsigned int)idx; i < src.length(); i++) {
    char c = src[i];
    if ((c >= '0' && c <= '9') || c == '-') num += c;
    else break;
  }
  return num;
}

void queueActionToMain(RemoteAction act, const String& previewLabel) {
  portENTER_CRITICAL(&netMux);
  pendingAction = act;
  tgRxCount++;
  if (previewLabel.length() > 0) {
    strncpy(lastTelegramPreview, previewLabel.c_str(), sizeof(lastTelegramPreview) - 1);
    lastTelegramPreview[sizeof(lastTelegramPreview) - 1] = '\0';
  }
  portEXIT_CRITICAL(&netMux);
}

void pollTelegramUpdates(WiFiClientSecure& client, long long& updateOffset) {
  if (!tgBotConfigured || WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  char offBuf[24];
  snprintf(offBuf, sizeof(offBuf), "%lld", updateOffset);
  String url = "https://api.telegram.org/bot" + String(TELEGRAM_BOT_TOKEN) +
               "/getUpdates?limit=1&timeout=0&offset=" + String(offBuf);

  http.setTimeout(5000);
  if (!http.begin(client, url)) return;

  int httpCode = http.GET();
  if (httpCode != 200) {
    http.end();
    return;
  }

  String payload = http.getString();
  http.end();

  portENTER_CRITICAL(&netMux);
  tgBotOnline = true;
  portEXIT_CRITICAL(&netMux);

  int resPos = payload.indexOf("\"result\":[{");
  if (resPos < 0) return;

  String upIdStr = extractIdAfterKey(payload, "\"update_id\":", resPos);
  if (upIdStr.length() > 0) {
    updateOffset = atoll(upIdStr.c_str()) + 1;
  }

  // 1. KLIK TOMBOL INLINE DASHBOARD (callback_query)
  int cbPos = payload.indexOf("\"callback_query\":{", resPos);
  if (cbPos >= 0) {
    String cbId = extractJsonString(payload, "id", cbPos);
    int msgPos = payload.indexOf("\"message\":{", cbPos);
    String msgIdStr = (msgPos >= 0) ? extractIdAfterKey(payload, "\"message_id\":", msgPos) : "0";
    int chatPos = payload.indexOf("\"chat\":{", cbPos);
    String chatId = (chatPos >= 0) ? extractIdAfterKey(payload, "\"id\":", chatPos) : "";
    String data = extractJsonString(payload, "data", cbPos);

    if (strlen(TELEGRAM_CHAT_ID) > 0 && chatId != String(TELEGRAM_CHAT_ID)) {
      tgAnswerCallback(client, cbId, "Akses ditolak!");
      return;
    }
    if (activeChatId.length() == 0 && chatId.length() > 0) {
      activeChatId = chatId;
      tgChatPaired = true;
    }

    String toast = "Dashboard diperbarui!";
    if (data == "act_love")         { queueActionToMain(ACT_LOVE, "Btn: Wink Love"); toast = "PIKO mengirim Love!"; }
    else if (data == "act_star")    { queueActionToMain(ACT_STAR, "Btn: Starry Eyes"); toast = "Mata Bintang aktif!"; }
    else if (data == "act_pleased") { queueActionToMain(ACT_PLEASED, "Btn: Elus PIKO"); toast = "PIKO keenakan dielus!"; }
    else if (data == "act_angry")   { queueActionToMain(ACT_ANGRY, "Btn: Ngambek"); toast = "PIKO ngambek >_<"; }
    else if (data == "act_left")    { queueActionToMain(ACT_LOOK_LEFT, "Btn: Nengok Kiri"); toast = "PIKO nengok kiri!"; }
    else if (data == "act_right")   { queueActionToMain(ACT_LOOK_RIGHT, "Btn: Nengok Kanan"); toast = "PIKO nengok kanan!"; }
    else if (data == "act_sleep")   { queueActionToMain(ACT_TOGGLE_SLEEP, "Btn: Tidur/Bangun"); toast = "Mode tidur di-toggle!"; }
    else if (data == "pg_face")     { queueActionToMain(ACT_PAGE_FACE, "Layar: Wajah"); toast = "Pindah ke Wajah!"; }
    else if (data == "pg_spot")     { queueActionToMain(ACT_PAGE_SPOTIFY, "Layar: Spotify"); toast = "Membuka Spotify Player!"; }
    else if (data == "pg_dash")     { queueActionToMain(ACT_PAGE_DASH, "Layar: Suhu"); toast = "Pindah ke Suhu!"; }
    else if (data == "pg_clock")    { queueActionToMain(ACT_PAGE_CLOCK, "Layar: Jam"); toast = "Pindah ke Jam!"; }
    else if (data == "pg_tg")       { queueActionToMain(ACT_PAGE_TG, "Layar: Info Bot"); toast = "Pindah ke Info Bot!"; }
    else if (data == "sp_toggle") {
      portENTER_CRITICAL(&netMux);
      pendingSpCmd = SP_CMD_TOGGLE_PLAY;
      tgRxCount++;
      portEXIT_CRITICAL(&netMux);
      toast = spConfigured ? "Toggle Play/Pause Spotify!" : "Token Spotify belum diisi!";
    } else if (data == "sp_next") {
      portENTER_CRITICAL(&netMux);
      pendingSpCmd = SP_CMD_NEXT;
      tgRxCount++;
      portEXIT_CRITICAL(&netMux);
      toast = spConfigured ? "Next lagu Spotify!" : "Token Spotify belum diisi!";
    } else {
      portENTER_CRITICAL(&netMux);
      tgRxCount++;
      portEXIT_CRITICAL(&netMux);
    }

    tgAnswerCallback(client, cbId, toast);
    vTaskDelay(pdMS_TO_TICKS(150));
    tgSendOrEditDashboard(client, chatId, msgIdStr.toInt());
    return;
  }

  // 2. PESAN TEKS / COMMAND
  int msgPos = payload.indexOf("\"message\":{", resPos);
  if (msgPos >= 0) {
    int chatPos = payload.indexOf("\"chat\":{", msgPos);
    String chatId = (chatPos >= 0) ? extractIdAfterKey(payload, "\"id\":", chatPos) : "";
    String text = extractJsonString(payload, "text", msgPos);
    text.trim();

    if (chatId.length() == 0 || text.length() == 0) return;

    if (strlen(TELEGRAM_CHAT_ID) > 0 && chatId != String(TELEGRAM_CHAT_ID)) {
      tgSendText(client, chatId, "⛔ Bot PIKO ini terkunci ke pemiliknya.", false);
      return;
    }

    if (activeChatId.length() == 0) {
      activeChatId = chatId;
      tgChatPaired = true;
    }

    String lowerCmd = text;
    lowerCmd.toLowerCase();

    if (lowerCmd.startsWith("/start") || lowerCmd.startsWith("/dashboard") || lowerCmd.startsWith("/menu") || lowerCmd.startsWith("/status")) {
      queueActionToMain(ACT_LOVE, "Cmd: /dashboard");
      tgSendOrEditDashboard(client, chatId, 0);
    } else if (lowerCmd.startsWith("/suhu")) {
      queueActionToMain(ACT_PAGE_DASH, "Cmd: /suhu");
      tgSendOrEditDashboard(client, chatId, 0);
    } else if (lowerCmd.startsWith("/spotify")) {
      queueActionToMain(ACT_PAGE_SPOTIFY, "Cmd: /spotify");
      tgSendOrEditDashboard(client, chatId, 0);
    } else if (lowerCmd.startsWith("/lagu ")) {
      // Bonus Demo Mode: "/lagu Hati-Hati di Jalan - Tulus" langsung tampil di OLED Spotify Player!
      String arg = text.substring(6);
      arg.trim();
      String demoT = arg;
      String demoA = "Spotify Demo";
      int sep = arg.indexOf(" - ");
      if (sep > 0) {
        demoT = arg.substring(0, sep);
        demoA = arg.substring(sep + 3);
      }
      demoT = sanitizeAscii(demoT);
      demoA = sanitizeAscii(demoA);
      portENTER_CRITICAL(&netMux);
      spDemoMode = true;
      spHasTrack = true;
      spIsPlaying = true;
      spProgressMs = 0;
      spDurationMs = 215000;
      spLastSyncMillis = millis();
      strncpy(spTitle, demoT.c_str(), sizeof(spTitle) - 1);
      spTitle[sizeof(spTitle) - 1] = '\0';
      strncpy(spArtist, demoA.c_str(), sizeof(spArtist) - 1);
      spArtist[sizeof(spArtist) - 1] = '\0';
      portEXIT_CRITICAL(&netMux);
      queueActionToMain(ACT_PAGE_SPOTIFY, "Demo: " + demoT);
      tgSendText(client, chatId, "🎵 <b>Demo Spotify Player aktif di OLED!</b>\nLagu: " + htmlEscape(demoT) + " — " + htmlEscape(demoA), true);
    } else if (lowerCmd.startsWith("/id")) {
      tgSendText(client, chatId, "🆔 <b>Chat ID Kamu:</b> <code>" + chatId + "</code>", false);
    } else if (lowerCmd.startsWith("/alert on")) {
      portENTER_CRITICAL(&netMux);
      overheatAlertEnabled = true;
      portEXIT_CRITICAL(&netMux);
      tgSendText(client, chatId, "✅ <b>Auto Overheat Alert AKTIF (>= 33.0°C)</b>", true);
    } else if (lowerCmd.startsWith("/alert off")) {
      portENTER_CRITICAL(&netMux);
      overheatAlertEnabled = false;
      portEXIT_CRITICAL(&netMux);
      tgSendText(client, chatId, "🔕 <b>Auto Overheat Alert NONAKTIF</b>", true);
    } else {
      String cleanMsg = text;
      if (lowerCmd.startsWith("/pesan ")) {
        cleanMsg = text.substring(7);
        cleanMsg.trim();
      }
      if (cleanMsg.length() > 0) {
        String safeOled = sanitizeAscii(cleanMsg);
        portENTER_CRITICAL(&netMux);
        strncpy(incomingPopupText, safeOled.c_str(), sizeof(incomingPopupText) - 1);
        incomingPopupText[sizeof(incomingPopupText) - 1] = '\0';
        strncpy(lastTelegramPreview, safeOled.c_str(), sizeof(lastTelegramPreview) - 1);
        lastTelegramPreview[sizeof(lastTelegramPreview) - 1] = '\0';
        pendingAction = ACT_SHOW_MESSAGE;
        tgRxCount++;
        portEXIT_CRITICAL(&netMux);

        tgSendText(client, chatId, "📟 <b>Tampil di OLED PIKO:</b>\n\"<i>" + htmlEscape(cleanMsg) + "</i>\"", true);
      }
    }
  }
}

void networkWorkerTask(void* parameter) {
  WiFiClientSecure secureClient;
  secureClient.setInsecure();

  long long tgOffset = 0;
  bool startupSent = false;
  unsigned long lastOverheatSent = 0;
  unsigned long lastTgPoll = 0;
  unsigned long lastSpPoll = 0;

  String spAccessToken = "";
  unsigned long spTokenExpiry = 0;

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!timeSynced) {
        struct tm ti;
        if (getLocalTime(&ti, 50)) timeSynced = true;
      }

      unsigned long now = millis();

      // 1. Prioritas: Jalankan perintah Play/Pause/Next Spotify jika ada
      SpotifyCtrlCmd spCmd = SP_CMD_NONE;
      portENTER_CRITICAL(&netMux);
      if (pendingSpCmd != SP_CMD_NONE) {
        spCmd = pendingSpCmd;
        pendingSpCmd = SP_CMD_NONE;
      }
      portEXIT_CRITICAL(&netMux);

      if (spCmd != SP_CMD_NONE && spConfigured) {
        if (spAccessToken.length() < 20 || millis() >= spTokenExpiry) {
          spotifyRefreshAccessToken(secureClient, spAccessToken, spTokenExpiry);
        }
        executeSpotifyControl(secureClient, spAccessToken, spCmd);
        vTaskDelay(pdMS_TO_TICKS(350));
        pollSpotifyCurrentlyPlaying(secureClient, spAccessToken, spTokenExpiry);
        lastSpPoll = millis();
      }

      // 2. Poll Spotify Now Playing tiap 3.5 detik
      if (spConfigured && (lastSpPoll == 0 || now - lastSpPoll >= 3500)) {
        pollSpotifyCurrentlyPlaying(secureClient, spAccessToken, spTokenExpiry);
        lastSpPoll = millis();
        vTaskDelay(pdMS_TO_TICKS(100));
      }

      // 3. Telegram startup, ping 5x tap, overheat alert, dan polling pesan
      if (tgBotConfigured) {
        if (!startupSent && activeChatId.length() > 0) {
          if (tgSendText(secureClient, activeChatId,
                         "🟢 <b>PIKO V4.0 Spotify + IoT Online!</b>\nPutar lagu di Spotify atau tekan tombol di bawah:",
                         true)) {
            startupSent = true;
          }
        }

        bool sendPing = false;
        portENTER_CRITICAL(&netMux);
        if (pendingTouchPing) {
          pendingTouchPing = false;
          sendPing = true;
        }
        portEXIT_CRITICAL(&netMux);

        if (sendPing && activeChatId.length() > 0) {
          String pMsg = "🐾 <b>PING DARI PIKO!</b>\nSeseorang menyentuh PIKO 5x di meja!\n";
          if (sharedDhtValid) {
            pMsg += "🌡 Suhu: <b>" + String(sharedTemp, 1) + " °C</b> | 💧 <b>" + String((int)sharedHum) + "%</b>";
          }
          tgSendText(secureClient, activeChatId, pMsg, true);
        }

        if (overheatAlertEnabled && sharedDhtValid && sharedTemp >= 33.0f && activeChatId.length() > 0) {
          if (lastOverheatSent == 0 || (millis() - lastOverheatSent > 600000UL)) {
            lastOverheatSent = millis();
            String wMsg = "⚠️ <b>PERINGATAN SUHU PANAS!</b>\nSuhu meja mencapai <b>" +
                          String(sharedTemp, 1) + " °C</b>. Jangan lupa minum air!";
            tgSendText(secureClient, activeChatId, wMsg, true);
          }
        }

        if (millis() - lastTgPoll >= 2000) {
          pollTelegramUpdates(secureClient, tgOffset);
          lastTgPoll = millis();
        }
      }

      vTaskDelay(pdMS_TO_TICKS(250));
    } else {
      portENTER_CRITICAL(&netMux);
      tgBotOnline = false;
      spOnline = false;
      portEXIT_CRITICAL(&netMux);
      vTaskDelay(pdMS_TO_TICKS(2000));
    }
  }
}

// ============================================================================
// SYNC SPOTIFY AUTO-SWITCH & TELEGRAM COMMANDS ON MAIN LOOP
// ============================================================================
void processRemoteAndSpotifyEvents() {
  unsigned long now = millis();

  // 1. Cek update lagu Spotify terbaru untuk Auto-Tampil di OLED!
  bool hasTrackNow, playingNow;
  char newTitle[64], newArtist[48];

  portENTER_CRITICAL(&netMux);
  hasTrackNow = spHasTrack;
  playingNow = spIsPlaying;
  strncpy(newTitle, spTitle, sizeof(newTitle) - 1);
  newTitle[sizeof(newTitle) - 1] = '\0';
  strncpy(newArtist, spArtist, sizeof(newArtist) - 1);
  newArtist[sizeof(newArtist) - 1] = '\0';
  portEXIT_CRITICAL(&netMux);

  bool trackChanged = (strcmp(uiSpTitle, newTitle) != 0);
  if (trackChanged) {
    strncpy(uiSpTitle, newTitle, sizeof(uiSpTitle) - 1);
    uiSpTitle[sizeof(uiSpTitle) - 1] = '\0';
    strncpy(uiSpArtist, newArtist, sizeof(uiSpArtist) - 1);
    uiSpArtist[sizeof(uiSpArtist) - 1] = '\0';
    spTitleScrollStart = now;
    spArtistScrollStart = now;
    // Lagu baru mulai -> reset izin auto-popup!
    dismissedTrackTitle[0] = '\0';
  }

  // AUTO-MUNCUL: Saat lagu baru mulai diputar di Spotify -> langsung pindah ke STATE_SPOTIFY!
  if (hasTrackNow && playingNow) {
    spPausedSince = 0;
    bool justStarted = (!prevSpPlayingUI || trackChanged);
    bool notDismissed = (strcmp(dismissedTrackTitle, uiSpTitle) != 0);
    if (justStarted && notDismissed && currentState != STATE_SPOTIFY && !showingPopup) {
      wakingUp = false;
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_SPOTIFY;
      resetInteractionTimer();
      Serial.printf("Auto-Switch -> Spotify Now Playing: %s - %s\n", uiSpTitle, uiSpArtist);
    }
  } else {
    // Jika sedang di halaman Spotify lalu lagu dijeda/stop > 12 detik, balik santai ke Wajah PIKO
    if (currentState == STATE_SPOTIFY) {
      if (spPausedSince == 0) spPausedSince = now;
      else if (now - spPausedSince > 12000 && hasTrackNow) {
        inTransition = true;
        transitionWipeY = SCREEN_HEIGHT;
        currentState = STATE_FACE;
        setMood(MOOD_NORMAL);
        setLook(LOOK_CENTER);
        spPausedSince = 0;
      }
    }
  }
  prevSpPlayingUI = (hasTrackNow && playingNow);

  // 2. Proses perintah remote dari Telegram
  RemoteAction act = ACT_NONE;
  char msgBuf[60] = "";

  portENTER_CRITICAL(&netMux);
  act = pendingAction;
  pendingAction = ACT_NONE;
  if (act == ACT_SHOW_MESSAGE) {
    strncpy(msgBuf, incomingPopupText, sizeof(msgBuf) - 1);
    msgBuf[sizeof(msgBuf) - 1] = '\0';
  }
  portEXIT_CRITICAL(&netMux);

  if (act == ACT_NONE) return;

  resetInteractionTimer();

  if (currentState == STATE_SLEEP && act != ACT_TOGGLE_SLEEP) {
    wakingUp = false;
    currentState = STATE_FACE;
    setMood(MOOD_NORMAL);
    setLook(LOOK_CENTER);
  }

  switch (act) {
    case ACT_LOVE:
      currentState = STATE_FACE;
      triggerMoodReaction(MOOD_WINK_LOVE, 3500);
      break;
    case ACT_STAR:
      currentState = STATE_FACE;
      triggerMoodReaction(MOOD_STARRY, 3800);
      break;
    case ACT_PLEASED:
      currentState = STATE_FACE;
      triggerMoodReaction(MOOD_PLEASED, 3800);
      break;
    case ACT_ANGRY:
      currentState = STATE_FACE;
      triggerMoodReaction(MOOD_ANNOYED, 3500);
      break;
    case ACT_LOOK_LEFT:
      currentState = STATE_FACE;
      reactionActive = false;
      setMood(MOOD_NORMAL);
      setLook(LOOK_LEFT);
      lookResetTime = now + 2200;
      break;
    case ACT_LOOK_RIGHT:
      currentState = STATE_FACE;
      reactionActive = false;
      setMood(MOOD_NORMAL);
      setLook(LOOK_RIGHT);
      lookResetTime = now + 2200;
      break;
    case ACT_TOGGLE_SLEEP:
      if (currentState == STATE_SLEEP) wakeFromSleep();
      else enterSleep();
      break;
    case ACT_PAGE_FACE:
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_FACE;
      strncpy(dismissedTrackTitle, uiSpTitle, sizeof(dismissedTrackTitle) - 1);
      dismissedTrackTitle[sizeof(dismissedTrackTitle) - 1] = '\0';
      triggerMoodReaction(MOOD_HAPPY, 1200);
      break;
    case ACT_PAGE_SPOTIFY:
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_SPOTIFY;
      spPausedSince = 0;
      break;
    case ACT_PAGE_DASH:
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_DASHBOARD;
      readDHTData();
      break;
    case ACT_PAGE_CLOCK:
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_CLOCK;
      break;
    case ACT_PAGE_TG:
      inTransition = true;
      transitionWipeY = SCREEN_HEIGHT;
      currentState = STATE_TELEGRAM;
      break;
    case ACT_SHOW_MESSAGE:
      strncpy(activePopupText, msgBuf, sizeof(activePopupText) - 1);
      activePopupText[sizeof(activePopupText) - 1] = '\0';
      showingPopup = true;
      isPingPopup = false;
      popupStart = now;
      break;
    default:
      break;
  }
}

// ============================================================================
// SMART TOUCH CALIBRATION & MULTI-TAP ENGINE
// ============================================================================
void calibrateTouchSensors() {
  int highCount0 = 0;
  int highCount1 = 0;

  for (int i = 0; i < 12; i++) {
    if (digitalRead(TOUCH_0_PIN) == HIGH) highCount0++;
    if (digitalRead(TOUCH_1_PIN) == HIGH) highCount1++;
    delay(10);
  }

  touch0Idle = (highCount0 >= 8) ? HIGH : LOW;
  touch1Idle = (highCount1 >= 8) ? HIGH : LOW;
}

bool readCalibratedPin(int pin, int& idleLevel, unsigned long& stuckTimer) {
  int raw = digitalRead(pin);
  bool active = (raw != idleLevel);

  if (active) {
    if (stuckTimer == 0) stuckTimer = millis();
    else if (millis() - stuckTimer > 6000) {
      idleLevel = raw;
      stuckTimer = 0;
      active = false;
    }
  } else {
    stuckTimer = 0;
  }

  return active;
}

void readTouch() {
  unsigned long now = millis();
  bool t0 = readCalibratedPin(TOUCH_0_PIN, touch0Idle, touch0HighStart);
  bool t1 = readCalibratedPin(TOUCH_1_PIN, touch1Idle, touch1HighStart);

  bool rising0 = t0 && !previousTouch0;
  bool rising1 = t1 && !previousTouch1;
  bool falling0 = !t0 && previousTouch0;
  bool falling1 = !t1 && previousTouch1;

  if (rising0) pressStart0 = now;
  if (rising1) pressStart1 = now;

  if (showingPopup && (rising0 || rising1) && (now - popupStart > 400)) {
    showingPopup = false;
    previousTouch0 = t0;
    previousTouch1 = t1;
    return;
  }

  if (currentState == STATE_SLEEP) {
    if ((rising0 || rising1) && !wakingUp) wakeFromSleep();
    previousTouch0 = t0;
    previousTouch1 = t1;
    return;
  }

  // Long Press -> Pindah Halaman
  if (t0 || t1) {
    if (!holdActive) {
      holdActive = true;
      holdStart = now;
      holdHandled = false;
    } else if (!holdHandled) {
      unsigned long requiredHold = (t0 && t1) ? 450 : HOLD_DURATION;
      if (now - holdStart >= requiredHold) {
        holdHandled = true;
        tapCount = 0;
        swipeCount = 0;
        if (currentState == STATE_SPOTIFY) {
          strncpy(dismissedTrackTitle, uiSpTitle, sizeof(dismissedTrackTitle) - 1);
          dismissedTrackTitle[sizeof(dismissedTrackTitle) - 1] = '\0';
        }
        switchNextPage();
      }
    }
  } else {
    holdActive = false;
  }

  if (!holdHandled) {
    if (falling0 && (now - pressStart0 >= 20)) registerShortTap(0);
    if (falling1 && (now - pressStart1 >= 20)) registerShortTap(1);
  }

  if (!t0 && !t1) holdHandled = false;

  previousTouch0 = t0;
  previousTouch1 = t1;
}

void registerShortTap(int pin) {
  unsigned long now = millis();
  resetInteractionTimer();

  portENTER_CRITICAL(&netMux);
  totalTouchCount++;
  portEXIT_CRITICAL(&netMux);

  // Di layar Spotify, izinkan deteksi 1x Tap (pindah) vs 2x Tap (Next lagu)
  if (currentState == STATE_SPOTIFY) {
    tapCount++;
    lastTappedPin = pin;
    lastTapTime = now;
    return;
  }

  // Di halaman Dashboard / Jam / Telegram: 1x Tap langsung pindah halaman
  if (currentState != STATE_FACE) {
    switchNextPage();
    return;
  }

  // Di STATE_FACE: cek elusan kiri-kanan
  if (now - lastSwipeTime > SWIPE_WINDOW) {
    swipeCount = 0;
    lastSwipedPin = -1;
  }

  if (lastSwipedPin != -1 && lastSwipedPin != pin) {
    swipeCount++;
    lastSwipedPin = pin;
    lastSwipeTime = now;

    if (swipeCount >= 2) {
      tapCount = 0;
      swipeCount = 0;
      lastSwipedPin = -1;
      triggerMoodReaction(MOOD_PLEASED, 3200);
      return;
    }
  } else {
    lastSwipedPin = pin;
    lastSwipeTime = now;
  }

  tapCount++;
  lastTappedPin = pin;
  lastTapTime = now;
}

void switchNextPage() {
  resetInteractionTimer();
  inTransition = true;
  transitionWipeY = SCREEN_HEIGHT;

  if (currentState == STATE_FACE) {
    currentState = STATE_SPOTIFY;
    spPausedSince = 0;
    reactionActive = false;
  } else if (currentState == STATE_SPOTIFY) {
    currentState = STATE_DASHBOARD;
    readDHTData();
  } else if (currentState == STATE_DASHBOARD) {
    currentState = STATE_CLOCK;
  } else if (currentState == STATE_CLOCK) {
    currentState = STATE_TELEGRAM;
  } else {
    currentState = STATE_FACE;
    triggerMoodReaction(MOOD_HAPPY, 1000);
  }
}

void triggerMoodReaction(Mood mood, unsigned long durationMs) {
  setLook(LOOK_CENTER);
  setMood(mood);
  reactionActive = true;
  reactionStart = millis();
  reactionDuration = durationMs;
  spawnParticles();
}

// ============================================================================
// DHT11 & FACE BEHAVIOR
// ============================================================================
void readDHTData() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (!isnan(h) && !isnan(t)) {
    humidity = h;
    temperature = t;
    dhtValid = true;
  }
  lastDHTRead = millis();
}

void updateFaceBehavior() {
  unsigned long now = millis();

  if (tapCount > 0 && (now - lastTapTime > TAP_COMBO_WINDOW)) {
    int count = tapCount;
    int pin = lastTappedPin;
    tapCount = 0;
    swipeCount = 0;

    if (count == 1) {
      reactionActive = false;
      setMood(MOOD_NORMAL);
      setLook((pin == 0) ? LOOK_LEFT : LOOK_RIGHT);
      lookResetTime = now + 1300;
    } else if (count == 2) {
      triggerMoodReaction(MOOD_WINK_LOVE, 2800);
    } else if (count == 3) {
      triggerMoodReaction(MOOD_STARRY, 3200);
    } else if (count == 4) {
      triggerMoodReaction(MOOD_ANNOYED, 3000);
    } else {
      showingPopup = true;
      isPingPopup = true;
      popupStart = now;
      if (tgChatPaired && wifiConnected && tgBotConfigured) {
        strncpy(activePopupText, "Mengirim Ping ke HP via Telegram!", sizeof(activePopupText) - 1);
        activePopupText[sizeof(activePopupText) - 1] = '\0';
        portENTER_CRITICAL(&netMux);
        pendingTouchPing = true;
        portEXIT_CRITICAL(&netMux);
      } else {
        strncpy(activePopupText, "Ketik /start dulu di Bot Telegram!", sizeof(activePopupText) - 1);
        activePopupText[sizeof(activePopupText) - 1] = '\0';
      }
    }
  }

  if (reactionActive && (now - reactionStart > reactionDuration)) {
    reactionActive = false;
    setMood(MOOD_NORMAL);
    setLook(LOOK_CENTER);
  }

  if (!reactionActive && lookDirection != LOOK_CENTER && lookResetTime > 0 && now > lookResetTime) {
    setLook(LOOK_CENTER);
    lookResetTime = 0;
  }

  if (!reactionActive && lookDirection == LOOK_CENTER && now > nextIdleAction) {
    int action = random(0, 5);
    if (action == 0) {
      setLook(LOOK_LEFT);
      lookResetTime = now + 950;
    } else if (action == 1) {
      setLook(LOOK_RIGHT);
      lookResetTime = now + 950;
    } else if (action == 2) {
      setMood(MOOD_HAPPY);
      reactionActive = true;
      reactionStart = now;
      reactionDuration = 1400;
    } else {
      leftEye.nextBlinkTime = now;
    }
    nextIdleAction = now + random(6000, 11000);
  }

  // Jangan tidur saat Spotify sedang berputar aktif (biar tetap vibing!)
  if (!(spHasTrack && spIsPlaying) && (now - lastInteraction > SLEEP_TIMEOUT)) {
    enterSleep();
  }
}

// ============================================================================
// EYES & MOOD PHYSICS
// ============================================================================
void setupEyes() {
  leftEye.init(LEFT_EYE_BASE_X, EYE_BASE_Y, 32, 32);
  rightEye.init(RIGHT_EYE_BASE_X, EYE_BASE_Y, 32, 32);
}

void setLook(FaceDirection direction) {
  lookDirection = direction;
  float pupilTarget = 0.0f;
  float eyeShift = 0.0f;

  if (direction == LOOK_LEFT) {
    pupilTarget = -9.0f;
    eyeShift = -14.0f;
  } else if (direction == LOOK_RIGHT) {
    pupilTarget = 9.0f;
    eyeShift = 14.0f;
  }

  leftEye.targetPupilX = pupilTarget;
  rightEye.targetPupilX = pupilTarget;
  leftEye.targetX = LEFT_EYE_BASE_X + eyeShift;
  rightEye.targetX = RIGHT_EYE_BASE_X + eyeShift;
}

void setMood(Mood mood) {
  currentMood = mood;
  leftEye.targetY = EYE_BASE_Y;
  rightEye.targetY = EYE_BASE_Y;

  switch (mood) {
    case MOOD_NORMAL:
      leftEye.targetW = rightEye.targetW = 32;
      leftEye.targetH = rightEye.targetH = 32;
      leftEye.targetPupilY = rightEye.targetPupilY = 0;
      break;
    case MOOD_HAPPY:
      leftEye.targetW = rightEye.targetW = 33;
      leftEye.targetH = rightEye.targetH = 22;
      leftEye.targetPupilY = rightEye.targetPupilY = -2;
      break;
    case MOOD_PLEASED:
      leftEye.targetW = rightEye.targetW = 34;
      leftEye.targetH = rightEye.targetH = 14;
      leftEye.targetPupilY = rightEye.targetPupilY = -2;
      break;
    case MOOD_WINK_LOVE:
      leftEye.targetW = 32;
      leftEye.targetH = 30;
      rightEye.targetW = 34;
      rightEye.targetH = 8;
      leftEye.targetY = EYE_BASE_Y - 2;
      rightEye.targetY = EYE_BASE_Y + 2;
      break;
    case MOOD_STARRY:
      leftEye.targetW = rightEye.targetW = 34;
      leftEye.targetH = rightEye.targetH = 34;
      leftEye.targetY = rightEye.targetY = EYE_BASE_Y - 2;
      break;
    case MOOD_ANNOYED:
      leftEye.targetW = rightEye.targetW = 32;
      leftEye.targetH = rightEye.targetH = 20;
      leftEye.targetPupilY = rightEye.targetPupilY = 2;
      break;
    case MOOD_SLEEPY:
      leftEye.targetW = rightEye.targetW = 32;
      leftEye.targetH = rightEye.targetH = 14;
      break;
  }
}

void updateEyePhysics() {
  leftEye.update();
  rightEye.update();
}

void updateBlink() {
  unsigned long now = millis();

  if (currentMood == MOOD_PLEASED || currentMood == MOOD_WINK_LOVE ||
      currentMood == MOOD_STARRY || currentMood == MOOD_ANNOYED) {
    leftEye.blinking = rightEye.blinking = false;
    return;
  }

  if (!leftEye.blinking && now > leftEye.nextBlinkTime) {
    leftEye.blinking = rightEye.blinking = true;
    leftEye.lastBlink = now;
    leftEye.nextBlinkTime = now + random(2400, 5200);
  }

  if (leftEye.blinking) {
    leftEye.targetH = rightEye.targetH = 4;
    if (now - leftEye.lastBlink > 95) {
      leftEye.blinking = rightEye.blinking = false;
      setMood(currentMood);
    }
  }
}

// ============================================================================
// PARTICLES SYSTEM
// ============================================================================
void initParticles() {
  for (int i = 0; i < 5; i++) particles[i].active = false;
}

void spawnParticles() {
  int xs[5] = { 10, 26, 64, 102, 118 };
  for (int i = 0; i < 5; i++) {
    particles[i].x = (float)xs[i];
    particles[i].y = (float)random(28, 56);
    particles[i].speedY = 0.55f + (random(0, 40) / 100.0f);
    particles[i].phase = random(0, 628) / 100.0f;
    particles[i].size = random(3, 6);
    particles[i].active = true;
  }
}

void updateAndDrawParticles() {
  if (!reactionActive) return;

  for (int i = 0; i < 5; i++) {
    if (!particles[i].active) continue;

    particles[i].y -= particles[i].speedY;
    int drawX = (int)(particles[i].x + sin((millis() / 180.0f) + particles[i].phase) * 3.0f);
    int drawY = (int)particles[i].y;
    if (drawY < 3) particles[i].y = 58.0f;

    if (currentMood == MOOD_PLEASED || currentMood == MOOD_WINK_LOVE) {
      if (i % 2 == 0 || currentMood == MOOD_PLEASED) drawHeart(drawX, drawY, particles[i].size);
    } else if (currentMood == MOOD_STARRY) {
      drawSparkle(drawX, drawY, particles[i].size - 1);
    }
  }
}

// ============================================================================
// CINEMATIC BOOT, ESP32-C3 WIFI FIX, & GREETING
// ============================================================================
void setupDisplay() {
  Wire.begin(SDA_PIN, SCL_PIN);
  delay(100);

  if (!display.begin(0x3C, true)) {
    while (1) delay(1000);
  }

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.display();
}

void showCyberBootScreen() {
  for (int step = 0; step <= 25; step++) {
    display.clearDisplay();
    drawCornerBrackets(2, 2, 124, 60, 8);

    display.drawRoundRect(50, 6, 28, 16, 4, SH110X_WHITE);
    display.fillCircle(58, 14, 2, SH110X_WHITE);
    display.fillCircle(70, 14, 2, SH110X_WHITE);
    display.drawLine(64, 2, 64, 6, SH110X_WHITE);
    display.fillCircle(64, 2, 1, SH110X_WHITE);

    drawCenteredText("PIKO OS v4.0", 26, 1);

    display.drawRoundRect(18, 40, 92, 9, 3, SH110X_WHITE);
    int barW = (step * 86) / 25;
    if (barW > 0) display.fillRoundRect(21, 42, barW, 5, 2, SH110X_WHITE);

    drawCenteredText(step < 14 ? "SPOTIFY + IoT..." : "SYSTEM READY!", 52, 1);
    display.display();
    delay(28);
  }
  delay(180);
}

void setupWiFiAnimated() {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_STA);

  // WAJIB UNTUK ESP32-C3 SUPERMINI (Fix pantulan antena keramik bawaan)
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  unsigned long start = millis();
  int frame = 0;

  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    display.clearDisplay();
    drawCornerBrackets(2, 2, 124, 60, 6);

    int cx = 64, cy = 22;
    display.fillCircle(cx, cy, 2, SH110X_WHITE);
    int wave = frame % 4;
    if (wave >= 1) display.drawCircle(cx, cy, 6, SH110X_WHITE);
    if (wave >= 2) display.drawCircle(cx, cy, 11, SH110X_WHITE);
    if (wave >= 3) display.drawCircle(cx, cy, 16, SH110X_WHITE);
    display.fillRect(44, cy + 3, 40, 18, SH110X_BLACK);

    char ssidLine[24];
    snprintf(ssidLine, sizeof(ssidLine), "WIFI: %s", WIFI_SSID);
    drawCenteredText(ssidLine, 34, 1);

    display.drawRect(28, 48, 72, 5, SH110X_WHITE);
    int sliderX = 30 + ((frame * 6) % 54);
    display.fillRect(sliderX, 49, 14, 3, SH110X_WHITE);

    display.display();
    frame++;
    delay(120);
  }

  display.clearDisplay();
  drawCornerBrackets(2, 2, 124, 60, 8);

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    display.fillRoundRect(14, 12, 100, 16, 4, SH110X_WHITE);
    drawCenteredText("ONLINE! V4.0", 16, 1, SH110X_BLACK);
    drawCenteredText("Syncing NTP Time...", 36, 1);
    display.display();

    struct tm timeinfo;
    unsigned long ntpStart = millis();
    while (!getLocalTime(&timeinfo, 100) && millis() - ntpStart < 2500) {
      delay(100);
    }
    if (getLocalTime(&timeinfo, 50)) timeSynced = true;
    delay(350);
  } else {
    wifiConnected = false;
    wl_status_t st = WiFi.status();
    display.drawRoundRect(14, 12, 100, 16, 4, SH110X_WHITE);
    drawCenteredText("OFFLINE MODE", 16, 1);
    if (st == WL_NO_SSID_AVAIL) {
      drawCenteredText("SSID Tidak Ketemu!", 34, 1);
      drawCenteredText("(Wajib WiFi 2.4GHz)", 46, 1);
    } else {
      drawCenteredText("Gagal Konek WiFi!", 34, 1);
      drawCenteredText("Cek Sandi / Sinyal", 46, 1);
    }
    display.display();
    delay(1500);
  }
}

void showWakeupGreeting() {
  for (int f = 0; f < 20; f++) {
    display.clearDisplay();

    int eh = min(26, 4 + f * 2);
    int ey = 10 + (26 - eh) / 2;

    display.fillRoundRect(26, ey, 28, eh, 6, SH110X_WHITE);
    if (f > 9) {
      display.fillRoundRect(74, 20, 28, 5, 2, SH110X_WHITE);
      drawMusicNote(110, 10);
      drawSparkle(14, 14, 4);
    } else {
      display.fillRoundRect(74, ey, 28, eh, 6, SH110X_WHITE);
    }

    if (eh > 12) {
      display.fillRoundRect(35, ey + 6, 10, min(12, eh - 8), 3, SH110X_BLACK);
      display.fillCircle(37, ey + 8, 2, SH110X_WHITE);
    }

    display.fillRoundRect(10, 45, 108, 15, 4, SH110X_WHITE);
    drawCenteredText("PIKO V4.0 READY!", 49, 1, SH110X_BLACK);

    display.display();
    delay(42);
  }
  delay(500);
}

// ============================================================================
// UI HELPERS & VECTOR ICONS
// ============================================================================
void drawCenteredText(const char* text, int y, int textSize) {
  drawCenteredText(text, y, textSize, SH110X_WHITE);
}

void drawCenteredText(const char* text, int y, int textSize, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;

  display.setTextSize(textSize);
  display.setTextColor(color);
  display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  int x = (SCREEN_WIDTH - (int)w) / 2;
  display.setCursor(x, y);
  display.print(text);
  display.setTextColor(SH110X_WHITE);
}

void drawCornerBrackets(int x, int y, int w, int h, int len) {
  display.drawFastHLine(x, y, len, SH110X_WHITE);
  display.drawFastVLine(x, y, len, SH110X_WHITE);
  display.drawFastHLine(x + w - len, y, len, SH110X_WHITE);
  display.drawFastVLine(x + w - 1, y, len, SH110X_WHITE);
  display.drawFastHLine(x, y + h - 1, len, SH110X_WHITE);
  display.drawFastVLine(x, y + h - len, len, SH110X_WHITE);
  display.drawFastHLine(x + w - len, y + h - 1, len, SH110X_WHITE);
  display.drawFastVLine(x + w - 1, y + h - len, len, SH110X_WHITE);
}

void drawWiFiIcon(int x, int y, int bars) {
  for (int i = 0; i < 3; i++) {
    int bh = (i + 1) * 2 + 1;
    if (i < bars) display.fillRect(x + i * 3, y + (7 - bh), 2, bh, SH110X_BLACK);
    else display.drawPixel(x + i * 3, y + 6, SH110X_BLACK);
  }
}

void drawPaperPlaneIcon(int x, int y, uint16_t color) {
  display.drawLine(x, y + 4, x + 10, y, color);
  display.drawLine(x + 10, y, x + 7, y + 9, color);
  display.drawLine(x + 7, y + 9, x + 4, y + 6, color);
  display.drawLine(x, y + 4, x + 4, y + 6, color);
  display.drawLine(x + 4, y + 6, x + 10, y, color);
}

void drawEnvelopeIcon(int x, int y, uint16_t color) {
  display.drawRect(x, y, 13, 9, color);
  display.drawLine(x, y, x + 6, y + 5, color);
  display.drawLine(x + 12, y, x + 6, y + 5, color);
}

void drawSpotifyLogo(int x, int y, uint16_t bgColor, uint16_t waveColor) {
  // Ikon bulat Spotify mini 9x9 px dengan 3 garis gelombang suara
  display.fillCircle(x + 4, y + 4, 4, bgColor);
  display.drawFastHLine(x + 2, y + 2, 5, waveColor);
  display.drawFastHLine(x + 2, y + 4, 4, waveColor);
  display.drawFastHLine(x + 3, y + 6, 3, waveColor);
}

void drawMusicNote(int x, int y) {
  // Not balok lucu 7x9 px
  display.fillCircle(x + 1, y + 7, 2, SH110X_WHITE);
  display.drawFastVLine(x + 3, y + 1, 7, SH110X_WHITE);
  display.drawLine(x + 3, y + 1, x + 7, y, SH110X_WHITE);
  display.drawLine(x + 3, y + 2, x + 7, y + 1, SH110X_WHITE);
  display.drawFastVLine(x + 7, y, 5, SH110X_WHITE);
  display.fillCircle(x + 5, y + 6, 2, SH110X_WHITE);
}

void drawHeart(int16_t x, int16_t y, int size) {
  if (size < 2) return;
  int r = size / 2;
  display.fillCircle(x - r + 1, y - r / 2, r, SH110X_WHITE);
  display.fillCircle(x + r - 1, y - r / 2, r, SH110X_WHITE);
  display.fillTriangle(x - size + 1, y - r / 2 + 1,
                       x + size - 1, y - r / 2 + 1,
                       x, y + size, SH110X_WHITE);
}

void drawSparkle(int16_t cx, int16_t cy, int r) {
  if (r < 1) r = 2;
  display.drawFastHLine(cx - r, cy, r * 2 + 1, SH110X_WHITE);
  display.drawFastVLine(cx, cy - r, r * 2 + 1, SH110X_WHITE);
  display.drawPixel(cx - 1, cy - 1, SH110X_WHITE);
  display.drawPixel(cx + 1, cy - 1, SH110X_WHITE);
  display.drawPixel(cx - 1, cy + 1, SH110X_WHITE);
  display.drawPixel(cx + 1, cy + 1, SH110X_WHITE);
}

void drawStarShape(int16_t cx, int16_t cy, int r) {
  display.fillTriangle(cx, cy - r, cx - r / 3, cy, cx + r / 3, cy, SH110X_BLACK);
  display.fillTriangle(cx, cy + r, cx - r / 3, cy, cx + r / 3, cy, SH110X_BLACK);
  display.fillTriangle(cx - r, cy, cx, cy - r / 3, cx, cy + r / 3, SH110X_BLACK);
  display.fillTriangle(cx + r, cy, cx, cy - r / 3, cx, cy + r / 3, SH110X_BLACK);
  display.fillCircle(cx, cy, 2, SH110X_WHITE);
}

void drawAngryMark(int16_t x, int16_t y) {
  display.drawLine(x, y + 3, x + 3, y + 3, SH110X_WHITE);
  display.drawLine(x + 3, y, x + 3, y + 3, SH110X_WHITE);
  display.drawLine(x + 6, y, x + 6, y + 3, SH110X_WHITE);
  display.drawLine(x + 6, y + 3, x + 9, y + 3, SH110X_WHITE);
  display.drawLine(x, y + 6, x + 3, y + 6, SH110X_WHITE);
  display.drawLine(x + 3, y + 6, x + 3, y + 9, SH110X_WHITE);
  display.drawLine(x + 6, y + 6, x + 9, y + 6, SH110X_WHITE);
  display.drawLine(x + 6, y + 6, x + 6, y + 9, SH110X_WHITE);
}

void applyTransitionOverlay() {
  if (!inTransition) return;
  if (transitionWipeY > 0) {
    display.fillRect(0, 0, SCREEN_WIDTH, transitionWipeY, SH110X_BLACK);
    display.drawFastHLine(0, transitionWipeY, SCREEN_WIDTH, SH110X_WHITE);
    transitionWipeY -= 16;
  } else {
    inTransition = false;
  }
}

// ============================================================================
// PAGE 1: PIKO FACE + MODE "VIBING" SAAT SPOTIFY BERPUTAR DI BACKGROUND
// ============================================================================
void drawFace() {
  display.clearDisplay();

  int shakeX = 0, shakeY = 0;
  if (currentMood == MOOD_ANNOYED) {
    shakeX = random(-2, 3);
    shakeY = random(-1, 2);
  } else if (spHasTrack && spIsPlaying && currentMood == MOOD_NORMAL) {
    // Mode VIBING: Wajah PIKO bergoyang halus mengikuti irama musik Spotify!
    shakeY = (int)(sin(millis() / 160.0f) * 2.5f);
    shakeX = (int)(cos(millis() / 320.0f) * 1.5f);
  }

  updateAndDrawParticles();
  drawStyledEye(leftEye, true, shakeX, shakeY);
  drawStyledEye(rightEye, false, shakeX, shakeY);
  drawMouth(shakeX, shakeY);

  // Not balok melayang saat musik Spotify sedang diputar di background!
  if (spHasTrack && spIsPlaying) {
    int noteY1 = 10 - (int)((millis() / 80) % 10);
    int noteY2 = 16 - (int)(((millis() + 400) / 80) % 10);
    drawMusicNote(4, max(1, noteY1));
    drawMusicNote(116, max(1, noteY2));
  } else if (tgBotOnline) {
    display.fillCircle(124, 3, 1, SH110X_WHITE);
  }

  if (currentMood == MOOD_ANNOYED && ((millis() / 160) % 2 == 0)) {
    drawAngryMark(108 + shakeX, 5 + shakeY);
  } else if (currentMood == MOOD_WINK_LOVE) {
    float pulse = (sin(millis() / 140.0f) + 1.0f) * 0.5f;
    drawHeart(110, 12 - (int)(pulse * 4), 5 + (int)(pulse * 2));
  }

  if (holdActive && !holdHandled && (millis() - holdStart > 180)) {
    int prog = constrain((int)((millis() - holdStart) * 128 / HOLD_DURATION), 0, 128);
    display.fillRect(0, 62, prog, 2, SH110X_WHITE);
  }

  applyTransitionOverlay();
  display.display();
}

void drawStyledEye(Eye& e, bool isLeft, int shakeX, int shakeY) {
  int iw = max(2, (int)e.w);
  int ih = max(2, (int)e.h);
  int ix = (int)e.x + shakeX;
  int iy = (int)(e.y + (32 - ih) / 2.0f) + shakeY;

  if (currentMood == MOOD_PLEASED || (currentMood == MOOD_HAPPY && reactionActive)) {
    float pulse = sin(millis() / 130.0f) * 1.5f;
    int hCurve = max(6, (int)(14 + pulse));
    display.fillRoundRect(ix, iy + 2, iw, hCurve, 6, SH110X_WHITE);
    display.fillRoundRect(ix + 3, iy + 7, iw - 6, hCurve, 5, SH110X_BLACK);
    return;
  }

  if (currentMood == MOOD_WINK_LOVE && !isLeft) {
    display.fillRoundRect(ix, iy + 4, iw, 12, 5, SH110X_WHITE);
    display.fillRoundRect(ix + 3, iy + 8, iw - 6, 12, 4, SH110X_BLACK);
    return;
  }

  if (currentMood == MOOD_STARRY) {
    display.fillRoundRect(ix, iy, iw, ih, 9, SH110X_WHITE);
    float bounce = sin(millis() / 110.0f) * 2.0f;
    drawStarShape(ix + iw / 2, iy + ih / 2, 10 + (int)bounce);
    display.fillCircle(ix + 7, iy + 7, 2, SH110X_BLACK);
    return;
  }

  if (currentMood == MOOD_ANNOYED) {
    display.fillRoundRect(ix, iy, iw, ih, 5, SH110X_WHITE);
    if (isLeft) {
      display.fillTriangle(ix - 1, iy - 1, ix + iw + 1, iy - 1, ix + iw + 1, iy + 9, SH110X_BLACK);
    } else {
      display.fillTriangle(ix - 1, iy - 1, ix + iw + 1, iy - 1, ix - 1, iy + 9, SH110X_BLACK);
    }
    int px = ix + iw / 2 - 4;
    int py = iy + ih / 2 - 2;
    display.fillRoundRect(px, py, 8, 9, 3, SH110X_BLACK);
    display.drawPixel(px + 2, py + 2, SH110X_WHITE);
    return;
  }

  int r = min(8, ih / 3);
  display.fillRoundRect(ix, iy, iw, ih, r, SH110X_WHITE);

  if (ih > 6) {
    int pupilW = 11;
    int pupilH = min(18, ih - 4);
    int px = ix + iw / 2 - pupilW / 2 + (int)e.pupilX;
    int py = iy + ih / 2 - pupilH / 2 + (int)e.pupilY;

    px = constrain(px, ix + 2, ix + iw - pupilW - 2);
    py = constrain(py, iy + 2, iy + ih - pupilH - 2);

    if (pupilH > 2) display.fillRoundRect(px, py, pupilW, pupilH, min(4, pupilH / 2), SH110X_BLACK);
    if (ih > 14 && pupilH > 8) {
      display.fillCircle(px + 3, py + 4, 2, SH110X_WHITE);
      display.drawPixel(px + pupilW - 3, py + pupilH - 3, SH110X_WHITE);
    }
  }

  if (currentMood == MOOD_WINK_LOVE) {
    int by = iy + ih + 2;
    display.drawLine(ix + 4, by, ix + 8, by - 2, SH110X_WHITE);
    display.drawLine(ix + 10, by, ix + 14, by - 2, SH110X_WHITE);
  }
}

void drawMouth(int shakeX, int shakeY) {
  int y = 52 + shakeY;
  float eyeCenterX = (leftEye.x + (leftEye.w / 2.0f) + rightEye.x + (rightEye.w / 2.0f)) / 2.0f;
  int cx = (int)eyeCenterX + shakeX;

  if (currentMood == MOOD_PLEASED || currentMood == MOOD_WINK_LOVE || currentMood == MOOD_HAPPY) {
    display.drawCircle(cx - 4, y - 1, 4, SH110X_WHITE);
    display.drawCircle(cx + 4, y - 1, 4, SH110X_WHITE);
    display.fillRect(cx - 9, y - 5, 19, 4, SH110X_BLACK);
  } else if (currentMood == MOOD_STARRY) {
    display.fillRoundRect(cx - 6, y - 2, 12, 8, 4, SH110X_WHITE);
    display.fillRect(cx - 6, y - 3, 12, 3, SH110X_BLACK);
  } else if (currentMood == MOOD_ANNOYED) {
    display.drawLine(cx - 6, y + 2, cx - 2, y - 1, SH110X_WHITE);
    display.drawLine(cx - 2, y - 1, cx + 2, y + 2, SH110X_WHITE);
    display.drawLine(cx + 2, y + 2, cx + 6, y - 1, SH110X_WHITE);
  } else if (lookDirection != LOOK_CENTER) {
    display.fillCircle(cx, y + 1, 3, SH110X_WHITE);
    display.fillCircle(cx, y + 1, 1, SH110X_BLACK);
  } else {
    display.drawFastHLine(cx - 4, y + 1, 9, SH110X_WHITE);
    display.drawPixel(cx - 5, y, SH110X_WHITE);
    display.drawPixel(cx + 5, y, SH110X_WHITE);
  }
}

// ============================================================================
// PAGE 2: SPOTIFY NOW PLAYING OLED PLAYER (VINYL + EQUALIZER + MARQUEE)
// ============================================================================
void drawSpinningVinyl(int cx, int cy, int r, bool spinning) {
  if (spinning) {
    vinylAngle += 0.16f;
    if (vinylAngle > 6.283f) vinylAngle -= 6.283f;
  }

  // Piringan hitam dengan 2 lingkaran alur & lubang tengah
  display.drawCircle(cx, cy, r, SH110X_WHITE);
  display.drawCircle(cx, cy, r - 3, SH110X_WHITE);
  display.fillCircle(cx, cy, 4, SH110X_WHITE);
  display.fillCircle(cx, cy, 1, SH110X_BLACK);

  // Efek pantulan cahaya berputar pada piringan vinyl
  int gx1 = cx + (int)(cos(vinylAngle) * (r - 2));
  int gy1 = cy + (int)(sin(vinylAngle) * (r - 2));
  int gx2 = cx - (int)(cos(vinylAngle) * (r - 2));
  int gy2 = cy - (int)(sin(vinylAngle) * (r - 2));
  display.fillCircle(gx1, gy1, 1, SH110X_WHITE);
  display.drawPixel(gx2, gy2, SH110X_WHITE);
}

void drawMarqueeText(const char* text, int xLeft, int y, int boxWidth, unsigned long& scrollTimer) {
  int textPx = (int)strlen(text) * 6;
  display.setTextWrap(false);
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);

  if (textPx <= boxWidth) {
    display.setCursor(xLeft, y);
    display.print(text);
  } else {
    int maxOffset = textPx - boxWidth + 10;
    unsigned long elapsed = millis() - scrollTimer;
    int offset = 0;
    unsigned long holdMs = 1200;
    unsigned long scrollDuration = (unsigned long)maxOffset * 45UL;
    unsigned long cycle = holdMs + scrollDuration + holdMs;
    unsigned long t = elapsed % cycle;

    if (t < holdMs) offset = 0;
    else if (t < holdMs + scrollDuration) offset = (int)((t - holdMs) / 45UL);
    else offset = maxOffset;

    display.setCursor(xLeft - offset, y);
    display.print(text);
  }
  display.setTextWrap(true);
}

void drawSpotifyPage() {
  display.clearDisplay();

  bool hasTrack, playing, demo;
  unsigned long pMs, dMs, syncMs;

  portENTER_CRITICAL(&netMux);
  hasTrack = spHasTrack;
  playing = spIsPlaying;
  demo = spDemoMode;
  pMs = spProgressMs;
  dMs = spDurationMs;
  syncMs = spLastSyncMillis;
  portEXIT_CRITICAL(&netMux);

  // 1. Jika belum dikonfigurasi dan belum ada demo lagu
  if (!hasTrack) {
    display.fillRoundRect(0, 0, 128, 12, 2, SH110X_WHITE);
    drawSpotifyLogo(3, 1, SH110X_BLACK, SH110X_WHITE);
    display.setTextSize(1);
    display.setTextColor(SH110X_BLACK);
    display.setCursor(16, 2);
    display.print("SPOTIFY PLAYER");
    display.setTextColor(SH110X_WHITE);

    display.drawRoundRect(0, 15, 128, 36, 4, SH110X_WHITE);
    if (!spConfigured) {
      drawCenteredText("TOKEN SPOTIFY KOSONG", 21, 1);
      drawCenteredText("Atau tes via Telegram:", 32, 1);
      drawCenteredText("/lagu Judul - Artis", 41, 1);
    } else if (!wifiConnected) {
      drawCenteredText("WIFI OFFLINE", 27, 1);
      drawCenteredText("Menunggu Koneksi...", 39, 1);
    } else {
      drawCenteredText("TIDAK ADA LAGU", 24, 1);
      drawCenteredText("Putar Spotify di HP!", 36, 1);
    }
    drawCenteredText("[TAP: SUHU]", 55, 1);
    applyTransitionOverlay();
    display.display();
    return;
  }

  // Hitung progress real-time halus di antara polling API
  unsigned long liveProgMs = pMs;
  if (playing) {
    liveProgMs += (millis() - syncMs);
    if (dMs > 0 && liveProgMs > dMs) liveProgMs = dMs;
  }

  // 2. Gambar teks judul & artis lebih dulu (nanti sisi kirinya ditutupi masker vinyl agar tidak tembus!)
  drawMarqueeText(uiSpTitle, 31, 17, 95, spTitleScrollStart);
  drawMarqueeText(uiSpArtist, 31, 29, 95, spArtistScrollStart);

  // Masker hitam di sisi kiri (x = 0..29) + Piringan Vinyl berputar di atasnya!
  display.fillRect(0, 13, 30, 32, SH110X_BLACK);
  drawSpinningVinyl(14, 28, 12, playing);

  // Garis pemisah tipis + badge kecil status
  display.drawFastHLine(31, 40, 94, SH110X_WHITE);

  // 3. Header Bar Solid Putih + Logo Spotify + Equalizer 5-Bar Live!
  display.fillRoundRect(0, 0, 128, 12, 2, SH110X_WHITE);
  drawSpotifyLogo(3, 1, SH110X_BLACK, SH110X_WHITE);
  display.setTextSize(1);
  display.setTextColor(SH110X_BLACK);
  display.setCursor(16, 2);
  display.print(playing ? (demo ? "DEMO PLAY" : "NOW PLAYING") : "PAUSED");

  // Update & gambar 5-Bar Equalizer hidup di kanan header
  if (millis() - lastEqUpdate > 90) {
    lastEqUpdate = millis();
    for (int i = 0; i < 5; i++) {
      eqLevels[i] = playing ? random(2, 9) : 2;
    }
  }
  for (int i = 0; i < 5; i++) {
    int bh = eqLevels[i];
    display.fillRect(102 + i * 4, 10 - bh, 3, bh, SH110X_BLACK);
  }
  display.setTextColor(SH110X_WHITE);

  // 4. Progress Bar Musik + Playhead Knob
  display.drawRoundRect(3, 46, 122, 6, 2, SH110X_WHITE);
  int barFill = (dMs > 0) ? constrain((int)((liveProgMs * 118UL) / dMs), 0, 118) : 0;
  if (barFill > 0) {
    display.fillRect(5, 48, barFill, 2, SH110X_WHITE);
  }
  display.fillCircle(5 + barFill, 49, 2, SH110X_WHITE);

  // 5. Timestamps Kiri & Kanan + Ikon Play/Pause di Tengah
  int curSec = (int)(liveProgMs / 1000UL);
  int totSec = (int)(dMs / 1000UL);
  char tCur[8], tTot[8];
  snprintf(tCur, sizeof(tCur), "%02d:%02d", curSec / 60, curSec % 60);
  snprintf(tTot, sizeof(tTot), "%02d:%02d", totSec / 60, totSec % 60);

  display.setTextSize(1);
  display.setCursor(3, 55);
  display.print(tCur);

  display.setCursor(95, 55);
  display.print(tTot);

  if (playing) {
    // Ikon Play Segitiga di tengah bawah
    display.fillTriangle(61, 55, 61, 62, 67, 58, SH110X_WHITE);
  } else {
    // Ikon Pause ||
    display.fillRect(60, 55, 2, 7, SH110X_WHITE);
    display.fillRect(65, 55, 2, 7, SH110X_WHITE);
  }

  applyTransitionOverlay();
  display.display();
}

// ============================================================================
// PAGE 3: ENVIRONMENT DASHBOARD (SUHU & KELEMBAPAN)
// ============================================================================
void drawThermometerIcon(int x, int y, float temp) {
  display.drawRoundRect(x + 2, y, 5, 18, 2, SH110X_WHITE);
  display.fillCircle(x + 4, y + 19, 4, SH110X_WHITE);
  display.drawFastHLine(x + 8, y + 3, 2, SH110X_WHITE);
  display.drawFastHLine(x + 8, y + 7, 2, SH110X_WHITE);
  display.drawFastHLine(x + 8, y + 11, 2, SH110X_WHITE);

  int fillH = constrain((int)((temp - 15.0f) * 14.0f / 25.0f), 2, 14);
  if ((millis() / 400) % 2 == 0 && fillH < 14) fillH += 1;
  display.fillRect(x + 3, y + 16 - fillH, 3, fillH + 2, SH110X_WHITE);
  display.drawPixel(x + 3, y + 18, SH110X_BLACK);
}

void drawDropletIcon(int x, int y, float hum) {
  display.fillTriangle(x + 5, y + 1, x + 1, y + 13, x + 9, y + 13, SH110X_WHITE);
  display.fillCircle(x + 5, y + 15, 4, SH110X_WHITE);
  display.drawPixel(x + 3, y + 14, SH110X_BLACK);
  display.drawPixel(x + 3, y + 15, SH110X_BLACK);
  display.drawPixel(x + 4, y + 16, SH110X_BLACK);

  if ((millis() / 350) % 2 == 0) {
    display.drawFastHLine(x + 2, y + 22, 7, SH110X_WHITE);
  }
}

void drawDashboardPage() {
  display.clearDisplay();

  display.fillRoundRect(0, 0, 128, 12, 2, SH110X_WHITE);
  display.setTextSize(1);
  display.setTextColor(SH110X_BLACK);
  display.setCursor(4, 2);
  display.print("ENVIRO MONITOR");

  drawWiFiIcon(115, 2, wifiConnected ? 3 : 0);
  struct tm timeinfo;
  if (timeSynced && getLocalTime(&timeinfo, 10)) {
    char hm[6];
    strftime(hm, sizeof(hm), "%H:%M", &timeinfo);
    display.setCursor(82, 2);
    display.print(hm);
  }
  display.setTextColor(SH110X_WHITE);

  // Kartu Suhu
  display.drawRoundRect(0, 14, 62, 37, 4, SH110X_WHITE);
  drawThermometerIcon(3, 17, temperature);

  int tempInt = (int)temperature;
  int tempDec = abs((int)(temperature * 10.0f) % 10);

  display.setTextSize(2);
  display.setCursor(16, 18);
  if (dhtValid) display.printf("%2d", tempInt);
  else display.print("--");

  display.drawCircle(43, 19, 2, SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(48, 18);
  display.print("C");
  display.setCursor(42, 27);
  if (dhtValid) display.printf(".%d", tempDec);
  else display.print(".0");

  display.drawRect(4, 43, 54, 5, SH110X_WHITE);
  int tBar = dhtValid ? constrain((int)((temperature - 16.0f) * 50.0f / 24.0f), 2, 50) : 0;
  if (tBar > 0) display.fillRect(6, 44, tBar, 3, SH110X_WHITE);

  // Kartu Kelembapan
  display.drawRoundRect(66, 14, 62, 37, 4, SH110X_WHITE);
  drawDropletIcon(69, 17, humidity);

  int humInt = constrain((int)humidity, 0, 99);
  display.setTextSize(2);
  display.setCursor(82, 18);
  if (dhtValid) display.printf("%2d", humInt);
  else display.print("--");

  display.setTextSize(1);
  display.setCursor(108, 18);
  display.print("%");
  display.setCursor(108, 27);
  display.print("RH");

  display.drawRect(70, 43, 54, 5, SH110X_WHITE);
  int hBar = dhtValid ? constrain((int)(humidity * 50.0f / 100.0f), 2, 50) : 0;
  if (hBar > 0) display.fillRect(72, 44, hBar, 3, SH110X_WHITE);

  if (!dhtValid) {
    drawCenteredText("MEMBACA DHT11...", 54, 1);
  } else if (temperature >= 32.0f) {
    if (((millis() / 450) % 2) == 0) {
      display.fillRoundRect(4, 53, 120, 11, 3, SH110X_WHITE);
      drawCenteredText("GERAH! MINUM AIR >", 55, 1, SH110X_BLACK);
    } else {
      drawCenteredText("GERAH! [TAP: JAM]", 55, 1);
    }
  } else if (temperature >= 29.5f) {
    drawCenteredText("HANGAT  |  [TAP: JAM]", 55, 1);
  } else if (temperature < 23.0f) {
    drawCenteredText("SEJUK * |  [TAP: JAM]", 55, 1);
  } else {
    drawCenteredText("NYAMAN :3 | [TAP: JAM]", 55, 1);
  }

  applyTransitionOverlay();
  display.display();
}

// ============================================================================
// PAGE 4: CYBER DESK CLOCK
// ============================================================================
void drawMiniPeekPiko(int baseX, int baseY) {
  display.drawRoundRect(baseX, baseY, 34, 18, 6, SH110X_WHITE);
  int eyeShift = ((millis() / 1800) % 3) - 1;
  bool blinkNow = ((millis() % 3200) < 120);

  if (blinkNow) {
    display.drawFastHLine(baseX + 7, baseY + 8, 6, SH110X_WHITE);
    display.drawFastHLine(baseX + 21, baseY + 8, 6, SH110X_WHITE);
  } else {
    display.fillRoundRect(baseX + 7 + eyeShift, baseY + 5, 6, 6, 2, SH110X_WHITE);
    display.fillRoundRect(baseX + 21 + eyeShift, baseY + 5, 6, 6, 2, SH110X_WHITE);
  }
}

void drawClockPage() {
  display.clearDisplay();
  drawCornerBrackets(0, 0, 128, 64, 7);

  struct tm timeinfo;
  const char* namaHari[7] = { "MIN", "SEN", "SEL", "RAB", "KAM", "JUM", "SAB" };
  const char* namaBulan[12] = { "JAN", "FEB", "MAR", "APR", "MEI", "JUN",
                                "JUL", "AGU", "SEP", "OKT", "NOV", "DES" };

  if (timeSynced && getLocalTime(&timeinfo, 10)) {
    char dateBuf[24];
    snprintf(dateBuf, sizeof(dateBuf), "%s, %02d %s %04d",
             namaHari[timeinfo.tm_wday % 7],
             timeinfo.tm_mday,
             namaBulan[timeinfo.tm_mon % 12],
             timeinfo.tm_year + 1900);
    drawCenteredText(dateBuf, 4, 1);

    display.drawRoundRect(10, 15, 108, 25, 4, SH110X_WHITE);
    char timeBuf[12];
    strftime(timeBuf, sizeof(timeBuf), (((millis() / 500) % 2) == 0) ? "%H:%M:%S" : "%H %M %S", &timeinfo);
    drawCenteredText(timeBuf, 20, 2);
  } else {
    drawCenteredText("OFFLINE UPTIME", 4, 1);
    display.drawRoundRect(10, 15, 108, 25, 4, SH110X_WHITE);

    unsigned long totalSec = millis() / 1000;
    char upBuf[12];
    snprintf(upBuf, sizeof(upBuf), "%02lu:%02lu:%02lu",
             (totalSec / 3600) % 100, (totalSec % 3600) / 60, totalSec % 60);
    drawCenteredText(upBuf, 20, 2);
  }

  drawMiniPeekPiko(8, 46);

  display.fillRoundRect(48, 45, 74, 15, 3, SH110X_WHITE);
  display.setTextSize(1);
  display.setTextColor(SH110X_BLACK);
  display.setCursor(52, 49);
  display.print("TAP: TG HUB");
  display.setTextColor(SH110X_WHITE);

  applyTransitionOverlay();
  display.display();
}

// ============================================================================
// PAGE 5: TELEGRAM & SPOTIFY IOT HUB SCREEN + POPUP MODAL
// ============================================================================
void drawTelegramPage() {
  display.clearDisplay();

  display.fillRoundRect(0, 0, 128, 12, 2, SH110X_WHITE);
  drawPaperPlaneIcon(4, 1, SH110X_BLACK);
  display.setTextSize(1);
  display.setTextColor(SH110X_BLACK);
  display.setCursor(19, 2);
  display.print("IoT & SPOTIFY HUB");
  display.setTextColor(SH110X_WHITE);

  display.drawRoundRect(0, 14, 128, 37, 4, SH110X_WHITE);

  int rxSnap, txSnap;
  bool tgOn, spOn;
  char previewSnap[24];

  portENTER_CRITICAL(&netMux);
  rxSnap = tgRxCount;
  txSnap = tgTxCount;
  tgOn = tgBotOnline;
  spOn = spOnline;
  strncpy(previewSnap, lastTelegramPreview, sizeof(previewSnap) - 1);
  previewSnap[sizeof(previewSnap) - 1] = '\0';
  portEXIT_CRITICAL(&netMux);

  display.setCursor(5, 18);
  display.print("TG : ");
  if (!tgBotConfigured) display.print("NO TOKEN");
  else if (!wifiConnected) display.print("OFFLINE");
  else display.print(tgOn ? "ONLINE" : "SYNC...");

  display.setCursor(5, 29);
  display.print("SP : ");
  if (!spConfigured) display.print("NO TOKEN");
  else if (!wifiConnected) display.print("OFFLINE");
  else display.print(spOn ? "ONLINE" : "SYNC...");

  display.setCursor(80, 18);
  display.printf("RX:%d", rxSnap);
  display.setCursor(80, 29);
  display.printf("TX:%d", txSnap);

  display.setCursor(5, 40);
  display.print("> ");
  display.print(previewSnap);

  drawCenteredText("[TAP: WAJAH | 5x: PING]", 54, 1);

  applyTransitionOverlay();
  display.display();
}

void drawPopupModal() {
  display.clearDisplay();

  display.drawRoundRect(0, 0, 128, 64, 5, SH110X_WHITE);
  if (((millis() / 250) % 2) == 0) {
    display.drawRoundRect(2, 2, 124, 60, 4, SH110X_WHITE);
  }

  display.fillRoundRect(3, 3, 122, 13, 2, SH110X_WHITE);
  if (isPingPopup) {
    drawPaperPlaneIcon(7, 4, SH110X_BLACK);
    drawCenteredText("PIKO NOTIF", 5, 1, SH110X_BLACK);
  } else {
    drawEnvelopeIcon(7, 5, SH110X_BLACK);
    drawCenteredText("PESAN TELEGRAM", 5, 1, SH110X_BLACK);
  }

  String txt = String(activePopupText);
  int len = txt.length();
  int pos = 0;
  for (int line = 0; line < 3 && pos < len; line++) {
    int endPos = min(pos + 19, len);
    if (endPos < len) {
      int lastSpace = txt.lastIndexOf(' ', endPos);
      if (lastSpace > pos + 6) endPos = lastSpace;
    }
    String sub = txt.substring(pos, endPos);
    sub.trim();
    drawCenteredText(sub.c_str(), 21 + line * 11, 1);
    pos = endPos;
    while (pos < len && txt[pos] == ' ') pos++;
  }

  int remainW = constrain((int)(120 - ((millis() - popupStart) * 120 / POPUP_DURATION)), 0, 120);
  display.fillRect(4, 59, remainW, 2, SH110X_WHITE);

  display.display();
}

// ============================================================================
// SLEEP MODE & BREATHING ANIMATION
// ============================================================================
void drawFloatingZzz() {
  unsigned long t = millis();

  for (int i = 0; i < 3; i++) {
    float cycle = fmod((t / 2400.0f) + zList[i].offset, 1.0f);
    int startX = 94;
    int startY = 34;
    int currX = startX + (int)(sin(cycle * 6.28f) * 4.0f) + (int)(cycle * 12.0f);
    int currY = startY - (int)(cycle * 26.0f);

    if (cycle < 0.82f) {
      display.setTextSize((i > 0 && cycle > 0.35f) ? 2 : 1);
      display.setCursor(currX, currY);
      display.print("Z");
    }
  }
}

void enterSleep() {
  if (currentState == STATE_SLEEP) return;

  currentState = STATE_SLEEP;
  sleepStage = SLEEP_DROWSY;
  sleepStart = millis();
  wakingUp = false;
  setLook(LOOK_CENTER);
  setMood(MOOD_SLEEPY);
}

void updateSleep() {
  unsigned long elapsed = millis() - sleepStart;

  if (!wakingUp) {
    if (sleepStage == SLEEP_DROWSY) {
      setMood(MOOD_SLEEPY);
      if (elapsed > 1500) {
        sleepStage = SLEEP_CLOSING;
        sleepStart = millis();
      }
    } else if (sleepStage == SLEEP_CLOSING) {
      leftEye.targetH = rightEye.targetH = 2;
      if (elapsed > 800) {
        sleepStage = SLEEPING;
        sleepStart = millis();
      }
    } else if (sleepStage == SLEEPING) {
      leftEye.targetH = rightEye.targetH = 2;
    }
  } else {
    if (sleepStage == WAKE_OPENING) {
      float progress = constrain(elapsed / 250.0f, 0.0f, 1.0f);
      leftEye.targetH = rightEye.targetH = 2.0f + (13.0f * progress);
      if (elapsed > 250) {
        sleepStage = WAKE_AWAKENING;
        sleepStart = millis();
      }
    } else if (sleepStage == WAKE_AWAKENING) {
      float progress = constrain(elapsed / 380.0f, 0.0f, 1.0f);
      leftEye.targetH = rightEye.targetH = 15.0f + (17.0f * progress);
      if (elapsed > 380) {
        wakingUp = false;
        currentState = STATE_FACE;
        triggerMoodReaction(MOOD_HAPPY, 1200);
        resetInteractionTimer();
      }
    }
  }

  updateEyePhysics();
}

void drawSleep() {
  display.clearDisplay();

  if (sleepStage == SLEEP_DROWSY || sleepStage == WAKE_OPENING || sleepStage == WAKE_AWAKENING) {
    drawStyledEye(leftEye, true, 0, 0);
    drawStyledEye(rightEye, false, 0, 0);
    if (sleepStage == WAKE_OPENING || sleepStage == WAKE_AWAKENING) drawMouth(0, 0);
  } else {
    float breath = (sin(millis() / 420.0f) + 1.0f) * 0.5f;
    int eyeOffsetY = (int)(breath * 2.0f);

    display.drawFastHLine((int)leftEye.x + 2, 31 + eyeOffsetY, 28, SH110X_WHITE);
    display.drawFastHLine((int)leftEye.x + 4, 32 + eyeOffsetY, 24, SH110X_WHITE);
    display.drawFastHLine((int)rightEye.x + 2, 31 + eyeOffsetY, 28, SH110X_WHITE);
    display.drawFastHLine((int)rightEye.x + 4, 32 + eyeOffsetY, 24, SH110X_WHITE);
  }

  if (sleepStage == SLEEPING) {
    drawFloatingZzz();
    float breathPhase = (sin(millis() / 420.0f) + 1.0f) * 0.5f;
    int bubbleR = 2 + (int)(breathPhase * 3.0f);
    display.drawCircle(68, 49, bubbleR, SH110X_WHITE);
    display.drawPixel(67, 48, SH110X_WHITE);
  }

  display.display();
}

void wakeFromSleep() {
  wakingUp = true;
  sleepStage = WAKE_OPENING;
  sleepStart = millis();

  leftEye.targetW = rightEye.targetW = 32;
  leftEye.targetH = rightEye.targetH = 2;
  leftEye.x = leftEye.targetX = LEFT_EYE_BASE_X;
  leftEye.y = leftEye.targetY = EYE_BASE_Y;
  rightEye.x = rightEye.targetX = RIGHT_EYE_BASE_X;
  rightEye.y = rightEye.targetY = EYE_BASE_Y;
  leftEye.targetPupilX = rightEye.targetPupilX = 0;
  leftEye.targetPupilY = rightEye.targetPupilY = 0;

  resetInteractionTimer();
}

void resetInteractionTimer() {
  lastInteraction = millis();
}
