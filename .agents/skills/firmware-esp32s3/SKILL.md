---
name: firmware-esp32s3
description: Đặc tả phần cứng, bản đồ GPIO, phân bổ 2 nhân FreeRTOS, driver cảm biến môi trường (DS18B20, DHT22, MQ-2, LDR), kiểm tra lỗi F11, Wi-Fi/MQTT/OTA và điểm chờ nâng cấp trên ESP32-S3-N16R8 (ESP-IDF v5.x). Dùng khi lập trình hoặc kiểm thử firmware biên.
---

# Firmware & Phần cứng ESP32-S3-N16R8 (`firmware/`)

Skill dành cho thành viên phụ trách **phần cứng, ESP-IDF v5.x, FreeRTOS, cảm biến môi trường, mạng & OTA**. Đọc kèm `AGENTS.md` (tổng quan), `modbus-mfm384` (nếu sửa RS485/MFM384), và `mqtt-contract` (nếu sửa payload).

---

## 1. Ràng buộc Phần cứng Bắt buộc

1. **Board:** `ESP32-S3-N16R8` (16 MB Flash, 8 MB Octal PSRAM, không có cổng ăng-ten ngoài IPEX → lắp chung với LCD trong hộp nhựa gắn **mặt ngoài cánh tủ** để đảm bảo sóng Wi-Fi).
2. **CHÂN CẤM SỬ DỤNG:** `GPIO 35`, `GPIO 36`, `GPIO 37` (đã bị Octal PSRAM 8 MB chiếm dụng nội bộ).
3. **ADC:** Bắt buộc dùng **ADC1 (`GPIO 1` – `GPIO 10`)** vì ADC2 xung đột với Wi-Fi.
4. **Nguồn cấp hiện tại:** Củ sạc 5V–2A cách ly Class II (2 chấu không nối đất PE), tách dây 5V riêng cho ESP32-S3 và MQ-2.
5. **RS485 hiện tại:** Module RS485-to-TTL **tự đảo chiều, không cách ly** → chỉ dùng 2 dây TX/RX, không cần chân DE/RE. **Không cắm USB vào PC nối đất khi tủ đang có điện**; ưu tiên nạp OTA qua Wi-Fi (Phase 5).

---

## 2. Bảng Phân bổ GPIO Cố định (`firmware/main/config_pins.h`)

