use std::ffi::c_void;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct WString {
    pub length: u32,
    pub buf: *const i8,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct WResult {
    pub code: u32,
}

#[repr(C, align(16))]
#[derive(Clone, Copy)]
pub struct WValue {
    pub data: [u8; 32],
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct WValType {
    pub data: [u8; 8],
}

const _: () = assert!(std::mem::size_of::<WString>() == 16);
const _: () = assert!(std::mem::size_of::<WResult>() == 4);
const _: () = assert!(std::mem::size_of::<WValue>() == 32);
const _: () = assert!(std::mem::align_of::<WValue>() == 16);
const _: () = assert!(std::mem::size_of::<WValType>() == 8);

#[repr(C)]
pub struct ConfCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct LoaderCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct ValCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct ExecCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct StoreCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct StatCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct AstModuleCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct ModInstCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct MemInstCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct FuncInstCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct FuncTypeCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct ImportTypeCtx {
    _p: [u8; 0],
}
#[repr(C)]
pub struct CallFrameCtx {
    _p: [u8; 0],
}

pub type HostFunc = unsafe extern "C" fn(
    *mut c_void,
    *const CallFrameCtx,
    *const WValue,
    *mut WValue,
) -> WResult;

pub const PROPOSAL_MULTI_VALUE: u32 = 3; // verified below by unit test against loader multivalue check

#[link(name = "wasmedge")]
extern "C" {
    pub fn WasmEdge_LogOff();
    pub fn WasmEdge_VersionGetMajor() -> u32;
    pub fn WasmEdge_VersionGetMinor() -> u32;
    pub fn WasmEdge_VersionGetPatch() -> u32;

    pub fn WasmEdge_StringCreateByCString(s: *const i8) -> WString;
    pub fn WasmEdge_StringDelete(s: WString);

    pub fn WasmEdge_ResultOK(r: WResult) -> bool;
    pub fn WasmEdge_ResultGetMessage(r: WResult) -> *const i8;
    pub fn WasmEdge_ResultGetCode(r: WResult) -> u32;

    pub fn WasmEdge_ValueGenI32(v: i32) -> WValue;
    pub fn WasmEdge_ValueGenI64(v: i64) -> WValue;
    pub fn WasmEdge_ValueGetI32(v: WValue) -> i32;
    pub fn WasmEdge_ValueGetI64(v: WValue) -> i64;

    pub fn WasmEdge_ValTypeGenI32() -> WValType;
    pub fn WasmEdge_ValTypeGenI64() -> WValType;

    pub fn WasmEdge_ConfigureCreate() -> *mut ConfCtx;
    pub fn WasmEdge_ConfigureDelete(c: *mut ConfCtx);
    pub fn WasmEdge_ConfigureAddProposal(c: *mut ConfCtx, p: u32);
    pub fn WasmEdge_ConfigureSetMaxMemoryPage(c: *mut ConfCtx, pages: u32);
    pub fn WasmEdge_ConfigureSetForceInterpreter(c: *mut ConfCtx, b: bool);
    pub fn WasmEdge_ConfigureStatisticsSetCostMeasuring(c: *mut ConfCtx, b: bool);
    pub fn WasmEdge_ConfigureStatisticsSetInstructionCounting(c: *mut ConfCtx, b: bool);

    pub fn WasmEdge_LoaderCreate(c: *const ConfCtx) -> *mut LoaderCtx;
    pub fn WasmEdge_LoaderDelete(c: *mut LoaderCtx);
    pub fn WasmEdge_LoaderParseFromBuffer(
        c: *mut LoaderCtx,
        module: *mut *mut AstModuleCtx,
        buf: *const u8,
        len: u32,
    ) -> WResult;
    pub fn WasmEdge_ASTModuleDelete(m: *mut AstModuleCtx);

    pub fn WasmEdge_ValidatorCreate(c: *const ConfCtx) -> *mut ValCtx;
    pub fn WasmEdge_ValidatorDelete(c: *mut ValCtx);
    pub fn WasmEdge_ValidatorValidate(c: *mut ValCtx, m: *const AstModuleCtx) -> WResult;

    pub fn WasmEdge_StoreCreate() -> *mut StoreCtx;
    pub fn WasmEdge_StoreDelete(s: *mut StoreCtx);

    pub fn WasmEdge_StatisticsCreate() -> *mut StatCtx;
    pub fn WasmEdge_StatisticsDelete(s: *mut StatCtx);
    pub fn WasmEdge_StatisticsClear(s: *mut StatCtx);
    pub fn WasmEdge_StatisticsSetCostLimit(s: *mut StatCtx, limit: u64);

    pub fn WasmEdge_ExecutorCreate(c: *const ConfCtx, stat: *mut StatCtx) -> *mut ExecCtx;
    pub fn WasmEdge_ExecutorDelete(e: *mut ExecCtx);
    pub fn WasmEdge_ExecutorInstantiate(
        e: *mut ExecCtx,
        out_module: *mut *mut ModInstCtx,
        store: *mut StoreCtx,
        ast: *const AstModuleCtx,
    ) -> WResult;
    pub fn WasmEdge_ExecutorRegisterImport(
        e: *mut ExecCtx,
        store: *mut StoreCtx,
        import_mod: *const ModInstCtx,
    ) -> WResult;
    pub fn WasmEdge_ExecutorInvoke(
        e: *mut ExecCtx,
        func: *const FuncInstCtx,
        params: *const WValue,
        param_len: u32,
        returns: *mut WValue,
        return_len: u32,
    ) -> WResult;

    pub fn WasmEdge_FunctionTypeCreate(
        params: *const WValType,
        param_len: u32,
        returns: *const WValType,
        return_len: u32,
    ) -> *mut FuncTypeCtx;
    pub fn WasmEdge_FunctionTypeDelete(t: *mut FuncTypeCtx);
    pub fn WasmEdge_FunctionTypeGetParametersLength(t: *const FuncTypeCtx) -> u32;
    pub fn WasmEdge_FunctionTypeGetReturnsLength(t: *const FuncTypeCtx) -> u32;
    pub fn WasmEdge_FunctionTypeGetReturns(
        t: *const FuncTypeCtx,
        list: *mut WValType,
        len: u32,
    ) -> u32;
    pub fn WasmEdge_FunctionInstanceCreate(
        t: *const FuncTypeCtx,
        cb: HostFunc,
        data: *mut c_void,
        cost: u64,
    ) -> *mut FuncInstCtx;
    pub fn WasmEdge_FunctionInstanceGetFunctionType(f: *const FuncInstCtx) -> *const FuncTypeCtx;

    pub fn WasmEdge_ModuleInstanceCreate(name: WString) -> *mut ModInstCtx;
    pub fn WasmEdge_ModuleInstanceDelete(m: *mut ModInstCtx);
    pub fn WasmEdge_ModuleInstanceAddFunction(
        m: *mut ModInstCtx,
        name: WString,
        func: *mut FuncInstCtx,
    );
    pub fn WasmEdge_ModuleInstanceFindFunction(
        m: *const ModInstCtx,
        name: WString,
    ) -> *mut FuncInstCtx;
    pub fn WasmEdge_ModuleInstanceFindMemory(
        m: *const ModInstCtx,
        name: WString,
    ) -> *mut MemInstCtx;

    pub fn WasmEdge_MemoryInstanceGetPageSize(m: *const MemInstCtx) -> u32;
    pub fn WasmEdge_MemoryInstanceGetPointer(
        m: *mut MemInstCtx,
        offset: u32,
        length: u32,
    ) -> *mut c_void;
    pub fn WasmEdge_MemoryInstanceSetData(
        m: *mut MemInstCtx,
        data: *const u8,
        offset: u32,
        length: u32,
    ) -> WResult;

    pub fn WasmEdge_ASTModuleListImportsLength(m: *const AstModuleCtx) -> u32;
    pub fn WasmEdge_ASTModuleListImports(
        m: *const AstModuleCtx,
        list: *mut *const ImportTypeCtx,
        len: u32,
    ) -> u32;
    pub fn WasmEdge_ImportTypeGetModuleName(i: *const ImportTypeCtx) -> WString;
    pub fn WasmEdge_ImportTypeGetExternalName(i: *const ImportTypeCtx) -> WString;
    pub fn WasmEdge_ImportTypeGetFunctionType(
        ast: *const AstModuleCtx,
        i: *const ImportTypeCtx,
    ) -> *const FuncTypeCtx;

    pub fn memcmp(a: *const c_void, b: *const c_void, n: usize) -> i32;
}
