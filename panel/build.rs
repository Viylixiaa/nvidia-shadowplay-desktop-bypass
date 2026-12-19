use std::{env, path::PathBuf, process::Command};
fn main() {
    println!("cargo:rerun-if-changed=panel.rc");
    println!("cargo:rerun-if-changed=panel.manifest");
    println!("cargo:rerun-if-changed=../engine/app.ico");
    if env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    let outfile = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("panel.res");
    let windres = env::var("WINDRES").unwrap_or_else(|_| {
        if cfg!(windows) {
            "windres".into()
        } else {
            "x86_64-w64-mingw32-windres".into()
        }
    });
    let status = Command::new(windres)
        .args(["panel.rc", "-O", "coff", "-o"])
        .arg(&outfile)
        .status()
        .expect("MinGW windres is required");
    assert!(status.success(), "Could not build panel resources");
    println!("cargo:rustc-link-arg={}", outfile.display());
}
