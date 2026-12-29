---
name: tinyml-pipeline
description: Kiến trúc TinyML 2 nhánh trên ESP32-S3 Core 1 (Nhánh 1 Fusion Autoencoder INT8 dữ liệu thật 1 Hz, Nhánh 2 WaveformSource + esp-dsp FFT + 1D-CNN INT8 chờ CT SCT-013) và script Python huấn luyện trong ml_training/. Dùng khi phát triển firmware/main/ml/ hoặc ml_training/.
---

# TinyML 2 Nhánh (`firmware/main/ml/` & `ml_training/`)

Skill dành cho thành viên phụ trách **huấn luyện, lượng tử hóa INT8 và triển khai suy luận TinyML trên Core 1 ESP32-S3**. Đọc kèm `AGENTS.md` và `firmware-esp32s3`.

- **Stack trên ESP32-S3:** `esp-tflite-micro` + `esp-dsp` + `esp-nn` (cấu hình trong `firmware/sdkconfig.defaults`, chạy trên **Core 1**).
- **Script huấn luyện:** `ml_training/train_fusion_autoencoder.py`, `ml_training/train_arc_1dcnn.py`.

---

## 1. Nhánh 1 — TinyML Sống (Hợp nhất Đa cảm biến từ Dữ liệu THẬT)

- **Chu kỳ suy luận:** `1 Hz` trên Core 1.
- **Đầu vào (`12–16` đặc trưng):**
  - Điện năng (MFM384): `V1N`, `V2N`, `V3N`, `I1`, `I2`, `I3`, `I_neutral`, `PF_avg`, `THD_I_max`, `THD_V_max`.
  - Nhiệt & Môi trường: `delta_T = T_cb - T_cab`, `dT/dt`, `dew_margin = T_cab - T_dew`.
  - Khói & Ánh sáng: `mq2_ratio`, `light_delta`.
- **Mô hình:** **Autoencoder gọn lượng tử hóa INT8**.
- **Quy trình dữ liệu:** Thu CSV trạng thái *bình thường* của chính tủ thực hành từ HAOS → chạy `ml_training/train_fusion_autoencoder.py` → xuất mảng C (`.h`/`.cc`) nạp vào firmware.
- **Đầu ra:**
  - `anomaly_score` (Reconstruction Error).
  - `health_score`: chỉ số sức khỏe tủ (`0–100%`).
  - Gửi kèm trong `cabinet/<id>/telemetry` để hiển thị lên HAOS & LCD.

---

## 2. Nhánh 2 — TinyML Dạng sóng Hồ quang (Software-Ready chờ CT SCT-013)

Thiết kế sẵn để chạy thật ngay khi gắn CT SCT-013 mà **không phải thiết kế lại pipeline**:

- **Lớp trừu tượng nguồn sóng (`WaveformSource`):**
  - Hiện tại: `MOCK_STREAM_OR_FLASH` (đọc mẫu sóng thử nghiệm từ Flash hoặc bơm từ HAOS qua `sim/inject`).
  - Tương lai: đổi **1 cờ cấu hình** sang `ADC1_DMA_GPIO1` (đọc CT SCT-013 + mạch AFE trên `GPIO 1, 2, 3`).
- **Xử lý tín hiệu & đặc trưng:**
  - Cửa sổ **`1.024` mẫu** (tần số lấy mẫu `10–20 kSPS`).
  - Dùng **`esp-dsp` FFT** kết hợp trích xuất đặc trưng: `Zero-Crossing Flatness`, `Crest Factor`, `THD`, `HF Ratio`.
- **Mô hình:** **1D-CNN / MLP lượng tử hóa INT8** (huấn luyện bằng `ml_training/train_arc_1dcnn.py`).
- **Bộ lọc xác nhận trượt (Sliding Verification):** Chỉ phát cảnh báo hồ quang khi có **`≥ 6/10` cửa sổ** liên tiếp vượt ngưỡng để giảm báo giả.

---

## 3. Ràng buộc Hiệu năng & Tiêu chí Nghiệm thu (Phase 4)

- Bắt buộc tận dụng **`esp-nn`** tăng tốc toán tử INT8 trên ESP32-S3.
- Khi có cờ `simulation_mode: true` (bơm sóng mẫu từ HAOS), phải giữ nguyên cờ này trong log và payload gửi lên HAOS.
- **Phase 4 Done:**
  - Log đo được **thời gian suy luận INT8 thực tế (`ms`)** trên ESP32-S3 cho cả Nhánh 1 và Nhánh 2.
  - Điểm sức khỏe tủ (`0–100%`) và cảnh báo bất thường hiển thị trực quan lên cả HAOS và LCD.
