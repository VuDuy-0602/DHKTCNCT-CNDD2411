# 02. Giao tiếp Serial & Đấu nối RS485 — Selec MFM384-C-CE

## Thông số RS485 / Modbus RTU

| Thông số | Giá trị hỗ trợ | Mặc định nhà máy |
| :--- | :--- | :--- |
| **Chuẩn & Giao thức** | RS485, Modbus RTU (Half-duplex) | RS485 Modbus RTU |
| **Địa chỉ (Slave ID)** | `1` – `255` | `1` |
| **Kiểu dữ liệu** | Float (IEEE-754, 2 thanh ghi) & Integer (1 thanh ghi) | — |
| **Khoảng cách tối đa** | `500 m` | — |
| **Tốc độ Baud (bps)** | `300, 600, 1200, 2400, 4800, 9600, 19200` | `9600` |
| **Parity** | `None`, `Odd`, `Even` | `None` |
| **Stop bits** | `1` hoặc `2` | `1` |
| **Điện trở đầu cuối gợi ý** | `120 Ω, 1/4 W` (ở thiết bị cuối bus RS485) | — |

## Sơ đồ chân đấu nối (Terminal)

- **Nguồn phụ:** `N`, `L` (khuyến nghị cầu chì ngoài `0.5A / 275V AC`, loại class CC UL / fast acting `600V`).
- **Pulse O/P:** `+`, `-`.
- **RS485:** `+`, `-`.
- **Dòng CT:** `I1 (S1, S2)`, `I2 (S1, S2)`, `I3 (S1, S2)`.
- **Áp:** `N`, `V1`, `V2`, `V3`.
- **Cáp & lực siết:** `0.5–2.5 mm²` (20–14 AWG, chịu nhiệt `75°C`); lực siết ốc terminal `0.68–0.79 N·m`.
- **Lưu ý an toàn CT:** Luôn ngắn mạch thứ cấp CT trước khi tháo dây khỏi đồng hồ.
