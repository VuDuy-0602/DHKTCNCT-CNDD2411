#pragma once
#include <stdint.h>
#include <stddef.h>

// Bitmask đánh dấu pha bị ảnh hưởng
constexpr uint8_t PHASE_NONE = 0x00;
constexpr uint8_t PHASE_L1   = 0x01;
constexpr uint8_t PHASE_L2   = 0x02;
constexpr uint8_t PHASE_L3   = 0x04;
constexpr uint8_t PHASE_ALL  = 0x07;

// Mã lỗi chuẩn hóa nhóm Điện áp (0x02xx)
enum FaultCode : uint16_t {
    ERR_NONE              = 0x0000,
    ERR_OVERVOLTAGE       = 0x0201, // Quá áp kéo dài
    ERR_UNDERVOLTAGE      = 0x0202, // Thấp áp kéo dài
    ERR_VOLTAGE_SAG_LOCAL = 0x0203, // Sụt áp cục bộ khi đóng tải
    ERR_LOOSE_NEUTRAL     = 0x0204  // Lỏng / trôi dây trung tính
};

// Mức độ nghiêm trọng
enum Severity : uint8_t {
    SEV_NONE       = 0,
    SEV_PREDICTIVE = 1, // Dự đoán sớm / Bảo trì
    SEV_WARNING    = 2, // Nguy cơ cao
    SEV_CRITICAL   = 3  // Khẩn cấp
};

// Dữ liệu sạch sau khi lọc nhiễu (từ TV5 đưa vào)
struct CleanElectricalData {
    float u_l1n, u_l2n, u_l3n;  // Điện áp pha - trung tính (V)
    float u_l12, u_l23, u_l31;  // Điện áp dây (V)
    float u_n_pe;               // Điện áp trung tính - tiếp địa (V)
    float i_l1, i_l2, i_l3;     // Dòng điện 3 pha (A)
    float i_leak_ma;            // Dòng rò (mA)
    float temp_busbar[3];       // Nhiệt độ 3 thanh cái (°C)
    float temp_ambient;         // Nhiệt độ trong tủ (°C)
    bool  phase_seq_ok;         // Thứ tự pha đúng/sai
    uint32_t timestamp_ms;      // Mốc thời gian millis()
    bool  data_valid;           // false nếu cảm biến lỗi
};

// Bản ghi sự cố trả về cho FaultManager (TV5)
struct FaultReport {
    FaultCode fault_code;
    Severity  severity;
    uint8_t   affected_phase;
    float     measured_value;
    float     threshold_value;
};