// Serial Agent clean-room protocol engines (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

mod modbus;
mod serial_frame;

pub use modbus::{sa_modbus_read, SaByteTransport, SaModbusReadRequest, SaModbusReadResponse};
pub use serial_frame::sa_serial_build_frame;
