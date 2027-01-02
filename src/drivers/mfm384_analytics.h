/**
 * ============================================================================
 * @file    mfm384_analytics.h
 * @brief   Phân tích chỉ số dẫn xuất, dự đoán sự cố sớm (F01-F05, F11, quá tải
 *          dây N, ngược CT, lệch pha) và trích xuất đặc trưng TinyML Nhánh 1
 *          từ dữ liệu Selec MFM384-C-CE.
 * ============================================================================
 */
#pragma once

#include <stdint.h>

#include "drivers/mfm384_modbus.h"

namespace fsa {
namespace mfm {

// Chuẩn mã màu thống nhất với mqtt-contract (HAOS SVG & LCD LVGL)
enum class AlertStatus : uint8_t {
  GREEN = 0,        // Bình thường
  RED_PREDICT = 1,  // Dự đoán sớm
  RED_FAULT = 2,    // Sự cố nghiêm trọng
  GRAY_SENSOR = 3   // Mất tín hiệu / lỗi RS485 (F11) - khóa báo đỏ giả
};

// Cấu hình ngưỡng tủ điện (cập nhật linh hoạt qua config/HAOS)
struct MfmAnalyticsConfig {
  float rated_current_a       = 0.0f;    // 0.0f = chưa cài đặt I_đm (tự tắt cảnh báo F03 %I_đm)
  float nominal_vln_v         = 220.0f;  // Điện áp pha danh định
  float nominal_vll_v         = 380.0f;  // Điện áp dây danh định
  float nominal_freq_hz       = 50.0f;   // Tần số lưới danh định
  bool  allow_reverse_power   = false;   // False cho tủ tải thuần -> phát hiện đấu ngược CT
  float min_load_current_a    = 0.25f;   // Ngưỡng dòng tối thiểu để xét lệch pha / PF / THD I
  float vln_unbalance_warn_pct = 5.0f;   // Dự đoán sớm lỏng dây N (F01)
  float vll_unbalance_warn_pct = 2.0f;   // Dự đoán sớm mất cân bằng áp dây (F02)
  float curr_unbalance_warn_pct = 20.0f; // Cảnh báo lệch pha dòng
  float thd_v_warn_pct        = 5.0f;    // IEEE 519 cảnh báo sớm THD V
  float thd_v_fault_pct       = 8.0f;    // Nguy hiểm THD V
  float thd_i_warn_pct        = 20.0f;   // Cảnh báo sớm THD I (F05)
  float thd_i_fault_pct       = 30.0f;   // Nguy hiểm THD I (F05)
  float low_pf_warn           = 0.85f;   // Suy giảm tụ bù / non tải
};

// 10 đặc trưng điện năng chuẩn hóa sẵn cho TinyML Nhánh 1 (Fusion Autoencoder 1 Hz)
struct TinyMlElectricalFeatures {
  bool  valid     = false;
  float v1n       = 0.0f;
  float v2n       = 0.0f;
  float v3n       = 0.0f;
  float i1        = 0.0f;
  float i2        = 0.0f;
  float i3        = 0.0f;
  float i_neutral = 0.0f;
  float avg_pf    = 0.0f;
  float thd_i_max = 0.0f;
  float thd_v_max = 0.0f;
};

// Kết quả phân tích & dự đoán sự cố sớm từ MFM384
struct Mfm384AnalyticsResult {
  AlertStatus overall_status = AlertStatus::GRAY_SENSOR;
  bool        has_grid_voltage = false;

  // Chỉ số dẫn xuất
  float vln_unbalance_pct          = 0.0f;
  float vll_unbalance_pct          = 0.0f;
  float current_unbalance_pct      = 0.0f;
  float max_phase_current_a        = 0.0f;
  float effective_demand_current_a = 0.0f;
  float load_pct                   = 0.0f;  // 0 nếu chưa cấu hình rated_current_a
  float neutral_to_phase_ratio     = 0.0f;
  float thd_v_max_pct              = 0.0f;
  float thd_i_max_pct              = 0.0f;

  // Cờ sự cố & dự đoán sớm (F01-F05, F11 & mở rộng)
  bool    f11_comm_fault               = false;
  bool    f01_open_neutral_predict     = false;
  bool    f01_open_neutral_fault       = false;
  bool    f02_phase_loss_fault         = false;
  bool    f02_phase_reverse_fault      = false;
  bool    f02_voltage_unbalance_warn   = false;
  bool    f02_voltage_range_warn       = false;
  bool    f03_overload_predict         = false;
  bool    f03_overload_fault           = false;
  bool    f05_thd_v_predict            = false;
  bool    f05_thd_v_fault              = false;
  bool    f05_thd_i_predict            = false;
  bool    f05_thd_i_fault              = false;
  bool    neutral_overload_predict     = false;
  bool    current_unbalance_predict    = false;
  bool    low_pf_predict               = false;
  bool    freq_out_of_range_predict    = false;
  bool    freq_out_of_range_fault      = false;
  bool    aux_interrupt_increased      = false;
  bool    ct_config_mismatch_warn      = false;
  uint8_t reverse_ct_suspect_mask      = 0;  // bit0=P1, bit1=P2, bit2=P3

  TinyMlElectricalFeatures tinyml_features;
};

/**
 * @class Mfm384Analyzer
 * @brief Bộ phân tích trạng thái có nhớ lịch sử nhẹ (theo dõi Auxiliary Interrupt).
 */
class Mfm384Analyzer {
 public:
  explicit Mfm384Analyzer(const MfmAnalyticsConfig& cfg = MfmAnalyticsConfig{}) : cfg_(cfg) {}

  void setConfig(const MfmAnalyticsConfig& cfg) { cfg_ = cfg; }
  const MfmAnalyticsConfig& config() const { return cfg_; }

  Mfm384AnalyticsResult analyze(const Mfm384Telemetry&  tel,
                                const Mfm384ConfigInfo& meter_cfg);

  static const char* statusToString(AlertStatus status);

 private:
  MfmAnalyticsConfig cfg_;
  bool               has_prev_aux_int_ = false;
  float              prev_aux_int_     = 0.0f;
};

}  // namespace mfm
}  // namespace fsa
