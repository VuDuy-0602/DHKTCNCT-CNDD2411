/**
 * ============================================================================
 * @file    mfm384_modbus.h
 * @brief   Driver Modbus RTU CHỈ ĐỌC (FC 0x04 & FC 0x03) cho Selec MFM384-C-CE.
 *
 * Đặc tính chính:
 *  - 100% thụ động (Zero Actuation): TUYỆT ĐỐI KHÔNG chứa lệnh ghi Modbus.
 *  - Tự động nhận diện & chuyển đổi Endianness (CDAB <-> ABCD) hoàn toàn ở
 *    phần mềm bằng kiểm chứng đa tiêu chí (Frequency 0x38 + tính hợp lệ V/I/PF
 *    + gợi ý thanh ghi 40070), chống nhấp nháy bằng ngưỡng 3 chu kỳ liên tiếp.
 *  - Hỗ trợ đọc gộp tối ưu Block 0 (cấu hình lúc boot), Block 1-4 (cốt lõi),
 *    Block 5 (Demand cực đại, Auxiliary Interrupt, Run hour), và Block 6
 *    (sóng hài riêng lẻ bậc 2..31 + điện năng từng pha Imp/Exp theo sự kiện).
 *  - Tự chẩn đoán lỗi RS485 (F11) khi timeout/CRC fail > 3 chu kỳ liên tiếp,
 *    đóng băng/đánh dấu invalid để khóa báo cháy/sự cố giả.
 * ============================================================================
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef ARDUINO
#include <HardwareSerial.h>
#endif

namespace fsa {
namespace mfm {

// Chế độ cấu hình giải mã IEEE-754 Float 32-bit
enum class EndiannessMode : uint8_t {
  AUTO = 0,  // Tự động nhận diện & chuyển đổi giữa CDAB và ABCD
  CDAB = 1,  // Cố định Mid Little Endian (LSBF)
  ABCD = 2   // Cố định Big Endian (MSBF)
};

// Chế độ đấu dây đọc từ Holding Register 40001 (0x01)
enum class NetworkType : uint8_t {
  NET_3P4W    = 0,
  NET_3P3W    = 1,
  NET_1P2W_P1 = 2,
  NET_1P2W_P2 = 3,
  NET_1P2W_P3 = 4,
  NET_UNKNOWN = 255
};

// Chỉ thị thứ tự pha từ Input Register 30700 (0x2BC)
enum class PhaseSequence : uint8_t {
  INVALID       = 0,
  ANTICLOCKWISE = 1,  // Ngược pha
  CLOCKWISE_OK  = 2   // Đúng thứ tự pha
};

// Tham số CP (Constant Parameter) trong công thức tính địa chỉ sóng hài riêng lẻ
enum class HarmonicChannel : uint8_t {
  V1N = 0,
  V2N = 1,
  V3N = 2,
  V12 = 3,
  V23 = 4,
  V31 = 5,
  I1  = 6,
  I2  = 7,
  I3  = 8
};

// Mã lỗi giao tiếp tầng Modbus RTU chỉ đọc
enum class ReadStatus : uint8_t {
  OK = 0,
  TIMEOUT,
  CRC_ERROR,
  EXCEPTION_RESPONSE,
  INVALID_FRAME,
  INVALID_ARG
};

// Cấu hình Block 0 đọc 1 lần lúc khởi động (FC 0x03 / FC 0x04)
struct Mfm384ConfigInfo {
  bool        valid             = false;
  NetworkType network_type      = NetworkType::NET_3P4W;
  uint16_t    ct_secondary      = 5;
  uint16_t    ct_primary        = 50;
  uint16_t    pt_secondary      = 350;
  uint32_t    pt_primary        = 350;
  int8_t      endianness_reg    = -1;  // -1: chưa đọc, 0: CDAB, 1: ABCD
  uint32_t    serial_no_hex     = 0;
  bool        ct_mismatch_warn  = false;  // Cảnh báo nếu CT trên đồng hồ khác kỳ vọng
};

// Kết quả sóng hài riêng lẻ cho 3 pha dòng (Block 6b - đọc khi THD cao)
struct Mfm384HarmonicSnapshot {
  bool     valid        = false;
  uint32_t timestamp_ms = 0;
  float    i1_h2 = 0.0f, i1_h3 = 0.0f, i1_h5 = 0.0f, i1_h7 = 0.0f, i1_h9 = 0.0f;
  float    i2_h2 = 0.0f, i2_h3 = 0.0f, i2_h5 = 0.0f, i2_h7 = 0.0f, i2_h9 = 0.0f;
  float    i3_h2 = 0.0f, i3_h3 = 0.0f, i3_h5 = 0.0f, i3_h7 = 0.0f, i3_h9 = 0.0f;
};

// Toàn bộ dữ liệu đo từ đồng hồ Selec MFM384-C-CE (Block 1–6)
struct Mfm384Telemetry {
  // Trạng thái sức khỏe & tự chẩn đoán
  bool           valid                   = false;  // False khi chưa đọc hoặc đang lỗi F11
  bool           comm_fault_f11          = false;  // True khi timeout/CRC fail > 3 chu kỳ liên tiếp
  uint8_t        consecutive_errors      = 0;
  ReadStatus     last_status             = ReadStatus::OK;
  EndiannessMode active_endianness       = EndiannessMode::CDAB;
  bool           endianness_locked       = false;
  uint16_t       endianness_switch_count = 0;
  uint32_t       last_block1_ms          = 0;

  // --- Block 1: Điện tức thời (0x00..0x38, 29 Float) ---
  float v1n = 0.0f, v2n = 0.0f, v3n = 0.0f, avg_vln = 0.0f;
  float v12 = 0.0f, v23 = 0.0f, v31 = 0.0f, avg_vll = 0.0f;
  float i1 = 0.0f, i2 = 0.0f, i3 = 0.0f, avg_i = 0.0f;
  float kw1 = 0.0f, kw2 = 0.0f, kw3 = 0.0f;
  float kva1 = 0.0f, kva2 = 0.0f, kva3 = 0.0f;
  float kvar1 = 0.0f, kvar2 = 0.0f, kvar3 = 0.0f;
  float total_kw = 0.0f, total_kva = 0.0f, total_kvar = 0.0f;
  float pf1 = 0.0f, pf2 = 0.0f, pf3 = 0.0f, avg_pf = 0.0f;
  float frequency = 0.0f;

  // --- Block 2: Trung tính & Sóng hài tổng THD (0x7A..0x8C, 10 Float) ---
  bool  block2_valid    = false;
  float neutral_current = 0.0f;
  float thd_v1n = 0.0f, thd_v2n = 0.0f, thd_v3n = 0.0f;
  float thd_v12 = 0.0f, thd_v23 = 0.0f, thd_v31 = 0.0f;
  float thd_i1 = 0.0f, thd_i2 = 0.0f, thd_i3 = 0.0f;

  // --- Block 3: Thứ tự pha (0x2BC, 1 Float) ---
  bool          block3_valid   = false;
  PhaseSequence phase_sequence = PhaseSequence::INVALID;

  // --- Block 4: Điện năng tổng tích lũy (0x3A..0x3E, 3 Float) ---
  bool  block4_valid    = false;
  float total_net_kwh   = 0.0f;
  float total_net_kvah  = 0.0f;
  float total_net_kvarh = 0.0f;

  // --- Block 5: Demand cực đại & Lịch sử vận hành (mở rộng) ---
  bool  block5_valid         = false;
  float max_kw_dmd           = 0.0f;
  float min_kw_dmd           = 0.0f;
  float max_kvar_dmd         = 0.0f;
  float min_kvar_dmd         = 0.0f;
  float max_kva_dmd          = 0.0f;
  float auxiliary_interrupt  = 0.0f;  // 0x50: Số lần mất nguồn phụ
  float run_hour             = 0.0f;  // 0x52: Tổng số giờ chạy có tải
  float max_i1_dmd           = 0.0f;
  float max_i2_dmd           = 0.0f;
  float max_i3_dmd           = 0.0f;
  float max_avg_i_dmd        = 0.0f;
  float existing_max_kw_dmd   = 0.0f;
  float existing_min_kw_dmd   = 0.0f;
  float existing_max_kvar_dmd = 0.0f;
  float existing_min_kvar_dmd = 0.0f;
  float existing_max_kva_dmd  = 0.0f;
  float existing_max_i1_dmd   = 0.0f;
  float existing_max_i2_dmd   = 0.0f;
  float existing_max_i3_dmd   = 0.0f;
  float existing_max_avg_i_dmd = 0.0f;

  // --- Block 6a: Điện năng từng pha Imp/Exp (0x54..0x62, tùy chọn) ---
  bool  block6_energy_valid = false;
  float kwh1_imp = 0.0f, kwh2_imp = 0.0f, kwh3_imp = 0.0f;
  float kwh1_exp = 0.0f, kwh2_exp = 0.0f, kwh3_exp = 0.0f;
  float total_kwh_imp = 0.0f, total_kwh_exp = 0.0f;

  // --- Block 6b: Ảnh chụp sóng hài riêng lẻ khi THD vượt ngưỡng ---
  Mfm384HarmonicSnapshot harmonics;
};

// Cấu hình lịch đọc & ngưỡng cho driver MFM384
struct Mfm384DriverConfig {
  uint8_t        slave_id               = 1;
  uint32_t       response_timeout_ms    = 350;
  uint8_t        f11_error_threshold    = 3;       // > 3 lỗi liên tiếp -> F11
  EndiannessMode endianness_mode        = EndiannessMode::AUTO;
  uint16_t       expected_ct_primary    = 50;      // Mặc định tủ lab 50/5
  uint16_t       expected_ct_secondary  = 5;
  uint16_t       harmonic_base_address  = 143;     // Có thể đổi sang 142 sau khi test thật
  bool           enable_block5          = true;    // Bật Demand + AuxInt + RunHour
  bool           enable_block6_energy   = true;    // Bật đọc kWh Imp/Exp từng pha (chu kỳ chậm)
  bool           enable_block6_harmonic = false;   // Tắt mặc định cho đến khi xác nhận offset 143/142
  uint32_t       block1_interval_ms     = 1500;    // 1-2s
  uint32_t       block2_interval_ms     = 3000;    // 2-5s
  uint32_t       block3_interval_ms     = 5000;    // 5s
  uint32_t       block4_interval_ms     = 20000;   // 15-30s
  uint32_t       block5_interval_ms     = 45000;   // 30-60s
  uint32_t       block6_energy_ms       = 60000;   // 60s
  uint32_t       block6_harmonic_ms     = 30000;   // Khi THD cao
  float          thd_i_trigger_pct      = 15.0f;   // Ngưỡng kích hoạt đọc sóng hài riêng lẻ
};

// Interface giao tiếp vật lý RS485 trừu tượng (giúp chạy được cả ESP32 và Unit Test native)
class IMfmTransport {
 public:
  virtual ~IMfmTransport() = default;
  virtual void     flushRx() = 0;
  virtual size_t   writeBytes(const uint8_t* data, size_t len) = 0;
  virtual size_t   readBytes(uint8_t* buffer, size_t expected_len, uint32_t timeout_ms) = 0;
};

#ifdef ARDUINO
// Triển khai giao tiếp RS485 tự đảo chiều (2 dây TX/RX) trên HardwareSerial ESP32
class ArduinoRs485Transport : public IMfmTransport {
 public:
  explicit ArduinoRs485Transport(HardwareSerial& serial) : serial_(serial) {}

  void begin(uint32_t baudrate, int8_t rx_pin, int8_t tx_pin) {
    serial_.begin(baudrate, SERIAL_8N1, rx_pin, tx_pin);
    serial_.setTimeout(50);
  }

  void flushRx() override {
    while (serial_.available() > 0) {
      (void)serial_.read();
    }
  }

  size_t writeBytes(const uint8_t* data, size_t len) override {
    size_t written = serial_.write(data, len);
    serial_.flush();  // Đợi truyền hết byte cuối để mạch tự đảo chiều RS485 kịp chuyển RX
    return written;
  }

  size_t readBytes(uint8_t* buffer, size_t expected_len, uint32_t timeout_ms) override;

 private:
  HardwareSerial& serial_;
};
#endif

/**
 * @class Mfm384Modbus
 * @brief Driver Modbus RTU CHỈ ĐỌC cho Selec MFM384-C-CE.
 */
