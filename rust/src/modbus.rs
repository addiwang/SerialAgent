// Clean-room Modbus RTU / Modbus TCP client protocol engine (GPL-3.0-or-later).
// Implemented from public Modbus Application Protocol Specification V1.1b3 framing rules.
// Pure std; byte transport is provided by the host through synchronous C callbacks.

use std::ffi::c_void;
use std::ptr;
use std::sync::atomic::{AtomicU16, Ordering};

pub const SA_MB_OK: i32 = 0;
pub const SA_MB_ERR_INVALID_ARG: i32 = -1;
pub const SA_MB_ERR_UNSUPPORTED_FUNC: i32 = -2;
pub const SA_MB_ERR_WRITE_FAILED: i32 = -3;
pub const SA_MB_ERR_TIMEOUT: i32 = -4;
pub const SA_MB_ERR_CRC: i32 = -5;
pub const SA_MB_ERR_UNIT_MISMATCH: i32 = -6;
pub const SA_MB_ERR_EXCEPTION: i32 = -7;
pub const SA_MB_ERR_FUNCTION_MISMATCH: i32 = -8;
pub const SA_MB_ERR_MALFORMED: i32 = -9;

const MAX_FRAME: usize = 300;

#[repr(C)]
pub struct SaByteTransport {
    pub user_data: *mut c_void,
    pub write_all: Option<unsafe extern "C" fn(*mut c_void, *const u8, usize) -> bool>,
    pub read_exact: Option<unsafe extern "C" fn(*mut c_void, *mut u8, usize, u32) -> bool>,
    pub flush_input: Option<unsafe extern "C" fn(*mut c_void)>,
}

#[repr(C)]
pub struct SaModbusReadRequest {
    pub mode: u32, // 0 = Modbus RTU, 1 = Modbus TCP
    pub unit_id: u8,
    pub function_code: u8,
    pub start_address: u16,
    pub quantity: u16,
    pub timeout_ms: u32,
}

#[repr(C)]
pub struct SaModbusReadResponse {
    pub status: i32,
    pub exception_code: u32,
    pub data_offset: u32,
    pub data_len: u32,
    pub tx_len: u32,
    pub rx_len: u32,
    pub tx_frame: [u8; MAX_FRAME],
    pub rx_frame: [u8; MAX_FRAME],
}

impl Default for SaModbusReadResponse {
    fn default() -> Self {
        Self {
            status: SA_MB_ERR_MALFORMED,
            exception_code: 0,
            data_offset: 0,
            data_len: 0,
            tx_len: 0,
            rx_len: 0,
            tx_frame: [0u8; MAX_FRAME],
            rx_frame: [0u8; MAX_FRAME],
        }
    }
}

#[derive(Debug, PartialEq, Eq)]
struct MbError {
    code: i32,
    exception: u32,
}

fn err(code: i32) -> MbError {
    MbError { code, exception: 0 }
}

