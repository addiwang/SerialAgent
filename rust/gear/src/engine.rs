use crate::ffi::*;
use std::ffi::CString;
use std::sync::atomic::{AtomicI64, Ordering};
use std::sync::{Once, OnceLock};
use std::time::{Instant, SystemTime, UNIX_EPOCH};

static LOG_OFF: Once = Once::new();
static CLOCK_START: OnceLock<Instant> = OnceLock::new();
static CLOCK_BASE_MS: OnceLock<i64> = OnceLock::new();
static CLOCK_LAST_MS: AtomicI64 = AtomicI64::new(0);

fn monotonic_epoch_ms() -> i64 {
    let start = CLOCK_START.get_or_init(Instant::now);
    let base = *CLOCK_BASE_MS.get_or_init(|| {
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_millis() as i64)
            .unwrap_or(1_700_000_000_000)
    });
    let now = base + start.elapsed().as_millis() as i64;
    let prev = CLOCK_LAST_MS.fetch_max(now, Ordering::Relaxed);
    now.max(prev)
}

unsafe extern "C" fn host_epoch(
    _data: *mut std::ffi::c_void,
    _frame: *const CallFrameCtx,
    _params: *const WValue,
    returns: *mut WValue,
) -> WResult {
    if !returns.is_null() {
        returns.write(WasmEdge_ValueGenI64(monotonic_epoch_ms()));
    }
    WResult { code: 0 }
}

unsafe extern "C" fn host_abort_noop(
    _data: *mut std::ffi::c_void,
    _frame: *const CallFrameCtx,
    _params: *const WValue,
    _returns: *mut WValue,
) -> WResult {
    WResult { code: 0 }
}

pub struct WStr(WString);

impl WStr {
    pub fn new(s: &str) -> Self {
        let c = CString::new(s).unwrap_or_else(|_| CString::new("x").unwrap());
        Self(unsafe { WasmEdge_StringCreateByCString(c.as_ptr()) })
    }
}

impl Drop for WStr {
    fn drop(&mut self) {
        unsafe { WasmEdge_StringDelete(self.0) };
    }
}

fn result_msg(r: WResult) -> String {
    unsafe {
        let p = WasmEdge_ResultGetMessage(r);
        if p.is_null() {
            format!("WasmEdge 错误码 0x{:x}", WasmEdge_ResultGetCode(r))
        } else {
            let s = std::ffi::CStr::from_ptr(p).to_string_lossy().into_owned();
            format!("{s} (0x{:x})", WasmEdge_ResultGetCode(r))
        }
    }
}


struct ContextBundle {
    conf: *mut ConfCtx,
    loader: *mut LoaderCtx,
    val: *mut ValCtx,
    store: *mut StoreCtx,
    stat: *mut StatCtx,
    exec: *mut ExecCtx,
    import_ext: *mut ModInstCtx,
    import_env: *mut ModInstCtx,
    module: *mut ModInstCtx,
    memory: *mut MemInstCtx,
    f_reserve: *mut FuncInstCtx,
    f_process: *mut FuncInstCtx,
    f_poll: *mut FuncInstCtx,
    f_name: *mut FuncInstCtx,
    f_type: *mut FuncInstCtx,
    f_desc: *mut FuncInstCtx,
    f_id: *mut FuncInstCtx,
    f_ver: *mut FuncInstCtx,
    f_timer: *mut FuncInstCtx,
    process_params: u32,
    poll_params: u32,
    timer_ms: i64,
}

impl ContextBundle {
    fn empty() -> Self {
        Self {
            conf: std::ptr::null_mut(),
            loader: std::ptr::null_mut(),
            val: std::ptr::null_mut(),
            store: std::ptr::null_mut(),
            stat: std::ptr::null_mut(),
            exec: std::ptr::null_mut(),
            import_ext: std::ptr::null_mut(),
            import_env: std::ptr::null_mut(),
            module: std::ptr::null_mut(),
            memory: std::ptr::null_mut(),
            f_reserve: std::ptr::null_mut(),
            f_process: std::ptr::null_mut(),
            f_poll: std::ptr::null_mut(),
            f_name: std::ptr::null_mut(),
            f_type: std::ptr::null_mut(),
            f_desc: std::ptr::null_mut(),
            f_id: std::ptr::null_mut(),
            f_ver: std::ptr::null_mut(),
            f_timer: std::ptr::null_mut(),
            process_params: 0,
            poll_params: 0,
            timer_ms: 0,
        }
    }

