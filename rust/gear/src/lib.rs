mod engine;
mod ffi;

use engine::GearEngine;
use std::cell::RefCell;
use std::ffi::{c_char, CString};

thread_local! {
    static LAST_ERROR: RefCell<CString> = RefCell::new(CString::new("").unwrap());
}

fn set_last_error(msg: &str) {
    let clean = msg.replace('\0', " ");
    LAST_ERROR.with(|c| {
        *c.borrow_mut() = CString::new(clean).unwrap_or_else(|_| CString::new("error").unwrap());
    });
}

fn clear_last_error() {
    LAST_ERROR.with(|c| {
        *c.borrow_mut() = CString::new("").unwrap();
    });
}

fn copy_to_buf(dst: *mut u8, cap: u32, data: &[u8], out_len: *mut u32) {
    if !out_len.is_null() {
        unsafe { out_len.write(data.len() as u32) };
    }
    if dst.is_null() || cap == 0 || data.is_empty() {
        return;
    }
    let n = data.len().min(cap as usize);
    unsafe {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, n);
    }
}

#[no_mangle]
pub extern "C" fn sa_gear_runtime_version() -> u32 {
    unsafe {
        ffi::WasmEdge_VersionGetMajor() * 10000
            + ffi::WasmEdge_VersionGetMinor() * 100
            + ffi::WasmEdge_VersionGetPatch()
    }
}

/// Returns positive handle on success, negative on failure (see sa_gear_last_error).
#[no_mangle]
pub unsafe extern "C" fn sa_gear_load(
    wasm_ptr: *const u8,
    wasm_len: u32,
    meta_out: *mut u8,
    meta_cap: u32,
    meta_needed: *mut u32,
) -> i64 {
    clear_last_error();
    if wasm_ptr.is_null() || wasm_len == 0 {
        set_last_error("Gear 字节码为空");
        return -1;
    }
    let bytes = std::slice::from_raw_parts(wasm_ptr, wasm_len as usize);
    match GearEngine::new(bytes, 50_000_000) {
        Ok(eng) => {
            let meta = eng.meta_json().into_bytes();
            copy_to_buf(meta_out, meta_cap, &meta, meta_needed);
            Box::into_raw(Box::new(eng)) as i64
        }
        Err(e) => {
            set_last_error(&e);
            -1
        }
    }
}

/// Returns 1 when result bytes/JSON produced, 0 when process ran but returned -1, negative on error/trap.
#[no_mangle]
pub unsafe extern "C" fn sa_gear_feed(
    handle: i64,
    data_ptr: *const u8,
    data_len: u32,
    out_buf: *mut u8,
    out_cap: u32,
    out_len: *mut u32,
    res_buf: *mut u8,
    res_cap: u32,
    res_len: *mut u32,
) -> i32 {
    clear_last_error();
    if handle <= 0 {
        set_last_error("Gear 句柄无效");
        return -1;
    }
    let eng = &mut *(handle as *mut GearEngine);
    if !out_len.is_null() {
        out_len.write(0);
    }
    if !res_len.is_null() {
        res_len.write(0);
    }
    let input: &[u8] = if data_len == 0 {
        &[]
    } else if data_ptr.is_null() {
        set_last_error("输入数据指针为空");
        return -1;
    } else {
        std::slice::from_raw_parts(data_ptr, data_len as usize)
    };

    match eng.feed(input) {
        Ok((out, res, produced)) => {
            copy_to_buf(out_buf, out_cap, &out, out_len);
            copy_to_buf(res_buf, res_cap, &res, res_len);
            if produced { 1 } else { 0 }
        }
        Err(e) => {
            let msg = eng.record_trap(&e);
            set_last_error(&msg);
            -2
        }
    }
}