pub fn crc16(data: &[u8]) -> u16 {
    let mut crc: u16 = 0xFFFF;
    for &b in data {
        crc ^= b as u16;
        for _ in 0..8 {
            if crc & 1 != 0 {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    crc
}

pub fn build_rtu_request(unit_id: u8, func: u8, start: u16, qty: u16) -> Vec<u8> {
    let mut f = vec![
        unit_id,
        func,
        (start >> 8) as u8,
        (start & 0xFF) as u8,
        (qty >> 8) as u8,
        (qty & 0xFF) as u8,
    ];
    let crc = crc16(&f);
    f.push((crc & 0xFF) as u8);
    f.push((crc >> 8) as u8);
    f
}

pub fn build_tcp_request(tid: u16, unit_id: u8, func: u8, start: u16, qty: u16) -> Vec<u8> {
    vec![
        (tid >> 8) as u8,
        (tid & 0xFF) as u8,
        0x00,
        0x00,
        0x00,
        0x06,
        unit_id,
        func,
        (start >> 8) as u8,
        (start & 0xFF) as u8,
        (qty >> 8) as u8,
        (qty & 0xFF) as u8,
    ]
}

fn valid_function(func: u8) -> bool {
    matches!(func, 0x01 | 0x02 | 0x03 | 0x04)
}

fn validate_response_pdu(pdu: &[u8], expected_func: u8) -> Result<(usize, usize), MbError> {
    if pdu.len() < 2 {
        return Err(err(SA_MB_ERR_MALFORMED));
    }
    let func = pdu[0];
    if func & 0x80 != 0 {
        return Err(MbError { code: SA_MB_ERR_EXCEPTION, exception: pdu[1] as u32 });
    }
    if func != expected_func {
        return Err(err(SA_MB_ERR_FUNCTION_MISMATCH));
    }
    let byte_count = pdu[1] as usize;
    if pdu.len() != byte_count + 2 {
        return Err(err(SA_MB_ERR_MALFORMED));
    }
    // Offset of data within pdu is 2
    Ok((2, byte_count))
}

fn write_frame_to(dst: &mut [u8; MAX_FRAME], src: &[u8]) -> u32 {
    let n = src.len().min(MAX_FRAME);
    dst[..n].copy_from_slice(&src[..n]);
    n as u32
}

struct TransportAdapter<'a> {
    raw: &'a SaByteTransport,
}

impl<'a> TransportAdapter<'a> {
    fn write(&self, bytes: &[u8]) -> bool {
        match self.raw.write_all {
            Some(f) => unsafe { f(self.raw.user_data, bytes.as_ptr(), bytes.len()) },
            None => false,
        }
    }

    fn read_exact(&self, buf: &mut [u8], timeout_ms: u32) -> bool {
        match self.raw.read_exact {
            Some(f) => unsafe { f(self.raw.user_data, buf.as_mut_ptr(), buf.len(), timeout_ms) },
            None => false,
        }
    }

    fn flush(&self) {
        if let Some(f) = self.raw.flush_input {
            unsafe { f(self.raw.user_data) };
        }
    }
}

static NEXT_TID: AtomicU16 = AtomicU16::new(1);

fn transact(t: &TransportAdapter, req: &SaModbusReadRequest, out: &mut SaModbusReadResponse) -> Result<(), MbError> {
    if req.quantity == 0 || req.quantity > 2000 {
        return Err(err(SA_MB_ERR_INVALID_ARG));
    }
    if !valid_function(req.function_code) {
        return Err(err(SA_MB_ERR_UNSUPPORTED_FUNC));
    }
    let timeout_ms = if req.timeout_ms == 0 { 1200 } else { req.timeout_ms.min(30_000) };

    if req.mode == 0 {
        t.flush();
        let tx = build_rtu_request(req.unit_id, req.function_code, req.start_address, req.quantity);
        if !t.write(&tx) {
            return Err(err(SA_MB_ERR_WRITE_FAILED));
        }
        out.tx_len = write_frame_to(&mut out.tx_frame, &tx);

        let mut head2 = [0u8; 2];
        if !t.read_exact(&mut head2, timeout_ms) {
            return Err(err(SA_MB_ERR_TIMEOUT));
        }
        out.rx_frame[0] = head2[0];
        out.rx_frame[1] = head2[1];
        out.rx_len = 2;

        if head2[1] & 0x80 != 0 {
            let mut tail3 = [0u8; 3];
            if !t.read_exact(&mut tail3, timeout_ms) {
                return Err(err(SA_MB_ERR_TIMEOUT));
            }
            out.rx_frame[2..5].copy_from_slice(&tail3);
            out.rx_len = 5;
        } else {
            let mut bc = [0u8; 1];
            if !t.read_exact(&mut bc, timeout_ms) {
                return Err(err(SA_MB_ERR_TIMEOUT));
            }
            out.rx_frame[2] = bc[0];
            let rest_len = bc[0] as usize + 2; // data + crc
            if 3 + rest_len > MAX_FRAME {
                return Err(err(SA_MB_ERR_MALFORMED));
            }
            if !t.read_exact(&mut out.rx_frame[3..3 + rest_len], timeout_ms) {
                return Err(err(SA_MB_ERR_TIMEOUT));
            }
            out.rx_len = (3 + rest_len) as u32;
        }

        let rx = &out.rx_frame[..out.rx_len as usize];
        if rx.len() < 5 {
            return Err(err(SA_MB_ERR_MALFORMED));
        }
        let calc_crc = crc16(&rx[..rx.len() - 2]);
        let wire_crc = (rx[rx.len() - 2] as u16) | ((rx[rx.len() - 1] as u16) << 8);
        if calc_crc != wire_crc {
            return Err(err(SA_MB_ERR_CRC));
        }
        if rx[0] != req.unit_id {
            return Err(err(SA_MB_ERR_UNIT_MISMATCH));
        }
        let (pdu_off, pdu_len) = validate_response_pdu(&rx[1..rx.len() - 2], req.function_code)?;
        out.data_offset = (1 + pdu_off) as u32;
        out.data_len = pdu_len as u32;
        Ok(())
    } else if req.mode == 1 {
        t.flush();
        let tid = NEXT_TID.fetch_add(1, Ordering::Relaxed);
        let tx = build_tcp_request(tid, req.unit_id, req.function_code, req.start_address, req.quantity);
        if !t.write(&tx) {
            return Err(err(SA_MB_ERR_WRITE_FAILED));
        }
        out.tx_len = write_frame_to(&mut out.tx_frame, &tx);

        let mut hdr7 = [0u8; 7];
        if !t.read_exact(&mut hdr7, timeout_ms) {
            return Err(err(SA_MB_ERR_TIMEOUT));
        }
        out.rx_frame[..7].copy_from_slice(&hdr7);
        let len_field = ((hdr7[4] as usize) << 8) | (hdr7[5] as usize);
        if len_field < 2 || 6 + len_field > MAX_FRAME {
            return Err(err(SA_MB_ERR_MALFORMED));
        }
        let remaining = len_field - 1; // after unit_id
        if remaining > 0 && !t.read_exact(&mut out.rx_frame[7..7 + remaining], timeout_ms) {
            return Err(err(SA_MB_ERR_TIMEOUT));
        }
        out.rx_len = (6 + len_field) as u32;

        let rx = &out.rx_frame[..out.rx_len as usize];
        let rx_tid = ((rx[0] as u16) << 8) | (rx[1] as u16);
        let proto_id = ((rx[2] as u16) << 8) | (rx[3] as u16);
        if rx_tid != tid || proto_id != 0 {
            return Err(err(SA_MB_ERR_MALFORMED));
        }
        if rx[6] != req.unit_id {
            return Err(err(SA_MB_ERR_UNIT_MISMATCH));
        }
        // PDU is rx[7..], length is len_field - 1
        let (pdu_off, pdu_len) = validate_response_pdu(&rx[7..], req.function_code)?;
        out.data_offset = (7 + pdu_off) as u32;
        out.data_len = pdu_len as u32;
        Ok(())
    } else {
        Err(err(SA_MB_ERR_INVALID_ARG))
    }
}

/// # Safety
/// Caller guarantees valid non-null pointers for transport, req and out; user_data and
/// callbacks must remain valid for the duration of this synchronous call.
#[no_mangle]
pub unsafe extern "C" fn sa_modbus_read(
    transport: *mut SaByteTransport,
    req: *const SaModbusReadRequest,
    out: *mut SaModbusReadResponse,
) {
    if transport.is_null() || req.is_null() || out.is_null() {
        return;
    }
    ptr::write(out, SaModbusReadResponse::default());
    let t = &*transport;
    let r = &*req;
    let o = &mut *out;
    let adapter = TransportAdapter { raw: t };

    match transact(&adapter, r, o) {
        Ok(()) => {
            o.status = SA_MB_OK;
            o.exception_code = 0;
        }
        Err(e) => {
            o.status = e.code;
            o.exception_code = e.exception;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;

    struct FakeBus {
        script: Vec<Vec<u8>>, // successive read_exact chunks
        idx: usize,
        written: Vec<u8>,
        flushed: usize,
    }

    thread_local! {
        static BUS: RefCell<FakeBus> = RefCell::new(FakeBus { script: vec![], idx: 0, written: vec![], flushed: 0 });
    }

    unsafe extern "C" fn fake_write(_u: *mut c_void, p: *const u8, n: usize) -> bool {
        BUS.with(|b| {
            let mut b = b.borrow_mut();
            b.written.extend_from_slice(std::slice::from_raw_parts(p, n));
        });
        true
    }

    unsafe extern "C" fn fake_read(_u: *mut c_void, p: *mut u8, n: usize, _t: u32) -> bool {
        BUS.with(|b| {
            let mut b = b.borrow_mut();
            if b.idx >= b.script.len() {
                return false;
            }
            let chunk = b.script[b.idx].clone();
            b.idx += 1;
            if chunk.len() != n {
                return false;
            }
            ptr::copy_nonoverlapping(chunk.as_ptr(), p, n);
            true
        })
    }

    unsafe extern "C" fn fake_flush(_u: *mut c_void) {
        BUS.with(|b| b.borrow_mut().flushed += 1);
    }

    fn run_with_script(script: Vec<Vec<u8>>, req: SaModbusReadRequest) -> SaModbusReadResponse {
        BUS.with(|b| *b.borrow_mut() = FakeBus { script, idx: 0, written: vec![], flushed: 0 });
        let mut t = SaByteTransport {
            user_data: ptr::null_mut(),
            write_all: Some(fake_write),
            read_exact: Some(fake_read),
            flush_input: Some(fake_flush),
        };
        let mut out = SaModbusReadResponse::default();
        unsafe { sa_modbus_read(&mut t, &req, &mut out) };
        out
    }

    fn make_rtu_frame(unit: u8, pdu: &[u8]) -> Vec<u8> {
        let mut v = vec![unit];
        v.extend_from_slice(pdu);
        let c = crc16(&v);
        v.push((c & 0xFF) as u8);
        v.push((c >> 8) as u8);
        v
    }

    #[test]
    fn crc_vectors_match_standard() {
        let c1 = crc16(&[1, 3, 0, 0, 0, 1]);
        assert_eq!(c1, 0x0A84);
        let c2 = crc16(&[1, 3, 0, 0, 0, 2]);
        assert_eq!(c2, 0x0BC4);
    }

    #[test]
    fn rtu_read_holding_registers_success() {
        // unit 1, func 3, 2 registers: 0x1234, 0x5678
        let frame = make_rtu_frame(1, &[3, 4, 0x12, 0x34, 0x56, 0x78]);
        let script = vec![vec![frame[0], frame[1]], vec![frame[2]], frame[3..].to_vec()];
        let out = run_with_script(
            script,
            SaModbusReadRequest { mode: 0, unit_id: 1, function_code: 3, start_address: 0, quantity: 2, timeout_ms: 500 },
        );
        assert_eq!(out.status, SA_MB_OK);
        assert_eq!(out.data_len, 4);
        assert_eq!(&out.rx_frame[out.data_offset as usize..(out.data_offset + out.data_len) as usize], &[0x12, 0x34, 0x56, 0x78]);
        assert_eq!(&out.tx_frame[..out.tx_len as usize], &[1, 3, 0, 0, 0, 2, 0xC4, 0x0B]);
    }

    #[test]
    fn rtu_modbus_exception_and_crc_error_detected() {
        let exc = make_rtu_frame(1, &[0x83, 2]);
        let script = vec![vec![exc[0], exc[1]], exc[2..].to_vec()];
        let out = run_with_script(
            script,
            SaModbusReadRequest { mode: 0, unit_id: 1, function_code: 3, start_address: 999, quantity: 1, timeout_ms: 500 },
        );
        assert_eq!(out.status, SA_MB_ERR_EXCEPTION);
        assert_eq!(out.exception_code, 2);

        let mut bad = make_rtu_frame(1, &[3, 2, 0x12, 0x34]);
        bad[3] ^= 0xFF;
        let script2 = vec![vec![bad[0], bad[1]], vec![bad[2]], bad[3..].to_vec()];
        let out2 = run_with_script(
            script2,
            SaModbusReadRequest { mode: 0, unit_id: 1, function_code: 3, start_address: 0, quantity: 1, timeout_ms: 500 },
        );
        assert_eq!(out2.status, SA_MB_ERR_CRC);
    }

    #[test]
    fn tcp_mbap_success_and_wrong_tid_rejected() {
        // NEXT_TID.fetch_add(1) returns current NEXT_TID on next transaction.
        let tid = NEXT_TID.load(Ordering::Relaxed);
        let req = || SaModbusReadRequest { mode: 1, unit_id: 5, function_code: 3, start_address: 10, quantity: 1, timeout_ms: 200 };

        let rx = vec![(tid >> 8) as u8, (tid & 0xFF) as u8, 0, 0, 0, 5, 5, 3, 2, 0x01, 0xF4];
        assert_eq!(rx.len(), 11);
        let out = run_with_script(vec![rx[..7].to_vec(), rx[7..].to_vec()], req());
        assert_eq!(out.status, SA_MB_OK);
        assert_eq!(out.data_len, 2);
        assert_eq!(&out.tx_frame[..out.tx_len as usize], &[((tid >> 8) as u8), (tid & 0xFF) as u8, 0, 0, 0, 6, 5, 3, 0, 10, 0, 1]);
        assert_eq!(&out.rx_frame[out.data_offset as usize..out.data_offset as usize + 2], &[0x01, 0xF4]);

        // Next call: respond with wrong transaction id -> malformed
        let next_tid = NEXT_TID.load(Ordering::Relaxed);
        let wrong_tid = next_tid.wrapping_add(7);
        let bad_rx = vec![(wrong_tid >> 8) as u8, (wrong_tid & 0xFF) as u8, 0, 0, 0, 5, 5, 3, 2, 0x01, 0xF4];
        let out_bad = run_with_script(vec![bad_rx[..7].to_vec(), bad_rx[7..].to_vec()], req());
        assert_eq!(out_bad.status, SA_MB_ERR_MALFORMED);
    }

    #[test]
    fn ffi_layout_sizes_stable() {
        assert_eq!(std::mem::size_of::<SaByteTransport>(), 4 * std::mem::size_of::<usize>());
        assert_eq!(std::mem::offset_of!(SaModbusReadResponse, tx_frame), 24);
        assert_eq!(std::mem::size_of::<SaModbusReadResponse>(), 24 + 2 * MAX_FRAME);
    }
}
