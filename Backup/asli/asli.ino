#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

// ================== PINOUT ==================
#define SS_PIN       5
#define RST_PIN      15
#define BUZZER_PIN   4
#define RELAY1_PIN   33
#define RELAY2_PIN   26

// ================== OBJECTS ==================
MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================== WIFI & API ==================
const char* WIFI_SSID = "Kazoku_EXT";
const char* WIFI_PASS = "nept2908";

const char* URL_GET_ALL   = "https://group4-backend-despro.vercel.app/getAllPelajar";  
const char* URL_PUT_AMBIL = "https://group4-backend-despro.vercel.app/ambilMakan";

// ================== RELAY BEHAVIOR ==================
const bool RELAY_ACTIVE_LOW = true;
const uint32_t DISPENSE_MS  = 3000;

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

// ================== WIFI ==================
void ensureWiFi(uint8_t max_retry = 20) {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  lcd.clear(); lcd.setCursor(0,0); lcd.print("Connecting WiFi");
  Serial.print("Connecting WiFi");
  uint8_t tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < max_retry) { delay(500); Serial.print("."); tries++; }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi OK, IP: "); Serial.println(WiFi.localIP());
    lcd.clear(); lcd.setCursor(0,0); lcd.print("WiFi connected");
    lcd.setCursor(0,1); lcd.print(WiFi.localIP().toString());
    delay(600);
  } else {
    Serial.println("WiFi FAIL");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("WiFi gagal");
    errorTone();
  }
}

// ================== RELAY HELPERS ==================
inline void relayOff(uint8_t pin) { digitalWrite(pin, RELAY_ACTIVE_LOW ? HIGH : LOW); }
inline void relayOn(uint8_t pin)  { digitalWrite(pin, RELAY_ACTIVE_LOW ? LOW  : HIGH); }
void pulseRelay(uint8_t pin, uint32_t ms) { relayOn(pin); delay(ms); relayOff(pin); }

// ================== UID FORMAT ==================
String formatUIDUpperSpaced(const MFRC522::Uid &uid) {
  String s;
  for (byte i = 0; i < uid.size; i++) {
    if (uid.uidByte[i] < 0x10) s += "0";
    s += String(uid.uidByte[i], HEX);
    if (i < uid.size - 1) s += " ";
  }
  s.toUpperCase();
  return s;
}

bool httpGetAllPelajar(String &respOut, int &codeOut, uint8_t max_retry = 2) {
  ensureWiFi();
  WiFiClientSecure client; client.setTimeout(15000); client.setInsecure();

  for (uint8_t attempt = 0; attempt <= max_retry; ++attempt) {
    HTTPClient http;
    if (!http.begin(client, URL_GET_ALL)) { Serial.println("[HTTP] begin() fail (GET ALL)"); delay(300); continue; }
    codeOut = http.GET();
    respOut = http.getString();
    http.end();

    Serial.printf("GET /getAllPelajar -> code: %d\n", codeOut);
    if (codeOut > 0) return true;
    delay(300);
  }
  return false;
}

bool httpPutAmbilMakan(const String &email, int &codeOut) {
  ensureWiFi();
  WiFiClientSecure client; client.setTimeout(15000); client.setInsecure();

  HTTPClient http;
  if (!http.begin(client, URL_PUT_AMBIL)) { Serial.println("[HTTP] begin() fail (PUT)"); return false; }
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"email\":\"") + email + "\"}";
  codeOut = http.PUT(body);
  String resp = http.getString();
  http.end();

  Serial.printf("PUT /ambilMakan -> code: %d\n", codeOut);
  Serial.println("Resp: " + resp);
  return (codeOut == 200);
}

// ================== CLEANUP CARD ==================
void endCardSession() {
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(800);
  lcd.clear(); lcd.setCursor(0,0); lcd.print("Scan kartu...");
}

// ================== SETUP ==================
void setup() {
  Serial.begin(115200);

  lcd.init(); lcd.backlight();
  lcd.setCursor(0,0); lcd.print("Vending Machine");
  lcd.setCursor(0,1); lcd.print("Init...");

  pinMode(BUZZER_PIN, OUTPUT); noTone(BUZZER_PIN);
  pinMode(RELAY1_PIN, OUTPUT); pinMode(RELAY2_PIN, OUTPUT);
  relayOff(RELAY1_PIN); relayOff(RELAY2_PIN);

  SPI.begin(); // ESP32 default SCK=18 MISO=19 MOSI=23
  rfid.PCD_Init(SS_PIN, RST_PIN);
  delay(50);
  Serial.println("RFID ready");

  ensureWiFi();

  lcd.clear(); lcd.setCursor(0,0); lcd.print("Scan kartu...");
}

