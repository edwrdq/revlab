// The shell: starts the C++ core and forwards calls to it. No physics and no logic here.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
use std::ffi::{c_char, c_int, c_void, CStr, CString};
use std::path::PathBuf;
use tauri::{ipc::Response, Manager, State};
use tauri_plugin_dialog::DialogExt;

extern "C" {
    fn rl_create(data_dir: *const c_char) -> *mut c_void;
    fn rl_destroy(e: *mut c_void);
    fn rl_command(e: *mut c_void, line: *const c_char, out: *mut c_char, cap: usize) -> usize;
    fn rl_state(e: *mut c_void, out: *mut c_char, cap: usize) -> usize;
    fn rl_frame(e: *mut c_void, w: c_int, h: c_int, out: *mut u8, cap: usize) -> usize;
}

struct Core(*mut c_void);
// The C interface is documented as thread safe.
unsafe impl Send for Core {}
unsafe impl Sync for Core {}
impl Drop for Core {
    fn drop(&mut self) {
        unsafe { rl_destroy(self.0) }
    }
}
impl Core {
    fn new(data: &std::path::Path) -> Core {
        let d = CString::new(data.to_string_lossy().as_bytes()).unwrap_or_default();
        let p = unsafe { rl_create(d.as_ptr()) };
        assert!(!p.is_null(), "the solver could not start");
        Core(p)
    }
    fn text(&self, f: impl Fn(*mut c_char, usize) -> usize) -> String {
        let mut b = vec![0u8; 1 << 18];
        let need = f(b.as_mut_ptr().cast(), b.len());
        debug_assert!(need < b.len(), "reply cut short");
        CStr::from_bytes_until_nul(&b).map(|s| s.to_string_lossy().into_owned()).unwrap_or_default()
    }
    fn command(&self, line: &str) -> String {
        let l = CString::new(line).unwrap_or_default();
        self.text(|o, n| unsafe { rl_command(self.0, l.as_ptr(), o, n) })
    }
}

#[tauri::command(async)]
fn command(core: State<Core>, line: String) -> String {
    core.command(&line)
}
#[tauri::command(async)]
fn state(core: State<Core>) -> String {
    core.text(|o, n| unsafe { rl_state(core.0, o, n) })
}
#[tauri::command(async)]
fn frame(core: State<Core>, w: i32, h: i32) -> Response {
    let mut b = vec![0u8; 768 + (w.clamp(1, 4096) * h.clamp(1, 4096)) as usize];
    let n = unsafe { rl_frame(core.0, w, h, b.as_mut_ptr(), b.len()) };
    b.truncate(n);
    Response::new(b)
}

// The system's own file dialogs. None: cancelled. Tests can't press buttons outside the page, so they give the answer
// in REVLAB_DIALOG.
#[tauri::command(async)]
fn pick_file(app: tauri::AppHandle, save_as: Option<String>) -> Option<String> {
    if let Ok(p) = std::env::var("REVLAB_DIALOG") {
        return Some(p);
    }
    let picture = save_as.as_deref().is_some_and(|n| n.ends_with(".png"));
    let d = app.dialog().file();
    let d = if picture { d.add_filter("PNG picture", &["png"]) } else { d.add_filter("revlab engine", &["revlab"]) };
    let p = match save_as {
        Some(name) => d.set_title(if picture { "Save picture as" } else { "Save engine as" }).set_file_name(name).blocking_save_file(),
        None => d.set_title("Open engine").blocking_pick_file(),
    };
    p.and_then(|p| p.into_path().ok()).map(|p| p.to_string_lossy().into_owned())
}

// src-tauri/target/release/revlab -> data. Found from where the program is, so that no path of this computer goes into it.
fn dev_data() -> PathBuf {
    let exe = std::env::current_exe().and_then(|e| e.canonicalize()).unwrap_or_default();
    exe.ancestors().nth(4).map(|r| r.join("data")).unwrap_or_default()
}

fn main() {
    // `revlab --calc x` prints the self test number after a trip through Rust.
    let args: Vec<String> = std::env::args().collect();
    if args.len() == 3 && args[1] == "--calc" {
        let r = Core::new(&dev_data()).command(&format!("calc {}", args[2]));
        let v: serde_json::Value = serde_json::from_str(&r).unwrap_or_default();
        println!("{:?}", v["value"].as_f64().unwrap_or(f64::NAN));
        return;
    }
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .setup(|app| {
            let packed = app.path().resource_dir().map(|d| d.join("data")).unwrap_or_default();
            let data = if packed.join("engines").is_dir() { packed } else { dev_data() };
            app.manage(Core::new(&data));
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![command, state, frame, pick_file])
        .run(tauri::generate_context!())
        .expect("the window could not start");
}
