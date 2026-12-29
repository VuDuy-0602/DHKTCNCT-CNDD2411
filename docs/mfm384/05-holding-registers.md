# 05. Bảng Thanh ghi Cấu hình — Holding Registers (`40000–40070`, Integer)

> [!WARNING]
> Bảng này chỉ lưu để **tra cứu / đối chiếu bằng lệnh đọc `FC 0x03`**. Trong firmware `FSA-FaultSightAI`, **TUYỆT ĐỐI KHÔNG** gửi lệnh ghi (`FC 0x06`, `FC 0x10`) vào các thanh ghi này.

| Address | Hex | Thông số | Giá trị / Ý nghĩa | Length |
| :--- | :--- | :--- | :--- | :--- |
| `40000` | `0x00` | Password | `0 – 9998` (mặc định cấu hình mặt máy: `1000`) | 1 |
| `40001` | `0x01` | N/W Selection | `0`: `3P4W`, `1`: `3P3W`, `2`: `1P2W-P1`, `3`: `1P2W-P2`, `4`: `1P2W-P3` | 1 |
| `40002` | `0x02` | CT Secondary | `1 – 5` (`1A` / `5A`) | 1 |
| `40003` | `0x03` | CT Primary | `5–10000` (CT sec=5) / `1–10000` (CT sec=1) | 1 |
| `40004` | `0x04` | PT Secondary | `100 – 500` | 1 |
| `40005` | `0x05` | PT Primary | `100 – 500kV` | 2 |
| `40007` | `0x07` | Slave ID | `1 – 255` | 1 |
| `40008` | `0x08` | Baud rate | `0`: 300, `1`: 600, `2`: 1200, `3`: 2400, `4`: 4800, `5`: 9600, `6`: 19200 | 1 |
| `40009` | `0x09` | Parity | `0`: None, `1`: Odd, `2`: Even | 1 |
| `40010` | `0x0A` | Stop bit | `0`: 1, `1`: 2 | 1 |
| `40011` | `0x0B` | Backlight OFF | `0 – 7200` (giây) | 1 |
| `40012` | `0x0C` | Factory Default | `1`: Reset về mặc định nhà máy | 1 |
| `40013` | `0x0D` | Reset Active Energy | `1`: Reset Total Active Energy | 1 |
| `40014` | `0x0E` | Reset Apparent Energy | `1`: Reset Total Apparent Energy | 1 |
| `40015` | `0x0F` | Reset Reactive Energy | `1`: Reset Total Reactive Energy | 1 |
| `40016` | `0x10` | Auto Mode Pages | `1 – 21` | 1 |
| `40017–40033` | `0x11–0x21` | Page Address Sequence | `1 – 21` | 1 |
| `40034` | `0x22` | Demand Interval Method | `0`: Sliding, `1`: Fixed | 1 |
| `40035` | `0x23` | Demand Interval Duration | `1 – 30` | 1 |
| `40036` | `0x24` | Demand Interval Length | `1 – 30` | 1 |
| `40037` | `0x25` | Reset Max Active Power DMD | `1` | 1 |
| `40038` | `0x26` | Reset Min Active Power DMD | `1` | 1 |
| `40044` | `0x27` | Reset Max Reactive Power DMD | `1` *(theo đúng bảng gốc trang 4)* | 1 |
| `40040` | `0x2C` | Reset Min Reactive Power DMD | `1` *(datasheet ghi `Reset Max.Apparent Power DMD` ở cột Meaning)* | 1 |
| `40041` | `0x29` | Reset Max Apparent Power DMD | `1` *(datasheet ghi `Reset Run Hour` ở cột Meaning)* | 1 |
| `40042` | `0x2A` | Reset Run Hour | `1` *(datasheet ghi `Reset Auxiliary Interrupt` ở cột Meaning)* | 1 |
| `40043` | `0x2B` | Reset Auxiliary Interrupt | `1` *(datasheet ghi `Reset Min. Reactive power DMD` ở cột Meaning)* | 1 |
| `40054–40055` | `0x36–0x37` | Page Address Sequence | `1 – 21` | 1 |
| `40057` | `0x39` | Pulse Duration | `0.1 – 2.0 (sec)` | 1 |
| `40058` | `0x3A` | Pulse Weight | `0.01 – 99.99` | 1 |
| `40059–40060` | `0x3B–0x3C` | Page Address Sequence | `1 – 21` | 1 |
| `40064` | `0x40` | Reset Max Current | `1` | 1 |
| `40070` | `0x46` | Change Endianness | `0`: Mid Little Endian (`CDAB`), `1`: Big Endian (`ABCD`) | 1 |
