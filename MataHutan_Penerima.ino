#include <Wire.h>

#define PAKAI_ACTIVE_BUZZER true

uint8_t LCD_ADDR            = 0x27;
const uint8_t LCD_BACKLIGHT = 0x08;
const uint8_t LCD_EN        = 0x04;
const uint8_t LCD_RS        = 0x01;

// Pin Sensor Suara KY-037 (HIGH saat mendeteksi suara)
#define PIN_SOUND   2
#define SUARA_AKTIF HIGH

// Pin Output Indikator FSM
#define LED_HIJAU   7
#define LED_KUNING  8
#define LED_MERAH   9
#define PIN_BUZZER  10

bool sedangMenerima = false;
int jumlahBitMasuk = 0;
uint32_t buffer20Bit = 0;
unsigned long waktuBitTerakhir = 0;

// --- Driver LCD 20x4 I2C ---
void lcdWriteI2C(uint8_t data) {
  Wire.beginTransmission(LCD_ADDR);
  Wire.write(data | LCD_BACKLIGHT);
  Wire.endTransmission();
}

void lcdPulseEnable(uint8_t data) {
  lcdWriteI2C(data | LCD_EN);
  delayMicroseconds(1);
  lcdWriteI2C(data & ~LCD_EN);
  delayMicroseconds(50);
}

void lcdSendNibble(uint8_t nibble, uint8_t mode) {
  uint8_t data = (nibble & 0xF0) | mode;
  lcdWriteI2C(data);
  lcdPulseEnable(data);
}

void lcdSendByte(uint8_t val, uint8_t mode) {
  lcdSendNibble(val & 0xF0, mode);
  lcdSendNibble((val << 4) & 0xF0, mode);
}

void lcdCommand(uint8_t cmd) { lcdSendByte(cmd, 0); }

void lcdPrint(String text) {
  for (unsigned int i = 0; i < text.length(); i++) {
    lcdSendByte((uint8_t)text[i], LCD_RS);
  }
}

void lcdClear() { lcdCommand(0x01); delay(2); }

void lcdSetCursor(uint8_t col, uint8_t row) {
  uint8_t rowOffsets[] = {0x00, 0x40, 0x14, 0x54};
  if (row > 3) row = 3;
  lcdCommand(0x80 | (col + rowOffsets[row]));
}

bool deteksiAlamatLCD() {
  uint8_t kandidat[] = {0x27, 0x3F};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(kandidat[i]);
    if (Wire.endTransmission() == 0) {
      LCD_ADDR = kandidat[i];
      return true;
    }
  }
  return false;
}

void lcdInit() {
  delay(50);
  lcdWriteI2C(0x00);
  delay(100);
  lcdSendNibble(0x30, 0); delay(5);
  lcdSendNibble(0x30, 0); delayMicroseconds(150);
  lcdSendNibble(0x30, 0);
  lcdSendNibble(0x20, 0);
  lcdCommand(0x28);
  lcdCommand(0x0C);
  lcdCommand(0x06);
  lcdClear();
}
// ---------------------------

void bunyikanAlarmBahaya() {
  for (int i = 0; i < 3; i++) {
    if (PAKAI_ACTIVE_BUZZER) {
      digitalWrite(PIN_BUZZER, HIGH);
      delay(250);
      digitalWrite(PIN_BUZZER, LOW);
    } else {
      tone(PIN_BUZZER, 2000);
      delay(250);
      noTone(PIN_BUZZER);
    }
    delay(150);
  }
}

