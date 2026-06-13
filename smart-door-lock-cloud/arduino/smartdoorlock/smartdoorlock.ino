// ============================================================
// SMART DOOR LOCK — KODE FINAL (GABUNGAN + BUG FIX)
// ESP32 + MFRC522 + Servo + LED + LCD I2C (PCF8574)
// Versi: FINAL — Semua fitur online, offline, LCD, logging
// ============================================================

#include <WiFi.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_PCF8574.h>

// ===== PIN DEFINITION =====
#define SS_PIN        5
#define RST_PIN       22
#define LED_HIJAU     33
#define LED_MERAH     26
#define SERVO_GRENDEL 14
#define SERVO_PINTU   27

// ===== OBJEK HARDWARE =====
MFRC522 mfrc522(SS_PIN, RST_PIN);
Servo servoGrendel, servoPintu;
LiquidCrystal_PCF8574 lcd(0x27);  // Alamat I2C LCD

// ===== KONFIGURASI JARINGAN =====
const char* ssid       = "Nama_ssid";
const char* password   = "password ssid";
const char* serverName = "URL_server_lambda";

// ===== STATE GLOBAL =====
bool doorOpen          = false;
int  failCount         = 0;
bool lastOnlineStatus  = false;

// ===== DATA OFFLINE =====
String allowedUID[]  = {"your_code_unik_rfid"};
String offlinePIN    = "YOUR_OFFLINE_PIN";

// ===== BUFFER LOG OFFLINE =====
#define MAX_LOG 50
String logUID[MAX_LOG];
String logStatus[MAX_LOG];
int    logIndex = 0;


// ============================================================
// LCD HELPER
// ============================================================

void lcdStatus(String baris1, String baris2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(baris1.substring(0, 16));   // LCD 16 karakter max per baris
  lcd.setCursor(0, 1);
  lcd.print(baris2.substring(0, 16));
}


// ============================================================
// WIFI HELPER
// ============================================================

bool isOnline() {
  return WiFi.status() == WL_CONNECTED;
}


// ============================================================
// INPUT PIN (via Serial + tampil di LCD)
// ============================================================

String inputPIN() {
  lcdStatus("Masukan PIN:", "");
  Serial.println("Masukkan PIN:");

  String pin = "";
  lcd.setCursor(0, 1);

  unsigned long timeout = millis();

  while (true) {
    // Timeout 30 detik menunggu PIN
    if (millis() - timeout > 30000) {
      Serial.println("PIN TIMEOUT");
      lcdStatus("PIN timeout", "Coba lagi");
      delay(1500);
      return "";
    }

    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') {
        if (pin.length() > 0) break;
      } else {
        pin += c;
        lcd.print("*");
        Serial.print("*");
        timeout = millis();  // reset timeout setiap ketuk
      }
    }
  }

  Serial.println();
  return pin;
}


// ============================================================
// CEK UID OFFLINE
// ============================================================

bool isUIDValidOffline(String uid) {
  for (int i = 0; i < (int)(sizeof(allowedUID) / sizeof(allowedUID[0])); i++) {
    if (uid == allowedUID[i]) return true;
  }
  return false;
}


// ============================================================
// OFFLINE LOGGING
// ============================================================

void saveOfflineLog(String uid, String status) {
  if (logIndex < MAX_LOG) {
    logUID[logIndex]    = uid;
    logStatus[logIndex] = status;
    logIndex++;
    Serial.println("LOG DISIMPAN: " + uid + " | " + status);
  } else {
    Serial.println("BUFFER LOG PENUH");
  }
}


// ============================================================
// SYNC INDIKATOR (LED berkedip 3x)
// ============================================================

void syncIndicator() {
  lcdStatus("SYNC DATA...", "Mohon tunggu");
  Serial.println("SYNC DATA...");
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_HIJAU, HIGH);
    delay(200);
    digitalWrite(LED_HIJAU, LOW);
    delay(200);
  }
}


// ============================================================
// SYNC LOG OFFLINE KE SERVER
// ============================================================

