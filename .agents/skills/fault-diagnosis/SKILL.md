---
name: fault-diagnosis
description: Ma trận 11 nhóm lỗi F01–F11, công thức phát hiện/dự đoán sớm (Dew Point Magnus, dT/I^2), thuật toán khoanh vùng đồ thị (Graph Localizer) và cấu trúc Knowledge Base hướng dẫn kỹ sư. Dùng khi phát triển Rule Engine trong haos_addon/backend/.
---

# Chẩn đoán Lỗi (`F01–F11`), Khoanh vùng Đồ thị & Knowledge Base

Skill dành cho thành viên phụ trách **logic phát hiện, dự đoán sớm, khoanh vùng vị trí và hướng dẫn kỹ sư**. Đọc kèm `AGENTS.md` và `mqtt-contract`.

---

## 1. Ma trận 11 Nhóm Lỗi (`F01–F11`)

| Mã | Tên sự cố / Dự đoán | Nguồn dữ liệu hiện tại | Điều kiện / Công thức | Loại định vị |
| :--- | :--- | :--- | :--- | :--- |
| **F01** | Mất trung tính (Open Neutral) | MFM384 | 1 pha `> 250V` đồng thời pha khác `< 190V`, áp dây vẫn `~380V` | Dây `N` + Thanh cái `N` + nhánh 4P (`MCB1–3`) |
| **F02** | Mất pha / Ngược thứ tự pha / Sụt áp / Lệch pha | MFM384 | `V1N..3N`, `I1..3`, `Phase Sequence (0x2BC)` (`0`: Invalid, `1`: Ngược pha) | Chính xác dây pha lỗi + khoanh nhánh 3P (`MCB4–6`) |
| **F03** | Quá tải | MFM384 (`I1..3`) | Dự đoán: `80–95%` $I_{\text{đm}}$; Sự cố: `> 100%` $I_{\text{đm}}$ | `RCBO Tổng` / nhánh tương ứng |
| **F04** | Dự đoán lỏng đầu cos / Quá nhiệt tiếp điểm (Hotspot) | DS18B20 ($T_{\text{CB}}$) + DHT22 ($T_{\text{tủ}}$) + MFM384 ($I$) | Theo dõi $\Delta T = T_{\text{CB}} - T_{\text{tủ}}$ và tỷ số $\Delta T / I^2$ | **Pinpoint** đúng CB gắn đầu dò DS18B20 |
| **F05** | Hồ quang nối tiếp & Méo sóng hài bất thường | MFM384 (`THD I/V`, biến động dòng/PF) + Light/MQ-2 + **TinyML 2 nhánh** | Kết hợp điểm bất thường TinyML + biến thiên THD/PF/xung sáng | **Pinpoint** nhánh có CT hoặc khoanh vùng cụm tải |
| **F06** | Dự đoán ngưng tụ hơi nước / Đọng sương (Dew Point) | DHT22 ($T, RH$) | Công thức **Magnus** tính $T_d$: cảnh báo sớm $T - T_d < 3^\circ\text{C}$, nguy hiểm $< 1.5^\circ\text{C}$ | Viền vỏ tủ + Thanh cái |
| **F07** | Quá nhiệt khoang tủ (Tắc lọc gió / Chết quạt) | DHT22 ($T_{\text{tủ}}$) + $T_{\text{ngoài}}$ (HAOS/cài đặt) | $T_{\text{tủ}} - T_{\text{ngoài}} > 15^\circ\text{C}$ khi dòng tải `< 50%` $I_{\text{đm}}$ | Khung vỏ tủ & khu vực thông gió |
| **F08** | Cháy âm ỉ vỏ dây / Khói bất thường | MQ-2 | Vượt ngưỡng tương đối (`mq2_ratio`) so với nền hiệu chuẩn | Toàn khoang tủ (hoặc **gom vào F04/F05** nếu đồng thời) |
| **F09** | Mở cửa tủ bất thường / Lóe sáng hồ quang | Cảm biến ánh sáng (`GPIO 5`) | Sáng `> 3s` → Mở cửa; xung sáng ngắn `< 200ms` + bất thường dòng → Lóe hồ quang | Viền cửa tủ / Vùng thanh cái |
| **F10** | Nhảy CB nhánh / Mất nguồn nhánh | Gián tiếp (dòng tổng tụt đột ngột về `0` khi lưới còn áp) + sim từng MCB | Phát hiện sụt dòng đột biến; có thể mô phỏng từng `MCB` | Khoanh vùng cụm MCB (hoặc **Pinpoint** khi sim / có tiếp điểm phụ `PCF8574`) |
| **F11** | Tự chẩn đoán lỗi cảm biến / Mất RS485 | Timeout Modbus `> 3` chu kỳ, DS18B20 `-127°C/85°C`, lỗi checksum DHT22, đứt dây ADC | Tự khóa các luật phụ thuộc cảm biến lỗi | Đổi **Xám/Vàng** (`GRAY_SENSOR`), **khóa báo cháy giả** |

