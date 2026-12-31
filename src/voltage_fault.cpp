#include "voltage_fault.h"
#include <math.h>

namespace {
constexpr float NOMINAL_PHASE_V = 220.0f;
constexpr float BASELINE_EMA_ALPHA = 0.05f; // Cập nhật đường nền chậm

inline float min3(float a, float b, float c) {
    float m = (a < b) ? a : b;
    return (m < c) ? m : c;
}

inline float max3(float a, float b, float c) {
    float m = (a > b) ? a : b;
    return (m > c) ? m : c;
}
} // namespace

VoltageFaultDetector::VoltageFaultDetector(const VoltageThresholdConfig& cfg)
    : cfg_(cfg) {
    reset();
}

void VoltageFaultDetector::setConfig(const VoltageThresholdConfig& cfg) {
    cfg_ = cfg;
}

void VoltageFaultDetector::reset() {
    initialized_ = false;
    neutral_active_ = false;
    neutral_start_ms_ = 0;

    for (uint8_t i = 0; i < 3; ++i) {
        over_active_[i] = false;
        over_start_ms_[i] = 0;
        under_active_[i] = false;
        under_start_ms_[i] = 0;

        u_baseline_[i] = NOMINAL_PHASE_V;
        prev_i_[i] = 0.0f;
        load_event_until_ms_[i] = 0;
        sag_start_ms_[i] = 0;
        sag_hold_until_ms_[i] = 0;
        sag_peak_pct_[i] = 0.0f;
    }
}

bool VoltageFaultDetector::isElapsed(uint32_t now_ms, uint32_t start_ms, uint32_t duration_ms) {
    return (uint32_t)(now_ms - start_ms) >= duration_ms;
}

void VoltageFaultDetector::pushReport(FaultReport* out, size_t& count, size_t max_reports,
                                      FaultCode code, Severity sev, uint8_t phase_mask,
                                      float measured, float threshold) {
    if (out == nullptr || count >= max_reports) return;
    out[count++] = FaultReport{code, sev, phase_mask, measured, threshold};
}

size_t VoltageFaultDetector::update(const CleanElectricalData& data,
                                    FaultReport* out_reports, size_t max_reports) {
    if (!data.data_valid || out_reports == nullptr || max_reports == 0) {
        return 0;
    }

    const float u_phases[3] = {data.u_l1n, data.u_l2n, data.u_l3n};
    const float i_phases[3] = {data.i_l1,  data.i_l2,  data.i_l3};

    // Khởi tạo giá trị nền ở mẫu hợp lệ đầu tiên
    if (!initialized_) {
        for (uint8_t idx = 0; idx < 3; ++idx) {
            if (u_phases[idx] >= cfg_.under_warn_v && u_phases[idx] <= cfg_.over_warn_v) {
                u_baseline_[idx] = u_phases[idx];
            } else {
                u_baseline_[idx] = NOMINAL_PHASE_V;
            }
            prev_i_[idx] = i_phases[idx];
        }
        initialized_ = true;
    }

    size_t report_count = 0;

    // 1 & 2. Kiểm tra Quá/Thấp áp và Sụt áp cục bộ cho từng pha L1, L2, L3
    for (uint8_t idx = 0; idx < 3; ++idx) {
        checkOverUnderVoltage(idx, u_phases[idx], data.timestamp_ms, out_reports, report_count, max_reports);
        checkLocalVoltageSag(idx, u_phases[idx], i_phases[idx], data.timestamp_ms, out_reports, report_count, max_reports);
    }

    // 3. Kiểm tra Lỏng dây trung tính trên tổng thể 3 pha
    checkLooseNeutral(data, out_reports, report_count, max_reports);

    return report_count;
}

