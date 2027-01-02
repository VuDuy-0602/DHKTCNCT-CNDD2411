# 07. Bản đồ Khai thác Số liệu MFM384-C-CE cho Giám sát & Dự đoán Sớm Sự cố

Tài liệu đặc tả ánh xạ trực tiếp từ bản đồ thanh ghi Selec **MFM384-C-CE** (`OP INST MFM384-C-CE OP805-V03`, đối chiếu từ `04-input-registers.md`, `05-holding-registers.md` và 4 ảnh datasheet gốc trong `Photo_MFM384-c-ce.md`) sang bài toán **giám sát thời gian thực**, **dự đoán sớm sự cố tủ điện (`F01–F11`)** và **đầu vào TinyML Nhánh 1**.

> [!CAUTION]
> **Nguyên tắc 100% Thụ động (Zero Actuation):**
> - **TUYỆT ĐỐI KHÔNG** gửi lệnh ghi Modbus (`FC 0x06`, `FC 0x10`) xuống đồng hồ MFM384-C-CE.
> - Toàn bộ tính năng tự động chuyển đổi Endianness (`CDAB` ↔ `ABCD`) và kiểm tra cấu hình đều thực hiện bằng **đọc chỉ đọc (`FC 0x04`, `FC 0x03`) và giải mã ở phần mềm ESP32**.

---

## 1. Chiến lược Đọc theo Block (Tối ưu Bus RS485 `9600 bps`)

| Block | Function Code | Dải địa chỉ (Hex / Dec) | Số thanh ghi | Chu kỳ đọc | Mục đích chính |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Block 0** *(Boot)* | `FC 0x03` & `FC 0x04` | `40001–40006` (`0x01–0x06`), `40070` (`0x46`), `30684` (`0x2AC`) | `6 + 1 + 2` | 1 lần lúc khởi động (và khi khôi phục `F11`) | Đọc cấu hình `N/W Selection`, `CT/PT`, gợi ý `Endianness`, `Serial No.` để tự thích ứng tủ 1P/3P & phát hiện cài nhầm CT. |
| **Block 1** *(Cốt lõi)* | `FC 0x04` | `0x00` → `0x38` (`30000–30056`) | `58` (`29` Float) | `1–2 giây` | Điện áp `L-N`/`L-L`, dòng `I1–I3`, `kW/kVA/kVAr`, `PF1–3/Avg`, `Frequency` (kiểm chứng Auto-Endianness). |
| **Block 2** *(Cốt lõi)* | `FC 0x04` | `0x7A` → `0x8C` (`30122–30140`) | `20` (`10` Float) | `2–5 giây` | `Neutral Current` (`I_N`), `THD V1N..3N`, `THD V12..31`, `THD I1..3`. |
| **Block 3** *(Cốt lõi)* | `FC 0x04` | `0x2BC` (`30700`) | `2` (`1` Float) | `5 giây` | `Phase Sequence Indication` (`0`: Invalid, `1`: Ngược pha, `2`: Đúng pha). |
| **Block 4** *(Cốt lõi)* | `FC 0x04` | `0x3A` → `0x3E` (`30058–30062`) | `6` (`3` Float) | `15–30 giây` | `Total net kWh`, `Total net kVAh`, `Total net kVArh`. |
| **Block 5** *(Mở rộng)* | `FC 0x04` | `0x40–0x48` (`10` reg), `0x50–0x52` (`4` reg), `0x2B4–0x2BA` (`8` reg), `0x2BE–0x2CE` (`18` reg) | 4 nhóm nhỏ | `30–60 giây` | `Max/Min Power DMD`, `Auxiliary Interrupt`, `Run hour`, `MAX I Demand`, `Existing MAX I/Power Demand` (dự đoán quá tải nhiệt chuẩn, lọc dòng khởi động). |
| **Block 6** *(Theo sự kiện)* | `FC 0x04` | `0x54–0x62` (`kWh Imp/Exp` pha) & Công thức sóng hài riêng lẻ | Theo yêu cầu | Khi `THD` vượt ngưỡng hoặc kiểm tra định kỳ | Phân tích sóng hài bậc `3, 5, 7, 9, chẵn` (chỉ ra nguyên nhân cháy dây N / nóng động cơ / bất đối xứng) và kiểm tra đấu ngược CT qua `kWh Exp`. |

---

## 2. Ma trận Ánh xạ Thanh ghi → Giám sát & Dự đoán Sự cố Sớm