void tampilkanSemuaSensorKeLCD(uint32_t paket) {
  int K          = (paket >> 13) & 0x7F;
  int R          = (paket >> 12) & 0x01;
  int sRaw       = (paket >> 4) & 0xFF;
  int statusKode = (paket >> 2) & 0x03;
  int chkTerima  = paket & 0x03;
  int chkHitung  = (K + R + sRaw + statusKode) & 0x03;

  if (K > 100 || statusKode > 2 || chkTerima != chkHitung) {
    Serial.println("\n[ERROR] Checksum gagal (noise), menunggu paket ulang...");
    lcdSetCursor(0, 3);
    lcdPrint("Noise, Tunggu Ulang ");
    return;
  }

  float sudutDeg = sRaw / 10.0;

  digitalWrite(LED_HIJAU, LOW);
  digitalWrite(LED_KUNING, LOW);
  digitalWrite(LED_MERAH, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  String teksStatus = "AMAN";
  if (statusKode == 0) {
    digitalWrite(LED_HIJAU, HIGH);
  } else if (statusKode == 1) {
    teksStatus = "SIAGA";
    digitalWrite(LED_KUNING, HIGH);
  } else if (statusKode == 2) {
    teksStatus = "BAHAYA";
    digitalWrite(LED_MERAH, HIGH);
  }

  Serial.println("\n==========================================");
  Serial.println("   DATA LENGKAP DITERIMA (20-BIT KY-037)  ");
  Serial.println("==========================================");
  Serial.print("Tanah (K)  : "); Serial.print(K); Serial.println(" %");
  Serial.print("Hujan (R)  : "); Serial.println(R == 1 ? "1 (HUJAN)" : "0 (KERING)");
  Serial.print("Kemiringan : "); Serial.print(sudutDeg, 1); Serial.println(" deg");
  Serial.print("Status FSM : "); Serial.println(teksStatus);

  lcdClear();
  lcdSetCursor(0, 0);
  lcdPrint("MATA HUTAN | NODE 01");

  lcdSetCursor(0, 1);
  lcdPrint("Tanah:" + String(K) + "%  Hujan:" + (R == 1 ? "YA" : "TDK"));

  lcdSetCursor(0, 2);
  lcdPrint("Kemiringan: " + String(sudutDeg, 1) + " deg");

  lcdSetCursor(0, 3);
  lcdPrint("Status = " + teksStatus);

  if (statusKode == 2) {
    bunyikanAlarmBahaya();
  }
}

void setup() {
  Serial.begin(9600);
  Wire.begin();

  pinMode(PIN_SOUND, INPUT);
  pinMode(LED_HIJAU, OUTPUT);
  pinMode(LED_KUNING, OUTPUT);
  pinMode(LED_MERAH, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  if (deteksiAlamatLCD()) {
    Serial.print("[OK] LCD 20x4 ditemukan di 0x");
    Serial.println(LCD_ADDR, HEX);
  } else {
    Serial.println("[ERROR] LCD tidak terdeteksi!");
  }

  lcdInit();
  lcdSetCursor(0, 0); lcdPrint("=== MATA HUTAN ===");
  lcdSetCursor(0, 1); lcdPrint("RX Sensor KY-037 Siap");
  lcdSetCursor(0, 2); lcdPrint("Menunggu Sinyal...");
  lcdSetCursor(0, 3); lcdPrint("Status: Standby...");
}

void loop() {
  if (sedangMenerima && (millis() - waktuBitTerakhir > 800)) {
    sedangMenerima = false;
    Serial.println("\n[TIMEOUT] Paket terputus.");
    lcdSetCursor(0, 3);
    lcdPrint("Status: Standby...  ");
  }

  if (digitalRead(PIN_SOUND) == SUARA_AKTIF) {
    unsigned long waktuMulai = millis();
    unsigned long waktuTerakhirSuara = waktuMulai;

    while ((millis() - waktuTerakhirSuara) < 40 && (millis() - waktuMulai) < 1500) {
      if (digitalRead(PIN_SOUND) == SUARA_AKTIF) {
        waktuTerakhirSuara = millis();
      }
    }

    unsigned long durasi = waktuTerakhirSuara - waktuMulai;

    if (durasi >= 1300) {
      Serial.println("[PERINGATAN] KY-037 terus aktif! Putar trimpot hingga LED2 padam saat diam.");
      lcdSetCursor(0, 3);
      lcdPrint("Putar Trimpot KY037!");
      delay(300);
      return;
    }

    if (durasi >= 550 && durasi < 1300) {
      sedangMenerima = true;
      jumlahBitMasuk = 0;
      buffer20Bit = 0;
      waktuBitTerakhir = millis();

      Serial.print("\n[START "); Serial.print(durasi); Serial.print("ms] RX: ");
      lcdSetCursor(0, 3);
      lcdPrint("Menerima: 0/20 bit  ");
    }
    else if (sedangMenerima && durasi >= 50 && durasi < 550) {
      buffer20Bit <<= 1;
      if (durasi >= 230) {
        buffer20Bit |= 1;
        Serial.print("1");
      } else {
        Serial.print("0");
      }

      jumlahBitMasuk++;
      waktuBitTerakhir = millis();

      lcdSetCursor(10, 3);
      lcdPrint(String(jumlahBitMasuk) + "/20 ");

      if (jumlahBitMasuk == 20) {
        sedangMenerima = false;
        tampilkanSemuaSensorKeLCD(buffer20Bit);
      }
    }
  }
}