class Mfm384Modbus {
 public:
  Mfm384Modbus(IMfmTransport& transport, const Mfm384DriverConfig& cfg = Mfm384DriverConfig{});

  // Đọc các Block riêng lẻ (chỉ dùng FC 0x03 hoặc FC 0x04)
  ReadStatus readBlock0Config();
  ReadStatus readBlock1Instant(uint32_t now_ms);
  ReadStatus readBlock2NeutralThd();
  ReadStatus readBlock3PhaseSeq();
  ReadStatus readBlock4Energy();
  ReadStatus readBlock5DemandHistory();
  ReadStatus readBlock6PhaseEnergy();
  ReadStatus readIndividualHarmonic(HarmonicChannel cp, uint8_t harmonic_no, float& out_value);
  ReadStatus readBlock6HarmonicsSnapshot(uint32_t now_ms);

  // Vòng lặp lập lịch không chặn luồng: gọi định kỳ từ Core 1, mỗi lần chỉ chạy tối đa 1 tác vụ đến hạn
  bool poll(uint32_t now_ms);

  // Cập nhật cấu hình linh hoạt (ví dụ đổi cờ bật Block 6 hoặc Slave ID)
  void setConfig(const Mfm384DriverConfig& cfg);
  const Mfm384DriverConfig& config() const { return cfg_; }

