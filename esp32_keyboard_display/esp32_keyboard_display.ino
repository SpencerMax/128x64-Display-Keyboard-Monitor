/*
 * ESP32 OLED Keyboard Monitor
 * ============================================================
 * Hardware:
 *   - ESP32 (any variant)
 *   - 128x64 SSD1306 OLED display (white, I2C)
 *     SDA -> GPIO 21
 *     SCL -> GPIO 22
 *     VCC -> 3.3V
 *     GND -> GND
 *
 * Libraries required (install via Arduino Library Manager):
 *   - Adafruit SSD1306
 *   - Adafruit GFX Library
 *
 * Pair with the companion Python script (keyboard_sender.py) on the PC.
 * The PC script sends key events over USB serial at 115200 baud.
 *
 * Serial protocol (one line per event):
 *   PRESS:<keyname>\n    e.g. PRESS:a
 *   RELEASE:<keyname>\n  e.g. RELEASE:a
 * ============================================================
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ── Display config ──────────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1   // No reset pin
#define OLED_ADDRESS  0x3C  // Common SSD1306 I2C address (try 0x3D if blank)

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ── Key highlight duration (ms) ──────────────────────────────
#define HIGHLIGHT_MS 200

// ── Keyboard layout ─────────────────────────────────────────
// Each row: array of {label, x, y, w, h}
// The display is 128x64. We use rows 0-47 for the keyboard and
// the bottom strip (y 48-63) for the "last key" readout.

struct Key {
  const char* label;  // What we draw and match against
  int16_t x, y, w, h;
};

// Row heights and starting Y positions
//   Row 0 (numbers):  y=0,  h=12
//   Row 1 (QWERTY):   y=13, h=12
//   Row 2 (ASDF):     y=26, h=12
//   Row 3 (ZXCV):     y=39, h=12
//   Status bar:       y=53

#define ROW0_Y  0
#define ROW1_Y 13
#define ROW2_Y 26
#define ROW3_Y 39
#define KH     11   // key height
#define KG      1   // gap between keys

// Number row — 13 keys, each ~9px wide
const Key ROW0[] = {
  {"`",  0,ROW0_Y, 9,KH}, {"1",10,ROW0_Y, 9,KH}, {"2",20,ROW0_Y, 9,KH},
  {"3", 30,ROW0_Y, 9,KH}, {"4",40,ROW0_Y, 9,KH}, {"5",50,ROW0_Y, 9,KH},
  {"6", 60,ROW0_Y, 9,KH}, {"7",70,ROW0_Y, 9,KH}, {"8",80,ROW0_Y, 9,KH},
  {"9", 90,ROW0_Y, 9,KH}, {"0",100,ROW0_Y, 9,KH},{"-",110,ROW0_Y, 9,KH},
  {"BS",120,ROW0_Y, 8,KH}
};
const int ROW0_COUNT = sizeof(ROW0)/sizeof(ROW0[0]);

// QWERTY row — 10 keys
const Key ROW1[] = {
  {"Q", 4,ROW1_Y,10,KH}, {"W",15,ROW1_Y,10,KH}, {"E",26,ROW1_Y,10,KH},
  {"R",37,ROW1_Y,10,KH}, {"T",48,ROW1_Y,10,KH}, {"Y",59,ROW1_Y,10,KH},
  {"U",70,ROW1_Y,10,KH}, {"I",81,ROW1_Y,10,KH}, {"O",92,ROW1_Y,10,KH},
  {"P",103,ROW1_Y,10,KH}
};
const int ROW1_COUNT = sizeof(ROW1)/sizeof(ROW1[0]);

// ASDF row — 9 keys
const Key ROW2[] = {
  {"A", 7,ROW2_Y,10,KH}, {"S",18,ROW2_Y,10,KH}, {"D",29,ROW2_Y,10,KH},
  {"F",40,ROW2_Y,10,KH}, {"G",51,ROW2_Y,10,KH}, {"H",62,ROW2_Y,10,KH},
  {"J",73,ROW2_Y,10,KH}, {"K",84,ROW2_Y,10,KH}, {"L",95,ROW2_Y,10,KH}
};
const int ROW2_COUNT = sizeof(ROW2)/sizeof(ROW2[0]);

// ZXCV row — 7 keys + space
const Key ROW3[] = {
  {"Z",14,ROW3_Y,10,KH}, {"X",25,ROW3_Y,10,KH}, {"C",36,ROW3_Y,10,KH},
  {"V",47,ROW3_Y,10,KH}, {"B",58,ROW3_Y,10,KH}, {"N",69,ROW3_Y,10,KH},
  {"M",80,ROW3_Y,10,KH}
};
const int ROW3_COUNT = sizeof(ROW3)/sizeof(ROW3[0]);

// Space bar (treated separately for matching)
const Key SPACE_KEY = {"SPC", 24, ROW3_Y+KH+KG, 80, 9};

// ── State ────────────────────────────────────────────────────
char     activeKey[16]   = "";   // currently highlighted key label
uint32_t highlightUntil  = 0;    // millis() timestamp to clear highlight
char     lastKeyBuf[32]  = "";   // text shown in status bar
String   serialLine      = "";   // incoming serial accumulator

// ── Helpers ──────────────────────────────────────────────────

// Returns true if 'name' (from PC script) maps to key label 'label'.
// Handles upper/lower case and a few special names.
bool keyMatches(const char* label, const char* name) {
  // Direct match (case-insensitive for single letters)
  if (strcasecmp(label, name) == 0) return true;

  // Map special Python key names to our labels
  if (strcmp(label, "BS")  == 0 && strcmp(name, "backspace") == 0) return true;
  if (strcmp(label, "SPC") == 0 && strcmp(name, "space")     == 0) return true;
  if (strcmp(label, "-")   == 0 && strcmp(name, "minus")     == 0) return true;
  if (strcmp(label, "`")   == 0 && strcmp(name, "grave")     == 0) return true;
  if (strcmp(label, "`")   == 0 && (strcmp(name, "`") == 0))       return true;

  return false;
}

void drawKey(const Key& k, bool pressed) {
  if (pressed) {
    // Filled rectangle (inverted)
    display.fillRect(k.x, k.y, k.w, k.h, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
  } else {
    display.drawRect(k.x, k.y, k.w, k.h, SSD1306_WHITE);
    display.setTextColor(SSD1306_WHITE);
  }

  // Center the label text inside the key
  int16_t tx, ty;
  uint16_t tw, th;
  display.setTextSize(1);
  display.getTextBounds(k.label, 0, 0, &tx, &ty, &tw, &th);
  int cx = k.x + (k.w - tw) / 2 - tx;
  int cy = k.y + (k.h - th) / 2 - ty;
  display.setCursor(cx, cy);
  display.print(k.label);

  display.setTextColor(SSD1306_WHITE); // reset
}

void drawKeyboard(const char* pressedLabel) {
  display.clearDisplay();

  // Draw all rows
  for (int i = 0; i < ROW0_COUNT; i++)
    drawKey(ROW0[i], keyMatches(ROW0[i].label, pressedLabel));
  for (int i = 0; i < ROW1_COUNT; i++)
    drawKey(ROW1[i], keyMatches(ROW1[i].label, pressedLabel));
  for (int i = 0; i < ROW2_COUNT; i++)
    drawKey(ROW2[i], keyMatches(ROW2[i].label, pressedLabel));
  for (int i = 0; i < ROW3_COUNT; i++)
    drawKey(ROW3[i], keyMatches(ROW3[i].label, pressedLabel));
  drawKey(SPACE_KEY, keyMatches(SPACE_KEY.label, pressedLabel));

  // Status bar at bottom
  display.drawFastHLine(0, 53, 128, SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 56);
  if (strlen(lastKeyBuf) > 0) {
    display.print("Key: ");
    display.print(lastKeyBuf);
  } else {
    display.print("Waiting for input...");
  }

  display.display();
}

// ── Parse incoming serial line ────────────────────────────────
void handleLine(const String& line) {
  if (line.startsWith("PRESS:")) {
    String key = line.substring(6);
    key.trim();

    strncpy(activeKey, key.c_str(), sizeof(activeKey)-1);
    activeKey[sizeof(activeKey)-1] = '\0';

    snprintf(lastKeyBuf, sizeof(lastKeyBuf), "%s", key.c_str());
    highlightUntil = millis() + HIGHLIGHT_MS;

    drawKeyboard(activeKey);

  } else if (line.startsWith("RELEASE:")) {
    // On release we clear immediately (or let timer handle it)
    if (highlightUntil > millis()) {
      // Keep visible until HIGHLIGHT_MS elapses for short taps
    }
    // Note: activeKey is cleared by the timer loop below
  }
}

// ── Setup ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  serialLine.reserve(64);

  Wire.begin(21, 22); // SDA=21, SCL=22 (default for most ESP32 boards)

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    // If display not found, blink the built-in LED as error indicator
    pinMode(2, OUTPUT);
    while (true) {
      digitalWrite(2, HIGH); delay(200);
      digitalWrite(2, LOW);  delay(200);
    }
  }

  display.setRotation(0);
  display.cp437(true);

  // Splash screen
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 20);
  display.println("  Keyboard Monitor");
  display.setCursor(10, 32);
  display.println("Run keyboard_sender.py");
  display.setCursor(10, 44);
  display.println("  on your PC...");
  display.display();
  delay(2000);

  drawKeyboard("");
}

// ── Loop ──────────────────────────────────────────────────────
void loop() {
  // Read serial data from PC
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      serialLine.trim();
      if (serialLine.length() > 0) {
        handleLine(serialLine);
      }
      serialLine = "";
    } else {
      serialLine += c;
    }
  }

  // Clear highlight after timeout
  if (strlen(activeKey) > 0 && millis() > highlightUntil) {
    activeKey[0] = '\0';
    drawKeyboard("");
  }
}
