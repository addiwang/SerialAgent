// Clean-room Gear ABI v2 serial frame parser test fixture (no customer data).
// Frame format: AA 55 <temp> <humi> <crc> where crc = temp ^ humi ^ 0x5A.
// Output: JSON {"temp":T,"humi":H} and serial writeback ACK bytes [55, AA, crc^FF].
// poll_output: JSON {"pollCount":N} on each timer interval.
// SPDX-License-Identifier: MIT OR Apache-2.0

#![cfg_attr(target_arch = "wasm32", no_std)]
#![allow(static_mut_refs)]

#[cfg(target_arch = "wasm32")]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {}
}

#[cfg(target_arch = "wasm32")]
#[link(wasm_import_module = "extern")]
extern "C" {
    #[link_name = "epoch_millis"]
    fn epoch_millis() -> i64;
}

const VARIANT_CODE: u8 = match option_env!("SA_FIXTURE_VARIANT") {
    Some(s) => s.as_bytes()[0] - b'0',
    None => 1,
};
const VERSION_CODE: u32 = if VARIANT_CODE == 1 { 1 } else { 2 };
const TEMP_MULT: i32 = VARIANT_CODE as i32;
const VERSION_IS_CONFLICT: bool = VARIANT_CODE == 3;

const META_ID: u32 = 88001;
const META_TYPE: &[u8] = b"parser";
const META_DESC_V1: &[u8] = b"SerialAgent clean test AA55 frame parser";
const META_DESC_CONFLICT: &[u8] = b"SerialAgent clean test AA55 frame parser conflict-variant";
const META_DESC_V2: &[u8] = b"SerialAgent clean test AA55 frame parser v2";

const INPUT_CAP: usize = 65536;
const OUT_CAP: usize = 64;
const RES_CAP: usize = 512;

static mut INPUT: [u8; INPUT_CAP] = [0u8; INPUT_CAP];
static mut INPUT_LEN: usize = 0;
static mut OUT: [u8; OUT_CAP] = [0u8; OUT_CAP];
static mut RES: [u8; RES_CAP] = [0u8; RES_CAP];
static mut RES_LEN: usize = 0;
static mut POLL_N: u32 = 0;
static mut NAME_REF: [u32; 2] = [0, 0];
static mut TYPE_REF: [u32; 2] = [0, 0];
static mut DESC_REF: [u32; 2] = [0, 0];
static mut POLL_REF: [u32; 2] = [0, 0];
static mut PROC_REF: [u32; 4] = [0, 0, 0, 0];

#[no_mangle]
pub extern "C" fn name() -> i32 {
    let name_bytes: &[u8] = if VERSION_IS_CONFLICT {
        b"Clean Test AA55 Parser (conflict)"
    } else if VERSION_CODE == 2 {
        b"Clean Test AA55 Parser v2"
    } else {
        b"Clean Test AA55 Parser v1"
    };
    let r = unsafe { &mut *core::ptr::addr_of_mut!(NAME_REF) };
    r[0] = name_bytes.as_ptr() as usize as u32;
    r[1] = name_bytes.len() as u32;
    r as *const _ as usize as i32
}

#[export_name = "type"]
pub extern "C" fn plugin_type() -> i32 {
    let r = unsafe { &mut *core::ptr::addr_of_mut!(TYPE_REF) };
    r[0] = META_TYPE.as_ptr() as usize as u32;
    r[1] = META_TYPE.len() as u32;
    r as *const _ as usize as i32
}

#[no_mangle]
pub extern "C" fn description() -> i32 {
    let bytes: &[u8] = if VERSION_IS_CONFLICT {
        META_DESC_CONFLICT
    } else if VERSION_CODE == 2 {
        META_DESC_V2
    } else {
        META_DESC_V1
    };
    let r = unsafe { &mut *core::ptr::addr_of_mut!(DESC_REF) };
    r[0] = bytes.as_ptr() as usize as u32;
    r[1] = bytes.len() as u32;
    r as *const _ as usize as i32
}

#[no_mangle]
pub extern "C" fn id() -> u32 {
    META_ID
}

#[no_mangle]
pub extern "C" fn version_code() -> u32 {
    VERSION_CODE
}

#[no_mangle]
pub extern "C" fn timer_interval() -> i64 {
    1000
}

#[no_mangle]
pub extern "C" fn reserve_input(size: i32) -> i32 {
    if size <= 0 || size > INPUT_CAP as i32 {
        return 0;
    }
    unsafe { INPUT_LEN = size as usize };
    core::ptr::addr_of_mut!(INPUT) as usize as i32
}

fn push_u32_json(mut v: u32, pos: &mut usize) {
    let mut digits = [0u8; 10];
    let mut n = 0;
    if v == 0 {
        digits[0] = b'0';
        n = 1;
    } else {
        while v > 0 && n < 10 {
            digits[n] = b'0' + (v % 10) as u8;
            v /= 10;
            n += 1;
        }
    }
    unsafe {
        let res = &mut *core::ptr::addr_of_mut!(RES);
        for i in (0..n).rev() {
            if *pos < RES_CAP {
                res[*pos] = digits[i];
                *pos += 1;
            }
        }
    }
}

fn write_str(s: &[u8], pos: &mut usize) {
    unsafe {
        let res = &mut *core::ptr::addr_of_mut!(RES);
        for &b in s {
            if *pos < RES_CAP {
                res[*pos] = b;
                *pos += 1;
            }
        }
    }
}

/// 0-arg process using length recorded by reserve_input (v2 variant).
#[no_mangle]
pub extern "C" fn process() -> i32 {
    unsafe {
        let n = INPUT_LEN;
        let inp = &*core::ptr::addr_of!(INPUT);
        let mut i = 0usize;
        while i + 5 <= n && i < 64 {
            if inp[i] == 0xAA && inp[i + 1] == 0x55 {
                let t = inp[i + 2];
                let h = inp[i + 3];
                let crc = inp[i + 4];
                if (t ^ h ^ 0x5A) == crc {
                    let out = &mut *core::ptr::addr_of_mut!(OUT);
                    out[0] = 0x55;
                    out[1] = 0xAA;
                    out[2] = crc ^ 0xFF;
                    let mut pos = 0usize;
                    write_str(b"{\"temp\":", &mut pos);
                    push_u32_json((t as i32 * TEMP_MULT) as u32, &mut pos);
                    write_str(b",\"humi\":", &mut pos);
                    push_u32_json(h as u32, &mut pos);
                    write_str(b"}", &mut pos);
                    RES_LEN = pos;
                    let pr = &mut *core::ptr::addr_of_mut!(PROC_REF);
                    pr[0] = out.as_ptr() as usize as u32;
                    pr[1] = 3;
                    pr[2] = RES.as_ptr() as usize as u32;
                    pr[3] = RES_LEN as u32;
                    return pr as *const _ as usize as i32;
                }
            }
            i += 1;
        }
    }
    -1
}

#[no_mangle]
pub extern "C" fn poll_output(_now: i64) -> i32 {
    unsafe {
        POLL_N += 1;
        let pn = POLL_N;
        let _ = epoch_millis();
        let mut pos = 0usize;
        write_str(b"{\"pollCount\":", &mut pos);
        push_u32_json(pn, &mut pos);
        write_str(b"}", &mut pos);
        RES_LEN = pos;
        let pr = &mut *core::ptr::addr_of_mut!(POLL_REF);
        pr[0] = RES.as_ptr() as usize as u32;
        pr[1] = RES_LEN as u32;
        return pr as *const _ as usize as i32;
    }
}
