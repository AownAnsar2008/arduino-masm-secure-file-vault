// Secure File Vault - Arduino Uno (simplified)
//
// Keypad:  rows D2-D5, columns D6-D9
// microSD: CS D10, MOSI D11, MISO D12, SCK D13
// LCD 16x2 (I2C): SDA A4, SCL A5, address 0x27
// Green LED A0, Red LED A1, Buzzer A2
// Libraries to install: Keypad, LiquidCrystal I2C (Frank de Brabander).
// SPI and SD come with the Arduino IDE.
//
// The Arduino shows messages, reads the keypad and stores data on the SD card.
// The laptop program checks the PINs and encrypts/decrypts the data.
// F("text") keeps text in flash memory so the Uno's small RAM is not used up.

#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

const int SD_CS = 10;
const int GREEN_LED = A0;
const int RED_LED = A1;
const int BUZZER = A2;

const int MAX_TEXT = 60;               // longest text that can be stored
const char VAULT_FILE[] = "vault.txt";

// This keypad is wired rotated, so the map matches the printed key labels.
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'D', 'C', 'B', 'A'},
  {'#', '9', '6', '3'},
  {'0', '8', '5', '2'},
  {'*', '7', '4', '1'}
};
byte rowPins[ROWS] = {2, 3, 4, 5};
byte colPins[COLS] = {6, 7, 8, 9};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// What the keypad is used for right now
const int KEYS_OFF = 0;                // keys are ignored
const int KEYS_PIN = 1;                // typing a 4-digit PIN
const int KEYS_MENU = 2;               // choosing a menu option
int keyMode = KEYS_OFF;

bool cardReady = false;
bool locked = false;                   // true after 3 wrong PINs or GOODBYE
bool ownerPin = false;                 // true while the owner PIN is being typed
String pin = "";                       // digits typed so far
String line = "";                      // command received from the laptop

// ---------- LCD ----------
void show(const __FlashStringHelper* top) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(top);
}

void show(const __FlashStringHelper* top, const __FlashStringHelper* bottom) {
  show(top);
  lcd.setCursor(0, 1);
  lcd.print(bottom);
}

void showText(const __FlashStringHelper* top, const String& bottom) {
  show(top);
  lcd.setCursor(0, 1);
  lcd.print(bottom.substring(0, 16));  // the LCD shows only 16 characters
}

void showStars() {                     // second line: one * per typed digit
  int len = pin.length();
  lcd.setCursor(0, 1);
  for (int i = 0; i < 16; i++) {
    if (i < len) lcd.print('*');
    else lcd.print(' ');
  }
}

// ---------- LEDs and buzzer ----------
void beep(int ms) {
  digitalWrite(BUZZER, HIGH);
  delay(ms);
  digitalWrite(BUZZER, LOW);
}

// Blinks one LED "times" times, with the buzzer if sound is true.
// The LED goes back to the state it had before.
void blink(int led, int times, bool sound) {
  int before = digitalRead(led);
  for (int i = 0; i < times; i++) {
    digitalWrite(led, HIGH);
    if (sound) digitalWrite(BUZZER, HIGH);
    delay(150);
    digitalWrite(led, LOW);
    digitalWrite(BUZZER, LOW);
    delay(150);
  }
  digitalWrite(led, before);
}

// ---------- PIN screens ----------
void askPin(bool owner) {
  ownerPin = owner;
  pin = "";
  keyMode = KEYS_PIN;
  if (owner) show(F("Owner PIN:"), F("4 digits then #"));
  else show(F("Enter PIN:"), F("4 digits then #"));
}

void wrongPin() {
  keyMode = KEYS_OFF;
  show(F("Wrong PIN"), F("Try again"));
  blink(RED_LED, 3, true);
  askPin(ownerPin);
}

void lockSystem() {
  keyMode = KEYS_OFF;
  locked = true;
  digitalWrite(GREEN_LED, LOW);
  show(F("SYSTEM BLOCKED"), F("Press RESET"));
  blink(RED_LED, 6, true);
  digitalWrite(RED_LED, HIGH);         // red stays on until the Arduino is reset
}

// ---------- SD card ----------
void sendFile() {
  File f = SD.open(VAULT_FILE, FILE_READ);
  Serial.print(F("DATA:"));
  if (!f) {
    Serial.println(F("[NO DATA]"));
    show(F("Encrypted data"), F("No data"));
  } else {
    String text = "";
    while (f.available()) {
      char c = f.read();
      if (c != '\r' && c != '\n') text += c;
    }
    f.close();
    Serial.println(text);
    showText(F("Encrypted data"), text);
  }
  Serial.println(F("DATA_END"));
}

