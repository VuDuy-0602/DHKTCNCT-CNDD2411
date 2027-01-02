/**
 * ============================================================================
 * @file    test_mfm384.cpp
 * @brief   Bộ Unit Test tự động cho driver Selec MFM384-C-CE (chỉ đọc),
 *          Auto-Endianness (CDAB <-> ABCD), F11 và phân tích dự đoán sớm.
 * ============================================================================
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "drivers/mfm384_analytics.h"
#include "drivers/mfm384_modbus.h"

using namespace fsa::mfm;

namespace {

int g_tests_passed = 0;
int g_tests_failed = 0;

#define EXPECT_TRUE(cond)                                                            \
  do {                                                                               \
    if (!(cond)) {                                                                   \
      std::fprintf(stderr, "[FAIL] %s:%d: EXPECT_TRUE(%s)\n", __FILE__, __LINE__,  \
                   #cond);                                                           \
      g_tests_failed++;                                                              \
      return;                                                                        \
    }                                                                                \
  } while (0)

#define EXPECT_EQ(a, b)                                                              \
  do {                                                                               \
    if ((a) != (b)) {                                                                \
      std::fprintf(stderr, "[FAIL] %s:%d: EXPECT_EQ(%s, %s)\n", __FILE__, __LINE__,  \
                   #a, #b);                                                          \
      g_tests_failed++;                                                              \
      return;                                                                        \
    }                                                                                \
  } while (0)

#define EXPECT_NEAR(a, b, eps)                                                       \
  do {                                                                               \
    if (std::fabs((a) - (b)) > (eps)) {                                              \
      std::fprintf(stderr, "[FAIL] %s:%d: EXPECT_NEAR(%f, %f, %f)\n", __FILE__,      \
                   __LINE__, static_cast<double>(a), static_cast<double>(b),         \
                   static_cast<double>(eps));                                        \
      g_tests_failed++;                                                              \
      return;                                                                        \
    }                                                                                \
  } while (0)

// Mã hóa float32 thành 2 thanh ghi 16-bit theo chuẩn ABCD hoặc CDAB để mô phỏng đồng hồ thật
void encodeFloat32(float value, EndiannessMode mode, uint16_t& reg0, uint16_t& reg1) {
  uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  const uint16_t hi = static_cast<uint16_t>((bits >> 16U) & 0xFFFFU);
  const uint16_t lo = static_cast<uint16_t>(bits & 0xFFFFU);
  if (mode == EndiannessMode::ABCD) {
    reg0 = hi;
    reg1 = lo;
  } else {
    reg0 = lo;
    reg1 = hi;
  }
}

// Mô phỏng đồng hồ Selec MFM384-C-CE trên bus RS485
class MockMfm384Slave : public IMfmTransport {
 public:
  uint8_t        slave_id          = 1;
  EndiannessMode meter_endianness  = EndiannessMode::CDAB;
  bool           simulate_timeout  = false;
  bool           simulate_bad_crc  = false;
  bool           saw_write_command = false;

  std::map<uint16_t, uint16_t> holding_regs;
  std::map<uint16_t, float>    input_floats;
  std::map<uint16_t, uint16_t> raw_input_regs;  // Dành cho thanh ghi Hex như Serial No

  void setHolding(uint16_t addr, uint16_t val) { holding_regs[addr] = val; }
  void setInputFloat(uint16_t addr, float val) { input_floats[addr] = val; }
  void setRawInput(uint16_t addr, uint16_t val) { raw_input_regs[addr] = val; }

  void populateNormal3P4W() {
    // Block 0 (Holding Regs)
    setHolding(0x0001, 0);    // 3P4W
    setHolding(0x0002, 5);    // CT Secondary = 5A
    setHolding(0x0003, 50);   // CT Primary = 50A
    setHolding(0x0004, 350);  // PT Secondary
    setHolding(0x0005, 0);    // PT Primary HI
    setHolding(0x0006, 350);  // PT Primary LO
    setHolding(0x0046, (meter_endianness == EndiannessMode::ABCD) ? 1 : 0);
    setRawInput(0x02AC, 0x1234);
    setRawInput(0x02AD, 0x5678);

    // Block 1 (0x00..0x38)
    setInputFloat(0x00, 221.5f);
    setInputFloat(0x02, 220.2f);
    setInputFloat(0x04, 219.8f);
    setInputFloat(0x06, 220.5f);
    setInputFloat(0x08, 382.1f);
    setInputFloat(0x0A, 381.4f);
    setInputFloat(0x0C, 380.9f);
    setInputFloat(0x0E, 381.5f);
    setInputFloat(0x10, 10.2f);
    setInputFloat(0x12, 10.0f);
    setInputFloat(0x14, 9.8f);
    setInputFloat(0x16, 10.0f);
    setInputFloat(0x18, 2.15f);
    setInputFloat(0x1A, 2.10f);
    setInputFloat(0x1C, 2.05f);
    setInputFloat(0x1E, 2.26f);
    setInputFloat(0x20, 2.20f);
    setInputFloat(0x22, 2.15f);
    setInputFloat(0x24, 0.70f);
    setInputFloat(0x26, 0.68f);
    setInputFloat(0x28, 0.65f);
    setInputFloat(0x2A, 6.30f);
    setInputFloat(0x2C, 6.61f);
    setInputFloat(0x2E, 2.03f);
    setInputFloat(0x30, 0.95f);
    setInputFloat(0x32, 0.95f);
    setInputFloat(0x34, 0.95f);
    setInputFloat(0x36, 0.95f);
    setInputFloat(0x38, 50.02f);

    // Block 2 (0x7A..0x8C)
    setInputFloat(0x7A, 0.45f);
    setInputFloat(0x7C, 1.8f);
    setInputFloat(0x7E, 1.9f);
    setInputFloat(0x80, 1.7f);
    setInputFloat(0x82, 1.6f);
    setInputFloat(0x84, 1.5f);
    setInputFloat(0x86, 1.7f);
    setInputFloat(0x88, 6.2f);
    setInputFloat(0x8A, 5.9f);
    setInputFloat(0x8C, 6.5f);

    // Block 3 (0x2BC)
    setInputFloat(0x2BC, 2.0f);  // OK Clockwise

    // Block 4 (0x3A..0x3E)
    setInputFloat(0x3A, 1234.12f);
    setInputFloat(0x3C, 1300.50f);
    setInputFloat(0x3E, 410.25f);

    // Block 5 (Demand & History)
    setInputFloat(0x40, 8.5f);
    setInputFloat(0x42, 1.2f);
    setInputFloat(0x44, 2.8f);
    setInputFloat(0x46, 0.3f);
    setInputFloat(0x48, 9.0f);
    setInputFloat(0x50, 2.0f);    // Auxiliary Interrupt
    setInputFloat(0x52, 128.5f);  // Run hour
    setInputFloat(0x2B4, 14.5f);
    setInputFloat(0x2B6, 13.8f);
    setInputFloat(0x2B8, 13.2f);
    setInputFloat(0x2BA, 13.8f);
    setInputFloat(0x2BE, 6.4f);
    setInputFloat(0x2C0, 2.1f);
    setInputFloat(0x2C2, 2.1f);
    setInputFloat(0x2C4, 0.5f);
    setInputFloat(0x2C6, 6.8f);
    setInputFloat(0x2C8, 10.4f);
    setInputFloat(0x2CA, 10.1f);
    setInputFloat(0x2CC, 9.9f);
    setInputFloat(0x2CE, 10.1f);

    // Block 6a (Phase Energy Imp/Exp)
    setInputFloat(0x54, 410.0f);
    setInputFloat(0x56, 412.0f);
    setInputFloat(0x58, 412.12f);
    setInputFloat(0x5A, 0.0f);
    setInputFloat(0x5C, 0.0f);
    setInputFloat(0x5E, 0.0f);
    setInputFloat(0x60, 1234.12f);
    setInputFloat(0x62, 0.0f);
  }

  void flushRx() override { rx_buf_.clear(); }

  size_t writeBytes(const uint8_t* data, size_t len) override {
    rx_buf_.clear();
    if (len != 8U || simulate_timeout) {
      return len;
    }

    const uint8_t  id    = data[0];
    const uint8_t  fc    = data[1];
    const uint16_t start = (static_cast<uint16_t>(data[2]) << 8U) | data[3];
    const uint16_t count = (static_cast<uint16_t>(data[4]) << 8U) | data[5];

    // Kiểm tra nghiêm ngặt Zero Actuation: phát hiện nếu có bất kỳ lệnh ghi nào
    if (fc != 0x03U && fc != 0x04U) {
      saw_write_command = true;
      return len;
    }
    if (id != slave_id) {
      return len;
    }

    // Kiểm tra CRC yêu cầu
    const uint16_t calc_crc = Mfm384Modbus::computeCrc16(data, 6);
    const uint16_t recv_crc = static_cast<uint16_t>(data[6]) |
                              (static_cast<uint16_t>(data[7]) << 8U);
    if (calc_crc != recv_crc) {
      return len;
    }

    rx_buf_.push_back(id);
    rx_buf_.push_back(fc);
    rx_buf_.push_back(static_cast<uint8_t>(count * 2U));

    if (fc == 0x03U) {
      for (uint16_t i = 0; i < count; ++i) {
        const uint16_t val = holding_regs.count(start + i) ? holding_regs[start + i] : 0U;
        rx_buf_.push_back(static_cast<uint8_t>((val >> 8U) & 0xFFU));
        rx_buf_.push_back(static_cast<uint8_t>(val & 0xFFU));
      }
    } else {
      // FC 0x04 Input Registers
      for (uint16_t i = 0; i < count;) {
        const uint16_t addr = static_cast<uint16_t>(start + i);
        if (raw_input_regs.count(addr)) {
          const uint16_t val = raw_input_regs[addr];
          rx_buf_.push_back(static_cast<uint8_t>((val >> 8U) & 0xFFU));
          rx_buf_.push_back(static_cast<uint8_t>(val & 0xFFU));
          ++i;
        } else if ((i + 1U) < count) {
          const float fval = input_floats.count(addr) ? input_floats[addr] : 0.0f;
          uint16_t    r0 = 0, r1 = 0;
          encodeFloat32(fval, meter_endianness, r0, r1);
          rx_buf_.push_back(static_cast<uint8_t>((r0 >> 8U) & 0xFFU));
          rx_buf_.push_back(static_cast<uint8_t>(r0 & 0xFFU));
          rx_buf_.push_back(static_cast<uint8_t>((r1 >> 8U) & 0xFFU));
          rx_buf_.push_back(static_cast<uint8_t>(r1 & 0xFFU));
          i += 2U;
        } else {
          rx_buf_.push_back(0);
          rx_buf_.push_back(0);
          ++i;
        }
      }
    }

    uint16_t crc = Mfm384Modbus::computeCrc16(rx_buf_.data(), rx_buf_.size());
    if (simulate_bad_crc) {
      crc ^= 0x00FFU;
    }
    rx_buf_.push_back(static_cast<uint8_t>(crc & 0xFFU));
    rx_buf_.push_back(static_cast<uint8_t>((crc >> 8U) & 0xFFU));
    return len;
  }

  size_t readBytes(uint8_t* buffer, size_t expected_len, uint32_t /*timeout_ms*/) override {
    const size_t n = (rx_buf_.size() < expected_len) ? rx_buf_.size() : expected_len;
    if (n > 0) {
      std::memcpy(buffer, rx_buf_.data(), n);
    }
    return n;
  }

 private:
  std::vector<uint8_t> rx_buf_;
};

