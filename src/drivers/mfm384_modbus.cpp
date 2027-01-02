/**
 * ============================================================================
 * @file    mfm384_modbus.cpp
 * @brief   Triển khai driver Modbus RTU CHỈ ĐỌC (FC 0x04 & FC 0x03) cho
 *          đồng hồ năng lượng Selec MFM384-C-CE.
 * ============================================================================
 */
#include "drivers/mfm384_modbus.h"

#include <cmath>
#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace fsa {
namespace mfm {

namespace {

// Chỉ cho phép duy nhất 2 mã hàm CHỈ ĐỌC theo quy tắc Zero Actuation
constexpr uint8_t FC_READ_HOLDING_REGISTERS = 0x03;
constexpr uint8_t FC_READ_INPUT_REGISTERS   = 0x04;

// Số lần không khớp liên tiếp trước khi tự động chuyển đổi Endianness (chống nhấp nháy)
constexpr uint8_t ENDIANNESS_SWITCH_HYSTERESIS = 3;

// Kiểm tra giá trị float có phải số vật lý sạch (tránh NaN/Inf/subnormal rác khi sai Endianness)
inline bool isCleanFloat(float value, float min_val, float max_val, float min_nonzero_abs) {
  if (!std::isfinite(value)) {
    return false;
  }
  if (value < min_val || value > max_val) {
    return false;
  }
  const float abs_v = std::fabs(value);
  if (abs_v > 0.0f && abs_v < min_nonzero_abs) {
    return false;
  }
  return true;
}

inline EndiannessMode oppositeEndianness(EndiannessMode mode) {
  return (mode == EndiannessMode::CDAB) ? EndiannessMode::ABCD : EndiannessMode::CDAB;
}

}  // namespace

#ifdef ARDUINO
size_t ArduinoRs485Transport::readBytes(uint8_t* buffer, size_t expected_len, uint32_t timeout_ms) {
  const uint32_t start_ms = millis();
  size_t         received = 0;

  while (received < expected_len) {
    while (serial_.available() > 0 && received < expected_len) {
      buffer[received++] = static_cast<uint8_t>(serial_.read());
    }
    if (received >= expected_len) {
      break;
    }
    if ((millis() - start_ms) >= timeout_ms) {
      break;
    }
    // Nhường CPU ngắn (1ms) để không kích hoạt Task Watchdog khi chờ frame RS485
    delay(1);
  }
  return received;
}
#endif

Mfm384Modbus::Mfm384Modbus(IMfmTransport& transport, const Mfm384DriverConfig& cfg)
    : transport_(transport), cfg_(cfg) {
  if (cfg_.endianness_mode == EndiannessMode::ABCD) {
    telemetry_.active_endianness = EndiannessMode::ABCD;
    telemetry_.endianness_locked = true;
  } else if (cfg_.endianness_mode == EndiannessMode::CDAB) {
    telemetry_.active_endianness = EndiannessMode::CDAB;
    telemetry_.endianness_locked = true;
  } else {
    // Chế độ AUTO: bắt đầu bằng CDAB (LSBF khuyến nghị trong 03-endianness.md) và tự kiểm chứng
    telemetry_.active_endianness = EndiannessMode::CDAB;
    telemetry_.endianness_locked = false;
  }
}

void Mfm384Modbus::setConfig(const Mfm384DriverConfig& cfg) {
  cfg_ = cfg;
  if (cfg_.endianness_mode == EndiannessMode::ABCD) {
    telemetry_.active_endianness = EndiannessMode::ABCD;
    telemetry_.endianness_locked = true;
    endianness_mismatch_cnt_     = 0;
  } else if (cfg_.endianness_mode == EndiannessMode::CDAB) {
    telemetry_.active_endianness = EndiannessMode::CDAB;
    telemetry_.endianness_locked = true;
    endianness_mismatch_cnt_     = 0;
  } else {
    telemetry_.endianness_locked = false;
    endianness_mismatch_cnt_     = 0;
  }
}

uint16_t Mfm384Modbus::computeCrc16(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint16_t>(data[i]);
    for (uint8_t bit = 0; bit < 8; ++bit) {
      if ((crc & 0x0001U) != 0U) {
        crc = static_cast<uint16_t>((crc >> 1U) ^ 0xA001U);
      } else {
        crc = static_cast<uint16_t>(crc >> 1U);
      }
    }
  }
  return crc;
}