void saveData(const String& text) {
  if (text.length() > MAX_TEXT) {
    Serial.println(F("STORE_ERROR"));
    return;
  }
  if (SD.exists(VAULT_FILE)) SD.remove(VAULT_FILE);
  File f = SD.open(VAULT_FILE, FILE_WRITE);
  if (!f) {
    Serial.println(F("STORE_ERROR"));
    show(F("Save failed"), F("Check SD card"));
    return;
  }
  f.print(text);
  f.close();
  Serial.println(F("STORED"));
  show(F("Data saved"), F("Encrypted"));
  blink(GREEN_LED, 2, false);
}

void deleteData() {
  if (SD.exists(VAULT_FILE)) SD.remove(VAULT_FILE);
  Serial.println(F("DELETED"));
  show(F("Data removed"), F("Vault is empty"));
  blink(GREEN_LED, 2, false);
}

// ---------- Commands from the laptop ----------
void handleCommand(const String& cmd) {
  if (cmd == "STATUS") {
    if (cardReady) Serial.println(F("CARD_READY"));
    else Serial.println(F("SD_ERROR"));
  }
  else if (cmd == "ENTER_MAIN_PIN") {
    askPin(false);
  }
  else if (cmd == "OWNER_PROMPT") {
    askPin(true);
  }
  else if (cmd == "MAIN_OK") {
    keyMode = KEYS_OFF;
    show(F("Access granted"), F("Welcome"));
    blink(GREEN_LED, 3, true);
    digitalWrite(GREEN_LED, HIGH);     // green stays on
  }
  else if (cmd == "OWNER_OK") {
    keyMode = KEYS_OFF;
    show(F("Owner Mode"), F("Access granted"));
    blink(GREEN_LED, 5, true);
    digitalWrite(GREEN_LED, HIGH);
  }
  else if (cmd == "MAIN_BAD" || cmd == "OWNER_BAD") {
    wrongPin();
  }
  else if (cmd == "MAIN_LOCKED" || cmd == "OWNER_LOCKED") {
    lockSystem();
  }
  else if (cmd == "MENU_ON:M") {
    keyMode = KEYS_MENU;
    show(F("1:Show 2:Owner"), F("3:Exit"));
  }
  else if (cmd == "MENU_ON:O") {
    keyMode = KEYS_MENU;
    show(F("1:View 2:Enter"), F("3:Delete 4:Exit"));
  }
  else if (cmd == "READ") {
    sendFile();
  }
  else if (cmd.startsWith("STORE:")) {
    saveData(cmd.substring(6));
  }
  else if (cmd == "DELETE") {
    deleteData();
  }
  else if (cmd.startsWith("DISPLAY:")) {
    showText(F("Decrypted data"), cmd.substring(8));
  }
  else if (cmd == "GOODBYE") {
    keyMode = KEYS_OFF;
    locked = true;
    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, LOW);
    show(F("GOODBYE"));
    Serial.println(F("BYE"));
  }
}

void readSerial() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n') {
      handleCommand(line);
      line = "";
    } else if (c != '\r') {
      if (line.length() < MAX_TEXT + 20) line += c;
    }
  }
}

// ---------- Keypad ----------
void readKeypad() {
  if (locked || keyMode == KEYS_OFF) return;
  char k = keypad.getKey();
  if (!k) return;
  beep(20);                            // key click

  if (keyMode == KEYS_MENU) {          // menu choice: send the digit to the laptop
    if (k >= '0' && k <= '9') {
      keyMode = KEYS_OFF;
      Serial.print(F("KEY:"));
      Serial.println(k);
    }
    return;
  }

  // PIN entry: digits add, * clears, # sends
  if (k == '*') {
    pin = "";
    showStars();
  } else if (k == '#') {
    if (pin.length() == 4) {
      Serial.print(F("PIN:"));
      Serial.println(pin);
      keyMode = KEYS_OFF;
      show(F("Checking PIN..."));
    } else {
      show(F("Need 4 digits"), F("Then press #"));
      delay(700);
      askPin(ownerPin);
    }
  } else if (k >= '0' && k <= '9' && pin.length() < 4) {
    pin += k;
    showStars();
  }
}

void setup() {
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BUZZER, LOW);

  Serial.begin(9600);
  Serial.println(F("BOOT"));
  line.reserve(MAX_TEXT + 20);         // reserve memory once so it is not fragmented
  pin.reserve(5);

  lcd.init();
  lcd.backlight();
  show(F("Secure Vault"), F("Starting..."));
  blink(GREEN_LED, 1, false);          // LED test at start-up
  blink(RED_LED, 1, false);

  show(F("Insert microSD"), F("Please wait"));
  while (!SD.begin(SD_CS)) {           // retry until the card works
    Serial.println(F("SD_ERROR"));
    show(F("SD card error"), F("Check wiring"));
    blink(RED_LED, 5, false);
  }
  cardReady = true;
  Serial.println(F("CARD_READY"));
  show(F("SD card ready"), F("Start laptop app"));
}

void loop() {
  readSerial();
  readKeypad();
}