| Nhóm số liệu | Thanh ghi nguồn | Chỉ số dẫn xuất (Analytics) | Mã lỗi / Dự đoán sớm | Ngưỡng tham khảo (tủ `3P4W 380/220V`) |
| :--- | :--- | :--- | :--- | :--- |
| **Điện áp pha & dây** | `V1N..3N`, `Avg VLN`, `V12..31`, `Avg VLL` (`0x00–0x0E`) | Độ lệch áp pha $\Delta V_{LN\%} = \frac{\max\|V_{iN} - \bar{V}_{LN}\|}{\bar{V}_{LN}} \times 100\%$<br>Độ lệch áp dây $\Delta V_{LL\%}$ | **F01 (Mất trung tính / Lỏng dây N sớm)**<br>**F02 (Mất pha / Sụt áp / Mất cân bằng áp)** | - **Dự đoán F01:** $\Delta V_{LN\%} > 5\%$ khi `Avg VLL` ổn định.<br>- **Sự cố F01:** 1 pha $> 250\text{V}$ đồng thời pha khác $< 190\text{V}$ và `Avg VLL ≈ 380V`.<br>- **Dự đoán F02:** $\Delta V_{LL\%} > 2\%$ (gây nóng cuộn dây động cơ), áp pha ngoài `198–242V` (`±10%`).<br>- **Sự cố F02:** 1 pha $< 150\text{V}$ (mất pha). |
| **Thứ tự pha** | `Phase Sequence` (`0x2BC`) | Trạng thái pha (`0/1/2`) | **F02 (Ngược thứ tự pha / Mất pha)** | `1` = Ngược pha (cảnh báo nguy hiểm cho động cơ 3 pha), `0` = Invalid (khi có áp mà không xác định được pha). |
| **Dòng pha & Demand** | `I1..3`, `Avg I` (`0x10–0x16`), `Existing MAX I DMD` (`0x2C8–0x2CE`), `MAX I DMD` (`0x2B4–0x2BA`) | Tỷ lệ tải $\%I = \max(I_1,I_2,I_3) / I_{\text{đm}}$<br>Mất cân bằng dòng $\Delta I_{\%}$<br>Tốc độ sụt dòng $\Delta I / \Delta t$ | **F03 (Dự đoán & Sự cố quá tải)**<br>**F04 (Hỗ trợ lỏng đầu cos: $\Delta T / I^2$)**<br>**F10 (Nhảy CB nhánh gián tiếp)** | - **F03** *(chỉ bật khi đã cấu hình $I_{\text{đm}} > 0$)*: Dự đoán `80–95%` $I_{\text{đm}}$ (ưu tiên xác nhận bằng `Existing MAX I DMD` để lọc dòng khởi động); Sự cố `> 100%` $I_{\text{đm}}$.<br>- **Lệch pha dòng:** $\Delta I_{\%} > 20\%$ (khi $I_{\text{avg}} > 0.5\text{A}$). |
| **Dòng trung tính** | `Neutral Current` (`0x7A`) | Tỷ lệ $I_N / \max(I_1, I_2, I_3)$ và $I_N / I_{\text{đm}}$ | **Dự đoán quá tải / cháy dây trung tính** | Cảnh báo sớm khi $I_N > 0.8 \cdot \max(I_1, I_2, I_3)$ (và $I_N > 0.5\text{A}$), hoặc $I_N > 0.7 \cdot I_{\text{đm}}$ (nếu đã cài $I_{\text{đm}}$). Đặc biệt nguy hiểm khi tải phi tuyến tạo sóng hài bậc $3n$. |
| **Công suất & PF** | `kW1..3`, `kVA1..3`, `kVAr1..3`, `Total kW/kVA/kVAr`, `PF1..3`, `Avg PF` (`0x18–0x36`) | Kiểm tra dấu `kW1..3`, tỷ số `Total kW / Total kVA`, dao động `PF` | **Đấu ngược CT (`S1/S2`)**<br>**Suy giảm tụ bù / kẹt động cơ**<br>**Hỗ trợ F05 (TinyML Nhánh 1)** | - **Đấu ngược CT** *(tủ tải thuần)*: `kW_i < -0.02 kW` khi dòng pha có tải.<br>- **PF thấp:** `Avg PF < 0.85` kéo dài khi có tải.<br>- **Dao động PF + THD I:** đầu vào TinyML Nhánh 1. |
| **Sóng hài tổng THD** | `THD V1N..3N`, `THD V12..31`, `THD I1..3` (`0x7C–0x8C`) | `THD_V_max`, `THD_I_max` | **F05 (Méo sóng hài / dấu hiệu Hồ quang nối tiếp)**<br>**Lão hóa tụ bù / nóng cáp (IEEE 519)** | - `THD V`: Dự đoán `> 5%`, Nguy hiểm `> 8%`.<br>- `THD I` *(khi dòng pha đủ lớn)*: Dự đoán `> 20%`, Nguy hiểm `> 30%`. |
| **Sóng hài riêng lẻ** *(Block 6)* | Công thức `143 + ((H-2)*2) + 60*CP` (`H = 2..31`) | Biên độ `H3, H5, H7, H9` và bậc chẵn `H2, H4` | **Chẩn đoán gốc rễ sóng hài** | - `H3, H9` cao → giải thích $I_N$ cao.<br>- `H5, H7` cao → tải biến tần, nóng rô-to động cơ.<br>- `H2, H4` cao → bất đối xứng bán kỳ / nghi hồ quang. *(Cần test thực tế offset `143` vs `142` trên đồng hồ thật).* |
| **Tần số** | `Frequency` (`0x38`) | Độ lệch $\|\text{Freq} - 50.0\|$ | **Ổn định lưới / máy phát**<br>**Kiểm chứng Auto-Endianness** | Chỉ xét lỗi khi $V_{LN} > 20\text{V}$ hoặc $V_{LL} > 35\text{V}$. Dự đoán ngoài `49.5–50.5 Hz`; Sự cố ngoài `48.0–52.0 Hz`. |
| **Lịch sử & Bảo trì** | `Auxiliary Interrupt` (`0x50`), `Run hour` (`0x52`), `Net kWh/kVAh/kVArh` (`0x3A–0x3E`) | $\Delta \text{AuxInterrupt}$, mốc giờ vận hành | **Nguồn lưới chập chờn / Bảo trì dự phòng** | - `Auxiliary Interrupt` tăng đột ngột → mất/nháy nguồn phụ lặp lại.<br>- `Run hour` đạt mốc định kỳ → nhắc bảo trì (siết cos, vệ sinh lọc gió). |
| **Tự chẩn đoán RS485** | Bộ đếm timeout/CRC driver | `consecutive_errors > 3` | **F11 (Mất kết nối RS485 / Lỗi cảm biến)** | Khóa trạng thái `valid = false`, tô màu `GRAY_SENSOR`, **cấm phát báo đỏ giả `F01–F03`**. |

