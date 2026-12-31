# 03. Định dạng Endianness (IEEE-754 Float 32-bit)

Ví dụ trong datasheet: `Total Active Energy = 1234.12 kWh` → Hex IEEE-754: `0x449A43D7` (đọc tại `30090`, độ dài `2` thanh ghi):

| Chế độ | Giá trị reg `30090` (LSB / Word 0) | Giá trị reg `30091` (MSB / Word 1) | Thứ tự byte |
| :--- | :--- | :--- | :--- |
| **Big Endian** (`ABCD`) | `0x449A` (`A B`) | `0x43D7` (`C D`) | `A-B-C-D` |
| **Mid Little Endian** (`CDAB`) | `0x43D7` (`C D`) | `0x449A` (`A B`) | `C-D-A-B` |

> [!NOTE]
> Trang 2 (bảng Config mục 19) ghi mặc định `LSBF`, còn trang 4 (thanh ghi `40070`) ghi `Default Setting: Big Endian`. Do đó **bắt buộc dùng cờ cấu hình Endianness** trong firmware và kiểm chứng thực tế bằng thanh ghi **`Frequency` (`0x38`) ≈ `50.0 Hz`**. Hãy sử dụng `LSBF`