// ---------------------------------------------------------------------------
// Test 1: Giải mã IEEE-754 chuẩn ví dụ datasheet (1234.12 = 0x449A43D7)
// ---------------------------------------------------------------------------
void test_ieee754_datasheet_example() {
  const float abcd = Mfm384Modbus::decodeFloat32(0x449A, 0x43D7, EndiannessMode::ABCD);
  const float cdab = Mfm384Modbus::decodeFloat32(0x43D7, 0x449A, EndiannessMode::CDAB);
  EXPECT_NEAR(abcd, 1234.12f, 0.005f);
  EXPECT_NEAR(cdab, 1234.12f, 0.005f);

  // Kiểm tra công thức địa chỉ sóng hài riêng lẻ (ví dụ datasheet: H14 của V31 = 467)
  EXPECT_EQ(Mfm384Modbus::computeHarmonicAddress(HarmonicChannel::V31, 14, 143), 467U);
  EXPECT_EQ(Mfm384Modbus::computeHarmonicAddress(HarmonicChannel::V1N, 1, 143), 0U);
  EXPECT_EQ(Mfm384Modbus::computeHarmonicAddress(HarmonicChannel::I3, 32, 143), 0U);
  g_tests_passed++;
}

// ---------------------------------------------------------------------------
// Test 2: Tự động nhận diện & chuyển đổi nóng CDAB <-> ABCD không cần chỉnh tay
// ---------------------------------------------------------------------------
void test_auto_endianness_detection_and_hot_switch() {
  MockMfm384Slave slave;
  // Khởi đầu đồng hồ phát ABCD (trái với mặc định khởi đầu CDAB của driver)
  slave.meter_endianness = EndiannessMode::ABCD;
  slave.populateNormal3P4W();

  Mfm384DriverConfig cfg{};
  cfg.endianness_mode = EndiannessMode::AUTO;
  Mfm384Modbus drv(slave, cfg);

  // Đọc ngay Block 1 (kể cả khi chưa đọc Block 0!) -> phải tự nhận diện sang ABCD ngay lập tức
  EXPECT_EQ(drv.readBlock1Instant(1000), ReadStatus::OK);
  EXPECT_EQ(drv.telemetry().active_endianness, EndiannessMode::ABCD);
  EXPECT_TRUE(drv.telemetry().endianness_locked);
  EXPECT_EQ(drv.telemetry().endianness_switch_count, 1U);
  EXPECT_NEAR(drv.telemetry().frequency, 50.02f, 0.01f);
  EXPECT_NEAR(drv.telemetry().v1n, 221.5f, 0.05f);

  // Giả lập đổi đồng hồ khác chạy CDAB:
  // Chu kỳ 1 & 2: chưa chuyển ngay (hysteresis chống nhấp nháy)
  slave.meter_endianness = EndiannessMode::CDAB;
  EXPECT_EQ(drv.readBlock1Instant(2500), ReadStatus::OK);
  EXPECT_EQ(drv.telemetry().active_endianness, EndiannessMode::ABCD);
  EXPECT_EQ(drv.readBlock1Instant(4000), ReadStatus::OK);
  EXPECT_EQ(drv.telemetry().active_endianness, EndiannessMode::ABCD);

  // Chu kỳ 3 liên tiếp xác nhận -> tự động chuyển sang CDAB và giải mã chuẩn ngay lập tức
  EXPECT_EQ(drv.readBlock1Instant(5500), ReadStatus::OK);
  EXPECT_EQ(drv.telemetry().active_endianness, EndiannessMode::CDAB);
  EXPECT_EQ(drv.telemetry().endianness_switch_count, 2U);
  EXPECT_NEAR(drv.telemetry().frequency, 50.02f, 0.01f);
  EXPECT_NEAR(drv.telemetry().v1n, 221.5f, 0.05f);
  EXPECT_TRUE(!slave.saw_write_command);
  g_tests_passed++;
}