    fn find_fn(&self, name: &str) -> *mut FuncInstCtx {
        if self.module.is_null() {
            return std::ptr::null_mut();
        }
        let s = WStr::new(name);
        unsafe { WasmEdge_ModuleInstanceFindFunction(self.module, s.0) }
    }

    unsafe fn build(wasm: &[u8], cost_limit: u64) -> Result<Self, String> {
        LOG_OFF.call_once(|| WasmEdge_LogOff());
        if WasmEdge_VersionGetMajor() != 0 || WasmEdge_VersionGetMinor() != 14 {
            return Err(format!(
                "WasmEdge 运行库版本不匹配：期望 0.14.x，当前 {}.{}.{}",
                WasmEdge_VersionGetMajor(),
                WasmEdge_VersionGetMinor(),
                WasmEdge_VersionGetPatch()
            ));
        }

        let mut b = Self::empty();
        b.conf = WasmEdge_ConfigureCreate();
        if b.conf.is_null() {
            return Err("无法创建 WasmEdge Configure".into());
        }
        WasmEdge_ConfigureAddProposal(b.conf, PROPOSAL_MULTI_VALUE);
        WasmEdge_ConfigureSetMaxMemoryPage(b.conf, 48);
        WasmEdge_ConfigureSetForceInterpreter(b.conf, true);
        WasmEdge_ConfigureStatisticsSetCostMeasuring(b.conf, true);
        WasmEdge_ConfigureStatisticsSetInstructionCounting(b.conf, true);

        b.loader = WasmEdge_LoaderCreate(b.conf);
        b.val = WasmEdge_ValidatorCreate(b.conf);
        b.store = WasmEdge_StoreCreate();
        b.stat = WasmEdge_StatisticsCreate();
        b.exec = WasmEdge_ExecutorCreate(b.conf, b.stat);
        if b.loader.is_null() || b.val.is_null() || b.store.is_null() || b.stat.is_null() || b.exec.is_null() {
            return Err("WasmEdge 核心上下文创建失败".into());
        }

        // Host module: extern.epoch_millis () -> i64
        b.import_ext = WasmEdge_ModuleInstanceCreate(WStr::new("extern").0);
        let ret_i64 = WasmEdge_ValTypeGenI64();
        let ft_epoch = WasmEdge_FunctionTypeCreate(std::ptr::null(), 0, &ret_i64, 1);
        if b.import_ext.is_null() || ft_epoch.is_null() {
            return Err("创建 extern 宿主模块失败".into());
        }
        let h_epoch = WasmEdge_FunctionInstanceCreate(ft_epoch, host_epoch, std::ptr::null_mut(), 0);
        WasmEdge_FunctionTypeDelete(ft_epoch);
        WasmEdge_ModuleInstanceAddFunction(b.import_ext, WStr::new("epoch_millis").0, h_epoch);
        let r = WasmEdge_ExecutorRegisterImport(b.exec, b.store, b.import_ext);
        if !WasmEdge_ResultOK(r) {
            return Err(format!("注册 extern 导入模块失败: {}", result_msg(r)));
        }

        // Host module: env.abort (i32,i32,i32,i32) -> ()
        b.import_env = WasmEdge_ModuleInstanceCreate(WStr::new("env").0);
        let p_i32 = WasmEdge_ValTypeGenI32();
        let params4 = [p_i32, p_i32, p_i32, p_i32];
        let ft_abort = WasmEdge_FunctionTypeCreate(params4.as_ptr(), 4, std::ptr::null(), 0);
        if b.import_env.is_null() || ft_abort.is_null() {
            return Err("创建 env 宿主模块失败".into());
        }
        let h_abort = WasmEdge_FunctionInstanceCreate(ft_abort, host_abort_noop, std::ptr::null_mut(), 0);
        WasmEdge_FunctionTypeDelete(ft_abort);
        WasmEdge_ModuleInstanceAddFunction(b.import_env, WStr::new("abort").0, h_abort);
        let r = WasmEdge_ExecutorRegisterImport(b.exec, b.store, b.import_env);
        if !WasmEdge_ResultOK(r) {
            return Err(format!("注册 env 导入模块失败: {}", result_msg(r)));
        }

        let mut ast: *mut AstModuleCtx = std::ptr::null_mut();
        let r = WasmEdge_LoaderParseFromBuffer(b.loader, &mut ast, wasm.as_ptr(), wasm.len() as u32);
        if !WasmEdge_ResultOK(r) || ast.is_null() {
            return Err(format!("Wasm 字节码解析失败: {}", result_msg(r)));
        }

        // Import whitelist before validation/instantiation.
        let imp_len = WasmEdge_ASTModuleListImportsLength(ast);
        if imp_len > 256 {
            WasmEdge_ASTModuleDelete(ast);
            return Err("导入函数数量异常超限".into());
        }
        let mut imports: Vec<*const ImportTypeCtx> = vec![std::ptr::null(); imp_len as usize];
        if imp_len > 0 {
            WasmEdge_ASTModuleListImports(ast, imports.as_mut_ptr(), imp_len);
        }
        for imp in imports {
            if imp.is_null() {
                WasmEdge_ASTModuleDelete(ast);
                return Err("导入项为空".into());
            }
            let m = WasmEdge_ImportTypeGetModuleName(imp);
            let n = WasmEdge_ImportTypeGetExternalName(imp);
            let ft = WasmEdge_ImportTypeGetFunctionType(ast, imp);
            let m_ok = if m.buf.is_null() { false } else { std::slice::from_raw_parts(m.buf as *const u8, m.length as usize) == b"extern" };
            let n_bytes: &[u8] = if n.buf.is_null() { &[] } else { std::slice::from_raw_parts(n.buf as *const u8, n.length as usize) };
            if m_ok && n_bytes == b"epoch_millis" && !ft.is_null() {
                let np = WasmEdge_FunctionTypeGetParametersLength(ft);
                let nr = WasmEdge_FunctionTypeGetReturnsLength(ft);
                let mut rets = [WasmEdge_ValTypeGenI32(); 1];
                if nr == 1 {
                    WasmEdge_FunctionTypeGetReturns(ft, rets.as_mut_ptr(), 1);
                }
                let i64_ty = WasmEdge_ValTypeGenI64();
                let ok_ty = nr == 1
                    && wasm_edge_memcmp_val(rets.as_ptr() as *const _, &i64_ty as *const WValType as *const std::ffi::c_void) == 0;
                if np != 0 || !ok_ty {
                    WasmEdge_ASTModuleDelete(ast);
                    return Err("导入 extern.epoch_millis 签名不符合 () -> i64".into());
                }
            } else if {
                let ms: &[u8] = if m.buf.is_null() { &[] } else { std::slice::from_raw_parts(m.buf as *const u8, m.length as usize) };
                ms == b"env"
            } && n_bytes == b"abort"
            {
                if !ft.is_null() {
                    let np = WasmEdge_FunctionTypeGetParametersLength(ft);
                    let nr = WasmEdge_FunctionTypeGetReturnsLength(ft);
                    if !(np == 0 || np == 4) || nr != 0 {
                        WasmEdge_ASTModuleDelete(ast);
                        return Err("导入 env.abort 签名不符（仅支持 0 或 4 个 i32 参数）".into());
                    }
                } else {
                    WasmEdge_ASTModuleDelete(ast);
                    return Err("env.abort 非函数导入".into());
                }
            } else {
                let ms = if m.buf.is_null() { String::new() } else { String::from_utf8_lossy(std::slice::from_raw_parts(m.buf as *const u8, m.length as usize)).into_owned() };
                let ns = String::from_utf8_lossy(n_bytes).into_owned();
                WasmEdge_ASTModuleDelete(ast);
                return Err(format!("沙箱导入白名单拒绝：{ms}.{ns}（仅允许 extern.epoch_millis 与 env.abort）"));
            }
        }

        let r = WasmEdge_ValidatorValidate(b.val, ast);
        if !WasmEdge_ResultOK(r) {
            WasmEdge_ASTModuleDelete(ast);
            return Err(format!("Wasm 校验失败: {}", result_msg(r)));
        }

        let mut module: *mut ModInstCtx = std::ptr::null_mut();
        let r = WasmEdge_ExecutorInstantiate(b.exec, &mut module, b.store, ast);
        WasmEdge_ASTModuleDelete(ast);
        if !WasmEdge_ResultOK(r) || module.is_null() {
            return Err(format!("Gear 实例化失败: {}", result_msg(r)));
        }
        b.module = module;
        b.memory = WasmEdge_ModuleInstanceFindMemory(b.module, WStr::new("memory").0);

        if !b.memory.is_null() {
            let pages = WasmEdge_MemoryInstanceGetPageSize(b.memory);
            if pages > 48 {
                return Err(format!("Gear 内存页数超限：{pages} 页 > 48 页"));
            }
        }

        b.f_process = b.find_fn("process");
        if b.f_process.is_null() {
            return Err("Gear 缺少必需导出函数 process".into());
        }
        let ft_proc = WasmEdge_FunctionInstanceGetFunctionType(b.f_process);
        let ret_cnt = WasmEdge_FunctionTypeGetReturnsLength(ft_proc);
        if ret_cnt != 1 {
            return Err(format!(
                "不支持该 Gear 返回值个数（process 返回 {ret_cnt} 个值，疑似 legacy v1 多值 ABI）；本版本仅支持 ABI v2 单 i32 描述符返回"
            ));
        }
        b.process_params = WasmEdge_FunctionTypeGetParametersLength(ft_proc);
        if b.process_params > 1 {
            return Err(format!("process 参数个数不支持：{}（支持 0 或 1 个参数）", b.process_params));
        }
        b.f_reserve = b.find_fn("reserve_input");
        if b.f_reserve.is_null() {
            return Err("Gear 缺少必需导出函数 reserve_input".into());
        }
        b.f_poll = b.find_fn("poll_output");
        if !b.f_poll.is_null() {
            b.poll_params = WasmEdge_FunctionTypeGetParametersLength(WasmEdge_FunctionInstanceGetFunctionType(b.f_poll));
        }
        b.f_name = b.find_fn("name");
        b.f_type = b.find_fn("type");
        b.f_desc = b.find_fn("description");
        b.f_id = b.find_fn("id");
        b.f_ver = b.find_fn("version_code");
        b.f_timer = b.find_fn("timer_interval");
        if !b.f_timer.is_null() {
            if let Ok(o) = self_invoke_simple(&b, b.f_timer) {
                b.timer_ms = WasmEdge_ValueGetI64(o);
            }
        }

        let _ = cost_limit;
        Ok(b)
    }
}

