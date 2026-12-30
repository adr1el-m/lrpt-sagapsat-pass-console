// SagapSat Pass Console | Team Magalona
// WNI Meteor ground-station telemetry and an offline replay of a real pass.
// OLED wiring adapted from Velxio's DFRobot heart-rate example.
// Codex assisted with firmware and circuit preparation.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

constexpr int SDA_PIN = 21, SCL_PIN = 22;
constexpr int STEP_PIN = 18, MODE_PIN = 19;
constexpr uint32_t REPLAY_INTERVAL = 2900;
constexpr uint32_t SERIAL_TIMEOUT = 15000;
constexpr uint32_t STATION_TIMEOUT = 360000, RF_TIMEOUT = 90000;
constexpr long NO_SNR = -999999;

enum class View { Replay, Archive, Dropout, Live };
enum class Lock { Searching, Locked, Reacquiring, Unknown };

struct Sample {
  uint8_t seconds;
  float snr;
  Lock lock;
};

// SatDump native receiver log, Meteor-M2-3, 2026-11-04.
// These readings are ten seconds apart in the source log.
constexpr Sample replay[] = {
  {0, 0.0f, Lock::Searching},
  {10, 1.462176f, Lock::Searching},
  {20, 3.459560f, Lock::Locked},
  {30, 3.502461f, Lock::Locked},
  {40, 0.0f, Lock::Reacquiring},
  {50, 0.0f, Lock::Reacquiring},
  {60, 0.544062f, Lock::Reacquiring},
};
constexpr size_t SAMPLE_COUNT = sizeof(replay) / sizeof(replay[0]);
constexpr int ARCHIVE_FRAMES = 135;

struct Button {
  int pin;
  bool reading = HIGH;
  bool stable = HIGH;
  uint32_t changedAt = 0;

  bool pressed(uint32_t now) {
    bool current = digitalRead(pin);
    if (current != reading) {
      reading = current;
      changedAt = now;
    }
    if (reading == stable || now - changedAt < 25) return false;
    stable = reading;
    return stable == LOW;
  }
};

struct Telemetry {
  bool received = false;
  uint32_t arrival = 0;
  bool active = false;
  long snr = NO_SNR;
  int locked = -1;
  bool growing = false;
  unsigned long frames = 0, rfAge = 0, stationAge = 0;
};

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Button stepButton{STEP_PIN}, modeButton{MODE_PIN};
Telemetry telemetry;
View view = View::Replay;
size_t sampleIndex = 0;
bool autoReplay = true, dropout = false, displayReady = false;
uint32_t lastStep = 0, lastDraw = 0;
char input[104];
size_t inputLength = 0;
bool oversizedLine = false;

const char *lockLabel(Lock lock) {
  switch (lock) {
    case Lock::Searching: return "SEARCHING";
    case Lock::Locked: return "FRAME LOCK";
    case Lock::Reacquiring: return "REACQUIRING";
    case Lock::Unknown: return "RF UNAVAILABLE";
  }
  return "RF UNAVAILABLE";
}

void textAt(int x, int y, const char *text, uint8_t size = 1) {
  oled.setTextSize(size);
  oled.setCursor(x, y);
  oled.print(text);
}

void frame(const char *tag) {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  textAt(0, 1, "SAGAPSAT");
  oled.fillRect(83, 0, 45, 10, SSD1306_WHITE);
  oled.setTextColor(SSD1306_BLACK);
  textAt(86, 1, tag);
  oled.setTextColor(SSD1306_WHITE);
  oled.drawFastHLine(0, 12, 128, SSD1306_WHITE);
  oled.drawFastHLine(0, 52, 128, SSD1306_WHITE);
}

int chartY(float snr) {
  return 47 - int(constrain(snr, 0.0f, 5.0f) * 3.6f);
}

void drawReplay() {
  const Sample &sample = replay[sampleIndex];
  char line[24];
  frame("REPLAY");
  textAt(0, 16, lockLabel(sample.lock));
  snprintf(line, sizeof line, "%.2f", static_cast<double>(sample.snr));
  textAt(0, 29, line, 2);
  textAt(50, 38, "dB");
  oled.drawFastHLine(72, 47, 56, SSD1306_WHITE);
  for (size_t i = 0; i <= sampleIndex; ++i) {
    int x = 74 + 8 * i;
    int y = chartY(replay[i].snr);
    if (i > 0) oled.drawLine(x - 8, chartY(replay[i - 1].snr), x, y, SSD1306_WHITE);
    oled.drawPixel(x, y, SSD1306_WHITE);
  }
  snprintf(line, sizeof line, "+%02us %u/7 %s", unsigned(sample.seconds),
           unsigned(sampleIndex + 1), autoReplay ? "AUTO" : "STEP");
  textAt(0, 56, line);
}

void drawArchive() {
  frame("RESULT");
  textAt(0, 16, "04 NOV 26 | M2-3");
  textAt(0, 29, "135", 2);
  textAt(43, 31, "VALIDATED");
  textAt(43, 42, "CADU FRAMES");
  textAt(0, 56, "PARTIAL IMAGE");
}

void drawDropout() {
  frame("TEST");
  textAt(0, 16, "SYNTHETIC LINK TEST");
  textAt(0, 31, dropout ? "DATA STALE" : "FRAME LOCK", 2);
  textAt(0, 56, dropout ? "STEP: RESTORE DATA" : "STEP: DROP DATA");
}

