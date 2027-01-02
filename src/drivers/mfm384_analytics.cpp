/**
 * ============================================================================
 * @file    mfm384_analytics.cpp
 * @brief   Triển khai bộ phân tích giám sát & dự đoán sớm từ Selec MFM384-C-CE.
 * ============================================================================
 */
#include "drivers/mfm384_analytics.h"

#include <cmath>

namespace fsa {
namespace mfm {

namespace {

inline float max3(float a, float b, float c) {
  return std::fmax(a, std::fmax(b, c));
}

inline float min3(float a, float b, float c) {
  return std::fmin(a, std::fmin(b, c));
}

// Tính độ mất cân bằng lớn nhất (%) theo chuẩn NEMA: max|x_i - avg| / avg * 100%
float calcUnbalancePct(float a, float b, float c) {
  const float avg = (a + b + c) / 3.0f;
  if (avg <= 1e-4f) {
    return 0.0f;
  }
  const float max_dev =
      max3(std::fabs(a - avg), std::fabs(b - avg), std::fabs(c - avg));
  return (max_dev / avg) * 100.0f;
}

}  // namespace

const char* Mfm384Analyzer::statusToString(AlertStatus status) {
  switch (status) {
    case AlertStatus::GREEN:       return "GREEN";
    case AlertStatus::RED_PREDICT: return "RED_PREDICT";
    case AlertStatus::RED_FAULT:   return "RED_FAULT";
    case AlertStatus::GRAY_SENSOR: return "GRAY_SENSOR";
    default:                       return "GRAY_SENSOR";
  }
}

Mfm384AnalyticsResult Mfm384Analyzer::analyze(const Mfm384Telemetry&  tel,
                                              const Mfm384ConfigInfo& meter_cfg) {
  Mfm384AnalyticsResult res{};

  // 1. Kiểm tra F11 trước tiên: mất RS485 hoặc dữ liệu chưa hợp lệ -> KHÓA TOÀN BỘ BÁO ĐỎ GIẢ
  if (tel.comm_fault_f11 || !tel.valid) {
    res.f11_comm_fault = tel.comm_fault_f11;
    res.overall_status = AlertStatus::GRAY_SENSOR;
    return res;
  }

  const NetworkType net =
      meter_cfg.valid ? meter_cfg.network_type : NetworkType::NET_3P4W;
  const bool is_3p4w = (net == NetworkType::NET_3P4W || net == NetworkType::NET_UNKNOWN);
  const bool is_3p3w = (net == NetworkType::NET_3P3W);
  const bool is_1p2w = (net == NetworkType::NET_1P2W_P1 ||
                        net == NetworkType::NET_1P2W_P2 ||
                        net == NetworkType::NET_1P2W_P3);

  res.ct_config_mismatch_warn = meter_cfg.valid && meter_cfg.ct_mismatch_warn;

  // Kiểm tra sự có mặt của điện áp lưới (theo datasheet: Freq chỉ chính xác khi V_LN > 20V hoặc V_LL > 35V)
  res.has_grid_voltage = (tel.avg_vln > 20.0f) || (tel.avg_vll > 35.0f) ||
                         (max3(tel.v1n, tel.v2n, tel.v3n) > 20.0f);

  // 2. Dòng điện & Demand hiệu dụng
  if (is_1p2w) {
    if (net == NetworkType::NET_1P2W_P1) {
      res.max_phase_current_a = tel.i1;
      res.effective_demand_current_a =
          tel.block5_valid ? tel.existing_max_i1_dmd : tel.i1;
    } else if (net == NetworkType::NET_1P2W_P2) {
      res.max_phase_current_a = tel.i2;
      res.effective_demand_current_a =
          tel.block5_valid ? tel.existing_max_i2_dmd : tel.i2;
    } else {
      res.max_phase_current_a = tel.i3;
      res.effective_demand_current_a =
          tel.block5_valid ? tel.existing_max_i3_dmd : tel.i3;
    }
  } else {
    res.max_phase_current_a = max3(tel.i1, tel.i2, tel.i3);
    const float ex_dmd_max =
        max3(tel.existing_max_i1_dmd, tel.existing_max_i2_dmd, tel.existing_max_i3_dmd);
    // Dùng giá trị lớn hơn giữa Demand trượt (lọc khởi động) khi khả dụng để đánh giá quá tải nhiệt
    res.effective_demand_current_a =
        (tel.block5_valid && ex_dmd_max > 0.0f) ? ex_dmd_max : res.max_phase_current_a;
  }

  // 3. Phân tích Điện áp & F01 / F02 (chỉ xét khi có điện áp lưới)
  if (res.has_grid_voltage) {
    if (is_3p4w) {
      const float vln_max = max3(tel.v1n, tel.v2n, tel.v3n);
      const float vln_min = min3(tel.v1n, tel.v2n, tel.v3n);
      res.vln_unbalance_pct = calcUnbalancePct(tel.v1n, tel.v2n, tel.v3n);
      res.vll_unbalance_pct = calcUnbalancePct(tel.v12, tel.v23, tel.v31);

      const bool vll_healthy = (tel.avg_vll >= cfg_.nominal_vll_v * 0.88f) &&
                               (tel.avg_vll <= cfg_.nominal_vll_v * 1.12f);

      // F01: Mất trung tính (1 pha > 250V đồng thời pha khác < 190V trong khi áp dây vẫn ~380V)
      if (vll_healthy && (vln_max > 250.0f) && (vln_min < 190.0f)) {
        res.f01_open_neutral_fault = true;
      } else if (vll_healthy && (res.vln_unbalance_pct > cfg_.vln_unbalance_warn_pct)) {
        // Dự đoán sớm lỏng đầu cos trung tính trước khi đứt hẳn
        res.f01_open_neutral_predict = true;
      }

      // F02: Mất pha (1 pha < 150V khi không phải mất trung tính)
      if (!res.f01_open_neutral_fault && (vln_min < 150.0f)) {
        res.f02_phase_loss_fault = true;
      }

      // F02: Dự đoán mất cân bằng áp dây > 2% hoặc lệch ngoài ±10%
      if (res.vll_unbalance_pct > cfg_.vll_unbalance_warn_pct) {
        res.f02_voltage_unbalance_warn = true;
      }
      if ((vln_max > cfg_.nominal_vln_v * 1.10f) || (vln_min < cfg_.nominal_vln_v * 0.90f)) {
        res.f02_voltage_range_warn = true;
      }
    } else if (is_3p3w) {
      const float vll_max = max3(tel.v12, tel.v23, tel.v31);
      const float vll_min = min3(tel.v12, tel.v23, tel.v31);
      res.vll_unbalance_pct = calcUnbalancePct(tel.v12, tel.v23, tel.v31);
      if (vll_min < cfg_.nominal_vll_v * 0.65f) {
        res.f02_phase_loss_fault = true;
      }
      if (res.vll_unbalance_pct > cfg_.vll_unbalance_warn_pct) {
        res.f02_voltage_unbalance_warn = true;
      }
      if ((vll_max > cfg_.nominal_vll_v * 1.10f) || (vll_min < cfg_.nominal_vll_v * 0.90f)) {
        res.f02_voltage_range_warn = true;
      }
    } else if (is_1p2w) {
      const float v_active = (net == NetworkType::NET_1P2W_P1)   ? tel.v1n
                             : (net == NetworkType::NET_1P2W_P2) ? tel.v2n
                                                                 : tel.v3n;
      if ((v_active > cfg_.nominal_vln_v * 1.10f) || (v_active < cfg_.nominal_vln_v * 0.90f)) {
        res.f02_voltage_range_warn = true;
      }
    }

    // F02: Ngược thứ tự pha (chỉ xét cho tủ 3 pha khi Block 3 hợp lệ)
    if (!is_1p2w && tel.block3_valid) {
      if (tel.phase_sequence == PhaseSequence::ANTICLOCKWISE) {
        res.f02_phase_reverse_fault = true;
      }
    }

    // Tần số lưới / máy phát
    const float freq_dev = std::fabs(tel.frequency - cfg_.nominal_freq_hz);
    if (freq_dev > 2.0f) {
      res.freq_out_of_range_fault = true;
    } else if (freq_dev > 0.5f) {
      res.freq_out_of_range_predict = true;
    }
  }

  // 4. F03: Dự đoán & Sự cố quá tải (CHỈ BẬT khi người dùng đã cấu hình rated_current_a > 0)
  if (cfg_.rated_current_a > 0.0f) {
    // Sự cố tức thời xét theo dòng pha hiện tại hoặc Demand trượt
    const float peak_for_overload =
        std::fmax(res.max_phase_current_a, res.effective_demand_current_a);
    res.load_pct = (peak_for_overload / cfg_.rated_current_a) * 100.0f;
    if (res.load_pct > 100.0f) {
      res.f03_overload_fault = true;
    } else if (res.load_pct >= 80.0f) {
      res.f03_overload_predict = true;
    }
  }

  // 5. Mất cân bằng dòng & Quá tải dây trung tính (tủ 3 pha)
  if (!is_1p2w && (tel.avg_i >= cfg_.min_load_current_a)) {
    res.current_unbalance_pct = calcUnbalancePct(tel.i1, tel.i2, tel.i3);
    if (res.current_unbalance_pct > cfg_.curr_unbalance_warn_pct) {
      res.current_unbalance_predict = true;
    }
  }
  if (is_3p4w && tel.block2_valid) {
    if (res.max_phase_current_a > 0.05f) {
      res.neutral_to_phase_ratio = tel.neutral_current / res.max_phase_current_a;
    }
    const bool neutral_high_vs_phase =
        (tel.neutral_current > 0.5f) && (res.neutral_to_phase_ratio > 0.80f);
    const bool neutral_high_vs_rated =
        (cfg_.rated_current_a > 0.0f) && (tel.neutral_current > cfg_.rated_current_a * 0.70f);
    if (neutral_high_vs_phase || neutral_high_vs_rated) {
      res.neutral_overload_predict = true;
    }
  }

  // 6. Phát hiện đấu ngược CT (kW âm trên tủ tải thuần) & PF thấp
  if (!cfg_.allow_reverse_power) {
    if (tel.i1 >= cfg_.min_load_current_a && tel.kw1 < -0.02f) {
      res.reverse_ct_suspect_mask |= 0x01U;
    }
    if (tel.i2 >= cfg_.min_load_current_a && tel.kw2 < -0.02f) {
      res.reverse_ct_suspect_mask |= 0x02U;
    }
    if (tel.i3 >= cfg_.min_load_current_a && tel.kw3 < -0.02f) {
      res.reverse_ct_suspect_mask |= 0x04U;
    }
  }
  if (res.max_phase_current_a >= cfg_.min_load_current_a &&
      std::fabs(tel.avg_pf) > 0.01f && std::fabs(tel.avg_pf) < cfg_.low_pf_warn) {
    res.low_pf_predict = true;
  }

  // 7. F05: Sóng hài tổng THD V / THD I (Block 2)
  if (tel.block2_valid) {
    const float thd_vln_max = max3(tel.thd_v1n, tel.thd_v2n, tel.thd_v3n);
    const float thd_vll_max = max3(tel.thd_v12, tel.thd_v23, tel.thd_v31);
    res.thd_v_max_pct       = std::fmax(thd_vln_max, thd_vll_max);
    res.thd_i_max_pct       = max3(tel.thd_i1, tel.thd_i2, tel.thd_i3);

    if (res.has_grid_voltage) {
      if (res.thd_v_max_pct > cfg_.thd_v_fault_pct) {
        res.f05_thd_v_fault = true;
      } else if (res.thd_v_max_pct > cfg_.thd_v_warn_pct) {
        res.f05_thd_v_predict = true;
      }
    }

    if (res.max_phase_current_a >= cfg_.min_load_current_a) {
      if (res.thd_i_max_pct > cfg_.thd_i_fault_pct) {
        res.f05_thd_i_fault = true;
      } else if (res.thd_i_max_pct > cfg_.thd_i_warn_pct) {
        res.f05_thd_i_predict = true;
      }
    }
  }

  // 8. Theo dõi gián đoạn nguồn phụ (Block 5: Auxiliary Interrupt tăng bất thường)
  if (tel.block5_valid) {
    if (has_prev_aux_int_ && (tel.auxiliary_interrupt > prev_aux_int_ + 0.5f)) {
      res.aux_interrupt_increased = true;
    }
    prev_aux_int_     = tel.auxiliary_interrupt;
    has_prev_aux_int_ = true;
  }

  // 9. Chuẩn bị 10 đặc trưng điện năng cho TinyML Nhánh 1
  res.tinyml_features.valid     = true;
  res.tinyml_features.v1n       = tel.v1n;
  res.tinyml_features.v2n       = tel.v2n;
  res.tinyml_features.v3n       = tel.v3n;
  res.tinyml_features.i1        = tel.i1;
  res.tinyml_features.i2        = tel.i2;
  res.tinyml_features.i3        = tel.i3;
  res.tinyml_features.i_neutral = tel.block2_valid ? tel.neutral_current : 0.0f;
  res.tinyml_features.avg_pf    = tel.avg_pf;
  res.tinyml_features.thd_i_max = res.thd_i_max_pct;
  res.tinyml_features.thd_v_max = res.thd_v_max_pct;

  // 10. Tổng hợp mã trạng thái màu (GREEN / RED_PREDICT / RED_FAULT)
  const bool any_fault = res.f01_open_neutral_fault || res.f02_phase_loss_fault ||
                         res.f02_phase_reverse_fault || res.f03_overload_fault ||
                         res.f05_thd_v_fault || res.f05_thd_i_fault ||
                         res.freq_out_of_range_fault;

  const bool any_predict = res.f01_open_neutral_predict || res.f02_voltage_unbalance_warn ||
                           res.f02_voltage_range_warn || res.f03_overload_predict ||
                           res.f05_thd_v_predict || res.f05_thd_i_predict ||
                           res.neutral_overload_predict || res.current_unbalance_predict ||
                           res.low_pf_predict || res.freq_out_of_range_predict ||
                           res.aux_interrupt_increased || res.ct_config_mismatch_warn ||
                           (res.reverse_ct_suspect_mask != 0U);

  if (any_fault) {
    res.overall_status = AlertStatus::RED_FAULT;
  } else if (any_predict) {
    res.overall_status = AlertStatus::RED_PREDICT;
  } else {
    res.overall_status = AlertStatus::GREEN;
  }

  return res;
}

}  // namespace mfm
}  // namespace fsa
