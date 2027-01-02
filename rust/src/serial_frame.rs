// Clean-room serial frame checksum & framing helpers (GPL-3.0-or-later).
// Pure std implementation; exposed via C ABI for the Qt serial assistant UI.

use crate::modbus::crc16;

pub const CK_NONE: u32 = 0;
pub const CK_SUM8: u32 = 1;
pub const CK_XOR8: u32 = 2;
pub const CK_CRC16_MODBUS: u32 = 3;
pub const CK_CRC16_CCITT: u32 = 4;

#[must_use]
pub fn sum8(data: &[u8]) -> u8 {
    data.iter().fold(0u8, |acc, &b| acc.wrapping_add(b))
}

#[must_use]
pub fn xor8(data: &[u8]) -> u8 {
    data.iter().fold(0u8, |acc, &b| acc ^ b)
}

/// CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, xorout 0.
#[must_use]
pub fn crc16_ccitt_false(data: &[u8]) -> u16 {
    let mut crc: u16 = 0xFFFF;
    for &b in data {
        crc ^= (b as u16) << 8;
        for _ in 0..8 {
            if crc & 0x8000 != 0 {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc <<= 1;
            }
        }
    }
    crc
}

#[must_use]
pub fn build_frame(
    payload: &[u8],
    header: &[u8],
    tail: &[u8],
    checksum_type: u32,
    include_header: bool,
    crc_hi_first: bool,
) -> Result<Vec<u8>, String> {
    let mut covered = Vec::with_capacity(header.len() + payload.len());
    if include_header {
        covered.extend_from_slice(header);
    }
    covered.extend_from_slice(payload);

    let mut out = Vec::with_capacity(header.len() + payload.len() + tail.len() + 2);
    out.extend_from_slice(header);
    out.extend_from_slice(payload);

    match checksum_type {
        CK_NONE => {}
        CK_SUM8 => out.push(sum8(&covered)),
        CK_XOR8 => out.push(xor8(&covered)),
        CK_CRC16_MODBUS | CK_CRC16_CCITT => {
            let crc = if checksum_type == CK_CRC16_MODBUS {
                crc16(&covered)
            } else {
                crc16_ccitt_false(&covered)
            };
            if crc_hi_first {
                out.push(((crc >> 8) & 0xFF) as u8);
                out.push((crc & 0xFF) as u8);
            } else {
                out.push((crc & 0xFF) as u8);
                out.push(((crc >> 8) & 0xFF) as u8);
            }
        }
        other => return Err(format!("未知校验类型编号 {other}")),
    }

    out.extend_from_slice(tail);
    Ok(out)
}

/// C ABI: writes up to out_cap bytes and sets *out_len to produced length (even if > out_cap, caller checks).
#[no_mangle]
pub unsafe extern "C" fn sa_serial_build_frame(
    payload_ptr: *const u8,
    payload_len: u32,
    header_ptr: *const u8,
    header_len: u32,
    tail_ptr: *const u8,
    tail_len: u32,
    checksum_type: u32,
    include_header: i32,
    crc_hi_first: i32,
    out_buf: *mut u8,
    out_cap: u32,
    out_len: *mut u32,
) -> i32 {
    if payload_ptr.is_null() && payload_len > 0 {
        return -1;
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
    let payload: &[u8] = if payload_len == 0 {
        &[]
    } else {
        std::slice::from_raw_parts(payload_ptr, payload_len as usize)
    };
    let header: &[u8] = if header_len == 0 || header_ptr.is_null() {
        &[]
    } else {
        std::slice::from_raw_parts(header_ptr, header_len as usize)
    };
    let tail: &[u8] = if tail_len == 0 || tail_ptr.is_null() {
        &[]
    } else {
        std::slice::from_raw_parts(tail_ptr, tail_len as usize)
    };

    match build_frame(
        payload,
        header,
        tail,
        checksum_type,
        include_header != 0,
        crc_hi_first != 0,
    ) {
        Ok(bytes) => {
            let needed = bytes.len();
            if !out_buf.is_null() && out_cap > 0 {
                let n = needed.min(out_cap as usize);
                std::ptr::copy_nonoverlapping(bytes.as_ptr(), out_buf, n);
            }
            if !out_len.is_null() {
                *out_len = needed as u32;
            }
            if needed > out_cap as usize {
                -2
            } else {
                0
            }
        }
        Err(_) => -3,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_crc_vectors() {
        assert_eq!(crc16(b"123456789"), 0x4B37);
        assert_eq!(crc16_ccitt_false(b"123456789"), 0x29B1);
        assert_eq!(sum8(&[1, 2, 3, 255]), 5);
        assert_eq!(xor8(&[0xAA, 0x55, 0xFF]), 0x00);
    }

    #[test]
    fn build_frame_variants() {
        // Modbus standard frame 01 03 00 00 00 01 has CRC value 0x0A84 -> wire low-byte-first bytes 84 0A
        let f = build_frame(&[0x01, 0x03, 0x00, 0x00, 0x00, 0x01], &[], &[], CK_CRC16_MODBUS, true, false).unwrap();
        assert_eq!(f, vec![0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A]);
        // Same with high byte first -> 0A 84
        let f2 = build_frame(&[0x01, 0x03, 0x00, 0x00, 0x00, 0x01], &[], &[], CK_CRC16_MODBUS, true, true).unwrap();
        assert_eq!(&f2[6..], &[0x0A, 0x84]);
        // Header excluded from CRC: payload [0x01], header [0xAA], tail [0x0D, 0x0A], XOR8 = 0x01
        let f3 = build_frame(&[0x01], &[0xAA], &[0x0D, 0x0A], CK_XOR8, false, false).unwrap();
        assert_eq!(f3, vec![0xAA, 0x01, 0x01, 0x0D, 0x0A]);
        // Include header in XOR -> AA ^ 01 = AB
        let f4 = build_frame(&[0x01], &[0xAA], &[], CK_XOR8, true, false).unwrap();
        assert_eq!(f4, vec![0xAA, 0x01, 0xAB]);
        assert!(build_frame(&[1], &[], &[], 99, true, false).is_err());
    }
}
