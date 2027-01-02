// SerialAgent — FFI for Rust serial framing helpers (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>

extern "C" {
int32_t sa_serial_build_frame(const uint8_t* payload_ptr, uint32_t payload_len,
                              const uint8_t* header_ptr, uint32_t header_len,
                              const uint8_t* tail_ptr, uint32_t tail_len,
                              uint32_t checksum_type, int32_t include_header,
                              int32_t crc_hi_first, uint8_t* out_buf, uint32_t out_cap,
                              uint32_t* out_len);
}