fn wasm_edge_memcmp_val(a: *const std::ffi::c_void, b: *const std::ffi::c_void) -> i32 {
    unsafe { memcmp(a, b, 8) }
}

impl Drop for ContextBundle {
    fn drop(&mut self) {
        unsafe {
            if !self.module.is_null() {
                WasmEdge_ModuleInstanceDelete(self.module);
            }
            if !self.import_ext.is_null() {
                WasmEdge_ModuleInstanceDelete(self.import_ext);
            }
            if !self.import_env.is_null() {
                WasmEdge_ModuleInstanceDelete(self.import_env);
            }
            if !self.store.is_null() {
                WasmEdge_StoreDelete(self.store);
            }
            if !self.exec.is_null() {
                WasmEdge_ExecutorDelete(self.exec);
            }
            if !self.stat.is_null() {
                WasmEdge_StatisticsDelete(self.stat);
            }
            if !self.val.is_null() {
                WasmEdge_ValidatorDelete(self.val);
            }
            if !self.loader.is_null() {
                WasmEdge_LoaderDelete(self.loader);
            }
            if !self.conf.is_null() {
                WasmEdge_ConfigureDelete(self.conf);
            }
        }
    }
}

pub struct GearEngine {
    wasm: Vec<u8>,
    pub cost_limit: u64,
    ctx: ContextBundle,
    pub calls: u64,
    pub traps: u64,
    pub rebuilds: u64,
}