// ---------------------------------------------------------------------------
// Test 3: Đọc đủ Block 0-6, xác minh CT 50/5 & không có lệnh ghi nào
// ---------------------------------------------------------------------------
void test_all_blocks_and_ct_check() {
  MockMfm384Slave slave;
  slave.meter_endianness = EndiannessMode::CDAB;
  slave.populateNormal3P4W();

  // Giả lập thêm sóng hài riêng lẻ bậc 3 dòng I1
  const uint16_t h3_i1_addr = Mfm384Modbus::computeHarmonicAddress(HarmonicChannel::I1, 3, 143);
  slave.setInputFloat(h3_i1_addr, 12.4f);

  Mfm384DriverConfig cfg{};
  cfg.expected_ct_primary    = 50;
  cfg.expected_ct_secondary  = 5;
  cfg.enable_block5          = true;
  cfg.enable_block6_energy   = true;
  cfg.enable_block6_harmonic = true;

  Mfm384Modbus drv(slave, cfg);

  EXPECT_EQ(drv.readBlock0Config(), ReadStatus::OK);
  EXPECT_TRUE(drv.meterConfig().valid);
  EXPECT_EQ(drv.meterConfig().ct_primary, 50U);
  EXPECT_EQ(drv.meterConfig().ct_secondary, 5U);
  EXPECT_TRUE(!drv.meterConfig().ct_mismatch_warn);
  EXPECT_EQ(drv.meterConfig().serial_no_hex, 0x12345678U);

  EXPECT_EQ(drv.readBlock1Instant(1000), ReadStatus::OK);
  EXPECT_EQ(drv.readBlock2NeutralThd(), ReadStatus::OK);
  EXPECT_EQ(drv.readBlock3PhaseSeq(), ReadStatus::OK);
  EXPECT_EQ(drv.readBlock4Energy(), ReadStatus::OK);
  EXPECT_EQ(drv.readBlock5DemandHistory(), ReadStatus::OK);
  EXPECT_EQ(drv.readBlock6PhaseEnergy(), ReadStatus::OK);

  float h3_val = 0.0f;
  EXPECT_EQ(drv.readIndividualHarmonic(HarmonicChannel::I1, 3, h3_val), ReadStatus::OK);
  EXPECT_NEAR(h3_val, 12.4f, 0.01f);

  EXPECT_EQ(drv.telemetry().phase_sequence, PhaseSequence::CLOCKWISE_OK);
  EXPECT_NEAR(drv.telemetry().total_net_kwh, 1234.12f, 0.05f);
  EXPECT_NEAR(drv.telemetry().auxiliary_interrupt, 2.0f, 0.01f);
  EXPECT_NEAR(drv.telemetry().run_hour, 128.5f, 0.01f);
  EXPECT_NEAR(drv.telemetry().existing_max_i1_dmd, 10.4f, 0.01f);
  EXPECT_TRUE(!slave.saw_write_command);

  // Thử đồng hồ cài nhầm CT 100/5 thay vì 50/5 -> phải bật cảnh báo ct_mismatch_warn
  slave.setHolding(0x0003, 100);
  EXPECT_EQ(drv.readBlock0Config(), ReadStatus::OK);
  EXPECT_TRUE(drv.meterConfig().ct_mismatch_warn);
  g_tests_passed++;
}