void VoltageFaultDetector::checkOverUnderVoltage(uint8_t idx, float u_phase, uint32_t now_ms,
                                                 FaultReport* out, size_t& count, size_t max_reports) {
    const uint8_t phase_mask = static_cast<uint8_t>(1U << idx);
    const uint32_t ts = (now_ms == 0) ? 1 : now_ms;

    // --- A. QUÁ ÁP KÉO DÀI ---
    if (!over_active_[idx]) {
        if (u_phase >= cfg_.over_warn_v) {
            if (over_start_ms_[idx] == 0) {
                over_start_ms_[idx] = ts;
            }
            if (isElapsed(ts, over_start_ms_[idx], cfg_.over_delay_ms)) {
                over_active_[idx] = true;
            }
        } else {
            over_start_ms_[idx] = 0;
        }
    } else {
        // Hysteresis: chỉ tắt lỗi khi giảm dưới ngưỡng - vùng trễ
        if (u_phase <= (cfg_.over_warn_v - cfg_.voltage_hyst_v)) {
            over_active_[idx] = false;
            over_start_ms_[idx] = 0;
        }
    }

    if (over_active_[idx]) {
        const bool is_crit = (u_phase >= cfg_.over_crit_v);
        pushReport(out, count, max_reports,
                   ERR_OVERVOLTAGE,
                   is_crit ? SEV_CRITICAL : SEV_WARNING,
                   phase_mask,
                   u_phase,
                   is_crit ? cfg_.over_crit_v : cfg_.over_warn_v);
    }

    // --- B. THẤP ÁP KÉO DÀI ---
    if (!under_active_[idx]) {
        if (u_phase <= cfg_.under_warn_v) {
            if (under_start_ms_[idx] == 0) {
                under_start_ms_[idx] = ts;
            }
            if (isElapsed(ts, under_start_ms_[idx], cfg_.under_delay_ms)) {
                under_active_[idx] = true;
            }
        } else {
            under_start_ms_[idx] = 0;
        }
    } else {
        // Hysteresis: chỉ tắt lỗi khi tăng vượt ngưỡng + vùng trễ
        if (u_phase >= (cfg_.under_warn_v + cfg_.voltage_hyst_v)) {
            under_active_[idx] = false;
            under_start_ms_[idx] = 0;
        }
    }

    if (under_active_[idx]) {
        const bool is_crit = (u_phase <= cfg_.under_crit_v);
        pushReport(out, count, max_reports,
                   ERR_UNDERVOLTAGE,
                   is_crit ? SEV_CRITICAL : SEV_WARNING,
                   phase_mask,
                   u_phase,
                   is_crit ? cfg_.under_crit_v : cfg_.under_warn_v);
    }
}

void VoltageFaultDetector::checkLocalVoltageSag(uint8_t idx, float u_phase, float i_phase, uint32_t now_ms,
                                                FaultReport* out, size_t& count, size_t max_reports) {
    const uint8_t phase_mask = static_cast<uint8_t>(1U << idx);
    const uint32_t ts = (now_ms == 0) ? 1 : now_ms;

    // Phát hiện bước tăng dòng (đóng tải) và mở cửa sổ theo dõi sụt áp
    const float di = i_phase - prev_i_[idx];
    prev_i_[idx] = i_phase;
    if (di >= cfg_.load_step_a) {
        const uint32_t until = ts + cfg_.load_window_ms;
        load_event_until_ms_[idx] = (until == 0) ? 1 : until;
    }

    const bool in_load_window = (load_event_until_ms_[idx] != 0) &&
                                (static_cast<int32_t>(load_event_until_ms_[idx] - ts) > 0);
    if (!in_load_window) {
        load_event_until_ms_[idx] = 0;
    }

    // Tính % sụt áp so với điện áp nền
    const float sag_pct = (u_baseline_[idx] > 1.0f)
                              ? ((u_baseline_[idx] - u_phase) / u_baseline_[idx]) * 100.0f
                              : 0.0f;

    // Chỉ cập nhật điện áp nền EMA khi lưới ổn định (không đóng tải, không lỗi áp)
    if (!in_load_window && !over_active_[idx] && !under_active_[idx] &&
        u_phase >= cfg_.under_warn_v && u_phase <= cfg_.over_warn_v &&
        sag_pct < cfg_.sag_warn_pct) {
        u_baseline_[idx] = (1.0f - BASELINE_EMA_ALPHA) * u_baseline_[idx] +
                           BASELINE_EMA_ALPHA * u_phase;
    }

    // Kiểm tra sụt áp kéo dài tối thiểu sag_min_ms trong cửa sổ đóng tải
    if (in_load_window && sag_pct >= cfg_.sag_warn_pct) {
        if (sag_start_ms_[idx] == 0) {
            sag_start_ms_[idx] = ts;
        }
        if (isElapsed(ts, sag_start_ms_[idx], cfg_.sag_min_ms)) {
            const bool hold_active = (sag_hold_until_ms_[idx] != 0) &&
                                     (static_cast<int32_t>(sag_hold_until_ms_[idx] - ts) > 0);
            if (!hold_active || sag_pct > sag_peak_pct_[idx]) {
                sag_peak_pct_[idx] = sag_pct;
            }
            const uint32_t hold_until = ts + cfg_.sag_hold_ms;
            sag_hold_until_ms_[idx] = (hold_until == 0) ? 1 : hold_until;
        }
    } else {
        sag_start_ms_[idx] = 0;
    }

    // Giữ bản tin cảnh báo trong thời gian sag_hold_ms để kịp truyền đi
    if (sag_hold_until_ms_[idx] != 0) {
        if (static_cast<int32_t>(sag_hold_until_ms_[idx] - ts) > 0) {
            const bool is_crit = (sag_peak_pct_[idx] >= cfg_.sag_crit_pct);
            pushReport(out, count, max_reports,
                       ERR_VOLTAGE_SAG_LOCAL,
                       is_crit ? SEV_CRITICAL : SEV_WARNING,
                       phase_mask,
                       sag_peak_pct_[idx],
                       is_crit ? cfg_.sag_crit_pct : cfg_.sag_warn_pct);
        } else {
            sag_hold_until_ms_[idx] = 0;
            sag_peak_pct_[idx] = 0.0f;
        }
    }
}