void syncOfflineLogs() {
  if (!isOnline())     return;
  if (logIndex == 0)   return;

  syncIndicator();

  for (int i = 0; i < logIndex; i++) {
    HTTPClient http;
    http.begin(serverName);
    http.addHeader("Content-Type", "application/json");

    String json = "{\"log\":true,\"uid\":\"" + logUID[i] + "\",\"status\":\"" + logStatus[i] + "\"}";
    int code = http.POST(json);

    if (code > 0) {
      Serial.println("SYNC OK: " + logUID[i] + " | " + logStatus[i]);
    } else {
      Serial.println("GAGAL SYNC — berhenti");
      http.end();
      return;  // Coba lagi di loop berikutnya
    }

    http.end();
    delay(200);
  }

  logIndex = 0;
  lcdStatus("SYNC SELESAI", "Semua tersync");
  Serial.println("SEMUA DATA TERSYNC");
  delay(1000);
}


// ============================================================
// KIRIM DATA KE AWS LAMBDA
// ============================================================

String sendToAWS(String uid, String pin) {
  if (!isOnline()) return "OFFLINE";

  HTTPClient http;
  http.begin(serverName);
  http.addHeader("Content-Type", "application/json");

  String json = "{\"uid\":\"" + uid + "\",\"pin\":\"" + pin + "\"}";
  int code = http.POST(json);

  if (code <= 0) {
    http.end();
    return "OFFLINE";
  }

  String res = http.getString();
  http.end();
  Serial.println("AWS RES: " + res);
  return res;
}


// ============================================================
// CEK REMOTE COMMAND (ALLOW / BLOCK dari email)
// [BUG FIX] Fungsi ini HILANG di kode baru — dikembalikan
// ============================================================

String checkCommand() {
  if (!isOnline()) return "NONE";

  HTTPClient http;
  http.begin(serverName);
  http.addHeader("Content-Type", "application/json");

  String json = "{\"check_command\":true}";
  int code = http.POST(json);

  if (code <= 0) {
    http.end();
    return "NONE";
  }

  String res = http.getString();
  http.end();
  Serial.println("CMD: " + res);
  return res;
}


// ============================================================
// BUKA PINTU
// ============================================================

void bukaPintu() {
  Serial.println("BUKA PINTU");
  lcdStatus("Akses diterima", "Pintu terbuka");

  servoGrendel.write(85);
  delay(1500);
  servoPintu.write(300);
  delay(2000);

  digitalWrite(LED_HIJAU, HIGH);
  delay(1000);
  digitalWrite(LED_HIJAU, LOW);

  doorOpen = true;
}


// ============================================================
// TUTUP PINTU
// [BUG FIX] Kirim log ke server saat tutup pintu
// ============================================================

void tutupPintu(String uid) {
  Serial.println("TUTUP PINTU");
  lcdStatus("Pintu ditutup", "");

  servoPintu.write(0);
  delay(2000);
  servoGrendel.write(0);

  doorOpen = false;

  // Kirim log tutup ke server (ada di kode lama, hilang di kode baru)
  if (isOnline()) {
    sendToAWS(uid, "TUTUP");
  } else {
    saveOfflineLog(uid, "TUTUP");
  }
}


// ============================================================
// LED MERAH BERKEDIP (blocking dengan durasi ms)
// ============================================================

void blinkMerah(unsigned long durasi) {
  unsigned long t = millis();
  while (millis() - t < durasi) {
    digitalWrite(LED_MERAH, HIGH);
    delay(200);
    digitalWrite(LED_MERAH, LOW);
    delay(200);
  }
}


// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);

  pinMode(LED_HIJAU, OUTPUT);
  pinMode(LED_MERAH, OUTPUT);

  SPI.begin();
  mfrc522.PCD_Init();

  servoGrendel.attach(SERVO_GRENDEL);
  servoPintu.attach(SERVO_PINTU);

  // LCD I2C — SDA=21, SCL=17
  Wire.begin(21, 17);
  lcd.begin(16, 2);
  lcd.setBacklight(255);

  lcdStatus("SMART LOCK", "CONNECTING...");

  WiFi.begin(ssid, password);
  Serial.print("Menghubungkan WiFi");

  unsigned long wifiTimeout = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - wifiTimeout > 15000) {
      Serial.println("\nWiFi gagal — mode OFFLINE");
      lcdStatus("SMART LOCK", "OFFLINE MODE");
      delay(1500);
      lastOnlineStatus = false;
      return;  // Lanjut tanpa WiFi
    }
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nONLINE");
  lcdStatus("SMART LOCK", "ONLINE");
  lastOnlineStatus = true;
  delay(1500);
}


// ============================================================
// LOOP UTAMA
// ============================================================