float Mfm384Modbus::decodeFloat32(uint16_t reg0, uint16_t reg1, EndiannessMode mode) {
  uint32_t raw_bits = 0;
  if (mode == EndiannessMode::ABCD) {
    // Big Endian (A-B-C-D): reg0 là word cao (AB), reg1 là word thấp (CD)
    raw_bits = (static_cast<uint32_t>(reg0) << 16U) | static_cast<uint32_t>(reg1);
  } else {
    // Mid Little Endian (C-D-A-B / LSBF): reg0 là word thấp (CD), reg1 là word cao (AB)
    raw_bits = (static_cast<uint32_t>(reg1) << 16U) | static_cast<uint32_t>(reg0);
  }
  float value = 0.0f;
  std::memcpy(&value, &raw_bits, sizeof(value));
  return value;
}

uint16_t Mfm384Modbus::computeHarmonicAddress(HarmonicChannel cp,
                                              uint8_t         harmonic_no,
                                              uint16_t        base_address) {
  if (harmonic_no < 2 || harmonic_no > 31) {
    return 0;
  }
  return static_cast<uint16_t>(base_address + ((harmonic_no - 2U) * 2U) +
                               (60U * static_cast<uint16_t>(cp)));
}

int32_t Mfm384Modbus::scoreBlock1Endianness(const uint16_t raw_regs[58],
                                            EndiannessMode candidate,
                                            bool&          out_freq_valid) {
  int32_t score = 0;

  // 1. Tiêu chí vàng: thanh ghi Frequency (0x38, float index 28 -> raw[56], raw[57])
  const float freq = decodeFloat32(raw_regs[56], raw_regs[57], candidate);
  out_freq_valid   = std::isfinite(freq) && (freq >= 45.0f) && (freq <= 65.0f);
  if (out_freq_valid) {
    score += 100;
    // Ưu tiên cao hơn nếu nằm sát tần số lưới chuẩn 50 Hz hoặc 60 Hz
    if (std::fabs(freq - 50.0f) <= 2.5f || std::fabs(freq - 60.0f) <= 2.5f) {
      score += 20;
    }
  } else if (!std::isfinite(freq) || freq < -0.1f || freq > 100.0f ||
             (std::fabs(freq) > 0.0f && std::fabs(freq) < 0.1f)) {
    score -= 40;
  }

  // 2. Kiểm chứng phụ: Điện áp pha V1N..Avg VLN (index 0..3)
  for (size_t idx = 0; idx < 4; ++idx) {
    const float vln = decodeFloat32(raw_regs[idx * 2], raw_regs[idx * 2 + 1], candidate);
    if (isCleanFloat(vln, 0.0f, 400.0f, 0.5f)) {
      score += (vln > 0.0f) ? 6 : 1;
    } else {
      score -= 15;
    }
  }

  // 3. Kiểm chứng phụ: Điện áp dây V12..Avg VLL (index 4..7)
  for (size_t idx = 4; idx < 8; ++idx) {
    const float vll = decodeFloat32(raw_regs[idx * 2], raw_regs[idx * 2 + 1], candidate);
    if (isCleanFloat(vll, 0.0f, 650.0f, 0.5f)) {
      score += (vll > 0.0f) ? 6 : 1;
    } else {
      score -= 15;
    }
  }

  // 4. Kiểm chứng phụ: Dòng điện I1..Avg I (index 8..11)
  for (size_t idx = 8; idx < 12; ++idx) {
    const float curr = decodeFloat32(raw_regs[idx * 2], raw_regs[idx * 2 + 1], candidate);
    if (isCleanFloat(curr, 0.0f, 20000.0f, 0.001f)) {
      score += (curr > 0.0f) ? 4 : 1;
    } else {
      score -= 15;
    }
  }

  // 5. Kiểm chứng phụ: Hệ số công suất PF1..Avg PF (index 24..27)
  for (size_t idx = 24; idx < 28; ++idx) {
    const float pf = decodeFloat32(raw_regs[idx * 2], raw_regs[idx * 2 + 1], candidate);
    if (isCleanFloat(pf, -1.05f, 1.05f, 0.001f)) {
      score += (pf != 0.0f) ? 4 : 1;
    } else {
      score -= 15;
    }
  }

  return score;
}

