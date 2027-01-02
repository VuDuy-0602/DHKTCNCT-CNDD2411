/**
 * ============================================================================
 * @file    config_pins.h
 * @brief   Bản đồ GPIO cố định & thông số phần cứng mặc định cho hệ thống
 *          Giám sát & Dự đoán Sớm Sự cố Tủ điện (Zero Actuation).
 *
 * Lưu ý ràng buộc cứng trên ESP32-S3-N16R8:
 *  - TUYỆT ĐỐI CẤM dùng GPIO 35, 36, 37 (chiếm dụng nội bộ bởi Octal PSRAM 8MB).
 *  - Mọi cảm biến analog chỉ dùng ADC1 (GPIO 1..10) để không xung đột Wi-Fi.
 *  - Module RS485 tự đảo chiều (2 dây TX/RX), không dùng chân DE/RE.
 * ============================================================================
 */
#pragma once

#include <stdint.h>

namespace fsa {
namespace pins {

#if defined(FSA_TARGET_ESP32S3) || (!defined(FSA_TARGET_ESP32_DEVKIT) && !defined(FSA_NATIVE_TEST))

// --- Ràng buộc phần cứng ESP32-S3-N16R8 ---
// CẤM dùng GPIO 35, 36, 37 (Octal PSRAM 8MB)

// Chừa sẵn cho tương lai: ADC1 DMA đọc 1-3 biến dòng CT SCT-013 + mạch AFE
constexpr int8_t PIN_CT_SCT013_P1 = 1;
constexpr int8_t PIN_CT_SCT013_P2 = 2;
constexpr int8_t PIN_CT_SCT013_P3 = 3;

// Cảm biến môi trường (ADC1 & Digital)
constexpr int8_t PIN_MQ2_ADC      = 4;   // ADC1 qua cầu chia áp <= 3.3V
constexpr int8_t PIN_LDR_ADC      = 5;   // ADC1 phát hiện mở cửa & xung hồ quang
constexpr int8_t PIN_DS18B20_1W   = 6;   // 1-Wire (kéo lên 4.7kΩ)
constexpr int8_t PIN_DHT22_DATA   = 7;   // Chu kỳ đọc tối thiểu >= 2.5s

// Chừa sẵn cho tương lai: I2C0 (SHT30 / MLX90614 / PCF8574)
constexpr int8_t PIN_I2C0_SDA     = 8;
constexpr int8_t PIN_I2C0_SCL     = 9;

// Màn hình LCD SPI2 DMA (ST7789 / ILI9341, buffer trên Octal PSRAM)
constexpr int8_t PIN_LCD_CS       = 10;
constexpr int8_t PIN_LCD_MOSI     = 11;
constexpr int8_t PIN_LCD_SCK      = 12;
constexpr int8_t PIN_LCD_DC       = 13;
constexpr int8_t PIN_LCD_RST      = 14;
constexpr int8_t PIN_LCD_BL       = 21;  // LEDC PWM điều chỉnh độ sáng

// Giao tiếp RS485 tự đảo chiều (Modbus RTU chỉ đọc - UART1)
constexpr uint8_t MFM_UART_NUM    = 1;
constexpr int8_t  PIN_RS485_TX    = 17;  // UART1_TX -> RXD module RS485
constexpr int8_t  PIN_RS485_RX    = 18;  // UART1_RX <- TXD module RS485

#else
// --- Cấu hình song song cho test bàn trên ESP32 DOIT DevKit V1 ---
// Sử dụng UART2 (GPIO 17 TX2 / GPIO 16 RX2) để không xung đột USB Serial0 (GPIO 1/3)
constexpr uint8_t MFM_UART_NUM    = 2;
constexpr int8_t  PIN_RS485_TX    = 17;  // UART2_TX -> RXD module RS485
constexpr int8_t  PIN_RS485_RX    = 16;  // UART2_RX <- TXD module RS485

// Cảm biến môi trường trên ADC1 (GPIO 32..35) khi test bàn với DevKit V1
constexpr int8_t PIN_MQ2_ADC      = 34;
constexpr int8_t PIN_LDR_ADC      = 35;
constexpr int8_t PIN_DS18B20_1W   = 4;
constexpr int8_t PIN_DHT22_DATA   = 27;
#endif

// --- Thông số mặc định giao tiếp Selec MFM384-C-CE ---
constexpr uint8_t  MFM_DEFAULT_SLAVE_ID   = 1;
constexpr uint32_t MFM_DEFAULT_BAUDRATE   = 9600;
constexpr uint32_t MFM_RESPONSE_TIMEOUT_MS = 350;
constexpr uint8_t  MFM_F11_MAX_ERRORS     = 3;  // > 3 chu kỳ lỗi liên tiếp -> bật F11

// --- Thông số mặc định tủ thực hành panel_3p_lab01 ---
#ifndef FSA_CT_PRIMARY_DEFAULT
#define FSA_CT_PRIMARY_DEFAULT 50
#endif
#ifndef FSA_CT_SECONDARY_DEFAULT
#define FSA_CT_SECONDARY_DEFAULT 5
#endif
#ifndef FSA_RATED_CURRENT_A_DEFAULT
#define FSA_RATED_CURRENT_A_DEFAULT 0.0f
#endif

constexpr uint16_t DEFAULT_CT_PRIMARY     = FSA_CT_PRIMARY_DEFAULT;     // 50A
constexpr uint16_t DEFAULT_CT_SECONDARY   = FSA_CT_SECONDARY_DEFAULT;   // 5A
constexpr float    DEFAULT_RATED_CURRENT_A = FSA_RATED_CURRENT_A_DEFAULT; // 0 = chưa cấu hình

}  // namespace pins
}  // namespace fsa
