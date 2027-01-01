// SerialAgent Modbus Rust FFI bridge (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

struct SaByteTransport {
  void* user_data;
  bool (*write_all)(void*, const uint8_t*, size_t);
  bool (*read_exact)(void*, uint8_t*, size_t, uint32_t);
  void (*flush_input)(void*);
};

struct SaModbusReadRequest {
  uint32_t mode; // 0 = RTU, 1 = TCP
  uint8_t unit_id;
  uint8_t function_code;
  uint16_t start_address;
  uint16_t quantity;
  uint32_t timeout_ms;
};

static constexpr int kSaMaxModbusFrame = 300;

struct SaModbusReadResponse {
  int32_t status;
  uint32_t exception_code;
  uint32_t data_offset;
  uint32_t data_len;
  uint32_t tx_len;
  uint32_t rx_len;
  uint8_t tx_frame[kSaMaxModbusFrame];
  uint8_t rx_frame[kSaMaxModbusFrame];
};

static_assert(std::is_standard_layout_v<SaModbusReadRequest>);
static_assert(sizeof(SaModbusReadRequest) == 16, "SaModbusReadRequest ABI size mismatch");
static_assert(offsetof(SaModbusReadResponse, tx_frame) == 24, "SaModbusReadResponse offset mismatch");
static_assert(sizeof(SaModbusReadResponse) == 24 + 2 * kSaMaxModbusFrame, "SaModbusReadResponse size mismatch");

extern "C" void sa_modbus_read(SaByteTransport* transport,
                              const SaModbusReadRequest* req,
                              SaModbusReadResponse* out);

inline constexpr int kSaMbOk            = 0;
inline constexpr int kSaMbErrTimeout    = -4;
inline constexpr int kSaMbErrException  = -7;