void Mfm384Modbus::evaluateAutoEndianness(const uint16_t raw_regs[58]) {
  if (cfg_.endianness_mode != EndiannessMode::AUTO) {
    return;
  }

  bool          freq_cdab_ok = false;
  bool          freq_abcd_ok = false;
  const int32_t score_cdab   = scoreBlock1Endianness(raw_regs, EndiannessMode::CDAB, freq_cdab_ok);
  const int32_t score_abcd   = scoreBlock1Endianness(raw_regs, EndiannessMode::ABCD, freq_abcd_ok);

  const EndiannessMode active      = telemetry_.active_endianness;
  const EndiannessMode other       = oppositeEndianness(active);
  const bool           active_freq = (active == EndiannessMode::CDAB) ? freq_cdab_ok : freq_abcd_ok;
  const bool           other_freq  = (other == EndiannessMode::CDAB) ? freq_cdab_ok : freq_abcd_ok;
  const int32_t        active_scr  = (active == EndiannessMode::CDAB) ? score_cdab : score_abcd;
  const int32_t        other_scr   = (other == EndiannessMode::CDAB) ? score_cdab : score_abcd;

  if (!telemetry_.endianness_locked) {
    // Giai đoạn khởi động: chốt ngay nếu 1 phía cho Frequency hợp lệ hoặc điểm vượt trội rõ rệt
    if (active_freq && !other_freq) {
      telemetry_.endianness_locked = true;
      endianness_mismatch_cnt_     = 0;
    } else if (other_freq && !active_freq) {
      telemetry_.active_endianness = other;
      telemetry_.endianness_locked = true;
      telemetry_.endianness_switch_count++;
      endianness_mismatch_cnt_ = 0;
    } else if (other_scr >= (active_scr + 20)) {
      // Trường hợp tủ đang mất áp (Frequency = 0) nhưng điện áp/PF chỉ sạch ở chế độ kia
      telemetry_.active_endianness = other;
      telemetry_.endianness_switch_count++;
      endianness_mismatch_cnt_ = 0;
    }
    return;
  }

  // Đã khóa mềm: chỉ tự động chuyển khi chế độ còn lại vượt trội liên tiếp >= 3 chu kỳ
  const bool other_clearly_better =
      (other_freq && !active_freq) || (other_scr >= (active_scr + 30));

  if (other_clearly_better) {
    if (endianness_mismatch_cnt_ < 255U) {
      endianness_mismatch_cnt_++;
    }
    if (endianness_mismatch_cnt_ >= ENDIANNESS_SWITCH_HYSTERESIS) {
      telemetry_.active_endianness = other;
      telemetry_.endianness_switch_count++;
      endianness_mismatch_cnt_ = 0;
    }
  } else {
    endianness_mismatch_cnt_ = 0;
  }
}

