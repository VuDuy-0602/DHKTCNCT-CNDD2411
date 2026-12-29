# 04. Bảng Thanh ghi CHỈ ĐỌC — Input Registers (`FC 0x04`)

Độ dài mặc định: **2 thanh ghi (32-bit Float IEEE-754)**, trừ `Serial no.` ghi chú kiểu Hex.

## Tóm tắt Block 1–4 (Đọc gộp trên Core 1)

| Block | Địa chỉ bắt đầu (Hex / Dec) | Địa chỉ kết thúc (Hex) | Số thanh ghi (`count`) | Số Float | Chu kỳ đọc | Nội dung |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Block 1** | `0x00` (`30000`) | `0x38` | `58` | `29` | `1–2 giây` | Điện áp `L-N`/`L-L`, dòng `I1–I3`, công suất `kW/kVA/kVAr`, `PF`, `Frequency` |
| **Block 2** | `0x7A` (`30122`) | `0x8C` | `20` | `10` | `2–5 giây` | `Neutral Current`, `THD V1N..3N`, `THD V12..31`, `THD I1..3` |
| **Block 3** | `0x2BC` (`30700`) | `0x2BC` | `2` | `1` | `5 giây` | `Phase Sequence Indication` (`0`: Invalid, `1`: Ngược pha, `2`: OK) |
| **Block 4** | `0x3A` (`30058`) | `0x3E` | `6` | `3` | `15–30 giây` | `Total net kWh`, `Total net kVAh`, `Total net kVArh` |

## Bảng Thanh ghi Đầy đủ