void VoltageFaultDetector::checkLooseNeutral(const CleanElectricalData& data,
                                             FaultReport* out, size_t& count, size_t max_reports) {
    // Chỉ kiểm tra khi lưới 3 pha còn điện
    const float u_line_min = min3(data.u_l12, data.u_l23, data.u_l31);
    if (u_line_min < cfg_.line_present_min_v) {
        neutral_active_ = false;
        neutral_start_ms_ = 0;
        return;
    }

    const uint32_t ts = (data.timestamp_ms == 0) ? 1 : data.timestamp_ms;
    const float u_max = max3(data.u_l1n, data.u_l2n, data.u_l3n);
    const float u_min = min3(data.u_l1n, data.u_l2n, data.u_l3n);
    const float spread = u_max - u_min;
    const float u_n_pe = fabsf(data.u_n_pe);

    const bool drift_condition = (spread >= cfg_.neutral_spread_v) &&
                                 (u_max >= cfg_.neutral_high_v) &&
                                 (u_min <= cfg_.neutral_low_v);
    const bool unpe_condition = (u_n_pe >= cfg_.unpe_warn_v);
    const bool fault_condition = drift_condition || unpe_condition;

    const bool recover_drift = (spread <= (cfg_.neutral_spread_v - cfg_.neutral_hyst_v)) ||
                               ((u_max <= (cfg_.neutral_high_v - cfg_.neutral_hyst_v)) &&
                                (u_min >= (cfg_.neutral_low_v + cfg_.neutral_hyst_v)));
    const bool recover_unpe = (u_n_pe <= (cfg_.unpe_warn_v - cfg_.neutral_hyst_v));
    const bool recovered = recover_drift && recover_unpe;

    if (!neutral_active_) {
        if (fault_condition) {
            if (neutral_start_ms_ == 0) {
                neutral_start_ms_ = ts;
            }
            if (isElapsed(ts, neutral_start_ms_, cfg_.neutral_delay_ms)) {
                neutral_active_ = true;
            }
        } else {
            neutral_start_ms_ = 0;
        }
    } else if (recovered) {
        neutral_active_ = false;
        neutral_start_ms_ = 0;
    }

    if (neutral_active_) {
        uint8_t phase_mask = PHASE_NONE;
        if (data.u_l1n >= cfg_.neutral_high_v || data.u_l1n <= cfg_.neutral_low_v) phase_mask |= PHASE_L1;
        if (data.u_l2n >= cfg_.neutral_high_v || data.u_l2n <= cfg_.neutral_low_v) phase_mask |= PHASE_L2;
        if (data.u_l3n >= cfg_.neutral_high_v || data.u_l3n <= cfg_.neutral_low_v) phase_mask |= PHASE_L3;
        if (phase_mask == PHASE_NONE) {
            phase_mask = PHASE_ALL;
        }

        const bool is_crit = (u_n_pe >= cfg_.unpe_crit_v) ||
                             (u_max >= cfg_.over_crit_v) ||
                             (u_min <= cfg_.under_crit_v);
        const bool report_unpe = unpe_condition;
        const float measured = report_unpe ? u_n_pe : spread;
        const float threshold = report_unpe
                                    ? ((u_n_pe >= cfg_.unpe_crit_v) ? cfg_.unpe_crit_v : cfg_.unpe_warn_v)
                                    : cfg_.neutral_spread_v;

        pushReport(out, count, max_reports,
                   ERR_LOOSE_NEUTRAL,
                   is_crit ? SEV_CRITICAL : SEV_WARNING,
                   phase_mask,
                   measured,
                   threshold);
    }
}
taobingu
uauhsduas