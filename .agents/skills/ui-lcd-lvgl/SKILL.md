---
name: ui-lcd-lvgl
description: Hướng dẫn phát triển giao diện LCD SPI (ST7789/ILI9341) bằng LVGL với SPI2 DMA và Octal PSRAM trên Core 0 ESP32-S3, render động cabinet_topology.json và đồng bộ màu Xanh/Đỏ với HAOS. Dùng khi làm việc trong firmware/main/ui_lcd/.
---

# Giao diện LCD SPI bằng LVGL (`firmware/main/ui_lcd/`)

Skill dành cho thành viên phụ trách **hiển thị đồ họa tại tủ trên màn hình LCD SPI (2.4–3.5") bằng LVGL**. Đọc kèm `AGENTS.md` và `mqtt-contract` (để khớp schema `config/layout` và `diagnosis/state`).

---

## 1. Cấu hình Phần cứng & Tối ưu Bộ nhớ

- **Màn hình:** LCD SPI (ST7789 / ILI9341, kích thước 2.4–3.5"), lắp mặt ngoài cánh tủ chung với ESP32-S3.
- **Bản đồ chân SPI2 DMA:**
  - `GPIO 10`: `CS`
  - `GPIO 11`: `MOSI`
  - `GPIO 12`: `SCK`
  - `GPIO 13`: `DC` (Digital Out)
  - `GPIO 14`: `RST` (Digital Out)
  - `GPIO 21`: `BL` (Backlight — **LEDC PWM** điều chỉnh độ sáng)
- **Tối ưu hiệu năng:**
  - Chạy Task LVGL hoàn toàn trên **Core 0**.
  - Dùng **SPI2 DMA** kết hợp frame buffer đặt trên **Octal PSRAM 8MB** (`sdkconfig.defaults`).
  - Không gọi lệnh vẽ hoặc block từ Core 1; nhận dữ liệu qua queue/mutex an toàn luồng để tránh giật hoặc sụt khung hình.

---

## 2. Cơ chế Vẽ Động từ `cabinet_topology.json`

- Lắng nghe MQTT topic `cabinet/<id>/config/layout` (`retain=true`).
- Lưu bản mới nhất vào **LittleFS / NVS** để khi mất điện/khởi động lại hoặc mất kết nối HAOS, LCD vẫn vẽ đúng sơ đồ tủ gần nhất.
- Phân tích `grid`, `nodes`, `edges` trong JSON để tự bố trí và vẽ sơ đồ khối rút gọn mà không cần biên dịch lại firmware khi thêm/xóa nhánh CB.

---

## 3. Cấu trúc 2 Trang Giao diện tại Tủ

Chuyển đổi giữa 2 trang bằng **nút nhấn / cảm ứng** hoặc **tự động chuyển sang Trang 2 khi có lỗi mới**:

- **Trang 1 — Giám sát tổng quan:**
  - Sơ đồ khối rút gọn theo lưới `grid` từ JSON.
  - Màu sắc dây dẫn và thiết bị đồng bộ **100%** với HAOS.
  - Thanh thông số đáy hiển thị nhanh các giá trị chính ($V, I, \cos\varphi, f, T_{\text{CB}}, T_{\text{tủ}}, RH, T_d$ và điểm sức khỏe TinyML).
- **Trang 2 — Phiếu kiểm tra & khắc phục rút gọn:**
  - Hiển thị mã lỗi, nhãn (`[SỰ CỐ]` / `[DỰ ĐOÁN SỚM]` / `[LỖI CẢM BIẾN]`), vị trí/vùng ảnh hưởng.
  - Tối đa **2–3 gạch đầu dòng ngắn gọn**, chữ dễ đọc tại tủ (lấy từ `diagnosis/state`).

---

## 4. Quy chuẩn Màu sắc Đồng bộ với HAOS

| Trạng thái (`mqtt-contract`) | Hiển thị trên LCD LVGL |
| :--- | :--- |
| `GREEN` (`NORMAL`) | Đường dây điện **xanh lá**, thiết bị màu tiêu chuẩn. |
| `RED_FAULT` (`CRITICAL`) | Tô **đỏ** thiết bị và đoạn dây liên quan kèm nhãn `[SỰ CỐ]`. |
| `RED_PREDICT` (`PREDICTIVE`) | Tô **đỏ** (hoặc cảnh báo nổi bật) kèm nhãn `[DỰ ĐOÁN SỚM]`. |
| `ZONE_DASHED` | **Khung viền đỏ nét đứt** khoanh vùng cụm thiết bị nghi ngờ kèm độ tin cậy `%`. |
| `GRAY_SENSOR` (`SENSOR_FAULT` — F11) | Tô **xám/vàng**. **Tuyệt đối không tô đỏ báo cháy giả.** |

---

## 5. Module & Tiêu chí Nghiệm thu (Phase 3)

- **Thư mục code:** `firmware/main/ui_lcd/` (`lvgl_port_spi_dma`, `cabinet_renderer`, `guide_screen`).
- **Phase 3 Done:** Sửa cấu trúc tủ hoặc kích lỗi mô phỏng trên HAOS → LCD cập nhật bố cục & đổi màu đồng bộ trong **`< 2 giây`**, không giật, không sụt khung hình, không rò rỉ bộ nhớ heap/PSRAM.
