# AGENTS.md — Hệ Thống Giám Sát & Dự Đoán Sớm Sự Cố Tủ Điện

Tài liệu tổng quan bắt buộc cho toàn bộ team và AI Agent khi làm việc trên dự án **ESP32-S3 + Home Assistant OS (HAOS) + TinyML**.
Để tránh đọc toàn bộ đặc tả, mỗi thành viên chỉ cần đọc file này để nắm luật chung, sau đó mở đúng `SKILL.md` của bộ phận được giao trong bảng mục **5. Phân chia Skill theo bộ phận**.

---

## 1. Mục tiêu & Kiến trúc Hệ thống

- **Mục tiêu:** Giám sát & dự đoán sớm sự cố tủ điện linh hoạt (1 pha, 3 pha). Người không chuyên tự chọn mẫu tủ hoặc chỉnh sửa sơ đồ khối trực quan trên HAOS rồi đồng bộ xuống màn hình LCD tại tủ.
- **Tủ mô hình thực hành mặc định (`panel_3p_lab01`):** Tủ phân phối `3P4W` (380V/220V) gồm: Biến dòng TI → **Selec MFM384-C-CE** (RS485) → **RCBO Tổng (4P)** → Thanh cái 3P+N → `MCB1, MCB2, MCB3` (4P) + `MCB4, MCB5, MCB6` (3P).
- **Phương thức thử nghiệm:** Cấp điện thật (220V/380V) kèm tải nhỏ (đèn, quạt, máy sấy) kết hợp **chế độ kích lỗi giả lập trên HAOS** (`simulation_mode: true`).

| Thành phần | Công nghệ / Framework | Vai trò chính |
| :--- | :--- | :--- |
| **Firmware biên** | **Platformio** (C/C++) trên **ESP32-S3-N16R8** | Đọc MFM384 + cảm biến, chạy TinyML 2 nhánh, lái LCD SPI bằng LVGL (SPI2 DMA + PSRAM), giao tiếp MQTT. |
| **Máy chủ HAOS** | **HAOS Custom Add-on** (**FastAPI** + **Paho-MQTT** + **SQLite** + **Web SVG Ingress**) | Builder dựng tủ động, Engine chẩn đoán & khoanh vùng đồ thị, Knowledge Base, Simulation Panel, MQTT Discovery. |
| **Truyền thông** | **Mosquitto MQTT Broker cục bộ** (trên HAOS) | Đồng bộ 2 chiều độ trễ thấp, 100% cục bộ không phụ thuộc Internet. |

---

## 2. Nguyên tắc An toàn Cốt lõi — 100% THỤ ĐỘNG (ZERO ACTUATION)

- Hệ thống **CHỈ** giám sát, phát hiện, dự đoán sớm, khoanh vùng vị trí và hiển thị hướng dẫn kiểm tra/khắc phục cho kỹ sư.
- **TUYỆT ĐỐI KHÔNG** viết code hoặc sinh mạch điều khiển đóng/cắt mạch lực tủ điện (không kích relay, contactor, shunt-trip, không can thiệp tải).
- **TUYỆT ĐỐI KHÔNG** gửi lệnh ghi Modbus (`FC 0x06`, `FC 0x10`) xuống Selec MFM384-C-CE; chỉ dùng lệnh chỉ đọc `FC 0x04` (Read Input Registers) và `FC 0x03` (Read Holding Registers để đối chiếu nếu cần).
- **Ràng buộc phần cứng cứng:** Cấm dùng `GPIO 35, 36, 37` (chiếm bởi Octal PSRAM 8MB). ADC chỉ dùng **ADC1 (`GPIO 1–10`)**. Không cắm USB vào PC nối đất khi tủ đang có điện (ưu tiên OTA qua Wi-Fi).

---

## 3. Quy tắc Làm việc & Code Bắt buộc

1. **Ngôn ngữ:** Luôn phản hồi và viết comment code bằng **Tiếng Việt** (giữ nguyên thuật ngữ kỹ thuật tiếng Anh chuẩn như `GPIO`, `DMA`, `Modbus RTU`, `Ingress`, `PSRAM`, `THD`, `Dew Point`).
2. **Lập Plan trước khi code:** Ở đầu mỗi Phase, trình bày kế hoạch (file tạo/sửa, cấu trúc module, luồng dữ liệu, kế hoạch test) và chờ xác nhận trước khi triển khai.
3. **Hoàn thiện từng Phase một:** Không nhảy sang giai đoạn sau khi chưa đạt đủ `Definition of Done` của giai đoạn hiện tại.
4. **Sửa code tối thiểu & không chặn luồng:**
   - Ưu tiên sửa dạng diff đúng vị trí cần thiết, giữ nguyên khung logic hiện có.
   - Không dùng `vTaskDelay` dài gây treo UI hoặc rớt mẫu cảm biến; tách rõ **Core 1** (realtime: Modbus, cảm biến, DSP/TinyML, F11) và **Core 0** (mạng Wi-Fi/MQTT/OTA, LittleFS, LVGL DMA).
   - Không để code giả lập ẩn; mọi chế độ mô phỏng bắt buộc gắn cờ `simulation_mode: true`.
5. **Tự kiểm tra biên dịch & chạy thử:** Chạy build/test sau khi sửa (`idf.py build` / `pio run` cho firmware; `pytest` / `uvicorn` / `npm run build` cho HAOS Add-on) và xử lý triệt để lỗi, warning nghiêm trọng trước khi báo xong.
6. **Bảo mật thông tin nhạy cảm:** Cô lập Wi-Fi, mật khẩu MQTT, token HAOS trong `firmware/main/secrets.h` và `haos_addon/.env` (kèm file mẫu `*.example` và đưa file thật vào `.gitignore`).

---