// ---------------------------------------------------------------------------
// Test 4: Luật F11 (timeout > 3 chu kỳ khóa báo đỏ giả) và tự khôi phục
// ---------------------------------------------------------------------------
void test_f11_comm_timeout_locks_false_alarm() {
  MockMfm384Slave slave;
  slave.populateNormal3P4W();
  // Đặt trạng thái đang có lỗi mất trung tính trước khi rút dây RS485
  slave.setInputFloat(0x00, 265.0f);
  slave.setInputFloat(0x04, 175.0f);

  Mfm384Modbus   drv(slave);
  Mfm384Analyzer analyzer;

  EXPECT_EQ(drv.readBlock1Instant(1000), ReadStatus::OK);
  auto before = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_EQ(before.overall_status, AlertStatus::RED_FAULT);
  EXPECT_TRUE(before.f01_open_neutral_fault);

  // Rút dây RS485 (timeout 4 lần liên tiếp > ngưỡng 3)
  slave.simulate_timeout = true;
  for (int i = 0; i < 3; ++i) {
    EXPECT_EQ(drv.readBlock1Instant(2000 + i * 1000), ReadStatus::TIMEOUT);
    EXPECT_TRUE(!drv.telemetry().comm_fault_f11);
  }
  EXPECT_EQ(drv.readBlock1Instant(5000), ReadStatus::TIMEOUT);
  EXPECT_TRUE(drv.telemetry().comm_fault_f11);
  EXPECT_TRUE(!drv.telemetry().valid);

  // Khi F11 bật -> phải chuyển sang GRAY_SENSOR và KHÓA cờ F01 (không báo đỏ giả)
  auto during_f11 = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_EQ(during_f11.overall_status, AlertStatus::GRAY_SENSOR);
  EXPECT_TRUE(during_f11.f11_comm_fault);
  EXPECT_TRUE(!during_f11.f01_open_neutral_fault);

  // Cắm lại dây RS485 với lưới bình thường -> tự hồi phục về GREEN
  slave.simulate_timeout = false;
  slave.populateNormal3P4W();
  EXPECT_EQ(drv.readBlock1Instant(7000), ReadStatus::OK);
  EXPECT_TRUE(!drv.telemetry().comm_fault_f11);
  auto recovered = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_EQ(recovered.overall_status, AlertStatus::GREEN);
  g_tests_passed++;
}

