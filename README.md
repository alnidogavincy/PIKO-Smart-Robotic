# 🤖 PIKO V4.0 — Smart Desktop Companion Robot (ESP32-C3 + OLED + Telegram + Spotify)

<p align="center">
  <img src="https://img.shields.io/badge/MCU-ESP32--C3%20SuperMini-1E293B?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32-C3 SuperMini"/>
  <img src="https://img.shields.io/badge/Display-OLED%201.3%22%20SH1106-2563EB?style=for-the-badge" alt="OLED SH1106"/>
  <img src="https://img.shields.io/badge/IoT-Telegram%20Bot%202--Way-0284C7?style=for-the-badge&logo=telegram&logoColor=white" alt="Telegram Bot"/>
  <img src="https://img.shields.io/badge/Music-Spotify%20Now%20Playing-1DB954?style=for-the-badge&logo=spotify&logoColor=white" alt="Spotify API"/>
  <img src="https://img.shields.io/badge/RTOS-FreeRTOS%2050%20FPS-059669?style=for-the-badge" alt="50 FPS"/>
</p>

**PIKO V4.0** adalah *Smart Desktop Companion Robot* berbasis **ESP32-C3 SuperMini** yang memadukan animasi wajah ekspresif **50 FPS** pada layar OLED 1,3" SH1106, pemantauan suhu & kelembapan ruangan secara *real-time* (**DHT11**), interaksi sentuh multi-gestur (**2x TTP223** dengan *Smart Auto-Calibration*), kontrol & dashboard dua arah melalui **Bot Telegram**, serta tampilan otomatis **Spotify Now Playing** lengkap dengan piringan *vinyl* berputar dan *equalizer* hidup.

> ✨ **Keunggulan Utama:** Dibangun **tanpa library JSON/Telegram/Spotify pihak ketiga** (hanya menggunakan `WiFiClientSecure` & `HTTPClient` bawaan ESP32 dalam 1 FreeRTOS Background Task hemat RAM) sehingga bebas konflik versi library dan animasi OLED tetap mulus **50 FPS** tanpa *freeze*.

---

## ✨ Fitur Utama

### 1. 🎭 Wajah Ekspresif 50 FPS & Mode *Vibing*
- **Spring-Damper Eye Physics:** Gerakan mata, pupil, dan kedipan terasa halus dan organik seperti robot peliharaan hidup.
- **Autonomous Idle Life:** Saat didiamkan, PIKO sesekali melirik kiri/kanan, berkedip natural, dan tersenyum sendiri.
- **Mode *Vibing* Musik:** Jika Spotify sedang memutar lagu di latar belakang saat layar di halaman wajah, PIKO bergoyang halus mengikuti irama dengan **not balok (`♪`) melayang**.
- **Auto Sleep Mode:** Setelah 65 detik tanpa interaksi (saat musik tidak aktif), PIKO mengantuk lalu tertidur lengkap dengan animasi **gelembung tidur & `Zzz` melayang**.

### 2. ✋ Gestur Multi-Tap & *Smart Touch Auto-Calibration*
Otomatis mendeteksi kondisi awal pin sentuh saat booting (tahan terhadap modul *Active-LOW* maupun pin yang tersangkut) dan mendukung berbagai aksi:

| Gestur Sentuhan | Halaman Aktif | Respon PIKO |
| :--- | :--- | :--- |
| **1x Tap Kiri (`T0`) / Kanan (`T1`)** | Wajah | Menengok ke Kiri / Kanan + mulut bulat penasaran `"o"` |
| **2x Tap Cepat** | Wajah | **Wink & Love** — Kedip sebelah mata, pipi merona, mulut `:3` + partikel hati |
| **3x Tap Cepat** | Wajah | **Starry Eyes** — Bola mata berubah jadi bintang berkilau + hujan *sparkle* |
| **4x Tap Cepat** | Wajah | **Ngambek Gemoy `>_<`** — Alis menukik, mulut zig-zag, tanda kesal + efek getar layar |
| **5x Tap Cepat** | Wajah | **Ping ke HP!** — Kirim notifikasi langsung ke Bot Telegram beserta info suhu ruangan |
| **Elus Bolak-Balik (`T0 ↔ T1` 3x)** | Wajah | **Keenakan (`^ ^`)** — Merem bahagia + hujan partikel hati |
| **Tahan Sentuh (`≥ 0,75 dtk`)** | Semua | Pindah halaman dengan animasi transisi tirai *scanline* |
| **2x Tap Cepat** | Spotify Player | **Next Track (`⏭`)** *(khusus akun Spotify Premium)* |
| **1x Tap** | Suhu / Jam / Bot | Lanjut cepat ke halaman berikutnya |

### 3. 🎵 Spotify Now Playing Otomatis
- Begitu lagu diputar di Spotify (HP atau Laptop), layar OLED otomatis berpindah ke **Spotify Player**:
  - **Piringan Vinyl Berputar** (*pause* saat lagu dijeda).
  - **Header Logo Spotify + Equalizer 5-Bar** beranimasi.
  - **Judul Lagu & Nama Artis Auto-Scroll (*Marquee*)** halus.
  - **Progress Bar + Waktu Berjalan Real-Time (`01:24 / 03:45`)**.
- Dilengkapi **Mode Demo Cepat** lewat perintah Telegram `/lagu Judul - Artis` untuk langsung menguji tampilan *player* bahkan sebelum mengisi token Spotify.

### 4. ✈️ Dashboard Bot Telegram Interaktif (2 Arah)
- Ketik `/start` atau `/dashboard` di Bot Telegram untuk membuka panel live berisi **Lagu Spotify aktif, Suhu (`°C`), Kelembapan (`% RH`), Mood PIKO, Layar Aktif, Total Sentuhan, Sinyal WiFi (`dBm`), dan Uptime**.
- **Tombol Inline Klik Langsung:** `🔄 Refresh`, `🎵 Spotify`, `⏯ Play/Pause`, `⏭ Next`, `😍 Love`, `🤩 Bintang`, `😺 Elus`, `😤 Ngambek`, `👈 Kiri`, `👉 Kanan`, `😴 Tidur/Bangun`, dan pemindah halaman OLED.
- **Kirim Pesan ke Layar OLED:** Ketik teks apa saja di chat bot (atau `/pesan Halo!`) untuk memunculkan **Pop-up Amplop Surat Beranimasi** dengan *word-wrap* otomatis di layar OLED PIKO.
- **Auto Overheat Alert:** Peringatan otomatis ke Telegram jika suhu ruangan $\ge 33,0^\circ\text{C}$ (bisa diatur via `/alert on` dan `/alert off`).

### 5. 🌡️ Dashboard Lingkungan (`ENVIRO MONITOR`) & Cyber Desk Clock
- Kartu terpisah untuk **Suhu** (ikon termometer berdenyut + *bar gauge*) dan **Kelembapan** (ikon tetesan air *glossy* + *bar gauge*), lengkap dengan indikator kenyamanan ruangan otomatis (`SEJUK`, `NYAMAN`, `HANGAT`, hingga *alert* berkedip `GERAH! MINUM AIR`).
- **Cyber Desk Clock** sinkronisasi waktu NTP Indonesia (`UTC+7 WIB`) lengkap dengan hari & tanggal, ditemani animasi **Mini PIKO Mengintip** di sudut layar (otomatis menjadi *Uptime Timer* saat offline).

---

## 🏗️ Arsitektur Sistem IoT

![Diagram Blok dan Arsitektur Sistem IoT PIKO V4.0](docs/diagram_arsitektur_iot_piko.png)

---

## 🔌 Diagram Rangkaian & Daftar Komponen

![Diagram Rangkaian Wiring Schematic PIKO V4.0](docs/diagram_rangkaian_piko.png)