ReadStatus Mfm384Modbus::readRegistersReadOnly(uint8_t   function_code,
                                               uint16_t  start_addr,
                                               uint16_t  reg_count,
                                               uint16_t* out_regs) {
  // Bảo vệ cứng ở runtime: chỉ chấp nhận FC 0x03 hoặc FC 0x04
  if ((function_code != FC_READ_HOLDING_REGISTERS && function_code != FC_READ_INPUT_REGISTERS) ||
      reg_count == 0 || reg_count > 64 || out_regs == nullptr) {
    return ReadStatus::INVALID_ARG;
  }

  uint8_t req[8];
  req[0] = cfg_.slave_id;
  req[1] = function_code;
  req[2] = static_cast<uint8_t>((start_addr >> 8U) & 0xFFU);
  req[3] = static_cast<uint8_t>(start_addr & 0xFFU);
  req[4] = static_cast<uint8_t>((reg_count >> 8U) & 0xFFU);
  req[5] = static_cast<uint8_t>(reg_count & 0xFFU);
  const uint16_t req_crc = computeCrc16(req, 6);
  req[6] = static_cast<uint8_t>(req_crc & 0xFFU);         // CRC Low
  req[7] = static_cast<uint8_t>((req_crc >> 8U) & 0xFFU); // CRC High

  transport_.flushRx();
  if (transport_.writeBytes(req, sizeof(req)) != sizeof(req)) {
    return ReadStatus::TIMEOUT;
  }

  // Độ dài phản hồi hợp lệ: [SlaveID][FC][ByteCount][Data: 2*N][CRCL][CRCH]
  const size_t expected_len = 5U + (static_cast<size_t>(reg_count) * 2U);
  uint8_t      resp[140];
  if (expected_len > sizeof(resp)) {
    return ReadStatus::INVALID_ARG;
  }

  const size_t rx_len = transport_.readBytes(resp, expected_len, cfg_.response_timeout_ms);
  if (rx_len < 5U) {
    return ReadStatus::TIMEOUT;
  }

  // Kiểm tra Exception Response (5 byte: [SlaveID][FC|0x80][ErrCode][CRCL][CRCH])
  if (resp[0] == cfg_.slave_id && resp[1] == static_cast<uint8_t>(function_code | 0x80U)) {
    const uint16_t calc_crc = computeCrc16(resp, 3);
    const uint16_t recv_crc = static_cast<uint16_t>(resp[3]) |
                              (static_cast<uint16_t>(resp[4]) << 8U);
    return (calc_crc == recv_crc) ? ReadStatus::EXCEPTION_RESPONSE : ReadStatus::CRC_ERROR;
  }

  if (rx_len != expected_len) {
    return ReadStatus::TIMEOUT;
  }

  if (resp[0] != cfg_.slave_id || resp[1] != function_code ||
      resp[2] != static_cast<uint8_t>(reg_count * 2U)) {
    return ReadStatus::INVALID_FRAME;
  }

  const uint16_t calc_crc = computeCrc16(resp, expected_len - 2U);
  const uint16_t recv_crc = static_cast<uint16_t>(resp[expected_len - 2U]) |
                            (static_cast<uint16_t>(resp[expected_len - 1U]) << 8U);
  if (calc_crc != recv_crc) {
    return ReadStatus::CRC_ERROR;
  }

  for (uint16_t i = 0; i < reg_count; ++i) {
    const size_t offset = 3U + (static_cast<size_t>(i) * 2U);
    out_regs[i]         = (static_cast<uint16_t>(resp[offset]) << 8U) |
                          static_cast<uint16_t>(resp[offset + 1U]);
  }
  return ReadStatus::OK;
}

void Mfm384Modbus::recordCommSuccess() {
  const bool was_f11            = telemetry_.comm_fault_f11;
  telemetry_.consecutive_errors = 0;
  telemetry_.comm_fault_f11     = false;
  telemetry_.last_status        = ReadStatus::OK;
  if (was_f11) {
    // Khôi phục sau mất RS485 -> cho phép đọc lại Block 0 kiểm tra cấu hình đồng hồ
    block0_done_ = false;
  }
}

void Mfm384Modbus::recordCommFailure(ReadStatus status) {
  telemetry_.last_status = status;
  if (telemetry_.consecutive_errors < 255U) {
    telemetry_.consecutive_errors++;
  }
  // Luật F11: timeout/lỗi > 3 chu kỳ liên tiếp -> bật cờ F11 & vô hiệu hóa dữ liệu cũ
  if (telemetry_.consecutive_errors > cfg_.f11_error_threshold) {
    telemetry_.comm_fault_f11 = true;
    telemetry_.valid          = false;
  }
}

