# SerialAgent Gear 测试夹具（自研、无客户隐私数据）

本目录的 Gear 源码与编译产物均为项目自写的干净测试插件，许可为 **MIT OR Apache-2.0**（不链接 SerialAgent 的 GPLv3 代码，可在任意 Gear 宿主沙箱中运行，与 RightGate 网关 ABI v2 规范一致）。

## 文件说明

- `rust_serial_frame/`：Rust `no_std` 零依赖 Gear 模板。帧格式 `AA 55 <temp> <humi> <crc>`（`crc = temp ^ humi ^ 0x5A`），输出 JSON `{"temp":T,"humi":H}` 与 3 字节串口回写 ACK `[55 AA crc^FF]`，`process()` 为 0 参形式；`poll_output` 输出 JSON `{"pollCount":N}`。
- `as_counter/`：AssemblyScript（`asc 0.28.20`，`--runtime stub`）Gear。对输入字节求和（mod 256）输出 `{"sum":N}`，回写 `[55 sum]`，`process(len)` 为 1 参形式；`poll_output` 输出非 JSON 文本 `as-poll-ok`（测试宿主的非 JSON poll 保护逻辑）。
- `bin/`：预编译好的 ABI v2 `.wasm` 小夹具（每个约 1.5–3KB），用于离线自动化测试直接加载，不要求测试机安装 npm 或 Rust wasm target。
  - `serial_frame_v1.wasm`：`version_code = 1`，`temp` 系数为 1。
  - `serial_frame_v2.wasm`：`version_code = 2`，`temp` 系数为 2（用于多版本/回滚数值差异断言）。
  - `serial_frame_v2b.wasm`：与 v2 同为 `version_code = 2` 但内容/摘要不同（用于测试 GearLibrary 版本台账防覆盖拒绝逻辑）。

## 重新编译夹具

```bash
export PATH="$HOME/.cargo/bin:$PATH"
# 1. Rust no_std（需 wasm32-unknown-unknown target）
cd tests/fixtures/gears/rust_serial_frame
SA_FIXTURE_VARIANT=1 cargo build --release --target wasm32-unknown-unknown --offline
cp target/wasm32-unknown-unknown/release/sa_fixture_serial_frame.wasm ../bin/serial_frame_v1.wasm
SA_FIXTURE_VARIANT=2 cargo build --release --target wasm32-unknown-unknown --offline
cp target/wasm32-unknown-unknown/release/sa_fixture_serial_frame.wasm ../bin/serial_frame_v2.wasm
SA_FIXTURE_VARIANT=3 cargo build --release --target wasm32-unknown-unknown --offline
cp target/wasm32-unknown-unknown/release/sa_fixture_serial_frame.wasm ../bin/serial_frame_v2b.wasm

# 2. AssemblyScript（ASC 环境变量指向 assemblyscript 0.28.20 的 asc 可执行文件）
ASC=/path/to/asc bash tests/fixtures/gears/build-as.sh
```