void loop() {

  // ----- AUTO SYNC LOG OFFLINE -----
  syncOfflineLogs();

  // ----- UPDATE STATUS WIFI DI LCD (tidak spam) -----
  bool nowOnline = isOnline();
  if (nowOnline != lastOnlineStatus) {
    lcdStatus("STATUS", nowOnline ? "ONLINE" : "OFFLINE");
    Serial.println(nowOnline ? "ONLINE" : "OFFLINE");
    delay(1000);
    lastOnlineStatus = nowOnline;
  }

  // ----- TUNGGU KARTU RFID -----
  if (!mfrc522.PICC_IsNewCardPresent()) return;
  if (!mfrc522.PICC_ReadCardSerial())   return;

  // Baca UID
  String uid = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(mfrc522.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  Serial.println("UID: " + uid);
  mfrc522.PICC_HaltA();
  delay(500);

  // ----- JIKA PINTU SEDANG TERBUKA → TUTUP -----
  if (doorOpen) {
    tutupPintu(uid);
    return;
  }

  // ----- TAMPIL PROSES UID -----
  lcdStatus("UID Terdeteksi", "Memproses...");
  delay(800);

  // ----- KIRIM UID KE SERVER -----
  String res = sendToAWS(uid, "");
  Serial.println("SERVER RES: " + res);


  // ============================================================
  // MODE OFFLINE
  // ============================================================

  if (res == "OFFLINE") {
    Serial.println("MODE OFFLINE");
    lcdStatus("MODE OFFLINE", "Cek UID lokal");
    delay(800);

    if (!isUIDValidOffline(uid)) {
      Serial.println("UID DITOLAK (offline)");
      lcdStatus("Akses Ditolak", "UID tidak dikenal");
      digitalWrite(LED_MERAH, HIGH);
      delay(1500);
      digitalWrite(LED_MERAH, LOW);
      saveOfflineLog(uid, "DITOLAK_OFFLINE");
      return;
    }

    lcdStatus("UID Diterima", "Masukan PIN");
    String pin = inputPIN();

    if (pin == "") return;  // Timeout PIN

    if (pin == offlinePIN) {
      bukaPintu();
      failCount = 0;
      saveOfflineLog(uid, "BUKA_OFFLINE");
    } else {
      failCount++;
      Serial.println("PIN SALAH OFFLINE — " + String(failCount));
      lcdStatus("PIN Salah", "Percobaan: " + String(failCount));
      saveOfflineLog(uid, "SALAH_" + String(failCount));

      digitalWrite(LED_MERAH, HIGH);
      delay(1000);
      digitalWrite(LED_MERAH, LOW);

      if (failCount == 4) {
        lcdStatus("Akses Dikunci", "Tunggu 30 detik");
        blinkMerah(30000);
      } else if (failCount == 5) {
        lcdStatus("Akses Dikunci", "Tunggu 60 detik");
        blinkMerah(60000);
      } else if (failCount >= 6) {
        Serial.println("INTRUSION OFFLINE — Tunggu online");
        lcdStatus("INTRUSION", "Menunggu online");
        saveOfflineLog(uid, "INTRUSION_OFFLINE");
        failCount = 0;

        // [FITUR LAMA] Tunggu online lalu kirim notifikasi INTRUSION
        while (!isOnline()) {
          digitalWrite(LED_MERAH, HIGH);
          delay(200);
          digitalWrite(LED_MERAH, LOW);
          delay(200);
        }

        lcdStatus("Online kembali", "Kirim INTRUSION");
        sendToAWS(uid, "INTRUSION");
        Serial.println("INTRUSION OFFLINE DIKIRIM");
      }
    }

    return;
  }


  // ============================================================
  // MODE ONLINE — UID VALID
  // ============================================================

  if (res == "UID_VALID") {
    lcdStatus("UID Diterima", "Masukan PIN");
    String pin = inputPIN();

    if (pin == "") return;  // Timeout PIN

    String res2 = sendToAWS(uid, pin);
    Serial.println("SERVER RES2: " + res2);

    // ✅ AKSES DITERIMA
    if (res2 == "AKSES_DITERIMA") {
      bukaPintu();
      failCount = 0;
      return;
    }

    // ❌ PIN SALAH
    if (res2 == "PIN_SALAH") {
      failCount++;
      Serial.println("PIN SALAH — " + String(failCount));
      lcdStatus("PIN Salah", "Percobaan: " + String(failCount));
      digitalWrite(LED_MERAH, HIGH);
      delay(1000);
      digitalWrite(LED_MERAH, LOW);
      return;
    }

    // 🔒 LOCK 30 DETIK
    if (res2 == "LOCK30") {
      lcdStatus("Akses Dikunci", "Tunggu 30 detik");
      Serial.println("LOCK 30 DETIK");
      blinkMerah(30000);
      return;
    }

    // 🔒 LOCK 60 DETIK
    if (res2 == "LOCK60") {
      lcdStatus("Akses Dikunci", "Tunggu 60 detik");
      Serial.println("LOCK 60 DETIK");
      blinkMerah(60000);
      return;
    }

    // 🚨 INTRUSION — MENUNGGU REMOTE COMMAND
    // [BUG FIX UTAMA] Loop ini HILANG di kode baru — inilah penyebab ALLOW tidak bekerja
    if (res2 == "INTRUSION") {
      Serial.println("INTRUSION LOCK — Menunggu keputusan remote");
      failCount = 0;

      unsigned long startIntrusion = millis();
      bool selesai = false;

      while (!selesai) {
        // Tampil menunggu di LCD
        lcdStatus("INTRUSION", "Menunggu remote");
        Serial.println("Polling command...");

        // LED merah berkedip
        for (int b = 0; b < 5; b++) {
          digitalWrite(LED_MERAH, HIGH);
          delay(200);
          digitalWrite(LED_MERAH, LOW);
          delay(200);
        }

        // Polling perintah dari email
        String cmd = checkCommand();

        // ✅ ALLOW dari email → buka pintu
        if (cmd.indexOf("ALLOW") >= 0) {
          Serial.println("REMOTE ALLOW DITERIMA");
          lcdStatus("Remote ALLOW", "Pintu dibuka");
          delay(1000);
          bukaPintu();
          selesai = true;
        }

        // ❌ BLOCK dari email → tolak akses
        else if (cmd.indexOf("BLOCK") >= 0) {
          Serial.println("REMOTE BLOCK DITERIMA");
          lcdStatus("Remote BLOCK", "Akses ditolak");
          digitalWrite(LED_MERAH, HIGH);
          delay(2000);
          digitalWrite(LED_MERAH, LOW);
          selesai = true;
        }

        // ⏱ TIMEOUT 5 MENIT
        else if (millis() - startIntrusion > 300000) {
          Serial.println("INTRUSION TIMEOUT");
          lcdStatus("INTRUSION", "Timeout 5 menit");
          delay(1500);
          selesai = true;
        }
      }

      return;
    }

    return;
  }


  // ============================================================
  // MODE ONLINE — RESPON LAINNYA
  // ============================================================

  // 🚫 BLACKLIST
  if (res == "BLACKLIST") {
    Serial.println("USER DIBLOKIR");
    lcdStatus("Akses Ditolak", "User diblokir");
    digitalWrite(LED_MERAH, HIGH);
    delay(2000);
    digitalWrite(LED_MERAH, LOW);
    return;
  }

  // ✅ REMOTE ALLOW (tanpa scan kartu, dari server langsung)
  if (res == "ALLOW") {
    Serial.println("REMOTE ALLOW");
    lcdStatus("Remote Akses", "Pintu dibuka");
    delay(1000);
    bukaPintu();
    return;
  }

  // ❌ REMOTE BLOCK
  if (res == "BLOCK") {
    Serial.println("REMOTE BLOCK");
    lcdStatus("Remote Block", "Akses ditolak");
    digitalWrite(LED_MERAH, HIGH);
    delay(2000);
    digitalWrite(LED_MERAH, LOW);
    return;
  }

  // 🚨 INTRUSION STATUS DARI SERVER (tanpa PIN flow)
  if (res == "INTRUSION") {
    Serial.println("STATUS INTRUSION DARI SERVER");
    lcdStatus("INTRUSION", "Menunggu remote");
    delay(2000);
    return;
  }

  // ❌ UID TIDAK DIKENAL / DEFAULT
  Serial.println("UID DITOLAK");
  lcdStatus("Akses Ditolak", "UID tidak valid");
  digitalWrite(LED_MERAH, HIGH);
  delay(1000);
  digitalWrite(LED_MERAH, LOW);
}
