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
const char* BASE_GET_PELAJAR = "https://group4-backend-despro.vercel.app/getAllPelajar";
const char* BASE_GET_RFID    = "https://group4-backend-despro.vercel.app/getAllPelajarbyRFID";
const char* BASE_PUT_AMBIL   = "https://group4-backend-despro.vercel.app/ambilMakan";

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

bool fetchPelajarByRFID(const String& rfid, String& payload, int& httpCodeOut) {
  if (WiFi.status() != WL_CONNECTED) return false;
  HTTPClient http;
  http.begin(BASE_GET_BY_RFID);
  http.addHeader("Content-Type", "application/json");

  String body = String("{\"RFID_number\":\"") + rfid + "\"}";
  int httpCode = http.POST(body);
  httpCodeOut = httpCode;

  Serial.print("POST /getAllPelajarbyRFID code: ");
  Serial.println(httpCode);

  payload = http.getString();
  http.end();
  return (httpCode == 200);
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
  int httpCode = 0;
  bool ok = fetchPelajarByRFID(uidString, payload, httpCode);
  if (!ok) {
    Serial.println("Gagal ambil data by RFID. Payload:");
    Serial.println(payload);

    lcd.clear();
    lcd.setCursor(0, 0);

    if (httpCode == 404) {
      lcd.print("Kartu belum");
      lcd.setCursor(0, 1);
      lcd.print("terdaftar");
      errorTone();
    } else if (httpCode == 400) {
      lcd.print("RFID invalid");
      lcd.setCursor(0, 1);
      lcd.print("Coba lagi");
      errorTone();
    } else {
      lcd.print("Server error");
      lcd.setCursor(0, 1);
      lcd.print("Coba lagi");
      errorTone();
    }
    return;
  }

  // Sukses 200 -> parse "data" object
  StaticJsonDocument<2048> doc;
  DeserializationError jerr = deserializeJson(doc, payload);
  if (jerr) {
    Serial.print("Parsing Error: ");
    Serial.println(jerr.f_str());
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Parse JSON err");
    errorTone();
    return;
  }

  JsonObject pelajar = doc["data"].as<JsonObject>();
  if (pelajar.isNull()) {
    Serial.println("Field data null");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Data kosong");
    errorTone();
    return;
  }

  const char* nama      = pelajar["nama"]     | "";
  const char* sekolah   = pelajar["sekolah"]  | "";
  int slot              = pelajar["slot_makan"] | 0;
  bool hasPilihan       = !pelajar["pilihan_makanan"].isNull();
  int pilihan           = hasPilihan ? (int)pelajar["pilihan_makanan"] : 0;
  const char* email     = pelajar["email"]    | "";

  Serial.println("=== DATA DITEMUKAN (by RFID) ===");
  Serial.printf("Nama: %s\n", nama);
  Serial.printf("Sekolah: %s\n", sekolah);
  Serial.printf("Slot Makan: %d\n", slot);
  Serial.printf("Pilihan Makanan (ID): %s\n", hasPilihan ? String(pilihan).c_str() : "null");


  if (slot <= 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Slot sudah habis");
    lcd.setCursor(0, 1);
    lcd.print(nama);
    errorTone();
    return;
  }

  if (!hasPilihan) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Belum pilih");
    lcd.setCursor(0, 1);
    lcd.print("makanan");
    errorTone();
    return;
  }

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Kartu");
  lcd.setCursor(0, 1);
  lcd.print("Terdeteksi!");
  successTone();

  dispenseByPilihan(pilihan);

  if (!putAmbilMakan(String(email))) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("AmbilMakan fail");
    lcd.setCursor(0, 1);
    lcd.print("Cek server");
    Serial.println("Warning: PUT ambilMakan gagal");
  } else {
   
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Berhasil ambil!");
    lcd.setCursor(0, 1);
    lcd.print(nama);
  }
}
