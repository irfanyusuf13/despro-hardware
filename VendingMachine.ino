#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>

#define SS_PIN 5
#define RST_PIN 15
#define BUZZER_PIN 4

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
LiquidCrystal_I2C lcd(0x27, 16, 2);

const char* ssid = "Kazoku_EXT";        
const char* password = "nept2908";
const char* apiUrl = "https://mocki.io/v1/6078765e-2724-4c32-b36d-765798fd5af2";

byte nuidPICC[4];

void playSuccessTone() {
  tone(BUZZER_PIN, 1000, 200);
  delay(250);
  tone(BUZZER_PIN, 1500, 200);
  delay(250);
  tone(BUZZER_PIN, 2000, 300);
  delay(350);
  noTone(BUZZER_PIN);
}

void playErrorTone() {
  tone(BUZZER_PIN, 400, 500);
  delay(600);
  tone(BUZZER_PIN, 300, 500);
  delay(600);
  noTone(BUZZER_PIN);
}


bool fetchDataFromAPI(String& payload) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(apiUrl);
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
  } else {
    Serial.println("WiFi not connected");
    return false;
  }
}

void setup() {
  Serial.begin(115200);
  SPI.begin();
  rfid.PCD_Init();

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Vending Machine");

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;
  
  String uidString = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uidString += "0";
    uidString += String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) uidString += " ";
  }
  uidString.toUpperCase();
  Serial.print("UID: ");
  Serial.println(uidString);

  String payload;
  if (!fetchDataFromAPI(payload)) return;
  StaticJsonDocument<4096> doc;
  DeserializationError error = deserializeJson(doc, payload);

  if (error) 
  {
    Serial.print("deserializeJson() gagal: ");
    Serial.println(error.f_str());
    return;
  }

  bool found = false;
  for (JsonObject obj : doc.as<JsonArray>()) {
    const char* rfid_number = obj["RFID_number"];
    if (uidString == String(rfid_number)) {
      found = true;
      const char* nama = obj["nama"];
      const char* sekolah = obj["sekolah"];
      int slot = obj["slot_makan"];

      Serial.println("Access Granted");
      Serial.print("Nama: "); Serial.println(nama);
      Serial.print("Sekolah: "); Serial.println(sekolah);
      Serial.print("Slot Makan: "); Serial.println(slot);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print(nama);
      lcd.setCursor(0, 1);
      lcd.print("Slot: "); lcd.print(slot);

      playSuccessTone();  

      break;
    }
  }

  if (!found) 
  {
    Serial.println("Access Denied");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Access Denied");

    playErrorTone();  
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