/// Returns 1 when poll produced bytes, 0 when none, negative on error/trap.
#[no_mangle]
pub unsafe extern "C" fn sa_gear_poll(
    handle: i64,
    now_ms: i64,
    buf: *mut u8,
    cap: u32,
    len_out: *mut u32,
) -> i32 {
    clear_last_error();
    if handle <= 0 {
        set_last_error("Gear 句柄无效");
        return -1;
    }
    let eng = &mut *(handle as *mut GearEngine);
    if !len_out.is_null() {
        len_out.write(0);
    }
    match eng.poll(now_ms) {
        Ok(Some(bytes)) => {
            copy_to_buf(buf, cap, &bytes, len_out);
            1
        }
        Ok(None) => 0,
        Err(e) => {
            let msg = eng.record_trap(&e);
            set_last_error(&msg);
            -2
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn sa_gear_unload(handle: i64) {
    if handle != 0 {
        drop(Box::from_raw(handle as *mut GearEngine));
    }
}

#[no_mangle]
pub extern "C" fn sa_gear_last_error() -> *const c_char {
    LAST_ERROR.with(|c| c.borrow().as_ptr())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Instant;

    fn leb(mut n: usize) -> Vec<u8> {
        let mut out = Vec::new();
        loop {
            let mut b = (n & 0x7f) as u8;
            n >>= 7;
            if n != 0 {
                b |= 0x80;
            }
            out.push(b);
            if n == 0 {
                break;
            }
        }
        out
    }

    fn sec(id: u8, payload: Vec<u8>) -> Vec<u8> {
        let mut v = vec![id];
        v.extend(leb(payload.len()));
        v.extend(payload);
        v
    }

    fn evil_import_module() -> Vec<u8> {
        let types = sec(1, vec![0x01, 0x60, 0x00, 0x00]);
        let imps = sec(2, vec![0x01, 0x06, b's', b'e', b'r', b'i', b'a', b'l', 0x04, b'o', b'p', b'e', b'n', 0x00, 0x00]);
        let mut m = b"\0asm\x01\0\0\0".to_vec();
        m.extend(types); m.extend(imps);
        m
    }

    #[test]
    fn runtime_is_wasmedge_014() {
        assert!(sa_gear_runtime_version() >= 1400 && sa_gear_runtime_version() < 1500);
        let v = sa_gear_runtime_version();
        assert!(v >= 1400 && v < 1500, "expected 0.14.x runtime, got {v}");
    }

    #[test]
    fn whitelist_rejects_hardware_import() {
        let w = evil_import_module();
        let mut need = 0u32;
        unsafe {
            let h = sa_gear_load(w.as_ptr(), w.len() as u32, std::ptr::null_mut(), 0, &mut need);
            assert!(h < 0, "evil import must be rejected");
            let msg = std::ffi::CStr::from_ptr(sa_gear_last_error()).to_string_lossy();
            assert!(msg.contains("白名单"), "got message: {msg}");
        }
    }

    #[test]
    fn infinite_loop_aborts_under_cost_limit_and_recovers() {
        // Engine direct test on loop function without Gear ABI requirement.
        let eng = GearEngine::new(&loop_with_abi(), 50_000_000).expect("loop gear load");
        let t0 = Instant::now();
        let mut eng = eng;
        let r = eng.feed(b"abc");
        assert!(r.is_err(), "infinite loop should trap on cost limit");
        assert!(t0.elapsed().as_secs_f64() < 2.0, "cost limit abort took too long: {:?}", t0.elapsed());
        eng.record_trap(&r.unwrap_err());
        assert!(eng.rebuilds >= 1);
        drop(eng);
    }

    fn loop_with_abi() -> Vec<u8> {
        // types: 0: (i32)->i32 (reserve_input), 1: (i32)->i32 (process infinite loop), 2: ()->() helper
        let types = sec(1, vec![0x03, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x00, 0x00]);
        let funcs = sec(3, vec![0x03, 0x00, 0x01, 0x02]);
        let mem = sec(5, vec![0x01, 0x00, 0x01]);
        let exps = sec(7, vec![0x03, 0x0d, b'r',b'e',b's',b'e',b'r',b'v',b'e',b'_',b'i',b'n',b'p',b'u',b't', 0x00, 0x00, 0x07, b'p',b'r',b'o',b'c',b'e',b's',b's', 0x00, 0x01, 0x06, b'm',b'e',b'm',b'o',b'r',b'y', 0x02, 0x00]);
        let reserve = vec![0x00, 0x20, 0x00, 0x0b]; // local.get 0, end
        let proc = vec![0x00, 0x03, 0x7f, 0x0c, 0x00, 0x0b, 0x0b];
        let helper = vec![0x00, 0x0b];
        let mut codes = vec![0x03];
        for c in [reserve, proc, helper] {
            codes.extend(leb(c.len()));
            codes.extend(c);
        }
        let mut m = b"\0asm\x01\0\0\0".to_vec();
        m.extend(types); m.extend(funcs); m.extend(mem); m.extend(exps); m.extend(sec(10, codes));
        m
    }

    #[test]
    fn repeated_load_unload_no_leak_crash() {
        let w = loop_with_abi();
        for _ in 0..50 {
            unsafe {
                let h = sa_gear_load(w.as_ptr(), w.len() as u32, std::ptr::null_mut(), 0, std::ptr::null_mut());
                assert!(h > 0);
                sa_gear_unload(h);
            }
        }
    }

    #[test]
    fn self_owned_rust_and_as_fixtures_run_via_c_abi() {
        let base = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../tests/fixtures/gears/bin");
        let rust_wasm = std::fs::read(base.join("serial_frame_v1.wasm")).expect("read rust fixture wasm");
        let as_wasm = std::fs::read(base.join("as_counter_v1.wasm")).expect("read AS fixture wasm");
        unsafe {
            // Rust fixture: AA 55 19 3C 7F -> {"temp":25,"humi":60} + ACK 55 AA 80
            let h = sa_gear_load(rust_wasm.as_ptr(), rust_wasm.len() as u32, std::ptr::null_mut(), 0, std::ptr::null_mut());
            assert!(h > 0);
            let frame = [0xAAu8, 0x55, 0x19, 0x3C, 0x7F];
            let mut ob = [0u8; 64]; let mut ol = 0u32;
            let mut rb = [0u8; 4096]; let mut rl = 0u32;
            let rc = sa_gear_feed(h, frame.as_ptr(), frame.len() as u32,
                                  ob.as_mut_ptr(), ob.len() as u32, &mut ol,
                                  rb.as_mut_ptr(), rb.len() as u32, &mut rl);
            assert_eq!(rc, 1);
            let res = std::str::from_utf8(&rb[..rl as usize]).unwrap();
            assert!(res.contains("\"temp\":25") && res.contains("\"humi\":60"), "json={res}");
            assert_eq!(&ob[..ol as usize], &[0x55, 0xAA, 0x80]);
            sa_gear_unload(h);

            // AS fixture: bytes 01 02 03 -> {"sum":6} + ACK 55 06
            let ha = sa_gear_load(as_wasm.as_ptr(), as_wasm.len() as u32, std::ptr::null_mut(), 0, std::ptr::null_mut());
            assert!(ha > 0);
            let ab = [1u8, 2, 3];
            let rc2 = sa_gear_feed(ha, ab.as_ptr(), 3, ob.as_mut_ptr(), 64, &mut ol, rb.as_mut_ptr(), 4096, &mut rl);
            assert_eq!(rc2, 1);
            let res2 = std::str::from_utf8(&rb[..rl as usize]).unwrap();
            assert_eq!(res2, "{\"sum\":6}");
            assert_eq!(&ob[..ol as usize], &[0x55, 0x06]);
            sa_gear_unload(ha);
        }
    }
}
