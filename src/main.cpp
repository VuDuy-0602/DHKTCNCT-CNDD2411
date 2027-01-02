/**
 * ============================================================================
 * @file    main.cpp
 * @brief   Điểm khởi chạy Phase 1 — Đọc Selec MFM384-C-CE (100% chỉ đọc,
 *          tự động chuyển đổi CDAB <-> ABCD) và phân tích dự đoán sự cố sớm.
 *
 * Hỗ trợ song song:
 *  - [env:esp32-s3-n16r8]      (UART1: TX=GPIO17, RX=GPIO18)
 *  - [env:esp32doit-devkit-v1] (UART2: TX=GPIO17, RX=GPIO16)
 * ============================================================================
 */
#ifndef FSA_NATIVE_TEST

#include <Arduino.h>

#include "config_pins.h"
#include "drivers/mfm384_analytics.h"
#include "drivers/mfm384_modbus.h"

namespace {

HardwareSerial              g_rs485_serial(fsa::pins::MFM_UART_NUM);
fsa::mfm::ArduinoRs485Transport g_rs485_transport(g_rs485_serial);
fsa::mfm::Mfm384Modbus*     g_mfm_driver = nullptr;
fsa::mfm::Mfm384Analyzer    g_mfm_analyzer;

uint32_t g_last_report_ms = 0;
constexpr uint32_t REPORT_INTERVAL_MS = 2000;

const char* endiannessName(fsa::mfm::EndiannessMode mode) {
  return (mode == fsa::mfm::EndiannessMode::ABCD) ? "ABCD" : "CDAB";
}

void printTelemetryJson(const fsa::mfm::Mfm384Telemetry&       tel,
                        const fsa::mfm::Mfm384ConfigInfo&      mcfg,
                        const fsa::mfm::Mfm384AnalyticsResult& an) {
  // Xuất log JSON gọn (chuẩn bị trực tiếp cho topic cabinet/<id>/telemetry ở Phase 1b)
  Serial.printf(
      "{\"status\":\"%s\",\"f11\":%s,\"endian\":\"%s\",\"sw\":%u,"
      "\"ct\":\"%u/%u\",\"nw\":%u,"
      "\"vln\":[%.1f,%.1f,%.1f],\"vll\":[%.1f,%.1f,%.1f],"
      "\"i\":[%.2f,%.2f,%.2f],\"in\":%.2f,\"pf\":%.3f,\"hz\":%.2f,"
      "\"thd_v_max\":%.2f,\"thd_i_max\":%.2f,\"pseq\":%u,"
      "\"kwh\":%.2f,\"dmd_i_max\":%.2f,\"aux_int\":%.0f,\"run_hr\":%.1f,"
      "\"flags\":{\"f01_p\":%d,\"f01_f\":%d,\"f02_loss\":%d,\"f02_rev\":%d,"
      "\"f03_p\":%d,\"f03_f\":%d,\"in_p\":%d,\"rev_ct\":%u,\"thd_p\":%d}}\n",
      fsa::mfm::Mfm384Analyzer::statusToString(an.overall_status),
      tel.comm_fault_f11 ? "true" : "false",
      endiannessName(tel.active_endianness),
      static_cast<unsigned>(tel.endianness_switch_count),
      static_cast<unsigned>(mcfg.ct_primary),
      static_cast<unsigned>(mcfg.ct_secondary),
      static_cast<unsigned>(mcfg.network_type),
      tel.v1n, tel.v2n, tel.v3n,
      tel.v12, tel.v23, tel.v31,
      tel.i1, tel.i2, tel.i3,
      tel.neutral_current, tel.avg_pf, tel.frequency,
      an.thd_v_max_pct, an.thd_i_max_pct,
      static_cast<unsigned>(tel.phase_sequence),
      tel.total_net_kwh, an.effective_demand_current_a,
      tel.auxiliary_interrupt, tel.run_hour,
      an.f01_open_neutral_predict ? 1 : 0,
      an.f01_open_neutral_fault ? 1 : 0,
      an.f02_phase_loss_fault ? 1 : 0,
      an.f02_phase_reverse_fault ? 1 : 0,
      an.f03_overload_predict ? 1 : 0,
      an.f03_overload_fault ? 1 : 0,
      an.neutral_overload_predict ? 1 : 0,
      static_cast<unsigned>(an.reverse_ct_suspect_mask),
      (an.f05_thd_v_predict || an.f05_thd_i_predict) ? 1 : 0);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[FSA] Khoi dong giam sat Selec MFM384-C-CE (100% chi doc, Auto CDAB/ABCD)");

  // Khởi tạo UART RS485 tự đảo chiều (chỉ 2 dây TX/RX, không dùng DE/RE)
  g_rs485_transport.begin(fsa::pins::MFM_DEFAULT_BAUDRATE,
                          fsa::pins::PIN_RS485_RX,
                          fsa::pins::PIN_RS485_TX);

  fsa::mfm::Mfm384DriverConfig drv_cfg{};
  drv_cfg.slave_id              = fsa::pins::MFM_DEFAULT_SLAVE_ID;
  drv_cfg.response_timeout_ms   = fsa::pins::MFM_RESPONSE_TIMEOUT_MS;
  drv_cfg.f11_error_threshold   = fsa::pins::MFM_F11_MAX_ERRORS;
  drv_cfg.endianness_mode       = fsa::mfm::EndiannessMode::AUTO;  // Tự động CDAB <-> ABCD
  drv_cfg.expected_ct_primary   = fsa::pins::DEFAULT_CT_PRIMARY;   // 50A
  drv_cfg.expected_ct_secondary = fsa::pins::DEFAULT_CT_SECONDARY; // 5A
  drv_cfg.enable_block5         = true;
  drv_cfg.enable_block6_energy  = true;
  drv_cfg.enable_block6_harmonic = false;  // Bật sau khi xác nhận offset 143/142 trên đồng hồ thật

  static fsa::mfm::Mfm384Modbus s_mfm_driver(g_rs485_transport, drv_cfg);
  g_mfm_driver = &s_mfm_driver;

  fsa::mfm::MfmAnalyticsConfig an_cfg{};
  an_cfg.rated_current_a = fsa::pins::DEFAULT_RATED_CURRENT_A;  // 0.0f = chờ cấu hình I_đm thực tế
  g_mfm_analyzer.setConfig(an_cfg);
}

void loop() {
  // Arduino-ESP32 chạy loop() trên Core 1 (thời gian thực)
  const uint32_t now_ms = millis();
  if (g_mfm_driver != nullptr) {
    (void)g_mfm_driver->poll(now_ms);

    if ((now_ms - g_last_report_ms) >= REPORT_INTERVAL_MS) {
      g_last_report_ms = now_ms;
      const auto& tel  = g_mfm_driver->telemetry();
      const auto& mcfg = g_mfm_driver->meterConfig();
      const auto  an   = g_mfm_analyzer.analyze(tel, mcfg);
      printTelemetryJson(tel, mcfg, an);
    }
  }
  // Nhường CPU ngắn 10ms, không chặn luồng
  delay(10);
}

#endif  // FSA_NATIVE_TEST