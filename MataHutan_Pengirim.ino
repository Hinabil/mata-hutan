#include <Wire.h>

// Set ke true untuk Active Buzzer, atau false jika memakai Passive Buzzer
#define PAKAI_ACTIVE_BUZZER true

#define PIN_SOIL    A0      // Sensor Kelembapan Tanah (K)
#define PIN_RAIN    A1      // Sensor Hujan (R)
#define PIN_BUZZER  8       // Buzzer pengirim ke Mic HT

const int MPU_ADDR = 0x68;

// Kalibrasi sensor analog
const int SOIL_KERING = 1023;
const int SOIL_BASAH  = 300;
const int BATAS_HUJAN = 600;

// Ambang batas kemiringan (derajat) dari posisi awal kalibrasi
const float BATAS_SIAGA_DEG  = 2.0;  // >= 2.0 deg masuk SIAGA
const float BATAS_BAHAYA_DEG = 5.0;  // >  5.0 deg masuk BAHAYA

enum StateFSM {
  STATE_AMAN   = 0,
  STATE_SIAGA  = 1,
  STATE_BAHAYA = 2
};

StateFSM currentState = STATE_AMAN;
float pitchAwal = 0.0;
float rollAwal  = 0.0;

void bunyikanBuzzer(int durasiMs) {
  if (PAKAI_ACTIVE_BUZZER) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(durasiMs);
    digitalWrite(PIN_BUZZER, LOW);
  } else {
    tone(PIN_BUZZER, 1200);
    delay(durasiMs);
    noTone(PIN_BUZZER);
  }
}

bool bacaPitchRollMPU(float &pitchOut, float &rollOut, int jumlahSampel) {
  long sumX = 0, sumY = 0, sumZ = 0;
  int valid = 0;

  for (int i = 0; i < jumlahSampel; i++) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADDR, 6, true);

    if (Wire.available() >= 6) {
      sumX += (int16_t)((Wire.read() << 8) | Wire.read());
      sumY += (int16_t)((Wire.read() << 8) | Wire.read());
      sumZ += (int16_t)((Wire.read() << 8) | Wire.read());
      valid++;
    }
    delay(5);
  }

  if (valid > 0) {
    float ax = (sumX / (float)valid) / 16384.0;
    float ay = (sumY / (float)valid) / 16384.0;
    float az = (sumZ / (float)valid) / 16384.0;

    pitchOut = atan2(ay, sqrt(ax * ax + az * az)) * 180.0 / PI;
    rollOut  = atan2(-ax, sqrt(ay * ay + az * az)) * 180.0 / PI;
    return true;
  }
  return false;
}

StateFSM evaluasiFSM(StateFSM stateSaatIni, int K, int hujan, float sudutDeg) {
  bool isAman       = (K < 27) && (sudutDeg < BATAS_SIAGA_DEG);
  bool isBahaya     = (K > 54) || (sudutDeg > BATAS_BAHAYA_DEG);
  bool isSiagaHujan = (K >= 27 && K <= 54) && (hujan == 1);

  if (stateSaatIni == STATE_AMAN) {
    if (isBahaya) return STATE_BAHAYA;
    if ((K >= 27 && K <= 54) || (sudutDeg >= BATAS_SIAGA_DEG)) return STATE_SIAGA;
    return STATE_AMAN;
  } else if (stateSaatIni == STATE_SIAGA) {
    if (isBahaya || isSiagaHujan) return STATE_BAHAYA;
    if (isAman) return STATE_AMAN;
    return STATE_SIAGA;
  } else {
    if (isBahaya || isSiagaHujan) return STATE_BAHAYA;
    if (isAman) return STATE_AMAN;
    return STATE_SIAGA;
  }
}

// Mengirim 20-bit data: [K:7bit][R:1bit][Sudut_x10:8bit][Status:2bit][Checksum:2bit]
void kirimPaketSuara(int K, int R, float sudutDeg, int statusKode) {
  uint32_t kVal = constrain(K, 0, 100);
  uint32_t rVal = (R == 1) ? 1 : 0;
  uint32_t sDeg = constrain((int)round(sudutDeg * 10.0), 0, 255); // 0.0 - 25.5 deg
  uint32_t sVal = constrain(statusKode, 0, 2);
  uint32_t chk  = (kVal + rVal + sDeg + sVal) & 0x03;

  uint32_t paket20Bit = (kVal << 13) | (rVal << 12) | (sDeg << 4) | (sVal << 2) | chk;

  // 1. Pulsa pembuka panjang (800 ms)
  bunyikanBuzzer(1000);
  delay(250);

  // 2. Kirim 20 bit data dari MSB (bit 19) ke LSB (bit 0)
  for (int i = 19; i >= 0; i--) {
    bool bitNilai = (paket20Bit >> i) & 1;
    if (bitNilai) {
      bunyikanBuzzer(350);
      Serial.print("1");
    } else {
      bunyikanBuzzer(120);
      Serial.print("0");
    }
    delay(180);
  }
  bunyikanBuzzer(1000);
  Serial.println(" [TERKIRIM]");
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin();
  Wire.setWireTimeout(3000, true);

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  byte error = Wire.endTransmission(true);

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1A);
  Wire.write(0x06);
  Wire.endTransmission(true);

  Serial.println("==========================================");
  Serial.println("   MATA HUTAN - NODE PENGIRIM (20-BIT)    ");
  Serial.println("==========================================");

  if (error != 0) {
    Serial.println("[WARNING] MPU6050 tidak merespons! Cek kabel A4 & A5.");
  }

  Serial.println("Kalibrasi posisi awal MPU6050 (jangan digerakkan)...");
  delay(1500);
  bacaPitchRollMPU(pitchAwal, rollAwal, 50);
  Serial.print("Kalibrasi Selesai -> Pitch Awal: "); Serial.print(pitchAwal, 2);
  Serial.print(" | Roll Awal: "); Serial.println(rollAwal, 2);
}

void loop() {
  delay(5000);

  int K = constrain(map(analogRead(PIN_SOIL), SOIL_KERING, SOIL_BASAH, 0, 100), 0, 100);
  int R = (analogRead(PIN_RAIN) < BATAS_HUJAN) ? 1 : 0;

  float pitchSkrg = pitchAwal, rollSkrg = rollAwal;
  bacaPitchRollMPU(pitchSkrg, rollSkrg, 20);

  float dPitch = pitchSkrg - pitchAwal;
  float dRoll  = rollSkrg - rollAwal;
  float sudutDeg = sqrt(dPitch * dPitch + dRoll * dRoll);

  if (sudutDeg < 0.50) {
    sudutDeg = 0.0;
  }

  currentState = evaluasiFSM(currentState, K, R, sudutDeg);

  String teksStatus = "AMAN";
  if (currentState == STATE_SIAGA) teksStatus = "SIAGA";
  else if (currentState == STATE_BAHAYA) teksStatus = "BAHAYA";

  Serial.println("------------------------------------------");
  Serial.print("Tanah (K)   : "); Serial.print(K); Serial.println(" %");
  Serial.print("Hujan (R)   : "); Serial.println(R);
  Serial.print("Kemiringan  : "); Serial.print(sudutDeg, 1); Serial.println(" deg");
  Serial.print("Status      : "); Serial.println(teksStatus);
  Serial.print("Kirim Bit   : ");

  kirimPaketSuara(K, R, sudutDeg, (int)currentState);
}