---

## 2. Thuật toán Khoanh vùng Đồ thị (Graph Localizer)

- Đọc trực tiếp đồ thị `nodes` và `edges` từ `cabinet_topology.json` (không hardcode tên `MCB1..6` trong Engine).
- Phân biệt rõ 3 chế độ định vị:
  1. **Pinpoint (`RED_FAULT` / `RED_PREDICT`):** Khi lỗi gắn trực tiếp với cảm biến riêng (ví dụ DS18B20 trên RCBO, hoặc CT riêng từng nhánh trong tương lai, hoặc sim chỉ định node).
  2. **Zone Bounding (`ZONE_DASHED`):** Khi cảm biến dùng chung (ví dụ MFM384 tổng) báo bất thường nhưng nhánh con chưa có cảm biến riêng → duyệt `edges` từ node gốc bất thường xuống tập các node con cùng đặc tính (ví dụ mất trung tính → nhóm `MCB_4P`; mất pha → nhóm `MCB_3P`/pha liên quan) để vẽ **khung viền đỏ nét đứt** kèm độ tin cậy `%`.
  3. **Khóa lỗi giả (`GRAY_SENSOR`):** Khi `F11` kích hoạt trên cảm biến nào, chỉ tô xám/vàng node/cảm biến đó và vô hiệu hóa cảnh báo đỏ phát sinh từ nguồn dữ liệu hỏng.
- **Gom lỗi đồng thời (Alert Correlation):** Nếu `F08` (khói) xảy ra cùng lúc với `F04` hoặc `F05`, ưu tiên gộp chung vào sự kiện gốc kèm bằng chứng khói để kỹ sư không bị ngập cảnh báo trùng lặp.

---

## 3. Cấu trúc Knowledge Base (Hướng dẫn Kỹ sư)

Mỗi mã lỗi `F01–F11` cần có cả 2 phiên bản nội dung:
- **Bản đầy đủ cho HAOS (Drawer):**
  - `location_summary`: Vị trí / Vùng ảnh hưởng.
  - `evidence`: Bằng chứng số liệu thực tế tại thời điểm kích hoạt.
  - `safety_checks`: Các bước kiểm tra an toàn (100% hướng dẫn cho kỹ sư, tuân thủ quy tắc an toàn điện).
  - `remediation`: Hướng khắc phục đề xuất.
- **Bản rút gọn cho LCD ESP32-S3 (Trang 2):**
  - Tiêu đề ngắn + tối đa **2–3 gạch đầu dòng** súc tích, dễ đọc tại tủ.

---

## 4. Kiểm thử

- Viết unit test bằng `pytest` bao phủ đủ 11 mã lỗi `F01–F11`, kiểm tra đặc biệt:
  - `F11` **khóa thành công** báo đỏ giả khi mất RS485 hoặc DS18B20 trả `-127°C/85°C`.
  - Đồ thị tùy biến (thêm/xóa nhánh CB) vẫn khoanh vùng đúng mà không sửa code Engine.