impl GearEngine {
    pub fn new(wasm: &[u8], cost_limit: u64) -> Result<Self, String> {
        let ctx = unsafe { ContextBundle::build(wasm, cost_limit) }?;
        Ok(Self {
            wasm: wasm.to_vec(),
            cost_limit: if cost_limit == 0 { 50_000_000 } else { cost_limit },
            ctx,
            calls: 0,
            traps: 0,
            rebuilds: 0,
        })
    }

    pub fn rebuild(&mut self) -> Result<(), String> {
        self.ctx = ContextBundle::empty();
        let ctx = unsafe { ContextBundle::build(&self.wasm, self.cost_limit) }?;
        self.ctx = ctx;
        self.rebuilds += 1;
        Ok(())
    }

    unsafe fn invoke(
        &self,
        func: *const FuncInstCtx,
        params: *const WValue,
        param_len: u32,
        return_len: u32,
    ) -> Result<Vec<WValue>, String> {
        if func.is_null() {
            return Err("调用未导出的函数".into());
        }
        WasmEdge_StatisticsClear(self.ctx.stat);
        WasmEdge_StatisticsSetCostLimit(self.ctx.stat, self.cost_limit);
        let mut rets = vec![WValue { data: [0; 32] }; return_len.max(1) as usize];
        let r = WasmEdge_ExecutorInvoke(
            self.ctx.exec,
            func,
            params,
            param_len,
            if return_len == 0 { std::ptr::null_mut() } else { rets.as_mut_ptr() },
            return_len,
        );
        if !WasmEdge_ResultOK(r) {
            return Err(result_msg(r));
        }
        Ok(rets)
    }

