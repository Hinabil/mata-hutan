# Mata Hutan

Sistem peringatan dini tanah longsor berbasis dua Arduino Uno yang berkomunikasi lewat gelombang radio *Handy Talky* (HT) menggunakan pulsa suara digital 20-bit. Proyek ini dibuat agar alat pemantau di area lereng tetap bisa mengirim data ke pos pantau meskipun tidak ada jaringan internet maupun sinyal seluler.

## Isi Repository

* `MataHutan_Pengirim.ino` — Kode untuk node di area lereng (baca sensor kelembapan tanah, hujan, kemiringan MPU6050, hitung status FSM, dan kirim paket suara 20-bit lewat buzzer ke mic HT).
* `MataHutan_Penerima.ino` — Kode untuk unit penerima di pos pantau (tangkap pulsa suara dari speaker HT pakai sensor suara KY-037, tampilkan data ke LCD 20×4, serta nyalakan indikator LED & alarm).

## Komponen yang Dipakai

### Node Pengirim (Lereng)
* Arduino Uno R3
* Sensor Soil Moisture (kelembapan tanah)
* Sensor Hujan (Raindrop)
* Sensor MPU6050 (kemiringan lereng)
* Buzzer 5V (Active / Passive)
* HT WLN KD-C1 (mode VOX aktif) + baterai 18650

### Base Station Penerima (Pos Pantau)
* Arduino Uno R3
* Modul sensor suara KY-037
* LCD 20×4 I2C
* 3× LED (Hijau, Kuning, Merah) + resistor 220Ω–330Ω
* Buzzer 5V (alarm bahaya)
* HT WLN KD-C1 + baterai 18650

## Rangkaian Pin (Wiring)

### 1. Pengirim (`MataHutan_Pengirim.ino`)

| Komponen | Pin Modul | Pin Arduino |
| :--- | :--- | :--- |
| Soil Moisture | `AO` / `SIG` | `A0` |
| Sensor Hujan | `AO` | `A1` |
| MPU6050 | `SDA` / `SCL` | `A4` / `A5` |
| Buzzer Pengirim | `+` / `−` | `D8` / `GND` |

### 2. Penerima (`MataHutan_Penerima.ino`)

| Komponen | Pin Modul | Pin Arduino |
| :--- | :--- | :--- |
| Sensor Suara KY-037 | `D0` | `D2` |
| LCD 20×4 I2C | `SDA` / `SCL` | `A4` / `A5` |
| LED Hijau (Aman) | `+` | `D7` |
| LED Kuning (Siaga) | `+` | `D8` |
| LED Merah (Bahaya) | `+` | `D9` |
| Buzzer Alarm | `+` / `−` | `D10` / `GND` |

*(Semua `VCC` modul disambung ke `5V` dan seluruh jalur ground disatukan ke `GND` Arduino).*

## Cara Kerja Pengiriman Data (20-Bit)

Setiap siklus pembacaan, node pengirim memancarkan pulsa pembuka selama **800 ms** untuk membuka *squelch* HT, lalu mengirim **20 bit data** dengan durasi bunyi berbeda:
* **Bit `0`:** bip pendek `120 ms`
* **Bit `1`:** bip panjang `350 ms`
* **Jeda antar-bit:** `180 ms`

Susunan 20 bit yang dikirim:
* **7 bit** (`Bit 19–13`): Kelembapan tanah (`0–100%`)
* **1 bit** (`Bit 12`): Status hujan (`0` = kering, `1` = hujan)
* **8 bit** (`Bit 11–4`): Kemiringan lereng (`deg × 10`, rentang `0.0–25.5 deg`)
* **2 bit** (`Bit 3–2`): Status FSM (`0` = AMAN, `1` = SIAGA, `2` = BAHAYA)
* **2 bit** (`Bit 1–0`): *Checksum* sederhana untuk menolak paket yang tercampur *noise*

## Aturan Status (FSM)

* **AMAN (LED Hijau):** Tanah `< 27%` dan kemiringan `< 2.0 deg`.
* **SIAGA (LED Kuning):** Tanah `27%–54%` (tanpa hujan) atau kemiringan `2.0–5.0 deg`.
* **BAHAYA (LED Merah + Alarm 3× bip):** Tanah `> 54%`, atau kemiringan `> 5.0 deg`, atau tanah `27%–54%` saat turun hujan.

## Catatan Pemasangan & Kalibrasi

1. **Tipe Buzzer:** Atur baris `#define PAKAI_ACTIVE_BUZZER true` di bagian atas kedua file `.ino` (`true` jika memakai *Active Buzzer*, ubah ke `false` jika memakai *Passive Buzzer*).
2. **Kalibrasi Awal MPU6050:** Saat pengirim baru dinyalakan, diamkan papan sensor sekitar 3 detik di posisi rata agar sistem merekam posisi awal sebagai acuan `0.0 deg`.
3. **Kalibrasi KY-037:** Putar sekrup trimpot pada modul KY-037 sampai lampu indikator sinyal (`LED2`) tepat mati saat ruangan hening, dan hanya berkedip saat HT penerima mengeluarkan bunyi bip.
4. **Posisi HT:** Pada node pengirim, beri jarak kabel sekitar 15–30 cm antara kotak Arduino dan HT (hanya buzzer yang menempel di mic HT) supaya gelombang radio saat HT memancar tidak membuat Arduino ter-reset.