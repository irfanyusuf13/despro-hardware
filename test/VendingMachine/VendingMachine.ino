#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>

// ================== PIN DEFINITIONS ==================
#define SS_PIN      5
#define RST_PIN     15
#define BUZZER_PIN  4
#define RELAY1_PIN  33
#define RELAY2_PIN  26

// ================== RFID & LCD ==================
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
LiquidCrystal_I2C lcd(0x27, 16, 2);


const char* kUsersJson = R"rawliteral(
[
  {
    "id": 1,
    "RFID_number": "2B 38 46 06",
    "nama": "Andi Pratama",
    "NISN": "20240001",
    "email": "andi.pratama@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 1 Jakarta",
    "alergi": "Kacang",
    "slot_makan": 5,
    "pilihan_makan": 1,
    "photo_url": "https://randomuser.me/api/portraits/men/11.jpg"
  },
  {
    "id": 2,
    "RFID_number": "73 2F 3F 06",
    "nama": "Budi Santoso",
    "NISN": "20240002",
    "email": "budi.santoso@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 2 Bandung",
    "alergi": "Susu",
    "slot_makan": 0,
    "pilihan_makan": 2,
    "photo_url": "https://randomuser.me/api/portraits/men/12.jpg"
  },
  {
    "id": 3,
    "RFID_number": "16 26 47 06",
    "nama": "Citra Lestari",
    "NISN": "20240003",
    "email": "citra.lestari@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 3 Surabaya",
    "alergi": "-",
    "slot_makan": 5,
    "pilihan_makan": 0,
    "photo_url": "https://randomuser.me/api/portraits/women/13.jpg"
  },
  {
    "id": 4,
    "RFID_number": "2E BB 42 06",
    "nama": "Dedi Gunawan",
    "NISN": "20240004",
    "email": "dedi.gunawan@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 4 Yogyakarta",
    "alergi": "Udang",
    "slot_makan": 5,
    "pilihan_makan": 2,
    "photo_url": "https://randomuser.me/api/portraits/men/14.jpg"
  },
  {
    "id": 5,
    "RFID_number": "7C 19 A2 05",
    "nama": "Eka Ramadhani",
    "NISN": "20240005",
    "email": "eka.ramadhani@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 5 Medan",
    "alergi": "Telur",
    "slot_makan": 5,
    "pilihan_makan": 2,
    "photo_url": "https://randomuser.me/api/portraits/women/15.jpg"
  },
  {
    "id": 6,
    "RFID_number": "5A 3D C8 07",
    "nama": "Fajar Hidayat",
    "NISN": "20240006",
    "email": "fajar.hidayat@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 1 Jakarta",
    "alergi": "-",
    "slot_makan": 5,
    "pilihan_makan": 3,
    "photo_url": "https://randomuser.me/api/portraits/men/16.jpg"
  },
  {
    "id": 7,
    "RFID_number": "9D 42 6B 03",
    "nama": "Gita Sari",
    "NISN": "20240007",
    "email": "gita.sari@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 2 Bandung",
    "alergi": "Susu",
    "slot_makan": 5,
    "pilihan_makan": 1,
    "photo_url": "https://randomuser.me/api/portraits/women/17.jpg"
  },
  {
    "id": 8,
    "RFID_number": "4E 91 2C 09",
    "nama": "Hendra Wijaya",
    "NISN": "20240008",
    "email": "hendra.wijaya@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 3 Surabaya",
    "alergi": "-",
    "slot_makan": 5,
    "pilihan_makan": 2,
    "photo_url": "https://randomuser.me/api/portraits/men/18.jpg"
  },
  {
    "id": 9,
    "RFID_number": "8F 24 B7 02",
    "nama": "Intan Puspita",
    "NISN": "20240009",
    "email": "intan.puspita@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 4 Yogyakarta",
    "alergi": "Kacang",
    "slot_makan": 5,
    "pilihan_makan": 3,
    "photo_url": "https://randomuser.me/api/portraits/women/19.jpg"
  },
  {
    "id": 10,
    "RFID_number": "6B 73 58 08",
    "nama": "Joko Susilo",
    "NISN": "20240010",
    "email": "joko.susilo@example.com",
    "password": "password123",
    "sekolah": "SMA Negeri 5 Medan",
    "alergi": "-",
    "slot_makan": 5,
    "pilihan_makan": 1,
    "photo_url": "https://randomuser.me/api/portraits/men/20.jpg"
  }
]
)rawliteral";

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

// ================== SETUP ==================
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

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH);
  digitalWrite(RELAY2_PIN, HIGH); 

  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;

  Serial.println("Init selesai. Scan kartu...");
}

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

  Serial.print("UID: ");
  Serial.println(uidString);
  DynamicJsonDocument doc(16384);
  DeserializationError error = deserializeJson(doc, kUsersJson);

  if (error) {
    Serial.print("deserializeJson() gagal: ");
    Serial.println(error.f_str());
    errorTone();
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return;
  }

  bool found = false;

  for (JsonObject obj : doc.as<JsonArray>()) {
    const char* rfid_number = obj["RFID_number"] | "";
    int pilihan = obj["pilihan_makan"] | 0;
    int slot    = obj["slot_makan"]   | 0;

    // Debug tiap record
    Serial.print("Check UID JSON: ");
    Serial.print(rfid_number);
    Serial.print(" | Pilihan: ");
    Serial.println(pilihan);

    if (uidString == String(rfid_number)) {
      found = true;

      const char* nama    = obj["nama"]    | "-";
      const char* sekolah = obj["sekolah"] | "-";

      Serial.println("DATA DITEMUKAN");
      Serial.print("Nama: ");        Serial.println(nama);
      Serial.print("Sekolah: ");     Serial.println(sekolah);
      Serial.print("Slot Makan: ");  Serial.println(slot);
      Serial.print("Pilihan: ");     Serial.println(pilihan);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print(nama);
      lcd.setCursor(0, 1);
      lcd.print("Slot: "); lcd.print(slot);
      lcd.print(" P:");   lcd.print(pilihan);

      if (slot > 0) {
        if (pilihan == 1) {
          successTone();
          Serial.println("Dispense: Makanan 1 (RELAY1)");
          digitalWrite(RELAY1_PIN, LOW);
          delay(5000);
          digitalWrite(RELAY1_PIN, HIGH);
        } else if (pilihan == 2) {
          successTone();
          Serial.println("Dispense: Makanan 2 (RELAY2)");
          digitalWrite(RELAY2_PIN, LOW);
          delay(5000);
          digitalWrite(RELAY2_PIN, HIGH);
        } else {
          errorTone();
          Serial.println("Access Denied (Pilihan tidak valid untuk hardware ini)");
          lcd.clear();
          lcd.setCursor(0, 0); lcd.print("Pilihan tdk valid");
        }
      } else {
        errorTone();
        Serial.println("Access Denied (Jatah slot habis)");
        lcd.clear();
        lcd.setCursor(0, 0); lcd.print("Slot habis");
      }
      break;
    }
  }

  if (!found) {
    Serial.println("Access Denied (Data tidak ditemukan)");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Access Denied");
    lcd.setCursor(0, 1);
    lcd.print("Data tidak ada");
    errorTone();
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
