# ELBI BESS 10kW — ESP32 Integrated Monitoring & Telemetry System

Firmware terintegrasi berbasis **ESP32** untuk memonitor **Battery Management System (BMS)** dan **Inverter DEYE** melalui komunikasi RS485/Modbus RTU, menampilkannya secara *real-time* pada layar TFT **ILI9488 (8-bit Parallel)**, serta mengirimkan data telemetri ke broker **MQTT** melalui WiFi.

---

## ✨ Fitur Utama

* **Dual-Device Modbus RTU Polling (Core 0):**
  * Menggunakan satu jalur RS485 (UART2, 9600 bps) secara bergantian untuk membaca data **BMS** (Slave ID `0x99`, 8 *request* channel) dan **Inverter DEYE** (Slave ID `0x01`, 6 *request* grup register).
  * Dilengkapi *watchdog timeout* otomatis (30 detik untuk BMS, 35 detik untuk Inverter) dan *auto-reset* port RS485 jika BMS offline lebih dari 45 detik.
* **Antarmuka TFT ILI9488 8-Bit Parallel (Core 1):**
  * **Boot Screen:** Logo ELBI dan *tagline*.
  * **Dashboard Utama:** *Gauge* Tegangan, Arus, SOC (%), Kapasitas (`Ah`), Suhu, Daya (`kW`), status/alarm BMS, serta animasi jalur sirkuit elektronik.
  * **Halaman Cell Status:** Grid 16 sel baterai (`C1`–`C16`), 4 sensor suhu modul, serta statistik `Min/Max` dan total voltase di bagian bawah.
  * **Modal Detail:** Pop-up detail untuk setiap sel baterai atau sensor suhu.
  * **Sleep Mode:** Layar otomatis masuk ke mode *black screen saver* setelah 60 detik tidak ada aktivitas tombol.
* **Navigasi 4 Tombol Fisik:** Kontrol penuh tanpa *touchscreen* menggunakan tombol `ENTER`, `BACK`, `UP`, dan `DOWN` (mendukung kombinasi `UP + DOWN` di Dashboard untuk reset WiFi).
* **Konektivitas WiFi & MQTT:**
  * **Captive Portal AP Mode:** Jika kredensial WiFi belum tersimpan di NVS, ESP32 otomatis memancarkan Access Point `ELBI BESS WiFi Setup - XXXX` untuk konfigurasi melalui browser.
  * **NTP Sync:** Sinkronisasi waktu otomatis ke `GMT+7` (`pool.ntp.org` & `time.nist.gov`).
  * **MQTT Telemetry:** Mengirim payload JSON berisi data Inverter, BMS, dan Container setiap **15 detik**.
* **Serial Command Interface:** Pengaturan *debug logging* dan perintah reset BMS langsung dari Serial Monitor (disimpan permanen di NVS `Preferences`).

---

## 🛠️ Hardware & Pinout (ESP32 DevKit V1)

### 1. 8-Bit Parallel TFT Display (ILI9488)
| Pin TFT | GPIO ESP32 | Keterangan |
| :--- | :---: | :--- |
| `TFT_CS` | `33` | Chip Select |
| `TFT_DC` | `15` | Register Select (Command/Data) |
| `TFT_RST` | `32` | Reset |
| `TFT_WR` | `4` | Write Control |
| `TFT_RD` | `VCC` | Permanen terhubung ke VCC |
| `TFT_D0` | `12` | Data bus bit 0 |
| `TFT_D1` | `13` | Data bus bit 1 |
| `TFT_D2` | `26` | Data bus bit 2 |
| `TFT_D3` | `25` | Data bus bit 3 |
| `TFT_D4` | `17` | Data bus bit 4 |
| `TFT_D5` | `16` | Data bus bit 5 |
| `TFT_D6` | `27` | Data bus bit 6 |
| `TFT_D7` | `14` | Data bus bit 7 |

### 2. Tombol Navigasi Fisik (`INPUT_PULLUP`)
| Tombol | GPIO ESP32 | Fungsi |
| :--- | :---: | :--- |
| `ENTER` | `18` | Pilih menu / buka halaman Cell Status / buka modal detail |
| `BACK` | `5` | Kembali ke Dashboard / tutup modal |
| `UP` | `19` | Pindah seleksi ke atas |
| `DOWN` | `23` | Pindah seleksi ke bawah |

