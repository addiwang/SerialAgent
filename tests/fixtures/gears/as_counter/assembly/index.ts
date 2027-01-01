// SPDX-License-Identifier: MIT OR Apache-2.0
// Clean-room AssemblyScript Gear ABI v2 test fixture (no customer data).
// Sums all input bytes mod 256 -> JSON {"sum":N}, writes back 2-byte ACK [0x55, sum].

@external("extern", "epoch_millis")
declare function epoch_millis(): i64;

const META_NAME: StaticArray<u8> = [65, 83, 32, 67, 111, 117, 110, 116, 101, 114, 32, 70, 105, 120, 116, 117, 114, 101];
const META_TYPE: StaticArray<u8> = [112, 97, 114, 115, 101, 114];
const META_DESC: StaticArray<u8> = [67, 108, 101, 97, 110, 32, 65, 83, 32, 115, 117, 109, 32, 112, 97, 114, 115, 101, 114];
const POLL_BUF: StaticArray<u8> = [97, 115, 45, 112, 111, 108, 108, 45, 111, 107]; // "as-poll-ok" (non-JSON text)
const JSON_HEAD: StaticArray<u8> = [123, 34, 115, 117, 109, 34, 58]; // {"sum":
const J_CLOSE: u8 = 125; // }

const INPUT = new StaticArray<u8>(65536);
const OUT = new StaticArray<u8>(16);
const RES = new StaticArray<u8>(64);
let resLen: i32 = 0;

const NAME_REF = new StaticArray<i32>(2);
const TYPE_REF = new StaticArray<i32>(2);
const DESC_REF = new StaticArray<i32>(2);
const POLL_REF = new StaticArray<i32>(2);
const PROC_REF = new StaticArray<i32>(4);

function appendByte(b: u8): void {
  if (resLen < 64) {
    unchecked(RES[resLen] = b);
    resLen++;
  }
}

export function name(): i32 {
  unchecked(NAME_REF[0] = changetype<usize>(META_NAME) as i32);
  unchecked(NAME_REF[1] = META_NAME.length);
  return changetype<usize>(NAME_REF) as i32;
}

export function type(): i32 {
  unchecked(TYPE_REF[0] = changetype<usize>(META_TYPE) as i32);
  unchecked(TYPE_REF[1] = META_TYPE.length);
  return changetype<usize>(TYPE_REF) as i32;
}

export function description(): i32 {
  unchecked(DESC_REF[0] = changetype<usize>(META_DESC) as i32);
  unchecked(DESC_REF[1] = META_DESC.length);
  return changetype<usize>(DESC_REF) as i32;
}

export function id(): i32 { return 88002; }
export function version_code(): i32 { return 1; }
export function timer_interval(): i64 { return 2000; }

export function reserve_input(size: i32): i32 {
  if (size <= 0 || size > 65536) return 0;
  return changetype<usize>(INPUT) as i32;
}

// 1-arg process(len) variant.
export function process(len: i32): i32 {
  if (len <= 0) return -1;
  let sum: u32 = 0;
  for (let i = 0; i < len; i++) sum = (sum + unchecked(INPUT[i])) & 0xff;
  unchecked(OUT[0] = 0x55);
  unchecked(OUT[1] = sum as u8);
  resLen = 0;
  for (let j = 0; j < JSON_HEAD.length; j++) appendByte(unchecked(JSON_HEAD[j]));
  if (sum >= 100) appendByte((48 + sum / 100) as u8);
  if (sum >= 10) appendByte((48 + ((sum / 10) % 10)) as u8);
  appendByte((48 + (sum % 10)) as u8);
  appendByte(J_CLOSE);
  unchecked(PROC_REF[0] = changetype<usize>(OUT) as i32);
  unchecked(PROC_REF[1] = 2);
  unchecked(PROC_REF[2] = changetype<usize>(RES) as i32);
  unchecked(PROC_REF[3] = resLen);
  return changetype<usize>(PROC_REF) as i32;
}

export function poll_output(now: i64): i32 {
  if (now <= 0) now = epoch_millis();
  unchecked(POLL_REF[0] = changetype<usize>(POLL_BUF) as i32);
  unchecked(POLL_REF[1] = POLL_BUF.length);
  return changetype<usize>(POLL_REF) as i32;
}
