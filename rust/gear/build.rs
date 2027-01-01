fn main() {
    let lib_dir = std::env::var("WASMEDGE_LIB_DIR").unwrap_or_else(|_| {
        let manifest = std::env::var("CARGO_MANIFEST_DIR").unwrap_or_default();
        format!("{manifest}/../../build/wasmedge-sdk/lib")
    });
    println!("cargo:rerun-if-env-changed=WASMEDGE_LIB_DIR");
    println!("cargo:rustc-link-search=native={lib_dir}");
    println!("cargo:rustc-link-lib=dylib=wasmedge");
    println!("cargo:rustc-link-arg=-Wl,-rpath,{lib_dir}");
}