// ---------------------------------------------------------------------------
// Test 5: Bộ phân tích dự đoán sớm (F01, F02, F03, I_N, ngược CT, THD, AuxInt, 3P3W)
// ---------------------------------------------------------------------------
void test_predictive_analytics_matrix() {
  MockMfm384Slave slave;
  slave.populateNormal3P4W();
  Mfm384Modbus drv(slave);
  drv.readBlock0Config();
  drv.readBlock1Instant(1000);
  drv.readBlock2NeutralThd();
  drv.readBlock3PhaseSeq();
  drv.readBlock5DemandHistory();

  MfmAnalyticsConfig an_cfg{};
  an_cfg.rated_current_a = 0.0f;  // Chưa cài I_đm
  Mfm384Analyzer analyzer(an_cfg);

  // 5a. Bình thường -> GREEN, không báo F03 khi rated_current_a == 0
  auto res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_EQ(res.overall_status, AlertStatus::GREEN);
  EXPECT_TRUE(!res.f03_overload_predict);
  EXPECT_TRUE(res.tinyml_features.valid);

  // 5b. F01 Dự đoán sớm lỏng dây N (lệch pha > 5% khi áp dây vẫn ~380V)
  slave.setInputFloat(0x00, 236.0f);
  slave.setInputFloat(0x02, 220.0f);
  slave.setInputFloat(0x04, 204.0f);
  drv.readBlock1Instant(2000);
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(res.f01_open_neutral_predict);
  EXPECT_TRUE(!res.f01_open_neutral_fault);
  EXPECT_EQ(res.overall_status, AlertStatus::RED_PREDICT);

  // 5c. F02 Ngược thứ tự pha
  slave.populateNormal3P4W();
  slave.setInputFloat(0x2BC, 1.0f);
  drv.readBlock1Instant(3000);
  drv.readBlock3PhaseSeq();
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(res.f02_phase_reverse_fault);
  EXPECT_EQ(res.overall_status, AlertStatus::RED_FAULT);

  // 5d. F03 Dự đoán quá tải (85%) & Sự cố quá tải (105%) khi đã cấu hình I_đm = 40A
  slave.populateNormal3P4W();
  slave.setInputFloat(0x2C8, 35.0f);  // Existing MAX I1 Demand = 35A (87.5% của 40A)
  drv.readBlock1Instant(4000);
  drv.readBlock3PhaseSeq();
  drv.readBlock5DemandHistory();
  an_cfg.rated_current_a = 40.0f;
  analyzer.setConfig(an_cfg);
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(res.f03_overload_predict);
  EXPECT_TRUE(!res.f03_overload_fault);

  slave.setInputFloat(0x10, 42.0f);  // I1 tức thời = 42A (105%)
  drv.readBlock1Instant(5000);
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(res.f03_overload_fault);

  // 5e. Quá tải dây trung tính (I_N cao do sóng hài bậc 3n) + Đấu ngược CT pha 2 + THD I cao + AuxInt tăng
  slave.populateNormal3P4W();
  slave.setInputFloat(0x7A, 9.2f);   // I_N = 9.2A (> 80% I_max = 10.2A)
  slave.setInputFloat(0x1A, -1.8f);  // kW2 âm -> nghi đấu ngược CT pha 2
  slave.setInputFloat(0x88, 24.5f);  // THD I1 = 24.5% -> dự đoán F05
  slave.setInputFloat(0x50, 3.0f);   // Auxiliary Interrupt tăng từ 2 -> 3
  drv.readBlock1Instant(6000);
  drv.readBlock2NeutralThd();
  drv.readBlock5DemandHistory();
  an_cfg.rated_current_a = 0.0f;
  analyzer.setConfig(an_cfg);
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(res.neutral_overload_predict);
  EXPECT_EQ(res.reverse_ct_suspect_mask, 0x02U);
  EXPECT_TRUE(res.f05_thd_i_predict);
  EXPECT_TRUE(res.aux_interrupt_increased);
  EXPECT_EQ(res.overall_status, AlertStatus::RED_PREDICT);

  // 5f. Chế độ 3P3W: không được báo F01 mất trung tính giả
  slave.populateNormal3P4W();
  slave.setHolding(0x0001, 1);  // 3P3W
  slave.setInputFloat(0x00, 0.0f);
  slave.setInputFloat(0x02, 0.0f);
  slave.setInputFloat(0x04, 0.0f);
  slave.setInputFloat(0x06, 0.0f);
  drv.readBlock0Config();
  drv.readBlock1Instant(7000);
  drv.readBlock2NeutralThd();
  res = analyzer.analyze(drv.telemetry(), drv.meterConfig());
  EXPECT_TRUE(!res.f01_open_neutral_fault);
  EXPECT_TRUE(!res.f01_open_neutral_predict);
  EXPECT_EQ(res.overall_status, AlertStatus::GREEN);
  g_tests_passed++;
}

}  // namespace

int main() {
  test_ieee754_datasheet_example();
  test_auto_endianness_detection_and_hot_switch();
  test_all_blocks_and_ct_check();
  test_f11_comm_timeout_locks_false_alarm();
  test_predictive_analytics_matrix();

  std::printf("\n=== KET QUA UNIT TEST MFM384: %d PASS, %d FAIL ===\n",
              g_tests_passed, g_tests_failed);
  return (g_tests_failed == 0) ? 0 : 1;
}
