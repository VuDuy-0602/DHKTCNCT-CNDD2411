#pragma once
#include "fault_types.h"

struct VoltageThresholdConfig {
    // 1. Ngưỡng Quá áp / Thấp áp pha (danh định 220V)
    float over_warn_v         = 242.0f;  // +10%
    float over_crit_v         = 253.0f;  // +15%
    float under_warn_v        = 198.0f;  // -10%
    float under_crit_v        = 187.0f;  // -15%
    float voltage_hyst_v      = 5.0f;    // Vùng trễ hồi phục (V)
    uint32_t over_delay_ms    = 3000;    // Duy trì 3s mới báo quá áp
    uint32_t under_delay_ms   = 3000;    // Duy trì 3s mới báo thấp áp

    // 2. Ngưỡng Sụt áp cục bộ khi đóng tải
    float sag_warn_pct        = 6.0f;    // Sụt >= 6% so với điện áp nền
    float sag_crit_pct        = 10.0f;   // Sụt >= 10% là mức nghiêm trọng
    float load_step_a         = 3.0f;    // Bước tăng dòng xác nhận đang đóng tải (A)
    uint32_t load_window_ms   = 2500;    // Cửa sổ theo dõi sau khi đóng tải
    uint32_t sag_min_ms       = 200;     // Sụt tối thiểu 200ms (lọc nhiễu gai)
    uint32_t sag_hold_ms      = 5000;    // Giữ bản tin cảnh báo 5s để kịp truyền đi

    // 3. Ngưỡng Lỏng dây trung tính (Trôi điểm trung tính)
    float line_present_min_v  = 320.0f;  // Ngưỡng xác nhận lưới 3 pha còn điện
    float neutral_spread_v    = 20.0f;   // Chênh lệch Umax - Umin >= 20V
    float neutral_high_v      = 240.0f;  // Ngưỡng pha bị đẩy lên cao khi đứt N
    float neutral_low_v       = 200.0f;  // Ngưỡng pha bị kéo xuống thấp khi đứt N
    float unpe_warn_v         = 10.0f;   // Điện áp N-PE cảnh báo (V)
    float unpe_crit_v         = 20.0f;   // Điện áp N-PE nguy hiểm (V)
    float neutral_hyst_v      = 4.0f;    // Vùng trễ hồi phục lỗi trung tính
    uint32_t neutral_delay_ms = 2000;    // Duy trì 2s mới xác nhận lỏng N
};

class VoltageFaultDetector {
public:
    explicit VoltageFaultDetector(const VoltageThresholdConfig& cfg = VoltageThresholdConfig());

    void setConfig(const VoltageThresholdConfig& cfg);
    void reset();

    size_t update(const CleanElectricalData& data, FaultReport* out_reports, size_t max_reports);

private:
    VoltageThresholdConfig cfg_;
    bool initialized_;

    bool     over_active_[3];
    uint32_t over_start_ms_[3];
    bool     under_active_[3];
    uint32_t under_start_ms_[3];

    float    u_baseline_[3];
    float    prev_i_[3];
    uint32_t load_event_until_ms_[3];
    uint32_t sag_start_ms_[3];
    uint32_t sag_hold_until_ms_[3];
    float    sag_peak_pct_[3];

    bool     neutral_active_;
    uint32_t neutral_start_ms_;

    void checkOverUnderVoltage(uint8_t idx, float u_phase, uint32_t now_ms,
                               FaultReport* out, size_t& count, size_t max_reports);
    void checkLocalVoltageSag(uint8_t idx, float u_phase, float i_phase, uint32_t now_ms,
                              FaultReport* out, size_t& count, size_t max_reports);
    void checkLooseNeutral(const CleanElectricalData& data,
                           FaultReport* out, size_t& count, size_t max_reports);

    static bool isElapsed(uint32_t now_ms, uint32_t start_ms, uint32_t duration_ms);
    static void pushReport(FaultReport* out, size_t& count, size_t max_reports,
                           FaultCode code, Severity sev, uint8_t phase_mask,
                           float measured, float threshold);
};