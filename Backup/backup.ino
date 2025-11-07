#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#define SS_PIN      5
#define RST_PIN     15
#define BUZZER_PIN  4
#define RELAY1_PIN  33
#define RELAY2_PIN  26

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================== WIFI & API ==================
const char* ssid = "Kazoku_EXT"; 
const char* password = "nept2908";

const char* URL_GET_PELAJAR = "";
const char* URL_PUT_AMBIL   = "";

// ================== BUZZER ==================
void successTone() {
  tone(BUZZER_PIN, 1000, 200); delay(250);
  tone(BUZZER_PIN, 1500, 200); delay(250);
  tone(BUZZER_PIN, 2000, 300); delay(350);
  noTone(BUZZER_PIN);
}
void errorTone() {
  tone(BUZZER_PIN, 400, 500);  delay(600);
  tone(BUZZER_PIN, 300, 500);  delay(600);
  noTone(BUZZER_PIN);
}

// ================== WIFI & HTTP HELPERS ==================
void ensureWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi connected");
}

bool httpGetAllPelajar(String &payloadOut) {
  ensureWiFi();
  HTTPClient http;
  http.begin(URL_GET_PELAJAR);
  int code = http.GET();
  if (code == 200) {
    payloadOut = http.getString();
    http.end();
    return true;
  }
  Serial.printf("GET getAllPelajar failed: %d\n", code);
  http.end();
  return false;
}

bool httpPutAmbilMakan(const String &email) {
  ensureWiFi();
  HTTPClient http;
  http.begin(URL_PUT_AMBIL);
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"email\":\"") + email + "\"}";
  int code = http.PUT(body);
  Serial.printf("PUT /ambilMakan code: %d\n", code);
  String resp = http.getString();
  Serial.println("Resp ambilMakan: " + resp);
  http.end();
  return code == 200;
}

// ================== SETUP ==================
void setup() {
  Serial.begin(115200);
  SPI.begin();
  rfid.PCD_Init();

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0); lcd.print("Vending Machine");

  pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW);
  pinMode(RELAY1_PIN, OUTPUT); pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH);  // relay off (active LOW)
  digitalWrite(RELAY2_PIN, HIGH);

  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;

  ensureWiFi();
  Serial.println("Init selesai. Scan kartu...");
}

// ================== LOOP ==================
void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;
  String uidString = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uidString += "0";
    uidString += String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) uidString += " ";
  }
  uidString.toUpperCase();
  Serial.println("UID: " + uidString);
  String payload;
  if (!httpGetAllPelajar(payload)) {
    errorTone();
    lcd.clear(); lcd.setCursor(0,0); lcd.print("ERR get pelajar");
    goto HALT;
  }

  DynamicJsonDocument doc(16384);
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.print("JSON parse error: "); Serial.println(err.f_str());
    errorTone();
    lcd.clear(); lcd.setCursor(0,0); lcd.print("ERR parse JSON");
    goto HALT;
  }

  JsonArray arr = doc["data"].as<JsonArray>();  
  if (arr.isNull()) {
    Serial.println("Field 'data' null");
    errorTone();
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Data kosong");
    goto HALT;
  }

  bool found = false;

  for (JsonObject obj : arr) {
    const char* rfid_number = obj["RFID_number"] | "";
    if (uidString != String(rfid_number)) continue;

    found = true;

    const char* nama    = obj["nama"]    | "-";
    const char* sekolah = obj["sekolah"] | "-";
    const char* email   = obj["email"]   | "";
    int slot            = obj["slot_makan"]       | 0;
    int pilihan         = obj["pilihan_makanan"]  | 0;

    Serial.println("=== DATA DITEMUKAN ===");
    Serial.printf("Nama: %s\n", nama);
    Serial.printf("Sekolah: %s\n", sekolah);
    Serial.printf("Slot: %d | Pilihan(ID): %d\n", slot, pilihan);

    lcd.clear();
    lcd.setCursor(0,0); lcd.print(nama);
    lcd.setCursor(0,1); lcd.print("Slot: "); lcd.print(slot); lcd.print(" P:"); lcd.print(pilihan);

    if (slot > 0) {
      if (pilihan == 1) {
        successTone();
        Serial.println("Dispense: RELAY1 (ID=1)");
        digitalWrite(RELAY1_PIN, LOW); delay(3000); digitalWrite(RELAY1_PIN, HIGH);
        if (!httpPutAmbilMakan(String(email))) Serial.println("WARN: ambilMakan gagal");
      } else if (pilihan == 2) {
        successTone();
        Serial.println("Dispense: RELAY2 (ID=2)");
        digitalWrite(RELAY2_PIN, LOW); delay(3000); digitalWrite(RELAY2_PIN, HIGH);
        if (!httpPutAmbilMakan(String(email))) Serial.println("WARN: ambilMakan gagal");
      } else {
        errorTone();
        Serial.println("Access Denied: pilihan_makanan tidak valid untuk 2 relay");
        lcd.clear(); lcd.setCursor(0,0); lcd.print("Pilihan tdk valid");
      }
    } else {
      errorTone();
      Serial.println("Access Denied: slot habis");
      lcd.clear(); lcd.setCursor(0,0); lcd.print("Slot habis");
    }
    break;
  }

  if (!found) {
    errorTone();
    Serial.println("Access Denied: Data tidak ditemukan");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Access Denied");
    lcd.setCursor(0,1); lcd.print("Data tidak ada");
  }

HALT:
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