ReadStatus Mfm384Modbus::readBlock0Config() {
  uint16_t regs[6] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_HOLDING_REGISTERS, 0x0001, 6, regs);
  if (st != ReadStatus::OK) {
    // Một số thiết bị có thể không trả lời Holding Regs; chỉ ghi nhận lỗi nếu là timeout/CRC
    if (st == ReadStatus::TIMEOUT || st == ReadStatus::CRC_ERROR) {
      recordCommFailure(st);
    }
    return st;
  }

  recordCommSuccess();
  meter_cfg_.valid = true;
  meter_cfg_.network_type =
      (regs[0] <= 4U) ? static_cast<NetworkType>(regs[0]) : NetworkType::NET_UNKNOWN;
  meter_cfg_.ct_secondary = regs[1];
  meter_cfg_.ct_primary   = regs[2];
  meter_cfg_.pt_secondary = regs[3];
  meter_cfg_.pt_primary   = (static_cast<uint32_t>(regs[4]) << 16U) |
                            static_cast<uint32_t>(regs[5]);

  meter_cfg_.ct_mismatch_warn =
      (cfg_.expected_ct_primary > 0 && meter_cfg_.ct_primary != cfg_.expected_ct_primary) ||
      (cfg_.expected_ct_secondary > 0 && meter_cfg_.ct_secondary != cfg_.expected_ct_secondary);

  // Đọc gợi ý Endianness từ 40070 (0x46) — chỉ dùng làm gợi ý khởi đầu khi chưa khóa
  uint16_t end_reg = 0;
  if (readRegistersReadOnly(FC_READ_HOLDING_REGISTERS, 0x0046, 1, &end_reg) == ReadStatus::OK) {
    meter_cfg_.endianness_reg = (end_reg <= 1U) ? static_cast<int8_t>(end_reg) : -1;
    if (cfg_.endianness_mode == EndiannessMode::AUTO && !telemetry_.endianness_locked &&
        meter_cfg_.endianness_reg >= 0) {
      telemetry_.active_endianness =
          (meter_cfg_.endianness_reg == 1) ? EndiannessMode::ABCD : EndiannessMode::CDAB;
    }
  }

  // Đọc Serial Number Hex tại 30684 (0x2AC) bằng FC 0x04
  uint16_t ser_regs[2] = {0};
  if (readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x02AC, 2, ser_regs) == ReadStatus::OK) {
    meter_cfg_.serial_no_hex =
        (static_cast<uint32_t>(ser_regs[0]) << 16U) | static_cast<uint32_t>(ser_regs[1]);
  }

  block0_done_ = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock1Instant(uint32_t now_ms) {
  uint16_t raw[58] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x0000, 58, raw);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }

  recordCommSuccess();
  // Kiểm chứng & tự động chuyển đổi CDAB <-> ABCD trước khi giải mã giá trị cuối cùng
  evaluateAutoEndianness(raw);

  const EndiannessMode mode = telemetry_.active_endianness;
  auto                 f    = [&](size_t idx) -> float {
    return decodeFloat32(raw[idx * 2U], raw[idx * 2U + 1U], mode);
  };

  telemetry_.v1n        = f(0);
  telemetry_.v2n        = f(1);
  telemetry_.v3n        = f(2);
  telemetry_.avg_vln    = f(3);
  telemetry_.v12        = f(4);
  telemetry_.v23        = f(5);
  telemetry_.v31        = f(6);
  telemetry_.avg_vll    = f(7);
  telemetry_.i1         = f(8);
  telemetry_.i2         = f(9);
  telemetry_.i3         = f(10);
  telemetry_.avg_i      = f(11);
  telemetry_.kw1        = f(12);
  telemetry_.kw2        = f(13);
  telemetry_.kw3        = f(14);
  telemetry_.kva1       = f(15);
  telemetry_.kva2       = f(16);
  telemetry_.kva3       = f(17);
  telemetry_.kvar1      = f(18);
  telemetry_.kvar2      = f(19);
  telemetry_.kvar3      = f(20);
  telemetry_.total_kw   = f(21);
  telemetry_.total_kva  = f(22);
  telemetry_.total_kvar = f(23);
  telemetry_.pf1        = f(24);
  telemetry_.pf2        = f(25);
  telemetry_.pf3        = f(26);
  telemetry_.avg_pf     = f(27);
  telemetry_.frequency  = f(28);

  telemetry_.valid          = true;
  telemetry_.last_block1_ms = now_ms;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock2NeutralThd() {
  uint16_t raw[20] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x007A, 20, raw);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }

  recordCommSuccess();
  const EndiannessMode mode = telemetry_.active_endianness;
  auto                 f    = [&](size_t idx) -> float {
    return decodeFloat32(raw[idx * 2U], raw[idx * 2U + 1U], mode);
  };

  telemetry_.neutral_current = f(0);
  telemetry_.thd_v1n         = f(1);
  telemetry_.thd_v2n         = f(2);
  telemetry_.thd_v3n         = f(3);
  telemetry_.thd_v12         = f(4);
  telemetry_.thd_v23         = f(5);
  telemetry_.thd_v31         = f(6);
  telemetry_.thd_i1          = f(7);
  telemetry_.thd_i2          = f(8);
  telemetry_.thd_i3          = f(9);
  telemetry_.block2_valid    = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock3PhaseSeq() {
  uint16_t raw[2] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x02BC, 2, raw);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }

  recordCommSuccess();
  const float seq_f = decodeFloat32(raw[0], raw[1], telemetry_.active_endianness);
  const long  seq_i = std::isfinite(seq_f) ? std::lround(seq_f) : 0L;
  if (seq_i == 1L) {
    telemetry_.phase_sequence = PhaseSequence::ANTICLOCKWISE;
  } else if (seq_i == 2L) {
    telemetry_.phase_sequence = PhaseSequence::CLOCKWISE_OK;
  } else {
    telemetry_.phase_sequence = PhaseSequence::INVALID;
  }
  telemetry_.block3_valid = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock4Energy() {
  uint16_t raw[6] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x003A, 6, raw);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }

  recordCommSuccess();
  const EndiannessMode mode = telemetry_.active_endianness;
  telemetry_.total_net_kwh   = decodeFloat32(raw[0], raw[1], mode);
  telemetry_.total_net_kvah  = decodeFloat32(raw[2], raw[3], mode);
  telemetry_.total_net_kvarh = decodeFloat32(raw[4], raw[5], mode);
  telemetry_.block4_valid    = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock5DemandHistory() {
  const EndiannessMode mode = telemetry_.active_endianness;

  // 5a: Max/Min Power DMD (0x40..0x48, 10 thanh ghi)
  uint16_t raw_pwr[10] = {0};
  ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x0040, 10, raw_pwr);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }
  telemetry_.max_kw_dmd   = decodeFloat32(raw_pwr[0], raw_pwr[1], mode);
  telemetry_.min_kw_dmd   = decodeFloat32(raw_pwr[2], raw_pwr[3], mode);
  telemetry_.max_kvar_dmd = decodeFloat32(raw_pwr[4], raw_pwr[5], mode);
  telemetry_.min_kvar_dmd = decodeFloat32(raw_pwr[6], raw_pwr[7], mode);
  telemetry_.max_kva_dmd  = decodeFloat32(raw_pwr[8], raw_pwr[9], mode);

  // 5b: Auxiliary Interrupt (0x50) & Run hour (0x52) (4 thanh ghi)
  uint16_t raw_hist[4] = {0};
  st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x0050, 4, raw_hist);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }
  telemetry_.auxiliary_interrupt = decodeFloat32(raw_hist[0], raw_hist[1], mode);
  telemetry_.run_hour            = decodeFloat32(raw_hist[2], raw_hist[3], mode);

  // 5c: MAX I1..3, Avg I Demand (0x2B4..0x2BA, 8 thanh ghi)
  uint16_t raw_imax[8] = {0};
  st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x02B4, 8, raw_imax);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }
  telemetry_.max_i1_dmd    = decodeFloat32(raw_imax[0], raw_imax[1], mode);
  telemetry_.max_i2_dmd    = decodeFloat32(raw_imax[2], raw_imax[3], mode);
  telemetry_.max_i3_dmd    = decodeFloat32(raw_imax[4], raw_imax[5], mode);
  telemetry_.max_avg_i_dmd = decodeFloat32(raw_imax[6], raw_imax[7], mode);

  // 5d: Existing Max/Min Power & Current Demand (0x2BE..0x2CE, 18 thanh ghi)
  uint16_t raw_ex[18] = {0};
  st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x02BE, 18, raw_ex);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }
  telemetry_.existing_max_kw_dmd    = decodeFloat32(raw_ex[0], raw_ex[1], mode);
  telemetry_.existing_min_kw_dmd    = decodeFloat32(raw_ex[2], raw_ex[3], mode);
  telemetry_.existing_max_kvar_dmd  = decodeFloat32(raw_ex[4], raw_ex[5], mode);
  telemetry_.existing_min_kvar_dmd  = decodeFloat32(raw_ex[6], raw_ex[7], mode);
  telemetry_.existing_max_kva_dmd   = decodeFloat32(raw_ex[8], raw_ex[9], mode);
  telemetry_.existing_max_i1_dmd    = decodeFloat32(raw_ex[10], raw_ex[11], mode);
  telemetry_.existing_max_i2_dmd    = decodeFloat32(raw_ex[12], raw_ex[13], mode);
  telemetry_.existing_max_i3_dmd    = decodeFloat32(raw_ex[14], raw_ex[15], mode);
  telemetry_.existing_max_avg_i_dmd = decodeFloat32(raw_ex[16], raw_ex[17], mode);

  recordCommSuccess();
  telemetry_.block5_valid = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock6PhaseEnergy() {
  uint16_t raw[16] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, 0x0054, 16, raw);
  if (st != ReadStatus::OK) {
    recordCommFailure(st);
    return st;
  }

  recordCommSuccess();
  const EndiannessMode mode = telemetry_.active_endianness;
  telemetry_.kwh1_imp       = decodeFloat32(raw[0], raw[1], mode);
  telemetry_.kwh2_imp       = decodeFloat32(raw[2], raw[3], mode);
  telemetry_.kwh3_imp       = decodeFloat32(raw[4], raw[5], mode);
  telemetry_.kwh1_exp       = decodeFloat32(raw[6], raw[7], mode);
  telemetry_.kwh2_exp       = decodeFloat32(raw[8], raw[9], mode);
  telemetry_.kwh3_exp       = decodeFloat32(raw[10], raw[11], mode);
  telemetry_.total_kwh_imp  = decodeFloat32(raw[12], raw[13], mode);
  telemetry_.total_kwh_exp  = decodeFloat32(raw[14], raw[15], mode);
  telemetry_.block6_energy_valid = true;
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readIndividualHarmonic(HarmonicChannel cp,
                                                uint8_t         harmonic_no,
                                                float&          out_value) {
  const uint16_t addr = computeHarmonicAddress(cp, harmonic_no, cfg_.harmonic_base_address);
  if (addr == 0) {
    return ReadStatus::INVALID_ARG;
  }
  uint16_t raw[2] = {0};
  const ReadStatus st = readRegistersReadOnly(FC_READ_INPUT_REGISTERS, addr, 2, raw);
  if (st != ReadStatus::OK) {
    if (st == ReadStatus::TIMEOUT || st == ReadStatus::CRC_ERROR) {
      recordCommFailure(st);
    }
    return st;
  }
  recordCommSuccess();
  out_value = decodeFloat32(raw[0], raw[1], telemetry_.active_endianness);
  return ReadStatus::OK;
}