| Chân GPIO | Thiết bị / Chức năng | Giao tiếp & Ràng buộc |
| :--- | :--- | :--- |
| `GPIO 1`, `GPIO 2`, `GPIO 3` | *(ĐỂ TRỐNG — Chừa sẵn tương lai)* | **ADC1 DMA** chờ 1–3 biến dòng **CT SCT-013 + mạch AFE** |
| `GPIO 4` | Cảm biến khói **MQ-2** (qua cầu chia áp 1kΩ/2kΩ ≤ 3.3V) | **ADC1** (có tự hiệu chuẩn mức nền lúc khởi động) |
| `GPIO 5` | Cảm biến **Ánh sáng** (cấp 3.3V, đặt trong khoang tủ) | **ADC1** (phát hiện mở cửa tủ & xung lóe sáng hồ quang) |
| `GPIO 6` | **DS18B20** (hiện có 1 đầu dò gắn cách điện trên vỏ cực RCBO Tổng) | **1-Wire** (trở kéo lên 4.7kΩ; code phải quét tự động danh sách địa chỉ ROM 64-bit để sẵn sàng nối thêm nhiều đầu dò) |
| `GPIO 7` | **DHT22** (đo nhiệt độ & độ ẩm khoang tủ) | **Digital DHT** (chu kỳ đọc tối thiểu **≥ 2.5 giây/lần**) |
| `GPIO 8`, `GPIO 9` | *(ĐỂ TRỐNG — Chừa sẵn tương lai)* | **I2C0** (`SDA`, `SCL`) chờ SHT30 / MLX90614 / PCF8574 |
| `GPIO 10` | LCD SPI — `CS` | **SPI2 DMA** (ST7789 / ILI9341 2.4–3.5", buffer trên PSRAM) |
| `GPIO 11` | LCD SPI — `MOSI` | **SPI2 DMA** |
| `GPIO 12` | LCD SPI — `SCK` | **SPI2 DMA** |
| `GPIO 13` | LCD SPI — `DC` | Digital Out |
| `GPIO 14` | LCD SPI — `RST` | Digital Out |
| `GPIO 21` | LCD SPI — `BL` (Backlight) | LEDC PWM điều chỉnh độ sáng |
| `GPIO 17` | RS485 tự đảo — `TX` (`UART1_TX` → `RXD` module) | **UART1** (Modbus RTU Master) |
| `GPIO 18` | RS485 tự đảo — `RX` (`UART1_RX` ← `TXD` module) | **UART1** (Modbus RTU Master) |

---

## 3. Phân bổ 2 Nhân FreeRTOS & Cấu trúc Module

- **Core 1 (Thời gian thực — Ưu tiên cao):**
  - Task đọc Modbus MFM384 (`UART1`).
  - Task đọc cảm biến (`ADC1` MQ-2/LDR, 1-Wire DS18B20, DHT22).
  - Task DSP/TinyML (Nhánh 1 dữ liệu thật + Nhánh 2 chờ CT/mẫu sóng).
  - Kiểm tra sức khỏe cảm biến (`F11`).
- **Core 0 (Mạng & Đồ họa):**
  - Task Wi-Fi + MQTT Client + OTA.
  - Nhận/lưu `cabinet_topology.json` vào LittleFS/NVS.
  - Task LVGL render màn hình LCD SPI bằng DMA.

### Module phụ trách trong `firmware/`
- `sdkconfig.defaults`: Bật Octal PSRAM 8MB, Flash 16MB, `esp-dsp`, `esp-nn`.
- `main/main.cpp`: Khởi tạo 2 nhân FreeRTOS & Watchdog.
- `main/config_pins.h`: Khai báo hằng số GPIO cố định & chân chờ nâng cấp.
- `main/secrets.h.example`: Mẫu Wi-Fi & MQTT (`secrets.h` bắt buộc nằm trong `.gitignore`).
- `main/drivers/`: `ds18b20`, `dht22`, `mq2_ldr`, `waveform_src` (interface chờ CT SCT-013).
- `main/net/`: `wifi_manager`, `mqtt_client`, `ota_updater`.

---

## 4. Yêu cầu Driver Cảm biến & Tự chẩn đoán `F11`

- **DS18B20 (`GPIO 6`):** Quét tự động toàn bộ địa chỉ ROM 64-bit khi khởi động và định kỳ, gửi danh sách `ds18_rom_xxx` trong JSON telemetry để HAOS gán qua dropdown. Bắt lỗi `-127°C` hoặc `85°C` (chuyển đổi chưa hoàn tất/đứt dây) → gắn cờ `F11`.
- **DHT22 (`GPIO 7`):** Đảm bảo chu kỳ đọc tối thiểu **≥ 2.5 giây/lần**. Bắt lỗi checksum/timeout → gắn cờ `F11`.
- **MQ-2 (`GPIO 4`):** Tự hiệu chuẩn mức nền (`baseline`) khi khởi động. Xuất tỷ số `mq2_ratio` so với nền; kiểm tra đứt dây/giá trị bão hòa bất thường trên ADC1 → `F11`.
- **Ánh sáng / LDR (`GPIO 5`):** Phân biệt **sáng kéo dài > 3s** (mở cửa tủ) và **xung sáng ngắn < 200ms** (lóe sáng hồ quang) → phát tức thời qua topic `events`.
- **Nguyên tắc non-blocking:** Không dùng `vTaskDelay` dài gây rớt mẫu cảm biến hoặc treo UI.

---

## 5. Điểm chờ Nâng cấp Tương lai (Giữ sẵn Interface/Hook)

Không xóa các interface/hook sau khỏi kiến trúc:
1. **CT SCT-013 + Mạch AFE** trên `GPIO 1, 2, 3` (`ADC1` DMA 10–20 kSPS) → chuyển cờ `WaveformSource` của TinyML Nhánh 2 sang đọc sóng thật.
2. **RS485 cách ly quang** + **Nguồn DIN-rail 5V** + **Mini UPS** (báo mất điện lưới toàn tủ).
3. **Mở rộng định vị từng nhánh:** Gắn thêm đầu dò **DS18B20** trên cùng `GPIO 6`, **SHT30 / MLX90614 / PCF8574 (tiếp điểm phụ CB)** trên `I2C0` (`GPIO 8, 9`).
4. **Board ESP32-S3 có cổng ăng-ten ngoài U.FL**, **Camera xác minh mặt tủ** (main Redmi/ESP32-CAM) và **Node cảm biến vệ tinh** (ESP32 38P / Arduino Uno) qua cùng chuẩn MQTT.

---

## 6. Kiểm tra & Tiêu chí Nghiệm thu

- **Build:** `idf.py build` (hoặc `pio run` nếu cấu hình song song) sạch lỗi và không còn warning nghiêm trọng.
- **Phase 1 Done:** Đọc ổn định DS18B20, DHT22, MQ-2, LDR, MFM384; nhận đủ JSON thật trên MQTT Broker và tự báo `F11` khi rút thử 1 cảm biến.
- **Phase 5 Done:** Wi-Fi OTA hoạt động ổn định, không cần cắm USB khi tủ đang mang điện.