| Address | Hex | Thông số (Parameter) | Ghi chú / Block đọc dự án |
| :--- | :--- | :--- | :--- |
| `30000` | `0x00` | Voltage V1N | **Block 1** (`1–2s`) |
| `30002` | `0x02` | Voltage V2N | **Block 1** |
| `30004` | `0x04` | Voltage V3N | **Block 1** |
| `30006` | `0x06` | Average Voltage LN | **Block 1** |
| `30008` | `0x08` | Voltage V12 | **Block 1** |
| `30010` | `0x0A` | Voltage V23 | **Block 1** |
| `30012` | `0x0C` | Voltage V31 | **Block 1** |
| `30014` | `0x0E` | Average Voltage LL | **Block 1** |
| `30016` | `0x10` | Current I1 | **Block 1** |
| `30018` | `0x12` | Current I2 | **Block 1** |
| `30020` | `0x14` | Current I3 | **Block 1** |
| `30022` | `0x16` | Average Current | **Block 1** |
| `30024` | `0x18` | kW1 | **Block 1** |
| `30026` | `0x1A` | kW2 | **Block 1** |
| `30028` | `0x1C` | kW3 | **Block 1** |
| `30030` | `0x1E` | kVA1 | **Block 1** |
| `30032` | `0x20` | kVA2 | **Block 1** |
| `30034` | `0x22` | kVA3 | **Block 1** |
| `30036` | `0x24` | kVAr1 | **Block 1** |
| `30038` | `0x26` | kVAr2 | **Block 1** |
| `30040` | `0x28` | kVAr3 | **Block 1** |
| `30042` | `0x2A` | Total KW | **Block 1** |
| `30044` | `0x2C` | Total KVA | **Block 1** |
| `30046` | `0x2E` | Total KVAr | **Block 1** |
| `30048` | `0x30` | PF1 | **Block 1** |
| `30050` | `0x32` | PF2 | **Block 1** |
| `30052` | `0x34` | PF3 | **Block 1** |
| `30054` | `0x36` | Average PF | **Block 1** |
| `30056` | `0x38` | Frequency | **Block 1** (kiểm chứng Endianness `≈ 50.0 Hz`) |
| `30058` | `0x3A` | Total net kWh | **Block 4** (`15–30s`) |
| `30060` | `0x3C` | Total net kVAh | **Block 4** |
| `30062` | `0x3E` | Total net kVArh | **Block 4** |
| `30064` | `0x40` | Max. Active Power (kW) DMD | — |
| `30066` | `0x42` | Min. Active Power (kW) DMD | — |
| `30068` | `0x44` | Max. Reactive Power (kVAr) DMD | — |
| `30070` | `0x46` | Min. Reactive Power (kVAr) DMD | — |
| `30072` | `0x48` | Max. Apparent Power (kVA) DMD | — |
| `30080` | `0x50` | Auxiliary Interrupt | — |
| `30082` | `0x52` | Run hour | — |
| `30084` | `0x54` | kWh1 (Imp) | — |
| `30086` | `0x56` | kWh2 (Imp) | — |
| `30088` | `0x58` | kWh3 (Imp) | — |
| `30090` | `0x5A` | kWh1 (Exp) | — |
| `30092` | `0x5C` | kWh2 (Exp) | — |
| `30094` | `0x5E` | kWh3 (Exp) | — |
| `30096` | `0x60` | Total kWh (Imp) | — |
| `30098` | `0x62` | Total kWh (Exp) | — |
| `30100` | `0x64` | kVArh1 (Imp) | — |
| `30102` | `0x66` | kVArh2 (Imp) | — |
| `30104` | `0x68` | kVArh3 (Imp) | — |
| `30106` | `0x6A` | kVArh1 (Exp) | — |
| `30108` | `0x6C` | kVArh2 (Exp) | — |
| `30110` | `0x6E` | kVArh3 (Exp) | — |
| `30112` | `0x70` | Total kVArh (Imp) | — |
| `30114` | `0x72` | Total kVArh (Exp) | — |
| `30116` | `0x74` | kVAh1 | — |
| `30118` | `0x76` | kVAh2 | — |
| `30120` | `0x78` | kVAh3 | — |
| `30122` | `0x7A` | Neutral Current | **Block 2** (`2–5s`) |
| `30124` | `0x7C` | THD of 1st Phase Voltage (V1N) | **Block 2** |
| `30126` | `0x7E` | THD of 2nd Phase Voltage (V2N) | **Block 2** |
| `30128` | `0x80` | THD of 3rd Phase Voltage (V3N) | **Block 2** |
| `30130` | `0x82` | THD of Voltage V12 | **Block 2** |
| `30132` | `0x84` | THD of Voltage V23 | **Block 2** |
| `30134` | `0x86` | THD of Voltage V31 | **Block 2** |
| `30136` | `0x88` | THD of Current I1 | **Block 2** |
| `30138` | `0x8A` | THD of Current I2 | **Block 2** |
| `30140` | `0x8C` | THD of Current I3 | **Block 2** |
| `30684` | `0x2AC` | Serial no. *(Data Structure: Hex)* | — |
| `30692` | `0x2B4` | MAX I1 Demand | — |
| `30694` | `0x2B6` | MAX I2 Demand | — |
| `30696` | `0x2B8` | MAX I3 Demand | — |
| `30698` | `0x2BA` | MAX Avg. I Demand | — |
| `30700` | `0x2BC` | Phase Sequence Indication | **Block 3** (`5s`): `0`=Invalid, `1`=Anticlockwise, `2`=OK clockwise |
| `30702` | `0x2BE` | Existing Max. Active Power (kW) DMD | — |
| `30704` | `0x2C0` | Existing Min. Active Power (kW) DMD | — |
| `30706` | `0x2C2` | Existing Max. Reactive Power (kVAr) DMD | — |
| `30708` | `0x2C4` | Existing Min. Reactive Power (kVAr) DMD | — |
| `30710` | `0x2C6` | Existing Max. Apparent Power (kVA) DMD | — |
| `30712` | `0x2C8` | Existing MAX I1 Demand | — |
| `30714` | `0x2CA` | Existing MAX I2 Demand | — |
| `30716` | `0x2CC` | Existing MAX I3 Demand | — |
| `30718` | `0x2CE` | Existing MAX Avg. I Demand | — |

## Công thức tính địa chỉ Sóng hài riêng lẻ (Individual Harmonic)

\[
\text{Address} = 143 + ((\text{Harmonic\_no} - 2) \times 2) + (60 \times CP)
\]

Trong đó `CP` (Constant Parameter):
- `0`: `V1N` | `1`: `V2N` | `2`: `V3N`
- `3`: `V12` | `4`: `V23` | `5`: `V31`
- `6`: `I1`  | `7`: `I2`  | `8`: `I3`

*Ví dụ:* Sóng hài bậc 14 của `V31` (`CP = 5`): `143 + ((14 - 2) × 2) + (60 × 5) = 467`.