    unsafe fn read_mem(&self, off: u32, len: u32) -> Result<Vec<u8>, String> {
        if len == 0 || off == u32::MAX {
            return Ok(Vec::new());
        }
        if self.ctx.memory.is_null() {
            return Err("Gear 未导出 memory".into());
        }
        let pages = WasmEdge_MemoryInstanceGetPageSize(self.ctx.memory) as u64;
        if (off as u64) + (len as u64) > pages * 65536 {
            return Err(format!("Gear 内存读取越界 off={off} len={len} 总页数={pages}"));
        }
        let p = WasmEdge_MemoryInstanceGetPointer(self.ctx.memory, off, len);
        if p.is_null() {
            return Err("无法获取 Gear 内存指针（越界）".into());
        }
        Ok(std::slice::from_raw_parts(p as *const u8, len as usize).to_vec())
    }

    unsafe fn read_u32(&self, off: u32) -> Result<u32, String> {
        let b = self.read_mem(off, 4)?;
        Ok(u32::from_le_bytes([b[0], b[1], b[2], b[3]]))
    }

    unsafe fn call_meta_ref(&self, f: *mut FuncInstCtx) -> Option<String> {
        if f.is_null() {
            return None;
        }
        let out = self.invoke(f, std::ptr::null(), 0, 1).ok()?;
        let r = WasmEdge_ValueGetI32(out[0]);
        if r < 0 {
            return None;
        }
        let off = self.read_u32(r as u32).ok()?;
        let len = self.read_u32((r as u32).wrapping_add(4)).ok()?;
        let bytes = self.read_mem(off, len).ok()?;
        if bytes.is_empty() {
            None
        } else {
            Some(String::from_utf8_lossy(&bytes).into_owned())
        }
    }

    pub fn meta_json(&self) -> String {
        unsafe {
            let name = self.call_meta_ref(self.ctx.f_name).unwrap_or_default();
            let typ = self.call_meta_ref(self.ctx.f_type).unwrap_or_else(|| "parser".to_string());
            let desc = self.call_meta_ref(self.ctx.f_desc).unwrap_or_default();
            let mut id = 0i64;
            if !self.ctx.f_id.is_null() {
                if let Ok(o) = self.invoke(self.ctx.f_id, std::ptr::null(), 0, 1) {
                    id = WasmEdge_ValueGetI32(o[0]) as i64;
                }
            }
            let mut ver = 0i64;
            if !self.ctx.f_ver.is_null() {
                if let Ok(o) = self.invoke(self.ctx.f_ver, std::ptr::null(), 0, 1) {
                    ver = WasmEdge_ValueGetI32(o[0]) as i64;
                }
            }

            let pages = if self.ctx.memory.is_null() {
                0
            } else {
                WasmEdge_MemoryInstanceGetPageSize(self.ctx.memory)
            };
            format!(
                "{{\"abi\":\"v2\",\"name\":\"{}\",\"type\":\"{}\",\"description\":\"{}\",\"id\":{},\"versionCode\":{},\"timerMs\":{},\"processParams\":{},\"memoryPages\":{},\"costLimit\":{}}}",
                json_escape(&name),
                json_escape(&typ),
                json_escape(&desc),
                id,
                ver,
                self.ctx.timer_ms,
                self.ctx.process_params,
                pages,
                self.cost_limit
            )
        }
    }