---

## 3. Cơ chế Tự động Chuyển đổi Endianness (`CDAB` ↔ `ABCD`)

Datasheet gốc tồn tại điểm khác biệt giữa Trang 2 (Config mục 19 ghi mặc định `LSBF / CDAB`) và Trang 4 (thanh ghi `40070` ghi `Default Setting: Big Endian / ABCD`). Để hệ thống lắp vào **bất kỳ tủ điện hoặc đồng hồ MFM384 nào cũng chạy ngay không cần chỉnh tay**, driver áp dụng thuật toán **Auto-Endianness 3 tầng** hoàn toàn ở phần mềm:

1. **Gợi ý khởi đầu (Block 0 — `FC 0x03`):** Nếu đọc được thanh ghi `40070 (0x46)`, ghi nhận giá trị cấu hình (`0 → CDAB`, `1 → ABCD`). Mặc định ban đầu là `CDAB (LSBF)`.
2. **Chấm điểm đa tiêu chí trên Block 1 (mỗi chu kỳ đọc):** Giải mã đồng thời bộ thanh ghi Block 1 theo cả 2 chuẩn `CDAB` và `ABCD` rồi tính điểm hợp lệ vật lý:
   - **Tiêu chí vàng (+100 điểm):** `Frequency (0x38)` hữu hạn (`isfinite`) và nằm trong dải `[45.0, 65.0] Hz` (cộng thêm `+20` nếu gần lưới `50 Hz ± 2` hoặc `60 Hz ± 2`).
   - **Tiêu chí kiểm chứng phụ (khi tủ đang mất áp / chưa có tần số hoặc củng cố độ tin cậy):**
     - `V1N..3N, Avg VLN` nằm trong `[0.0, 400.0] V` (không phải giá trị rác `NaN/Inf/subnormal`).
     - `V12..31, Avg VLL` nằm trong `[0.0, 650.0] V`.
     - `PF1..3, Avg PF` nằm trong `[-1.05, 1.05]`.
     - `I1..3, Avg I` nằm trong `[0.0, 20000.0] A`.
