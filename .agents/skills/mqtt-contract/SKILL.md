---
name: mqtt-contract
description: Hợp đồng 5 MQTT topics giữa ESP32-S3, Mosquitto Broker và HAOS Add-on (telemetry, events, config/layout, diagnosis/state, sim/inject), chuẩn mã màu trạng thái và quy tắc đồng bộ topology JSON. Dùng khi sửa giao tiếp MQTT ở bất kỳ phía nào.
---

# Hợp đồng MQTT (`cabinet/<id>/...`)

Tài liệu giao ước bắt buộc giữa **team Firmware ESP32-S3** và **team HAOS Add-on** để làm việc song song không lệch schema.

- **Broker:** Mosquitto MQTT cục bộ chạy trên HAOS (100% offline, không phụ thuộc Internet).
- **`cabinet_id` mặc định:** `panel_3p_lab01`.

---

## 1. Danh sách 5 MQTT Topics Chuẩn

| Topic | Chiều truyền | Tần suất / Cờ | Nội dung chính (JSON) |
| :--- | :--- | :--- | :--- |
| `cabinet/<id>/telemetry` | ESP32 → HAOS | `1–2 giây` | Toàn bộ số liệu MFM384 (Block 1–4), cảm biến môi trường (`ds18b20`, `dht22`, `mq2`, `ldr`), điểm sương (`dew_point`), kết quả TinyML (Nhánh 1 & 2), và danh sách ROM 1-Wire tự quét (`ds18_rom_xxx`). |
| `cabinet/<id>/events` | ESP32 → HAOS | Tức thời | Sự kiện đột biến: lóe sáng hồ quang, mở cửa tủ (`> 3s`), mất RS485, lỗi cảm biến `F11`. |
| `cabinet/<id>/config/layout` | HAOS → ESP32 | Khi bấm Lưu & Đồng bộ (`retain=true`) | Gói `cabinet_topology.json` rút gọn (`grid`, `nodes`, `edges`, ngưỡng cảnh báo) để ESP32 lưu LittleFS và vẽ LVGL. |
| `cabinet/<id>/diagnosis/state` | HAOS → ESP32 | Khi trạng thái thay đổi | Trạng thái màu sắc từng node/edge, nhãn lỗi, độ tin cậy `%` (nếu khoanh vùng) và hướng dẫn rút gọn `2–3` gạch đầu dòng cho LCD. |
| `cabinet/<id>/sim/inject` | HAOS → ESP32 | Theo thao tác người dùng | Bật/tắt chế độ mô phỏng (`simulation_mode: true`) và bơm dữ liệu lỗi / mẫu sóng thử nghiệm cho TinyML Nhánh 2. |

---

## 2. Chuẩn Mã Màu & Trạng thái Node/Edge

Dùng thống nhất trên cả **HAOS SVG**, **Engine khoanh vùng** và **LCD LVGL**:

| Mã trạng thái | Ý nghĩa | Hiển thị trực quan |
| :--- | :--- | :--- |
| `GREEN` | Bình thường (`NORMAL`) | Đường dây **xanh lá**, thiết bị màu tiêu chuẩn. |
| `RED_FAULT` | Sự cố (`CRITICAL`) | Tô **đỏ** thiết bị/dây + nhãn `[SỰ CỐ]`. |
| `RED_PREDICT` | Dự đoán sớm (`PREDICTIVE`) | Tô **đỏ** thiết bị/dây + nhãn `[DỰ ĐOÁN SỚM]`. |
| `ZONE_DASHED` | Khoanh vùng nghi ngờ | **Khung viền đỏ nét đứt** quanh cụm node + độ tin cậy `%`. |
| `GRAY_SENSOR` | Mất tín hiệu cảm biến (`F11`) | Tô **xám/vàng**, **không** tô đỏ báo cháy giả. |

---

## 3. Quy ước An toàn & Đồng bộ

- Mọi gói tin phát sinh từ Simulation Panel hoặc `MOCK_STREAM_OR_FLASH` **bắt buộc** gắn `"simulation_mode": true`.
- `cabinet/<id>/config/layout` **bắt buộc** publish với `retain=true` để ESP32-S3 mới khởi động lại nhận ngay sơ đồ mới nhất.
- Không bổ sung topic hay lệnh có chức năng đóng/cắt thiết bị điện (giữ nguyên nguyên tắc 100% thụ động — Zero Actuation).
- Thay đổi cấu trúc JSON trên bất kỳ topic nào phải cập nhật file này trước và thông báo cho cả 2 nhánh Firmware & HAOS.