### 3. RS485 / Modbus RTU (UART2)
| Sinyal | GPIO ESP32 | Keterangan |
| :--- | :---: | :--- |
| `RS485_TX` | `21` | Transmit (TX) |
| `RS485_RX` | `35` | Receive (RX) |
| `RS485_RE_DE` | `2` | Direction Control (HIGH = TX, LOW = RX) |

### 4. Pin Bebas (Tersedia untuk CAN Bus)
* `GPIO 22` — Full I/O (direkomendasikan untuk `CAN TX`)
* `GPIO 34` — Input-only (direkomendasikan untuk `CAN RX`)
* `GPIO 36` (`VP`) & `GPIO 39` (`VN`) — Input-only

---

## 📂 Struktur File Proyek

| File | Deskripsi |
| :--- | :--- |
| `main.cpp` | Entry point, manajemen layar TFT, animasi, *sleep mode*, pembacaan tombol fisik, dan *serial command parser*. |
| `modbus_task.h` / `.cpp` | FreeRTOS Task (Core 0, Priority 2) untuk polling BMS & Inverter, *watchdog*, serta cetak ringkasan telemetri ke Serial. |
| `bms.h` / `.cpp` | Protokol Modbus kustom BMS (`0x99`): parsing Pack Data, 24/16 sel voltase, 4 suhu, status/alarm, dan perintah reset BMS. |
| `inverter.h` / `.cpp` | Protokol Modbus RTU Inverter DEYE (`0x01`): parsing energi harian/total, PV1/PV2, AC Grid, AC Load, dan baterai. |
| `rs485.h` / `.cpp` | Driver RS485 non-blocking berbasis `HardwareSerial` beserta fungsi perhitungan `modbusCRC`. |
| `bess_tft.h` / `.cpp` | Modul UI grafis menggunakan `TFT_eSPI` (Boot screen, Dashboard gauge, Cell Status grid, Modal detail). |
| `wifi_mqtt.h` / `.cpp` | FreeRTOS Task (Core 0, Priority 1) untuk WiFi Station, WebServer Captive Portal, NTP, dan publish JSON via `esp_mqtt_client`. |
| `credential.h` | Konfigurasi kredensial server MQTT (`SERVER_URL`, `SERVER_PORT`, `SERVER_CLIENT_ID`, topik, dll.). |
| `User_Setup_ILI9488.h` | Konfigurasi driver dan pinout paralel 8-bit untuk library `TFT_eSPI`. |
| `Port.txt` | Referensi pinout perangkat keras. |

---

## 📚 Dependensi Library

Pastikan library berikut sudah terpasang di **PlatformIO** atau **Arduino IDE**:
* **Arduino ESP32 Core** (mencakup `WiFi`, `WebServer`, `Preferences`, `esp_wifi`, dan `mqtt_client.h` dari ESP-IDF)
* **TFT_eSPI** (gunakan konfigurasi dari `User_Setup_ILI9488.h`)
* **ArduinoJson** (digunakan pada `wifi_mqtt.cpp` dengan `DynamicJsonDocument`)

---

## ⚙️ Konfigurasi Sebelum Upload

1. **Konfigurasi TFT_eSPI:** Salin isi `User_Setup_ILI9488.h` ke file `User_Setup.h` di dalam folder library `TFT_eSPI` (atau referensikan melalui `build_flags` di `platformio.ini`).
2. **Kredensial MQTT:** Sesuaikan parameter di `credential.h`:
   ```cpp
   #define SERVER_URL          "mqtt.elbisolo.id"
   #define SERVER_PORT         1883
   #define SERVER_CLIENT_ID    "Bess-PakTegar"
   #define SERVER_AUTH_USER    "dev"
   #define SERVER_AUTH_PASS    "administrator"
   #define SERVER_PUB_TOPIC    "Bess-PakTegar/sensor-dev"
   ```
   > **Catatan Keamanan:** Jangan lupa mengganti password dan kredensial sensitif sebelum mempublikasikan repositori ke GitHub (jika repositori bersifat publik).