ReadStatus Mfm384Modbus::readBlock6HarmonicsSnapshot(uint32_t now_ms) {
  Mfm384HarmonicSnapshot snap{};
  const uint8_t          orders[5] = {2, 3, 5, 7, 9};
  float* const           targets[3][5] = {
      {&snap.i1_h2, &snap.i1_h3, &snap.i1_h5, &snap.i1_h7, &snap.i1_h9},
      {&snap.i2_h2, &snap.i2_h3, &snap.i2_h5, &snap.i2_h7, &snap.i2_h9},
      {&snap.i3_h2, &snap.i3_h3, &snap.i3_h5, &snap.i3_h7, &snap.i3_h9},
  };
  const HarmonicChannel channels[3] = {
      HarmonicChannel::I1, HarmonicChannel::I2, HarmonicChannel::I3};

  for (size_t c = 0; c < 3; ++c) {
    for (size_t k = 0; k < 5; ++k) {
      const ReadStatus st = readIndividualHarmonic(channels[c], orders[k], *targets[c][k]);
      if (st != ReadStatus::OK) {
        return st;
      }
    }
  }
  snap.valid           = true;
  snap.timestamp_ms    = now_ms;
  telemetry_.harmonics = snap;
  return ReadStatus::OK;
}

bool Mfm384Modbus::poll(uint32_t now_ms) {
  // Ưu tiên 0: Đọc Block 0 một lần lúc khởi động (hoặc khi vừa khôi phục F11)
  if (!block0_done_) {
    (void)readBlock0Config();
    block0_done_ = true;  // Không kẹt lặp vô hạn nếu đồng hồ từ chối FC 0x03
    return true;
  }

  // Ưu tiên 1: Block 1 (1-2s) — dữ liệu điện tức thời + Auto-Endianness
  if (static_cast<int32_t>(now_ms - next_block1_ms_) >= 0) {
    next_block1_ms_ = now_ms + cfg_.block1_interval_ms;
    return readBlock1Instant(now_ms) == ReadStatus::OK;
  }

  // Ưu tiên 2: Block 2 (2-5s) — dòng trung tính & THD
  if (static_cast<int32_t>(now_ms - next_block2_ms_) >= 0) {
    next_block2_ms_ = now_ms + cfg_.block2_interval_ms;
    return readBlock2NeutralThd() == ReadStatus::OK;
  }

  // Ưu tiên 3: Block 3 (5s) — thứ tự pha
  if (static_cast<int32_t>(now_ms - next_block3_ms_) >= 0) {
    next_block3_ms_ = now_ms + cfg_.block3_interval_ms;
    return readBlock3PhaseSeq() == ReadStatus::OK;
  }

  // Ưu tiên 4: Block 4 (15-30s) — điện năng tổng
  if (static_cast<int32_t>(now_ms - next_block4_ms_) >= 0) {
    next_block4_ms_ = now_ms + cfg_.block4_interval_ms;
    return readBlock4Energy() == ReadStatus::OK;
  }

  // Ưu tiên 5: Block 5 (30-60s) — Demand cực đại, Aux Interrupt, Run hour
  if (cfg_.enable_block5 && static_cast<int32_t>(now_ms - next_block5_ms_) >= 0) {
    next_block5_ms_ = now_ms + cfg_.block5_interval_ms;
    return readBlock5DemandHistory() == ReadStatus::OK;
  }

  // Ưu tiên 6a: Block 6 điện năng từng pha Imp/Exp (60s)
  if (cfg_.enable_block6_energy && static_cast<int32_t>(now_ms - next_block6_energy_ms_) >= 0) {
    next_block6_energy_ms_ = now_ms + cfg_.block6_energy_ms;
    return readBlock6PhaseEnergy() == ReadStatus::OK;
  }

  // Ưu tiên 6b: Sóng hài riêng lẻ theo sự kiện khi THD dòng vượt ngưỡng
  if (cfg_.enable_block6_harmonic && telemetry_.block2_valid &&
      static_cast<int32_t>(now_ms - next_block6_harm_ms_) >= 0) {
    const float thd_i_max =
        std::fmax(telemetry_.thd_i1, std::fmax(telemetry_.thd_i2, telemetry_.thd_i3));
    if (thd_i_max >= cfg_.thd_i_trigger_pct) {
      next_block6_harm_ms_ = now_ms + cfg_.block6_harmonic_ms;
      return readBlock6HarmonicsSnapshot(now_ms) == ReadStatus::OK;
    }
  }

  return false;
}

}  // namespace mfm
}  // namespace fsa