// ================== LOOP ==================
void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;

  String uid = formatUIDUpperSpaced(rfid.uid);
  Serial.println("UID: " + uid);

  lcd.clear(); lcd.setCursor(0,0); lcd.print("Membaca kartu");
  lcd.setCursor(0,1); lcd.print(uid);

  // GET all pelajar, lalu filter by RFID di sisi ESP32
  String resp; int httpCode = -1;
  if (!httpGetAllPelajar(resp, httpCode)) {
    Serial.println("HTTP GET gagal (koneksi)");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Koneksi gagal");
    errorTone();
    endCardSession();
    return;
  }

  Serial.println("Resp len: " + String(resp.length()));

  if (httpCode != 200) {
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Server error");
    lcd.setCursor(0,1); lcd.print(String("Code ")+httpCode);
    errorTone();
    endCardSession();
    return;
  }


  StaticJsonDocument<12288> doc; 
  DeserializationError jerr = deserializeJson(doc, resp);
  if (jerr) {
    Serial.print("JSON parse error: "); Serial.println(jerr.f_str());
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Parse JSON err");
    errorTone();
    endCardSession();
    return;
  }

  JsonArray arr = doc["data"].as<JsonArray>();
  if (arr.isNull()) {
    Serial.println("Field 'data' tidak ada / null");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Data kosong");
    errorTone();
    endCardSession();
    return;
  }

  // Cari pelajar dengan RFID yang cocok
  JsonObject pelajarFound;
  for (JsonObject p : arr) {
    const char* r = p["RFID_number"] | "";
    if (uid == String(r)) { pelajarFound = p; break; }
  }

  if (pelajarFound.isNull()) {
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Kartu belum");
    lcd.setCursor(0,1); lcd.print("terdaftar");
    errorTone();
    endCardSession();
    return;
  }

  // Ambil field yang diperlukan
  const char* nama    = pelajarFound["nama"]    | "";
  const char* sekolah = pelajarFound["sekolah"] | "";
  int slot            = pelajarFound["slot_makan"] | 0;
  bool isPilihanNull  = pelajarFound["pilihan_makanan"].isNull();
  int pilihan         = isPilihanNull ? 0 : (int)pelajarFound["pilihan_makanan"];
  const char* email   = pelajarFound["email"]   | "";

  Serial.println("=== DATA DITEMUKAN (from ALL) ===");
  Serial.printf("Nama: %s\n", nama);
  Serial.printf("Sekolah: %s\n", sekolah);
  Serial.printf("Slot: %d\n", slot);
  Serial.printf("Pilihan(ID): %s\n", isPilihanNull ? "null" : String(pilihan).c_str());

  // Aturan hardware:
  if (slot <= 0) {
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Slot sudah habis");
    lcd.setCursor(0,1); lcd.print(nama);
    errorTone();
    endCardSession();
    return;
  }
  if (isPilihanNull) {
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Belum pilih");
    lcd.setCursor(0,1); lcd.print("makanan");
    errorTone();
    endCardSession();
    return;
  }

  // Aman -> bunyikan sukses
  lcd.clear(); lcd.setCursor(0,0); lcd.print("Kartu terdeteksi");
  lcd.setCursor(0,1); lcd.print(nama);
  successTone();

  bool dispensed = false;
  if (pilihan == 22) {
    Serial.println("Motor 1 On (RELAY1)");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Ambil: Slot#1");
    pulseRelay(RELAY1_PIN, DISPENSE_MS);
    dispensed = true;
  } else if (pilihan == 23) {
    Serial.println("Motor 2 On (RELAY2)");
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Ambil: Slot#2");
    pulseRelay(RELAY2_PIN, DISPENSE_MS);
    dispensed = true;
  } else {
    Serial.printf("Pilihan makanan tidak valid: %d\n", pilihan);
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Menu tdk dikenali");
    lcd.setCursor(0,1); lcd.print(String("ID: ")+String(pilihan));
    errorTone();
    endCardSession();
    return;
  }

  if (dispensed) {
    int putCode = -1;
    bool putOK = httpPutAmbilMakan(String(email), putCode);
    if (!putOK) {
      Serial.println("WARN: PUT ambilMakan gagal");
      lcd.clear(); lcd.setCursor(0,0); lcd.print("AmbilMakan fail");
      lcd.setCursor(0,1); lcd.print("Cek server");
    } else {
      lcd.clear(); lcd.setCursor(0,0); lcd.print("Berhasil ambil!");
      lcd.setCursor(0,1); lcd.print(nama);
    }
  }

  endCardSession(); // selesai 1 siklus kartu
}