### Pemetaan Pin (ESP32-C3 SuperMini)

| Modul / Komponen | Pin Modul | Pin ESP32-C3 SuperMini | Keterangan |
| :--- | :--- | :--- | :--- |
| **Sensor 1: TTP223 Kiri** | `VCC` / `GND` / `I/O` | `3V3` / `GND` / **`GPIO 0`** | Sentuh Kapasitif Kiri |
| **Sensor 2: TTP223 Kanan** | `VCC` / `GND` / `I/O` | `3V3` / `GND` / **`GPIO 1`** | Sentuh Kapasitif Kanan |
| **Sensor 3: DHT11** | `VCC` / `GND` / `OUT` | `3V3` / `GND` / **`GPIO 2`** | Sensor Suhu & Kelembapan |
| **OLED 1.3" SH1106 (I2C)** | `VCC` / `GND` / `SDA` / `SCL` | `3V3` / `GND` / **`GPIO 8`** / **`GPIO 9`** | Layar 128×64 (Alamat `0x3C`) |

### Daftar Komponen
- 1× **ESP32-C3 SuperMini**
- 1× **OLED 1.3" SH1106** (I2C, 128×64)
- 2× **Sensor Sentuh Kapasitif TTP223**
- 1× **Sensor Suhu & Kelembapan DHT11** (modul PCB)
- Kabel jumper & Kabel USB Type-C

---

## 🚀 Cara Instalasi & Upload

### 1. Persiapan Arduino IDE
1. Install Board **ESP32 by Espressif Systems** melalui *Boards Manager*.
2. Install 3 library berikut melalui *Library Manager*:
   - `Adafruit GFX Library`
   - `Adafruit SH110X`
   - `DHT sensor library` *(by Adafruit)*
3. Pengaturan di menu **Tools** untuk **ESP32-C3 SuperMini**:
   - **Board:** `ESP32C3 Dev Module`
   - **USB CDC On Boot:** `Enabled` *(agar Serial Monitor tampil)*

### 2. Konfigurasi WiFi & Telegram Bot
1. Buat bot baru lewat **`@BotFather`** di Telegram (`/newbot`) dan salin **HTTP API Token**-nya.
2. Buka `PIKO_V4_0.ino` (baris 45–52) lalu isi kredensialmu:
   ```cpp
   const char* WIFI_SSID     = "NAMA_WIFI_2.4GHZ_KAMU";
   const char* WIFI_PASSWORD = "PASSWORD_WIFI_KAMU";

   const char* TELEGRAM_BOT_TOKEN = "PASTE_BOT_TOKEN_DARI_BOTFATHER";
   const char* TELEGRAM_CHAT_ID   = ""; // Biarkan kosong agar Auto-Pair saat ketik /start
   ```

