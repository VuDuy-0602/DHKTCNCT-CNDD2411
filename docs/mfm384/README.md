# Datasheet Selec MFM384-C-CE (`OP805-V03`)

Bộ tài liệu tham chiếu nội bộ được trích xuất từ **Selec MFM384-C-CE Operating Instructions** (`Doc. name: OP INST MFM384-C-CE OP805-V03`, 4 trang), đã tách nhỏ theo từng phần để tra cứu nhanh khi code.

> [!CAUTION]
> **Nguyên tắc an toàn (`FSA-FaultSightAI` — Zero Actuation):**
> - **TUYỆT ĐỐI KHÔNG** gửi lệnh ghi Modbus (`FC 0x06`, `FC 0x10`) xuống đồng hồ MFM384-C-CE.
> - Chỉ dùng **`FC 0x04`** (Read Input Registers `30000–30718`) để đọc dữ liệu đo và **`FC 0x03`** (Read Holding Registers `40000–40070`) nếu cần đối chiếu cấu hình.

## Mục lục

| File | Nội dung |
| :--- | :--- |
| [01-specs.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/01-specs.md) | Thông số kỹ thuật chính, độ chính xác, bảng độ phân giải theo `PT × CT`. |
| [02-wiring-serial.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/02-wiring-serial.md) | Giao tiếp RS485, sơ đồ chân đấu nối terminal, lưu ý an toàn CT. |
| [03-endianness.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/03-endianness.md) | Định dạng IEEE-754 Float32 (`ABCD` vs `CDAB`) và cách kiểm chứng bằng `Frequency (0x38)`. |
| [04-input-registers.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/04-input-registers.md) | Bảng thanh ghi chỉ đọc `FC 0x04` (`30000–30718`), đánh dấu Block 1–4 & công thức sóng hài riêng lẻ. |
| [05-holding-registers.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/05-holding-registers.md) | Bảng thanh ghi cấu hình `40000–40070` (chỉ tra cứu / đọc đối chiếu `FC 0x03`). |
| [06-panel-config.md](file:///home/antigravity/VuDuy-0602/FSA-FaultSightAI/docs/mfm384/06-panel-config.md) | Thao tác phím & cài đặt nhanh trên mặt đồng hồ. |
| [07-monitoring-predictive-map.md](07-monitoring-predictive-map.md) | Ánh xạ thanh ghi MFM384 sang giám sát, dự đoán sớm sự cố (`F01–F11`), cơ chế Auto-Endianness `CDAB`/`ABCD` và lưu ý CT `50/5`. |
