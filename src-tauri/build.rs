// Builds the C++ core with CMake and links it in.
use std::{env, path::PathBuf, process::Command};

fn run(c: &mut Command) {
    let s = c.status().unwrap_or_else(|e| panic!("could not start {c:?}: {e}. Is CMake installed?"));
    assert!(s.success(), "{c:?} failed");
}

fn main() {
    let root = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap()).join("..");
    let out = PathBuf::from(env::var("OUT_DIR").unwrap()).join("core");
    let cmake = env::var("CMAKE").unwrap_or_else(|_| "cmake".into());
    run(Command::new(&cmake).arg("-S").arg(&root).arg("-B").arg(&out).args(["-DCMAKE_BUILD_TYPE=Release", "-DREVLAB_TOOLS=OFF"]));
    run(Command::new(&cmake).arg("--build").arg(&out).args(["--config", "Release", "-j", "3"]));
    println!("cargo:rustc-link-search=native={}", out.join("core").display());
    println!("cargo:rustc-link-lib=static=revlab_core");
    match env::var("CARGO_CFG_TARGET_OS").unwrap().as_str() {
        "linux" => println!("cargo:rustc-link-lib=stdc++"),
        "macos" => {
            println!("cargo:rustc-link-lib=c++");
            for f in ["CoreFoundation", "CoreAudio", "AudioToolbox"] {
                println!("cargo:rustc-link-lib=framework={f}");
            }
        }
        _ => {}
    }
    for p in ["core", "third_party", "CMakeLists.txt"] {
        println!("cargo:rerun-if-changed={}", root.join(p).display());
    }
    println!("cargo:rerun-if-env-changed=CMAKE");
    tauri_build::build();
}