### 3. Konfigurasi Spotify Now Playing (Opsional — 1 Klik di Windows!)
1. Buka [Spotify Developer Dashboard](https://developer.spotify.com/dashboard) → klik **Create app**.
2. Pada kolom **Redirect URIs**, wajib masukkan alamat loopback IP persis seperti ini *(Spotify tidak lagi mengizinkan `localhost`)*:
   ```text
   http://127.0.0.1:8888/callback
   ```
3. Centang **Web API** → **Save** → salin **`Client ID`** dan **`Client Secret`**.
4. Jalankan alat bantu bawaan di folder `extras/`:
   - Klik 2× **`extras/AMBIL_TOKEN_SPOTIFY.bat`** *(PowerShell native, tanpa perlu install Python/Node.js)*
   - Masukkan `Client ID` & `Client Secret` → login Spotify di browser → **`SPOTIFY_REFRESH_TOKEN`** otomatis ter-copy ke clipboard!
5. Tempelkan ketiga nilai tersebut ke `PIKO_V4_0.ino` (baris 56–58), lalu klik **Upload**.

---

## 📂 Struktur Folder

```text
PIKO-Smart Robotic/
├── PIKO_V4_0/
│   └── PIKO_V4_0.ino                     # Kode utama ESP32-C3 SuperMini (V4.0)
├── README.md                             # Dokumentasi proyek GitHub
├── docs/
│   ├── diagram_arsitektur_iot_piko.png   # Diagram Blok & Arsitektur 4-Layer IoT
│   ├── diagram_rangkaian_piko.png        # Diagram Rangkaian (Wiring Schematic)
│   ├── foto_wajah_piko.jpg               # Prototipe Wajah PIKO & Sensor TTP223 + DHT11
│   ├── foto_jam_piko.jpg                 # Prototipe Cyber Desk Clock NTP & Mini PIKO
│   └── foto_telegram_piko.jpg            # Screenshot Dashboard Bot Telegram 2-Arah
└── extras/
    ├── AMBIL_TOKEN_SPOTIFY.bat           # Peluncur 1-klik ambil Refresh Token Spotify
    └── get_spotify_token.ps1             # Skrip OAuth2 Spotify (Native Windows PowerShell)
```

---

## 🛠️ Catatan Teknis & Troubleshooting

- **WiFi ESP32-C3 SuperMini selalu Offline?**
  Board ESP32-C3 SuperMini memiliki antena keramik mungil yang sering gagal konek pada daya pancar maksimum default (`19.5 dBm`). Di dalam `PIKO_V4_0.ino`, hal ini sudah diatasi otomatis dengan `WiFi.setTxPower(WIFI_POWER_8_5dBm);`. Pastikan juga WiFi/Hotspot memakai pita **2.4 GHz** *(ESP32-C3 tidak mendukung 5 GHz)*.
- **Sensor Sentuh TTP223 Nyangkut `1` Terus?**
  Jangan sentuh permukaan sensor selama 0,5 detik pertama saat baru dinyalakan. Fitur *Smart Touch Auto-Calibration* di PIKO V4.0 akan otomatis membaca kondisi diam dan melakukan kalibrasi ulang bila salah satu pin tertahan aktif lebih dari 6 detik.
- **Keamanan Kredensial GitHub:**
  ⚠️ **Jangan pernah commit** `WIFI_PASSWORD`, `TELEGRAM_BOT_TOKEN`, `SPOTIFY_CLIENT_SECRET`, atau `SPOTIFY_REFRESH_TOKEN` asli kamu ke repositori GitHub publik! Selalu kembalikan ke teks placeholder sebelum `git push`.

---

## 📸 Dokumentasi Prototipe

| Wajah PIKO & Sensor (2× TTP223 + DHT11) | Cyber Desk Clock NTP & Mini PIKO | Dashboard Bot Telegram 2-Arah |
| :---: | :---: | :---: |
| <img src="docs/foto_wajah_piko.jpg" alt="Wajah PIKO dan Sensor TTP223 + DHT11" width="260"/> | <img src="docs/foto_jam_piko.jpg" alt="Cyber Desk Clock NTP dan Mini PIKO" width="260"/> | <img src="docs/foto_telegram_piko.jpg" alt="Dashboard Bot Telegram 2-Arah PIKO V4.0" width="230"/> |
| *Casing prototipe dengan layar OLED 1,3" SH1106, 2× sensor sentuh TTP223, dan modul DHT11 aktif.* | *Tampilan jam NTP real-time (`WIB`) + Mini PIKO dengan penutup sensor sentuh terpasang rapi.* | *Kontrol & monitoring 2-arah via Bot Telegram (`PIKO Robot`) lengkap dengan tombol inline.* |

---

## 👨‍💻 Author

**Muhammad Alnido Gavincy** (`2413025059`)  
Program Studi S-1 Pendidikan Teknologi Informasi  
Fakultas Keguruan dan Ilmu Pengetahuan Alam — **Universitas Lampung (UNILA)**  
Proyek Mata Kuliah **Internet of Things (IoT)**
