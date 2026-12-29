---
name: haos-addon
description: Hướng dẫn xây dựng HAOS Custom Add-on (FastAPI, Paho-MQTT, SQLite, Web Frontend SVG nhúng qua Ingress) gồm Builder tủ động, giao diện giám sát, Ngăn kéo hướng dẫn kỹ sư, Simulation Panel và MQTT Discovery. Dùng khi phát triển haos_addon/.
---

# HAOS Custom Add-on (`haos_addon/`)

Skill dành cho thành viên phụ trách **Backend FastAPI, SQLite, MQTT Discovery và Frontend Web SVG nhúng qua Home Assistant Ingress**. Đọc kèm `AGENTS.md`, `fault-diagnosis` và `mqtt-contract`.

---

## 1. Kiến trúc & Bảo mật

- **Thư mục:**
  - `haos_addon/config.yaml`, `haos_addon/Dockerfile`
  - `haos_addon/backend/`: FastAPI, Paho-MQTT, SQLite, Rule Engine `F01–F11`, Graph Localizer, Knowledge Base, Simulator.
  - `haos_addon/frontend/`: Web App (React/Vue + SVG Interactive Builder & Monitor).
- **Bảo mật:** Thông tin mật khẩu Mosquitto MQTT, token HAOS bắt buộc lưu trong `haos_addon/.env` (đưa vào `.gitignore`), cung cấp file mẫu `haos_addon/.env.example`.
- **Nguyên tắc An toàn:** 100% thụ động — **không** tạo nút hay API điều khiển đóng/cắt mạch lực tủ điện. Mọi chức năng kích lỗi mô phỏng bắt buộc gắn cờ `simulation_mode: true`.

---

## 2. Nguyên tắc "Một Topology JSON — Ba đích tự thích nghi"

Người không chuyên cấu hình tủ trên **Builder View** theo cơ chế lai:
1. **Chọn mẫu tủ có sẵn:**
   - *Tủ 1 pha dân dụng*
   - *Tủ 3 pha thực hành mặc định* (`MFM384` → `RCBO Tổng 4P` → Thanh cái `3P+N` → `MCB1–3 4P` + `MCB4–6 3P`)
   - *Tủ trống*
2. **Chỉnh sửa trực quan dạng lưới:** Thêm/xóa/sửa tên thiết bị, đổi loại (`RCBO`, `MCB_4P`, `MCB_3P`, `MCB_1P`, `BUSBAR`, `METER`), nối dây cha–con (`edges`).
3. **Gán cảm biến bằng Dropdown:** Lấy danh sách phần cứng do ESP32-S3 tự quét gửi lên (`ds18_rom_xxx`, `mfm384`, `dht22`, `mq2`, `ldr`, và slot chờ `ct_adc_ch1..3`, `aux_ch1..n`).
4. **Bấm "Lưu & Đồng bộ":** Lưu vào SQLite và publish lên `cabinet/<id>/config/layout` (`retain=true`) để cập nhật tức thời cho:
   - **(a)** Sơ đồ SVG trên HAOS.
   - **(b)** Engine khoanh vùng đồ thị (Graph Localizer).
   - **(c)** Sơ đồ rút gọn LVGL trên LCD ESP32-S3.

---

## 3. Giao diện Web SVG (Ingress)

- **Sơ đồ tủ SVG đầy đủ:**
  - `NORMAL`: đường dây **xanh lá**, thiết bị màu tiêu chuẩn, hiển thị trực tiếp thông số chính ($V, I, \cos\varphi, f, T_{\text{CB}}, T_{\text{tủ}}, RH, T_d$).
  - `CRITICAL` / `PREDICTIVE`: **Pinpoint** tô đỏ thiết bị/dây liên quan kèm nhãn `[SỰ CỐ]` / `[DỰ ĐOÁN SỚM]`.
  - **Zone Bounding:** vẽ **khung viền đỏ nét đứt** khoanh cụm thiết bị nghi ngờ kèm độ tin cậy `%`.
  - `SENSOR_FAULT` (`F11`): tô **xám/vàng**, tuyệt đối không tô đỏ báo cháy giả.
- **Biểu đồ xu hướng:** Lưu và truy vấn lịch sử từ SQLite.
- **Ngăn kéo hướng dẫn kỹ sư (Drawer):** Hiển thị đủ 4 mục:
  1. Vị trí / Vùng ảnh hưởng.
  2. Bằng chứng số liệu.
  3. Các bước kiểm tra an toàn.
  4. Hướng khắc phục.
- **Bảng kích lỗi mô phỏng (Simulation Panel):** Cho phép kích/tắt giả lập từng lỗi `F01–F11` (kể cả nhảy từng `MCB` trong `F10` và bơm mẫu sóng thử nghiệm cho TinyML Nhánh 2) qua topic `sim/inject` với cờ `simulation_mode: true`.

---

## 4. Tích hợp MQTT Discovery

- Đẩy các thực thể đo lường, chỉ số sức khỏe TinyML và trạng thái lỗi sang Home Assistant thông qua **MQTT Discovery** để:
  - Lưu lịch sử dài hạn (Recorder/History của HAOS).
  - Gửi thông báo đẩy về điện thoại khi có `PREDICTIVE` / `CRITICAL` / `F11` (Phase 5).

---

## 5. Kiểm tra & Tiêu chí Nghiệm thu

- **Kiểm thử bắt buộc sau khi sửa:** `pytest` (backend), chạy thử `uvicorn`, và `npm run build` (frontend) sạch lỗi.
- **Phase 2 Done:** Thêm/xóa được nhánh CB trên giao diện web không cần sửa code; bấm kích lỗi giả lập chuyển màu **Xanh → Đỏ** (hoặc khoanh vùng nét đứt) kèm đúng hướng dẫn kiểm tra/khắc phục.
- **Phase 5 Done:** Nhận được cảnh báo đẩy trên điện thoại từ HAOS khi có sự cố thật hoặc mô phỏng.
