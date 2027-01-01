/*
 * SerialAgent — FFI mirror for Rust sa_gear crate (GPL-3.0-or-later)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <cstdint>

extern "C" {
uint32_t sa_gear_runtime_version();
int64_t sa_gear_load(const uint8_t* wasm_ptr, uint32_t wasm_len,
                     uint8_t* meta_out, uint32_t meta_cap, uint32_t* meta_needed);
int32_t sa_gear_feed(int64_t handle, const uint8_t* data_ptr, uint32_t data_len,
                     uint8_t* out_buf, uint32_t out_cap, uint32_t* out_len,
                     uint8_t* res_buf, uint32_t res_cap, uint32_t* res_len);
int32_t sa_gear_poll(int64_t handle, int64_t now_ms, uint8_t* buf, uint32_t cap, uint32_t* len_out);
void sa_gear_unload(int64_t handle);
const char* sa_gear_last_error();
}