    pub fn feed(&mut self, data: &[u8]) -> Result<(Vec<u8>, Vec<u8>, bool), String> {
        unsafe {
            if data.is_empty() {
                return Ok((Vec::new(), Vec::new(), false));
            }
            let mut out_all: Vec<u8> = Vec::new();
            let mut res_last: Vec<u8> = Vec::new();
            let mut produced = false;
            for chunk in data.chunks(65536) {
                let pin = WasmEdge_ValueGenI32(chunk.len() as i32);
                let r = self.invoke(self.ctx.f_reserve, &pin, 1, 1)?;
                let addr = WasmEdge_ValueGetI32(r[0]);
                if addr <= 0 {
                    return Err(format!("reserve_input({}) 分配输入缓冲失败（返回 {addr}）", chunk.len()));
                }
                let wr = WasmEdge_MemoryInstanceSetData(
                    self.ctx.memory,
                    chunk.as_ptr(),
                    addr as u32,
                    chunk.len() as u32,
                );
                if !WasmEdge_ResultOK(wr) {
                    return Err("写入 Gear 输入内存失败（越界）".into());
                }

                let len_val = WasmEdge_ValueGenI32(chunk.len() as i32);
                let proc_out = if self.ctx.process_params == 1 {
                    self.invoke(self.ctx.f_process, &len_val, 1, 1)?
                } else {
                    self.invoke(self.ctx.f_process, std::ptr::null(), 0, 1)?
                };
                self.calls += 1;
                let desc = WasmEdge_ValueGetI32(proc_out[0]);
                if desc < 0 {
                    continue;
                }
                let d = desc as u32;
                let out_off = self.read_u32(d)?;
                let out_len = self.read_u32(d.wrapping_add(4))?;
                let res_off = self.read_u32(d.wrapping_add(8))?;
                let res_len = self.read_u32(d.wrapping_add(12))?;
                let ob = self.read_mem(out_off, out_len)?;
                let rb = self.read_mem(res_off, res_len)?;
                if !ob.is_empty() || !rb.is_empty() {
                    produced = true;
                }
                out_all.extend_from_slice(&ob);
                if !rb.is_empty() {
                    res_last = rb;
                }
            }
            Ok((out_all, res_last, produced))
        }
    }

    pub fn poll(&mut self, now_ms: i64) -> Result<Option<Vec<u8>>, String> {
        unsafe {
            if self.ctx.f_poll.is_null() {
                return Ok(None);
            }
            let now_v = WasmEdge_ValueGenI64(now_ms);
            let out = if self.ctx.poll_params == 1 {
                self.invoke(self.ctx.f_poll, &now_v, 1, 1)?
            } else {
                self.invoke(self.ctx.f_poll, std::ptr::null(), 0, 1)?
            };
            self.calls += 1;
            let desc = WasmEdge_ValueGetI32(out[0]);
            if desc < 0 {
                return Ok(None);
            }
            let d = desc as u32;
            let off = self.read_u32(d)?;
            let len = self.read_u32(d.wrapping_add(4))?;
            if off == u32::MAX || len == 0 {
                return Ok(None);
            }
            let bytes = self.read_mem(off, len)?;
            Ok(Some(bytes))
        }
    }

    pub fn record_trap(&mut self, err: &str) -> String {
        self.traps += 1;
        match self.rebuild() {
            Ok(()) => format!("{err}（沙箱已自动重置，下次轮询继续）"),
            Err(re) => format!("{err}（重建沙箱失败: {re}）"),
        }
    }

}

unsafe fn self_invoke_simple(b: &ContextBundle, f: *mut FuncInstCtx) -> Result<WValue, ()> {
    WasmEdge_StatisticsClear(b.stat);
    WasmEdge_StatisticsSetCostLimit(b.stat, 50_000_000);
    let mut rets = [WValue { data: [0; 32] }];
    let r = WasmEdge_ExecutorInvoke(b.exec, f, std::ptr::null(), 0, rets.as_mut_ptr(), 1);
    if WasmEdge_ResultOK(r) { Ok(rets[0]) } else { Err(()) }
}

pub fn json_escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len() + 8);
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out
}