3. **Orientasi Layar:** Jika arah tampilan terbalik, ubah nilai `DISPLAY_ROTATION` di `bess_tft.h` (`1` atau `3`).

---

## 🚀 Cara Penggunaan

### Setup WiFi (Captive Portal)
1. Saat pertama kali menyala tanpa kredensial WiFi di NVS, perangkat akan masuk ke **AP Mode** dengan nama `ELBI BESS WiFi Setup - XXXX`.
2. Hubungkan HP/laptop ke WiFi tersebut, buka browser, lalu akses IP default AP (biasanya `http://192.168.4.1`).
3. Masukkan **SSID** dan **Password** WiFi lokal, klik **Save Settings**, dan perangkat akan restart otomatis.
4. **Reset WiFi:** Tekan dan tahan kombinasi tombol fisik **`UP + DOWN`** secara bersamaan saat berada di halaman Dashboard.

### Navigasi Tombol
* **Di Dashboard:**
  * `ENTER` → Masuk ke halaman **Cell Status**.
  * `UP + DOWN` → Hapus kredensial WiFi dan kembali ke Config Portal.
* **Di Halaman Cell Status:**
  * `UP` / `DOWN` → Berpindah antar kotak sel (`C1`–`C16`) dan sensor suhu (`SUHU 1`–`SUHU 4`).
  * `ENTER` → Membuka modal detail (sel harus aktif / ≥ 0.7V dan BMS online).
  * `BACK` → Kembali ke Dashboard.
* **Di Dalam Modal Detail:**
  * `ENTER` atau `BACK` → Menutup modal.

### Perintah Serial Monitor (115200 bps)
| Perintah | Fungsi |
| :--- | :--- |
| `AT+DEBUG=1` | Mengaktifkan log ringkasan telemetri di Serial Monitor (disimpan di NVS). |
| `AT+DEBUG=0` | Menonaktifkan log ringkasan telemetri di Serial Monitor. |
| `AT+RESETBMS` / `AT+RESET` / `RESET` | Mengirim perintah reset ke BMS (`0x99`, Function `0x05`, Code `0x0010`). |

---

## 📡 Format Payload MQTT

Data dipublikasikan setiap 15 detik dalam format JSON ke topik yang didefinisikan pada `SERVER_PUB_TOPIC`:

```json
{
  "device_id": "ELBI_B10_002",
  "status": 255,
  "inverter": [
    {
      "inverter_id": "B10_INV001",
      "error_code": [],
      "battery": { "power": 0.0, "energy_charge": 0.0, "energy_discharge": 0.0, "voltage": 52.8, "timestamp": "2026-08-31 00:00:00 UTC+07:00" },
      "generator": { "power": 0.0, "energy": 0.0, "voltage": 0.0, "timestamp": "2026-08-31 00:00:00 UTC+07:00" },
      "grid": { "power": 0.0, "power_each": [0.0, 0.0, 0.0], "energy": 0.0, "energy_total": 0.0, "voltage": [220.0, 0.0, 0.0], "current": [0.0, 0.0, 0.0], "freq": 50.0, "timestamp": "..." },
      "load": { "power": 0.0, "power_each": [0.0, 0.0, 0.0], "energy": 0.0, "energy_total": 0.0, "voltage": [220.0, 0.0, 0.0], "current": [0.0, 0.0, 0.0], "freq": 50.0, "timestamp": "..." },
      "solar": { "power": 0.0, "power_each": [0.0, 0.0, 0.0, 0.0, 0.0, 0.0], "energy": 0.0, "energy_total": 0.0, "voltage": [0.0, 0.0, 0.0, 0.0, 0.0, 0.0], "current": [0.0, 0.0, 0.0, 0.0, 0.0, 0.0], "timestamp": "..." }
    }
  ],
  "bms": [
    {
      "battery_id": "B10_BATT001",
      "soc": 100,
      "soh": 100,
      "vpack": 52.8,
      "ipack": 0.0,
      "cell_voltage": [3300, 3300, ...],
      "temp": [28, 28, 28, 28],
      "error_code": 0
    }
  ],
  "container": {
    "hvac_id": "1",
    "hvac_temp": 28.0
  }
}
```