## 4. Cấu trúc Monorepo Chuẩn

```text
smart-cabinet-monitor/
├── AGENTS.md                      # File tổng quan này
├── RULES.md                       # Quy tắc quản lý Git & Tích hợp dự án cho Agent(đã có)
├── .agents/skills/                # Tài liệu SKILL.md riêng theo từng bộ phận
├── .gitignore
├── firmware/                      # Platformio cho ESP32-S3-N16R8
│   ├── CMakeLists.txt
│   ├── sdkconfig.defaults         # Bật Octal PSRAM 8MB, Flash 16MB, esp-dsp, esp-nn
├── include/
│       ├── secrets.example.h      # File mẫu chứa các thông tin nhạy cảm
├── src/
│       ├── main.cpp               # Khởi tạo 2 nhân FreeRTOS & Watchdog
│       ├── config_pins.h          # Bản đồ GPIO cố định & chân chờ nâng cấp
│       ├── drivers/               # mfm384_modbus, ds18b20, dht22, mq2_ldr, waveform_src
│       ├── ml/                    # tinyml_fusion (Nhánh 1), tinyml_arc_dsp (Nhánh 2)
│       ├── net/                   # wifi_manager, mqtt_client, ota_updater
│       └── ui_lcd/                # lvgl_port_spi_dma, cabinet_renderer, guide_screen
├── haos_addon/                    # Home Assistant OS Custom Add-on (Ingress)
│   ├── config.yaml
│   ├── Dockerfile
│   ├── backend/                   # FastAPI, Paho-MQTT, SQLite, Rule Engine F01-F11, Localizer, KB, Simulator
│   └── frontend/                  # Web App (SVG Interactive Builder & Monitor)
├── ml_training/                   # Script Python huấn luyện & lượng tử hóa INT8 TFLite
│   ├── train_fusion_autoencoder.py
│   └── train_arc_1dcnn.py
└── docs/                          # Sơ đồ đấu nối, bản đồ thanh ghi, kịch bản demo(đã có)
```

---

## 5. Phân chia Skill theo Bộ phận

| Bộ phận / Vai trò | Skill (`SKILL.md`) | Phạm vi tài liệu chi tiết |
| :--- | :--- | :--- |
| **Firmware & Phần cứng ESP32-S3** | [firmware-esp32s3](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/firmware-esp32s3/SKILL.md) | Bản đồ GPIO, ràng buộc N16R8, phân bổ 2 nhân FreeRTOS, driver DS18B20/DHT22/MQ-2/LDR, OTA, F11, điểm chờ nâng cấp. |
| **Modbus RTU & MFM384** | [modbus-mfm384](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/modbus-mfm384/SKILL.md) | Cấu hình UART1 RS485, xử lý Endianness `ABCD/CDAB`, chiến lược đọc gộp Block 1–4, bảng thanh ghi chỉ đọc. |
| **Giao diện LCD SPI (LVGL)** | [ui-lcd-lvgl](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/ui-lcd-lvgl/SKILL.md) | SPI2 DMA + PSRAM, parse `cabinet_topology.json`, sơ đồ khối động 2 trang, đồng bộ màu Xanh/Đỏ với HAOS. |
| **HAOS Add-on & Web SVG** | [haos-addon](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/haos-addon/SKILL.md) | FastAPI + SQLite + Ingress, Builder tủ động 3 mẫu mặc định, UI SVG, Ngăn kéo hướng dẫn, Simulation Panel, MQTT Discovery. |
| **Chẩn đoán Lỗi & Khoanh vùng** | [fault-diagnosis](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/fault-diagnosis/SKILL.md) | Ma trận F01–F11, công thức ngưỡng, Graph Localizer (Pinpoint vs Zone Bounding nét đứt), Knowledge Base. |
| **TinyML 2 Nhánh** | [tinyml-pipeline](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/tinyml-pipeline/SKILL.md) | Autoencoder INT8 (dữ liệu thật 1 Hz), pipeline `WaveformSource` + `esp-dsp` FFT + 1D-CNN INT8, script `ml_training/`. |
| **Hợp đồng MQTT** | [mqtt-contract](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/.agents/skills/mqtt-contract/SKILL.md) | Chuẩn 5 MQTT topics (`telemetry`, `events`, `config/layout`, `diagnosis/state`, `sim/inject`), mã màu và payload. |

---

## 6. Lộ trình 5 Giai đoạn (Tóm tắt)

| Phase | Mục tiêu chính | Tiêu chí Nghiệm thu (`Definition of Done`) |
| :--- | :--- | :--- |
| **Phase 1** | Nền tảng Platformio & cảm biến thật | Biên dịch sạch lỗi; nhận đủ JSON thật trên MQTT Broker; tự báo `F11` khi rút thử 1 cảm biến. |
| **Phase 2** | HAOS Add-on (Builder + Engine F01–F11 + Simulator) | Thêm/xóa nhánh CB trên web không cần sửa code; kích lỗi giả lập đổi **Xanh → Đỏ** / khoanh vùng nét đứt kèm đúng hướng dẫn. |
| **Phase 3** | Giao diện LCD SPI (LVGL) đồng bộ động | Sửa tủ hoặc kích lỗi trên HAOS → LCD cập nhật bố cục & màu đồng bộ trong `< 2 giây`, không giật. |
| **Phase 4** | Tích hợp TinyML 2 Nhánh | Log đo được thời gian suy luận INT8 thực tế (`ms`) trên ESP32-S3; điểm sức khỏe & cảnh báo hiển thị lên HAOS + LCD. |
| **Phase 5** | OTA Wi-Fi, cảnh báo đẩy & kịch bản trình diễn | OTA ổn định, nhận thông báo điện thoại từ HAOS, kiểm thử trơn tru với tải thật nhỏ + mô phỏng. |