3. **Chuyển đổi an toàn chống nhấp nháy (Hysteresis):**
   - Lần đầu tiên đạt điểm vượt trội (hoặc `Frequency` chỉ hợp lệ ở 1 phía) → khóa mềm vào chế độ đó ngay lập tức.
   - Khi đang vận hành, nếu chế độ hiện tại sai liên tiếp **3 chu kỳ** trong khi chế độ còn lại cho kết quả hợp lệ vượt trội (ví dụ khi thay đồng hồ khác hoặc kỹ sư đổi cài đặt mặt máy) → **tự động chuyển đổi sang chế độ đúng** và tăng bộ đếm `endianness_switch_count` để ghi log.

---

## 4. Lưu ý Phần cứng cho Tủ Thực hành (`panel_3p_lab01`, CT `50/5`)

- **Tỷ số CT mặc định: `50/5` (tỷ số `10:1`):**
  - Theo [01-specs.md](01-specs.md), ngưỡng dòng đo tối thiểu ở thứ cấp đồng hồ là **`12 mA`** (`Max 6A`).
  - Với CT `50/5`, dòng sơ cấp tối thiểu đồng hồ bắt đầu đọc được là:
    $$I_{\text{sơ cấp min}} = 12\text{ mA} \times 10 = 0.12\text{ A} \quad (\approx 26.4\text{ W ở } 220\text{V})$$
  - Các tải thử nghiệm như bóng đèn sợi đốt `40–100W`, quạt điện, máy sấy tóc đều đọc rất rõ. Nếu thử tải siêu nhỏ (`< 25W`) bị báo `0 A`, có thể **luồn dây sơ cấp nhiều vòng qua lõi CT** (ví dụ 5 vòng → giảm ngưỡng đọc xuống `~5W`, nhớ chia lại hệ số tương ứng khi kiểm tra).
- **Dòng định mức $I_{\text{đm}}$:** Để mặc định `0.0 A` (chưa cấu hình). Các luật **F03 quá tải theo `%I_đm`** sẽ ở trạng thái chờ (không báo lỗi giả) cho đến khi người dùng nhập giá trị $I_{\text{đm}}$ thực tế của RCBO Tổng qua cấu hình firmware hoặc HAOS.
- **Tự thích ứng chế độ mạng (`40001 N/W Selection`):**
  - `0 = 3P4W`: Bật đầy đủ toàn bộ luật `F01`, `F02`, `F03`, `I_N`, `THD`.
  - `1 = 3P3W`: Tự tắt luật `F01` (vì không có dây trung tính và thanh ghi `0x7A` hiển thị dòng trung bình thay cho $I_N$).
  - `2, 3, 4 = 1P2W (P1/P2/P3)`: Tự tắt luật `F01` mất trung tính 3 pha, `F02` mất pha/ngược pha 3 pha và độ lệch pha 3 pha; chỉ giám sát đúng pha đang cấu hình.

---

## 5. Ranh giới: Phần MFM384 cần Kết hợp Cảm biến Khác & TinyML

MFM384-C-CE là cảm biến điện năng đầu vào tổng (`1 Hz`), vì vậy trong kiến trúc hệ thống cần phối hợp:
1. **F04 (Lỏng đầu cos / Quá nhiệt tiếp điểm):** Kết hợp `I1..3` từ MFM384 với `DS18B20` ($T_{\text{CB}}$) và `DHT22` ($T_{\text{tủ}}$) để tính $\Delta T / I^2$.
2. **F06, F07, F08, F09 (Đọng sương, quá nhiệt khoang tủ, khói, mở cửa/lóe sáng):** Thực hiện bởi `DHT22`, `MQ-2`, `LDR`.
3. **F05 (Hồ quang cao tần `10–20 kSPS`):** MFM384 cung cấp `THD I/V`, `PF`, `I`, `V` cho **TinyML Nhánh 1 (`1 Hz`)**; nhận diện dạng sóng cao tần do **TinyML Nhánh 2** đảm nhiệm (sẵn sàng qua `WaveformSource` khi gắn CT `SCT-013`).
4. **Khoanh vùng nhánh `MCB1–MCB6`:** Do MFM384 đo tại tổng, HAOS **Graph Localizer** dùng chế độ **Zone Bounding nét đứt** kết hợp `cabinet_topology.json`.
