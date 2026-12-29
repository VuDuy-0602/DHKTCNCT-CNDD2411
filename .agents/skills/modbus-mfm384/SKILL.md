---
name: modbus-mfm384
description: Đặc tả giao tiếp Modbus RTU chỉ đọc với đồng hồ Selec MFM384-C-CE qua UART1 RS485 trên ESP32-S3 (Block 1–4, Float32, Endianness ABCD/CDAB, kiểm tra timeout F11). Dùng khi viết hoặc gỡ lỗi driver mfm384_modbus.
---

# Modbus RTU — Selec MFM384-C-CE (`firmware/main/drivers/mfm384_modbus`)

Skill dành cho thành viên phụ trách **đọc dữ liệu điện năng từ đồng hồ Selec MFM384-C-CE qua RS485**. Đọc kèm `AGENTS.md`, `firmware-esp32s3` và bộ tài liệu datasheet đã tách nhỏ tại [docs/mfm384/README.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/README.md).

---

## 1. Quy tắc An toàn Cốt lõi (CHỈ ĐỌC)

- **TUYỆT ĐỐI KHÔNG** gửi lệnh ghi Modbus (`FC 0x06`, `FC 0x10`) xuống đồng hồ.
- Chỉ được phép dùng:
  - `FC 0x04` (Read Input Registers) — dùng cho toàn bộ dữ liệu đo Block 1–4.
  - `FC 0x03` (Read Holding Registers) — chỉ khi cần đối chiếu cấu hình.

---

## 2. Cấu hình Kết nối & Định dạng Dữ liệu

- **Chân phần cứng:** `UART1` trên ESP32-S3: `GPIO 17` (`TX` → `RXD` module RS485), `GPIO 18` (`RX` ← `TXD` module RS485).
- **Module RS485 hiện tại:** Tự đảo chiều, không cách ly → **chỉ dùng 2 dây TX/RX**, không cấu hình chân `DE/RE`.
- **Thông số mặc định:** Slave ID = `1`, `9600 bps`, `8-N-1`, chế độ lưới `3P4W`, `FC 0x04`.
- **Kiểu dữ liệu:** `IEEE-754 Float 32-bit` (mỗi thông số chiếm **2 thanh ghi 16-bit**).
- **Xử lý Endianness (Bắt buộc có cờ cấu hình):** Hỗ trợ chuyển đổi giữa **Big Endian (`ABCD`)** và **Mid Little Endian (`CDAB`)** trong config. Kiểm chứng nhanh bằng thanh ghi **`Frequency` (`0x38`) ≈ `50.0 Hz`**.

---

## 3. Chiến lược Đọc Gộp theo Block (Tối ưu bus RS485)

Thực hiện trên **Core 1** theo chu kỳ độc lập để không làm nghẽn bus `9600 bps`:

### Block 1 — Thông số điện tức thời (Chu kỳ `1–2 giây`)
- **Dải địa chỉ:** `0x00` → `0x38` (**58 thanh ghi = 29 Float**).
  - `0x00, 0x02, 0x04, 0x06`: `V1N`, `V2N`, `V3N`, `Avg VLN`
  - `0x08, 0x0A, 0x0C, 0x0E`: `V12`, `V23`, `V31`, `Avg VLL`
  - `0x10, 0x12, 0x14, 0x16`: `I1`, `I2`, `I3`, `Avg I`
  - `0x18..0x28`: `kW1..3`, `kVA1..3`, `kVAr1..3`
  - `0x2A, 0x2C, 0x2E`: `Total kW`, `Total kVA`, `Total kVAr`
  - `0x30, 0x32, 0x34, 0x36`: `PF1`, `PF2`, `PF3`, `Avg PF`
  - `0x38`: `Frequency`

### Block 2 — Trung tính & Sóng hài THD (Chu kỳ `2–5 giây`)
- **Dải địa chỉ:** `0x7A` → `0x8C` (**20 thanh ghi = 10 Float**).
  - `0x7A` (`30122`): `Neutral Current`
  - `0x7C, 0x7E, 0x80`: `THD V1N`, `THD V2N`, `THD V3N`
  - `0x82, 0x84, 0x86`: `THD V12`, `THD V23`, `THD V31`
  - `0x88, 0x8A, 0x8C`: `THD I1`, `THD I2`, `THD I3`

### Block 3 — Thứ tự pha (Chu kỳ `5 giây`)
- **Dải địa chỉ:** `0x2BC` (`30700`, **2 thanh ghi**).
  - `Phase Sequence Indication`:
    - `0`: Invalid
    - `1`: Anticlockwise (Ngược pha)
    - `2`: OK Clockwise (Đúng pha)

### Block 4 — Điện năng tích lũy (Chu kỳ `15–30 giây`)
- **Dải địa chỉ:** `0x3A` → `0x3E` (**6 thanh ghi = 3 Float**).
  - `Total net kWh`, `Total net kVAh`, `Total net kVArh`

---

## 4. Xử lý Lỗi & Chẩn đoán `F11`

- Nếu **timeout Modbus > 3 chu kỳ liên tiếp** (hoặc lỗi CRC kéo dài):
  - Đánh dấu cờ **`F11` (Mất kết nối RS485)** và gửi sự kiện tức thời qua MQTT `events`.
  - Đóng băng/đánh dấu `invalid` cho các giá trị đo cũ để tránh kích hoạt nhầm các luật `F01–F03` (báo cháy/sự cố giả).
  - Không block vòng lặp bằng `vTaskDelay` dài; tự động thử kết nối lại ở chu kỳ kế tiếp.

---

## 5. Kiểm tra Nghiệm thu

- Kiểm tra thanh ghi `Frequency (0x38)` đọc ra xấp xỉ `50.0 Hz` để xác nhận đúng cờ Endianness (`ABCD` hoặc `CDAB`).
- Rút thử dây RS485 → hệ thống tự phát hiện và báo lỗi `F11` (màu Xám/Vàng trên HAOS & LCD), không báo đỏ giả.
- Đảm bảo trong toàn bộ mã nguồn không xuất hiện lời gọi hàm ghi `FC 0x06` / `FC 0x10`.