void drawLive(uint32_t now) {
  frame("LIVE");
  uint32_t elapsed = now - telemetry.arrival;
  if (!telemetry.received || elapsed >= SERIAL_TIMEOUT ||
      telemetry.stationAge + elapsed >= STATION_TIMEOUT) {
    textAt(0, 17, "STATION UNAVAILABLE");
    textAt(0, 33, "-- dB   -- frames");
    textAt(0, 56, "WAITING FOR USB DATA");
    return;
  }

  bool freshRf = telemetry.rfAge + elapsed < RF_TIMEOUT;
  const char *status = "RECEIVER IDLE";
  if (telemetry.active) {
    if (telemetry.growing) status = "FRAMES SAVING";
    else if (!freshRf || telemetry.locked < 0) status = "RF UNAVAILABLE";
    else status = telemetry.locked ? "FRAME LOCK" : "SEARCHING";
  }
  textAt(0, 16, status);
  char line[24];
  if (telemetry.active && freshRf && telemetry.snr != NO_SNR) {
    snprintf(line, sizeof line, "SNR %.2f dB", telemetry.snr / 1000.0);
  } else {
    snprintf(line, sizeof line, "SNR --");
  }
  textAt(0, 29, line);
  if (telemetry.active) {
    snprintf(line, sizeof line, "%lu CADU RECORDS", telemetry.frames);
    textAt(0, 41, line);
  }
  snprintf(line, sizeof line, "STATION AGE %lus", (telemetry.stationAge + elapsed) / 1000);
  textAt(0, 56, line);
}

void draw(uint32_t now) {
  lastDraw = now;
  if (!displayReady) return;
  switch (view) {
    case View::Replay: drawReplay(); break;
    case View::Archive: drawArchive(); break;
    case View::Dropout: drawDropout(); break;
    case View::Live: drawLive(now); break;
  }
  oled.display();
}

void report() {
  switch (view) {
    case View::Replay: {
      const Sample &sample = replay[sampleIndex];
      Serial.printf("REPLAY,%u,%.6f,%s\n", unsigned(sample.seconds),
                    static_cast<double>(sample.snr), lockLabel(sample.lock));
      break;
    }
    case View::Archive: Serial.printf("RESULT,%d,PARTIAL IMAGE\n", ARCHIVE_FRAMES); break;
    case View::Dropout: Serial.printf("TEST,%s\n", dropout ? "DATA STALE" : "FRAME LOCK"); break;
    case View::Live: Serial.println("LIVE,USB TELEMETRY"); break;
  }
}

void changeView(View next, uint32_t now) {
  view = next;
  if (view == View::Replay) {
    sampleIndex = 0;
    autoReplay = true;
    lastStep = now;
  }
  if (view == View::Dropout) dropout = false;
  report();
  draw(now);
}

void step(uint32_t now, bool manual) {
  if (view == View::Dropout) {
    dropout = !dropout;
  } else if (view == View::Replay) {
    autoReplay = !manual;
    if (++sampleIndex == SAMPLE_COUNT) {
      changeView(View::Archive, now);
      return;
    }
    lastStep = now;
  } else if (view == View::Archive && manual) {
    changeView(View::Replay, now);
    return;
  } else {
    return;
  }
  report();
  draw(now);
}

void readLine(uint32_t now) {
  if (strcmp(input, "n") == 0) step(now, true);
  else if (strcmp(input, "m") == 0) changeView(View((int(view) + 1) % 4), now);
  else if (strcmp(input, "r") == 0) changeView(View::Replay, now);
  else if (strcmp(input, "l") == 0) changeView(View::Live, now);
  else {
    int active, locked, growing, end = -1;
    long snr;
    unsigned long frames, rfAge, stationAge;
    if (sscanf(input, "T,%d,%ld,%d,%d,%lu,%lu,%lu%n", &active, &snr, &locked,
               &growing, &frames, &rfAge, &stationAge, &end) != 7 ||
        end != int(inputLength) || active < 0 || active > 1 || locked < -1 ||
        locked > 1 || growing < 0 || growing > 1 || rfAge > 3600000UL ||
        stationAge > 3600000UL || (snr != NO_SNR && (snr < -100000 || snr > 100000))) return;
    bool firstTelemetry = !telemetry.received;
    telemetry = {true, now, bool(active), snr, locked, bool(growing), frames, rfAge, stationAge};
    if (firstTelemetry) changeView(View::Live, now);
  }
}

void serviceSerial(uint32_t now) {
  for (int i = 0; i < 120 && Serial.available(); ++i) {
    char byte = char(Serial.read());
    if (byte == '\r') continue;
    if (byte == '\n') {
      if (!oversizedLine && inputLength) {
        input[inputLength] = '\0';
        readLine(now);
      }
      inputLength = 0;
      oversizedLine = false;
    } else if (inputLength < sizeof(input) - 1) {
      input[inputLength++] = byte;
    } else {
      oversizedLine = true;
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(STEP_PIN, INPUT_PULLUP);
  pinMode(MODE_PIN, INPUT_PULLUP);
  Wire.begin(SDA_PIN, SCL_PIN);
  displayReady = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  oled.setTextWrap(false);
  if (!displayReady) Serial.println("OLED initialization failed");
  changeView(View::Replay, millis());
}

void loop() {
  uint32_t now = millis();
  serviceSerial(now);
  if (modeButton.pressed(now)) changeView(View((int(view) + 1) % 4), now);
  if (stepButton.pressed(now)) step(now, true);
  if (view == View::Replay && autoReplay && now - lastStep >= REPLAY_INTERVAL) step(now, false);
  if (view == View::Live && now - lastDraw >= 500) draw(now);
  delay(4);
}