  // Truy xuất dữ liệu đo & cấu hình đã đọc
  const Mfm384Telemetry&  telemetry() const { return telemetry_; }
  const Mfm384ConfigInfo& meterConfig() const { return meter_cfg_; }

  // Các hàm tiện ích thuần (static) dùng cho kiểm thử và giải mã chuẩn
  static uint16_t computeCrc16(const uint8_t* data, size_t len);
  static float    decodeFloat32(uint16_t reg0, uint16_t reg1, EndiannessMode mode);
  static uint16_t computeHarmonicAddress(HarmonicChannel cp,
                                         uint8_t         harmonic_no,
                                         uint16_t        base_address = 143);
  static int32_t  scoreBlock1Endianness(const uint16_t raw_regs[58],
                                        EndiannessMode candidate,
                                        bool&          out_freq_valid);

 private:
  // Hàm gửi/nhận Modbus RTU CHỈ ĐỌC (chỉ chấp nhận fc == 0x03 hoặc fc == 0x04)
  ReadStatus readRegistersReadOnly(uint8_t   function_code,
                                   uint16_t  start_addr,
                                   uint16_t  reg_count,
                                   uint16_t* out_regs);

  void recordCommSuccess();
  void recordCommFailure(ReadStatus status);
  void evaluateAutoEndianness(const uint16_t raw_regs[58]);

  IMfmTransport&     transport_;
  Mfm384DriverConfig cfg_;
  Mfm384ConfigInfo   meter_cfg_;
  Mfm384Telemetry    telemetry_;

  bool     block0_done_            = false;
  uint8_t  endianness_mismatch_cnt_ = 0;
  uint32_t next_block1_ms_         = 0;
  uint32_t next_block2_ms_         = 0;
  uint32_t next_block3_ms_         = 0;
  uint32_t next_block4_ms_         = 0;
  uint32_t next_block5_ms_         = 0;
  uint32_t next_block6_energy_ms_  = 0;
  uint32_t next_block6_harm_ms_    = 0;
};

}  // namespace mfm
}  // namespace fsa
