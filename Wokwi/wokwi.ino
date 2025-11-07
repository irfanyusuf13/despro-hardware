#include <SPI.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>

#define BUZZER_PIN 4
#define RELAY1_PIN 33
#define RELAY2_PIN 26

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ====== WIFI & API ======
const char* ssid = "Wokwi-GUEST";
const char* password = "";
const char* BASE_GET_PELAJAR = "";
const char* BASE_PUT_AMBIL   = "";

void successTone() {
  tone(BUZZER_PIN, 1000, 200);
  delay(250);
  tone(BUZZER_PIN, 1500, 200);
  delay(250);
  tone(BUZZER_PIN, 2000, 300);
  delay(350);
  noTone(BUZZER_PIN);
}

void errorTone() {
  tone(BUZZER_PIN, 400, 500);
  delay(600);
  tone(BUZZER_PIN, 300, 500);
  delay(600);
  noTone(BUZZER_PIN);
}


bool fetchAllPelajar(String& payload) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return false;
  }
  HTTPClient http;
  http.begin(BASE_GET_PELAJAR);
  int httpCode = http.GET();
  if (httpCode == 200) {
    payload = http.getString();
    http.end();
    return true;
  } else {
    Serial.print("HTTP Error code: ");
    Serial.println(httpCode);
    http.end();
    return false;
  }
}


bool putAmbilMakan(const String& email) {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  http.begin(BASE_PUT_AMBIL);
  http.addHeader("Content-Type", "application/json");


  String body = String("{\"email\":\"") + email + "\"}";
  int httpCode = http.PUT(body);

  Serial.print("PUT /ambilMakan code: ");
  Serial.println(httpCode);
  if (httpCode == 200) {
    String resp = http.getString();
    Serial.println("Resp ambilMakan: " + resp);
    http.end();
    return true;
  } else {
    String resp = http.getString();
    Serial.println("Err ambilMakan: " + resp);
    http.end();
    return false;
  }
}

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Vending Machine");

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH); 
  digitalWrite(RELAY2_PIN, HIGH);

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.println("Ketik UID");
}

void loop() {
  if (Serial.available() <= 0) return;

  String uidString = Serial.readStringUntil('\n');
  uidString.trim();
  uidString.toUpperCase();

  Serial.print("UID Input: ");
  Serial.println(uidString);

  String payload;
  if (!fetchAllPelajar(payload)) return;

  StaticJsonDocument<8192> doc;
  DeserializationError error = deserializeJson(doc, payload);
  if (error) {
    Serial.print("Parsing Error: ");
    Serial.println(error.f_str());
    return;
  }
  JsonArray arr = doc["data"].as<JsonArray>();
  if (arr.isNull()) {
    Serial.println("Field 'data' tidak ada / null");
    return;
  }

  bool found = false;

  for (JsonObject obj : arr) {
    const char* rfid_number = obj["RFID_number"] | "";
    if (uidString != String(rfid_number)) continue;

    found = true;

    const char* nama    = obj["nama"]     | "";
    const char* sekolah = obj["sekolah"]  | "";
    int slot            = obj["slot_makan"] | 0;
    int pilihan         = obj["pilihan_makanan"] | 0;
    const char* email   = obj["email"]    | "";

    Serial.println("=== DATA DITEMUKAN ===");
    Serial.printf("Nama: %s\n", nama);
    Serial.printf("Sekolah: %s\n", sekolah);
    Serial.printf("Slot Makan: %d\n", slot);
    Serial.printf("Pilihan Makanan (ID): %d\n", pilihan);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(nama);
    lcd.setCursor(0, 1);
    lcd.print("Slot: ");
    lcd.print(slot);

    if (slot > 0) {
      if (pilihan == 21) {             
        successTone();
        Serial.println("Dispense: RELAY1 (ID=1)");
        digitalWrite(RELAY1_PIN, LOW);
        delay(3000);
        digitalWrite(RELAY1_PIN, HIGH);
        if (!putAmbilMakan(String(email))) {
          Serial.println("Warning: PUT ambilMakan gagal");
        }
      } else if (pilihan == 2) {       
        successTone();
        Serial.println("Dispense: RELAY2 (ID=2)");
        digitalWrite(RELAY2_PIN, LOW);
        delay(3000);
        digitalWrite(RELAY2_PIN, HIGH);

        if (!putAmbilMakan(String(email))) {
          Serial.println("Warning: PUT ambilMakan gagal");
        }
      } else {
        errorTone();
        Serial.println("Access Denied (pilihan_makanan bukan 1/2)");
      }
    } else {
      errorTone();
      Serial.println("Access Denied (Jatah slot habis)");
    }
    break;
  }

  if (!found) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Access Denied");
    lcd.setCursor(0, 1);
    lcd.print("Data tidak ditemukan");
    errorTone();
  }
}
