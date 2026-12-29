use crate::logbook::detail;
use std::ffi::OsStr;
use std::os::windows::ffi::OsStrExt;
use std::os::windows::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, SystemTime, UNIX_EPOCH};
use windows_sys::Win32::Foundation::{CloseHandle, FILETIME, HANDLE, INVALID_HANDLE_VALUE, WAIT_OBJECT_0};
use windows_sys::Win32::System::Diagnostics::ToolHelp::{
    CreateToolhelp32Snapshot, Module32FirstW, Module32NextW, Process32FirstW, Process32NextW,
    MODULEENTRY32W, PROCESSENTRY32W, TH32CS_SNAPMODULE, TH32CS_SNAPMODULE32, TH32CS_SNAPPROCESS,
};
use windows_sys::Win32::System::LibraryLoader::{GetModuleHandleW, GetProcAddress};
use windows_sys::Win32::System::Memory::{VirtualAllocEx, VirtualFreeEx, MEM_COMMIT, MEM_RELEASE, MEM_RESERVE, PAGE_READWRITE};
use windows_sys::Win32::System::ProcessStatus::{K32GetProcessMemoryInfo, PROCESS_MEMORY_COUNTERS};
use windows_sys::Win32::System::SystemInformation::{GetLocalTime, GlobalMemoryStatusEx, MEMORYSTATUSEX, OSVERSIONINFOW};
use windows_sys::Win32::System::Threading::{
    CreateProcessW, CreateRemoteThread, GetExitCodeProcess, GetExitCodeThread, GetProcessTimes, OpenProcess, QueryFullProcessImageNameW,
    DETACHED_PROCESS, PROCESS_INFORMATION, STARTUPINFOW,
    WaitForSingleObject, PROCESS_CREATE_THREAD, PROCESS_QUERY_INFORMATION, PROCESS_QUERY_LIMITED_INFORMATION,
    PROCESS_VM_OPERATION, PROCESS_VM_READ, PROCESS_VM_WRITE,
};
use windows_sys::Win32::UI::Shell::ShellExecuteW;
use windows_sys::Win32::Foundation::{BOOL, HWND, LPARAM};
use windows_sys::Win32::UI::WindowsAndMessaging::{
    EnumWindows, GetWindowThreadProcessId, IsIconic, IsWindowVisible, SetForegroundWindow, ShowWindow, SW_RESTORE,
    SW_SHOWNORMAL,
};

const CREATE_NO_WINDOW: u32 = 0x0800_0000;
const TARGET_EXE: &str = "Minecraft.Windows.exe";

/// The name of the game's program. Tests use a stand-in, so that they never touch a real game.
fn target() -> &'static str {
    #[cfg(feature = "shots")]
    if std::env::var_os("YORUNE_SHOTS_LOGS").is_some() {
        return "YoruneStandIn.exe";
    }
    TARGET_EXE
}

fn to_wide_null(s: &OsStr) -> Vec<u16> {
    s.encode_wide().chain(std::iter::once(0)).collect()
}

fn from_wide_null(buf: &[u16]) -> String {
    let end = buf.iter().position(|&c| c == 0).unwrap_or(buf.len());
    String::from_utf16_lossy(&buf[..end])
}

pub fn now_hms() -> String {
    unsafe {
        let mut st = std::mem::zeroed();
        GetLocalTime(&mut st);
        format!("{:02}:{:02}:{:02}", st.wHour, st.wMinute, st.wSecond)
    }
}

/// "2026-12-29 03:21:07.123", the way the client writes it too.
pub fn now_stamp() -> String {
    unsafe {
        let mut t = std::mem::zeroed();
        GetLocalTime(&mut t);
        format!("{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03}", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds)
    }
}

/// Facts about this computer that matter when something does not work. Nothing that says whose it is.
pub fn about_computer() -> Vec<String> {
    let mut out = Vec::new();
    unsafe {
        let ntdll = GetModuleHandleW(to_wide_null(OsStr::new("ntdll.dll")).as_ptr());
        if let Some(f) = GetProcAddress(ntdll, c"RtlGetVersion".as_ptr().cast()) {
            let f: unsafe extern "system" fn(*mut OSVERSIONINFOW) -> i32 = std::mem::transmute(f);
            let mut v: OSVERSIONINFOW = std::mem::zeroed();
            v.dwOSVersionInfoSize = std::mem::size_of::<OSVERSIONINFOW>() as u32;
            if f(&mut v) == 0 {
                let name = if v.dwBuildNumber >= 22000 { 11 } else { v.dwMajorVersion };
                out.push(format!("Windows {name} (build {})", v.dwBuildNumber));
            }
        }
        let cores = std::thread::available_parallelism().map_or(0, |n| n.get());
        out.push(format!("Processor: {}, {cores} threads", std::env::var("PROCESSOR_IDENTIFIER").unwrap_or_default()));
        let mut m: MEMORYSTATUSEX = std::mem::zeroed();
        m.dwLength = std::mem::size_of::<MEMORYSTATUSEX>() as u32;
        if GlobalMemoryStatusEx(&mut m) != 0 {
            out.push(format!("Memory: {} free of {}", size(m.ullAvailPhys), size(m.ullTotalPhys)));
        }
    }
    out
}

pub fn size(bytes: u64) -> String {
    match bytes {
        0x4000_0000.. => format!("{:.1} GB", bytes as f64 / 1073741824.0),
        0x10_0000.. => format!("{:.1} MB", bytes as f64 / 1048576.0),
        _ => format!("{} KB", bytes / 1024),
    }
}

/// "1 h 05 min", "2 min 07 s", "4.2 s"
pub fn span(d: Duration) -> String {
    let s = d.as_secs();
    match s {
        3600.. => format!("{} h {:02} min", s / 3600, s / 60 % 60),
        60.. => format!("{} min {:02} s", s / 60, s % 60),
        _ => format!("{:.1} s", d.as_secs_f32()),
    }
}

/// Looks on while a game runs, to know how it ended. It can only ask, not change anything.
pub struct Watch(HANDLE);

impl Watch {
    pub fn open(pid: u32) -> Option<Self> {
        const SYNCHRONIZE: u32 = 0x0010_0000;
        let h = unsafe { OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, 0, pid) };
        (!h.is_null()).then_some(Self(h))
    }

    /// None while it runs.
    pub fn exit_code(&self) -> Option<u32> {
        unsafe {
            let mut code = 0;
            (WaitForSingleObject(self.0, 0) == WAIT_OBJECT_0 && GetExitCodeProcess(self.0, &mut code) != 0).then_some(code)
        }
    }

    /// Memory in use now, and the most it has been.
    pub fn memory(&self) -> Option<(u64, u64)> {
        unsafe {
            let mut m: PROCESS_MEMORY_COUNTERS = std::mem::zeroed();
            m.cb = std::mem::size_of::<PROCESS_MEMORY_COUNTERS>() as u32;
            (K32GetProcessMemoryInfo(self.0, &mut m, m.cb) != 0).then_some((m.WorkingSetSize as u64, m.PeakWorkingSetSize as u64))
        }
    }

    pub fn program(&self) -> Option<PathBuf> {
        let mut name = [0u16; 1024];
        let mut len = name.len() as u32;
        let ok = unsafe { QueryFullProcessImageNameW(self.0, 0, name.as_mut_ptr(), &mut len) };
        (ok != 0).then(|| PathBuf::from(from_wide_null(&name)))
    }
}

impl Drop for Watch {
    fn drop(&mut self) {
        unsafe { CloseHandle(self.0) };
    }
}

/// What Windows wrote down about a program that crashed or stopped answering.
#[derive(Debug, PartialEq)]
pub enum Crash {
    Stopped { module: String, version: String, code: u32, offset: u64 },
    Hung,
}

/// Asks Windows' own log what happened to a game that has just ended.
pub fn crash_record(pid: u32) -> Option<Crash> {
    let query = "/q:*[System[Provider[@Name='Application Error' or @Name='Application Hang'] and TimeCreated[timediff(@SystemTime) <= 180000]]]";
    let out = Command::new("wevtutil")
        .args(["qe", "Application", "/c:20", "/rd:true", "/f:xml", query])
        .creation_flags(CREATE_NO_WINDOW)
        .output()
        .ok()?;
    find_crash(&String::from_utf8_lossy(&out.stdout), pid)
}

fn find_crash(xml: &str, pid: u32) -> Option<Crash> {
    let hex = |s: &str| u64::from_str_radix(s.trim_start_matches("0x"), 16).ok();
    xml.split("<Event ").skip(1).find_map(|event| {
        let data: Vec<&str> = event.split("<Data").skip(1).filter_map(|d| d.split_once('>')?.1.split_once("</Data>").map(|d| d.0)).collect();
        if !data.first()?.eq_ignore_ascii_case(target()) {
            return None;
        }
        if event.contains("Application Hang") {
            return (hex(data.get(2)?)? == pid as u64).then_some(Crash::Hung);
        }
        if hex(data.get(8)?)? != pid as u64 {
            return None;
        }
        Some(Crash::Stopped { module: data[3].to_owned(), version: data[4].to_owned(), code: hex(data[6])? as u32, offset: hex(data[7])? })
    })
}

/// What an error code means, for the ones games end with.
pub fn meaning(code: u32) -> &'static str {
    match code {
        0 => "closed normally",
        1 => "ended by another program or by itself",
        0x40010004 => "ended by a debugger",
        0x80000003 => "it stopped itself on purpose, after noticing something wrong",
        0xC0000005 => "it used memory it may not use",
        0xC000001D => "it ran something that is not code",
        0xC0000094 => "it divided by zero",
        0xC00000FD => "it called itself too often and ran out of stack",
        0xC0000135 => "a file it needs is missing",
        0xC000013A => "ended by Windows",
        0xC0000142 => "a file it needs could not start",
        0xC0000374 => "its memory was damaged",
        0xC0000409 => "a safety check stopped it",
        0xCFFFFFFF => "it stopped answering and Windows closed it",
        0xE06D7363 => "an error in it was not handled",
        _ => "an unusual ending",
    }
}

pub fn find_minecraft_pid() -> Option<u32> {
    unsafe {
        let snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if snap == INVALID_HANDLE_VALUE {
            return None;
        }
        let mut pe: PROCESSENTRY32W = std::mem::zeroed();
        pe.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;
        let mut found = None;
        if Process32FirstW(snap, &mut pe) != 0 {
            loop {
                let exe = from_wide_null(&pe.szExeFile);
                if exe.eq_ignore_ascii_case(target()) {
                    found = Some(pe.th32ProcessID);
                    break;
                }
                if Process32NextW(snap, &mut pe) == 0 {
                    break;
                }
            }
        }
        CloseHandle(snap);
        found
    }
}

/// Every running copy of the game with how long ago it was started, oldest first.
pub fn minecraft_instances() -> Vec<(u32, Duration)> {
    let mut found = Vec::new();
    unsafe {
        let snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if snap == INVALID_HANDLE_VALUE {
            return found;
        }
        let mut pe: PROCESSENTRY32W = std::mem::zeroed();
        pe.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;
        let mut more = Process32FirstW(snap, &mut pe) != 0;
        while more {
            if from_wide_null(&pe.szExeFile).eq_ignore_ascii_case(target()) {
                found.push((pe.th32ProcessID, process_age(pe.th32ProcessID)));
            }
            more = Process32NextW(snap, &mut pe) != 0;
        }
        CloseHandle(snap);
    }
    found.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(&b.0)));
    found
}

fn process_age(pid: u32) -> Duration {
    unsafe {
        let handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid);
        if handle.is_null() {
            return Duration::ZERO;
        }
        let (mut created, mut exited, mut kernel, mut user): (FILETIME, FILETIME, FILETIME, FILETIME) =
            (std::mem::zeroed(), std::mem::zeroed(), std::mem::zeroed(), std::mem::zeroed());
        let ok = GetProcessTimes(handle, &mut created, &mut exited, &mut kernel, &mut user);
        CloseHandle(handle);
        if ok == 0 {
            return Duration::ZERO;
        }
        // FILETIME counts 100 ns steps from 1601; Unix time starts 11,644,473,600 s later.
        let ticks = (created.dwHighDateTime as u64) << 32 | created.dwLowDateTime as u64;
        let since_epoch = Duration::from_nanos(ticks.saturating_mul(100)).saturating_sub(Duration::from_secs(11_644_473_600));
        SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().saturating_sub(since_epoch)
    }
}

/// Where the game is installed. The WindowsApps folder is only a link, so follow it.
fn game_folder() -> Option<PathBuf> {
    let out = Command::new("powershell")
        .args(["-NoProfile", "-NonInteractive", "-Command",
               "(Get-AppxPackage -Name Microsoft.MinecraftUWP | Select-Object -First 1).InstallLocation"])
        .creation_flags(CREATE_NO_WINDOW)
        .output()
        .ok()?;
    let installed = PathBuf::from(String::from_utf8_lossy(&out.stdout).trim());
    if installed.as_os_str().is_empty() {
        return None;
    }
    Some(std::fs::read_link(&installed).map(crate::builds::strip_verbatim).unwrap_or(installed))
}

/// The game's program file.
pub fn game_program() -> Option<PathBuf> {
    #[cfg(feature = "shots")]
    if let Some(p) = std::env::var_os("YORUNE_GAME") {
        return Some(p.into());
    }
    game_folder().map(|d| d.join(TARGET_EXE)).filter(|p| p.is_file())
}

/// Windows lets only one copy of the installed game run: a program started from the game's folder
/// gets the game's app identity and hands over to the copy already open. The same files reached
/// from another folder get no identity and run on their own. So make that other folder out of links
/// (hard links for the files, junctions for the folders), which takes no extra disk space.
fn linked_copy(game: &Path) -> Result<PathBuf, String> {
    let fail = |what: &str, e: std::io::Error| format!("Could not prepare the second game folder ({what}: {e})");
    let drive = game.components().next().ok_or("Minecraft's folder has no drive")?;
    // hard links only work on the drive the game is on
    let copy = match std::env::var_os("LOCALAPPDATA").map(PathBuf::from) {
        Some(data) if data.components().next() == Some(drive) => data.join("Yorune").join("extra-game"),
        _ => PathBuf::from(drive.as_os_str()).join(r"\YoruneExtraGame"),
    };
    std::fs::create_dir_all(&copy).map_err(|e| fail("folder", e))?;
    let mut linked = 0;
    for entry in std::fs::read_dir(game).map_err(|e| fail("reading the game", e))? {
        let entry = entry.map_err(|e| fail("reading the game", e))?;
        let target = copy.join(entry.file_name());
        if entry.path().is_dir() {
            if target.exists() {
                continue;
            }
            let _ = std::fs::remove_dir(&target); // a link left over from before an update
            let made = Command::new("cmd")
                .args(["/c", "mklink", "/J"])
                .arg(&target)
                .arg(entry.path())
                .creation_flags(CREATE_NO_WINDOW)
                .output()
                .map_err(|e| fail("folder link", e))?;
            if !made.status.success() {
                return Err("Could not prepare the second game folder (folder link)".to_owned());
            }
        } else {
            // after a game update an old link still points at the old file
            let stamp = |p: &Path| std::fs::metadata(p).ok().map(|m| (m.len(), m.modified().ok()));
            if stamp(&target) == stamp(&entry.path()) {
                continue;
            }
            let _ = std::fs::remove_file(&target);
            std::fs::hard_link(entry.path(), &target).map_err(|e| fail("file link", e))?;
        }
        linked += 1;
    }
    detail("Game", format!("The second game's folder is {} ({linked} links made anew)", copy.display()));
    Ok(copy)
}

/// Opens one more copy of the game.
pub fn launch_extra_minecraft() -> Result<(), String> {
    if minecraft_instances().is_empty() {
        return launch_minecraft();
    }
    let game = game_folder().ok_or("Could not find where Minecraft is installed")?;
    let copy = linked_copy(&game)?;
    start_alone(&copy.join(TARGET_EXE), &copy)
}

/// Starts a program that shares nothing with the launcher: no handles, no console.
fn start_alone(program: &Path, folder: &Path) -> Result<(), String> {
    let program = to_wide_null(program.as_os_str());
    let folder = to_wide_null(folder.as_os_str());
    unsafe {
        let mut startup: STARTUPINFOW = std::mem::zeroed();
        startup.cb = std::mem::size_of::<STARTUPINFOW>() as u32;
        let mut info: PROCESS_INFORMATION = std::mem::zeroed();
        let ok = CreateProcessW(
            program.as_ptr(),
            std::ptr::null_mut(),
            std::ptr::null(),
            std::ptr::null(),
            0, // inherit no handles
            DETACHED_PROCESS,
            std::ptr::null(),
            folder.as_ptr(),
            &startup,
            &mut info,
        );
        if ok == 0 {
            return Err(format!("Could not start another Minecraft ({})", std::io::Error::last_os_error()));
        }
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
    }
    Ok(())
}

/// Starts the launcher file again, after a newer one was put in its place.
pub fn restart() -> Result<(), String> {
    let exe = std::env::current_exe().map_err(|e| e.to_string())?;
    // The running program was renamed when it was replaced, so Windows may answer with the old file's new name.
    let name = exe.to_string_lossy().trim_end_matches(".previous").to_owned();
    let exe = PathBuf::from(name);
    let folder = exe.parent().map(Path::to_path_buf).unwrap_or_default();
    start_alone(&exe, &folder)
}

/// Brings one game's window to the front, so it is clear which row is which.
pub fn show_window(pid: u32) {
    unsafe extern "system" fn find(hwnd: HWND, data: LPARAM) -> BOOL {
        let want = &mut *(data as *mut (u32, HWND));
        let mut owner = 0u32;
        GetWindowThreadProcessId(hwnd, &mut owner);
        if owner == want.0 && IsWindowVisible(hwnd) != 0 {
            want.1 = hwnd;
            return 0;
        }
        1
    }
    let mut state: (u32, HWND) = (pid, std::ptr::null_mut());
    unsafe {
        EnumWindows(Some(find), &mut state as *mut _ as LPARAM);
        if !state.1.is_null() {
            if IsIconic(state.1) != 0 {
                ShowWindow(state.1, SW_RESTORE);
            }
            SetForegroundWindow(state.1);
        }
    }
}

/// True once the process has put a window on screen, which is when it is worth loading into.
pub fn has_visible_window(pid: u32) -> bool {
    unsafe extern "system" fn check(hwnd: HWND, data: LPARAM) -> BOOL {
        let want = &mut *(data as *mut (u32, bool));
        let mut owner = 0u32;
        GetWindowThreadProcessId(hwnd, &mut owner);
        if owner == want.0 && IsWindowVisible(hwnd) != 0 {
            want.1 = true;
            return 0;
        }
        1
    }
    let mut state = (pid, false);
    unsafe {
        EnumWindows(Some(check), &mut state as *mut _ as LPARAM);
    }
    state.1
}

pub fn is_module_loaded(pid: u32, dll_name_or_path: &Path) -> bool {
    find_module(pid, dll_name_or_path).is_some()
}

/// Where a .dll is in a program's memory, and how big it is there.
pub fn find_module(pid: u32, dll_name_or_path: &Path) -> Option<(usize, u32)> {
    let target_name = dll_name_or_path
        .file_name()
        .map(|s| s.to_string_lossy().to_ascii_lowercase())
        .unwrap_or_default();
    if target_name.is_empty() {
        return None;
    }
    unsafe {
        let snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if snap == INVALID_HANDLE_VALUE {
            return None;
        }
        let mut me: MODULEENTRY32W = std::mem::zeroed();
        me.dwSize = std::mem::size_of::<MODULEENTRY32W>() as u32;
        let mut found = None;
        if Module32FirstW(snap, &mut me) != 0 {
            loop {
                let mod_name = from_wide_null(&me.szModule).to_ascii_lowercase();
                if mod_name == target_name {
                    found = Some((me.modBaseAddr as usize, me.modBaseSize));
                    break;
                }
                if Module32NextW(snap, &mut me) == 0 {
                    break;
                }
            }
        }
        CloseHandle(snap);
        found
    }
}

pub fn detect_installed_mc_version() -> Option<String> {
    let out = Command::new("powershell")
        .args([
            "-NoProfile",
            "-NonInteractive",
            "-Command",
            "(Get-AppxPackage -Name Microsoft.MinecraftUWP | Select-Object -First 1).Version",
        ])
        .creation_flags(CREATE_NO_WINDOW)
        .output()
        .ok()?;
    let s = String::from_utf8_lossy(&out.stdout).trim().to_owned();
    if !s.is_empty() && s.chars().next().is_some_and(|c| c.is_ascii_digit()) {
        Some(s)
    } else {
        None
    }
}

pub fn launch_minecraft() -> Result<(), String> {
    let op = to_wide_null(OsStr::new("open"));
    let uri = to_wide_null(OsStr::new("minecraft://"));
    let res = unsafe {
        ShellExecuteW(
            std::ptr::null_mut(),
            op.as_ptr(),
            uri.as_ptr(),
            std::ptr::null(),
            std::ptr::null(),
            SW_SHOWNORMAL,
        )
    };
    if (res as isize) <= 32 {
        Err(format!("ShellExecuteW(minecraft://) returned code {}", res as isize))
    } else {
        Ok(())
    }
}

pub fn open_path(path: &Path) {
    let op = to_wide_null(OsStr::new("open"));
    let tgt = to_wide_null(path.as_os_str());
    unsafe {
        ShellExecuteW(
            std::ptr::null_mut(),
            op.as_ptr(),
            tgt.as_ptr(),
            std::ptr::null(),
            std::ptr::null(),
            SW_SHOWNORMAL,
        );
    }
}

pub fn reveal_in_explorer(file: &Path) {
    let _ = Command::new("explorer.exe")
        .arg(format!("/select,{}", file.display()))
        .spawn();
}

/// Ensures ALL APPLICATION PACKAGES (S-1-15-2-1) has read+execute so UWP Minecraft can load the DLL.
pub fn grant_uwp_acl(dll_path: &Path) -> Result<(), String> {
    let out = Command::new("icacls")
        .arg(dll_path)
        .args(["/grant", "*S-1-15-2-1:(RX)"])
        .creation_flags(CREATE_NO_WINDOW)
        .output()
        .map_err(|e| format!("failed to invoke icacls: {e}"))?;
    if out.status.success() {
        Ok(())
    } else {
        let stderr = String::from_utf8_lossy(&out.stderr);
        let stdout = String::from_utf8_lossy(&out.stdout);
        Err(format!("icacls failed: {}{}", stderr.trim(), stdout.trim()))
    }
}

/// Loads `dll_path` into the running `Minecraft.Windows.exe` process using standard Win32 LoadLibraryW.
pub fn load_dll_into_process(pid: u32, dll_path: &Path) -> Result<(), String> {
    let clean = crate::builds::strip_verbatim(dll_path.to_path_buf());
    if !clean.is_file() {
        return Err(format!("DLL not found: {}", clean.display()));
    }
    let wide = to_wide_null(clean.as_os_str());
    let byte_len = wide.len() * std::mem::size_of::<u16>();
    let why = || std::io::Error::last_os_error();

    unsafe {
        let access = PROCESS_CREATE_THREAD
            | PROCESS_QUERY_INFORMATION
            | PROCESS_VM_OPERATION
            | PROCESS_VM_WRITE
            | PROCESS_VM_READ;
        let hproc = OpenProcess(access, 0, pid);
        if hproc.is_null() {
            return Err(format!("OpenProcess({pid}) failed (try running as Administrator if blocked): {}", why()));
        }
        detail("Load", format!("Opened the game (PID {pid})"));

        let remote_buf = VirtualAllocEx(hproc, std::ptr::null(), byte_len, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if remote_buf.is_null() {
            let e = why();
            CloseHandle(hproc);
            return Err(format!("VirtualAllocEx failed: {e}"));
        }

        let mut written = 0usize;
        let ok = windows_sys::Win32::System::Diagnostics::Debug::WriteProcessMemory(
            hproc,
            remote_buf,
            wide.as_ptr().cast(),
            byte_len,
            &mut written,
        );
        if ok == 0 || written != byte_len {
            let e = why();
            VirtualFreeEx(hproc, remote_buf, 0, MEM_RELEASE);
            CloseHandle(hproc);
            return Err(format!("WriteProcessMemory failed: {e}"));
        }
        detail("Load", format!("Told it where the client is ({byte_len} bytes at {remote_buf:p})"));

        let k32_name = to_wide_null(OsStr::new("kernel32.dll"));
        let k32 = GetModuleHandleW(k32_name.as_ptr());
        if k32.is_null() {
            VirtualFreeEx(hproc, remote_buf, 0, MEM_RELEASE);
            CloseHandle(hproc);
            return Err("GetModuleHandleW(kernel32.dll) failed".to_owned());
        }
        let load_lib_addr = GetProcAddress(k32, b"LoadLibraryW\0".as_ptr());
        let Some(load_lib) = load_lib_addr else {
            VirtualFreeEx(hproc, remote_buf, 0, MEM_RELEASE);
            CloseHandle(hproc);
            return Err("GetProcAddress(LoadLibraryW) failed".to_owned());
        };

        let start: Option<unsafe extern "system" fn(*mut core::ffi::c_void) -> u32> =
            Some(std::mem::transmute(load_lib));
        let hthread = CreateRemoteThread(hproc, std::ptr::null(), 0, start, remote_buf, 0, std::ptr::null_mut());
        if hthread.is_null() {
            let e = why();
            VirtualFreeEx(hproc, remote_buf, 0, MEM_RELEASE);
            CloseHandle(hproc);
            return Err(format!("CreateRemoteThread failed: {e}"));
        }
        let began = std::time::Instant::now();

        let wait = WaitForSingleObject(hthread, 15_000);
        let mut exit_code: u32 = 0;
        let _ = GetExitCodeThread(hthread, &mut exit_code);
        CloseHandle(hthread);
        VirtualFreeEx(hproc, remote_buf, 0, MEM_RELEASE);
        CloseHandle(hproc);

        if wait != WAIT_OBJECT_0 {
            return Err("LoadLibraryW thread timed out".to_owned());
        }
        // Verify via module snapshot since x64 HMODULE can truncate to 0 in 32-bit exit code.
        if !is_module_loaded(pid, &clean) && exit_code == 0 {
            return Err("LoadLibraryW returned NULL (check ACL permissions & MC version)".to_owned());
        }
        match find_module(pid, &clean) {
            Some((base, len)) => {
                detail("Load", format!("Windows loaded it in {} ms: at {base:#x}, {} in memory", began.elapsed().as_millis(), size(len as u64)))
            }
            None => detail("Load", format!("Windows loaded it in {} ms, but it has already left the game", began.elapsed().as_millis())),
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn crashes_are_found_by_process() {
        let xml = "<Event xmlns='x'><System><Provider Name='Application Error'/></System><EventData><Data>Minecraft.Windows.exe</Data><Data>1.26.71.1</Data>\
<Data>6b1c57c1</Data><Data>Yorune_26_71.dll</Data><Data>0.0.0.0</Data><Data>6b1c57c1</Data><Data>c0000005</Data><Data>0000000000d0ac8d</Data><Data>0x462c</Data></EventData></Event>\
<Event xmlns='x'><System><Provider Name='Application Hang'/></System><EventData><Data Name='a'>Minecraft.Windows.exe</Data><Data>1</Data><Data>10</Data></EventData></Event>";
        let stopped = Crash::Stopped { module: "Yorune_26_71.dll".into(), version: "0.0.0.0".into(), code: 0xC0000005, offset: 0xD0AC8D };
        assert_eq!(find_crash(xml, 0x462C), Some(stopped));
        assert_eq!(find_crash(xml, 0x10), Some(Crash::Hung));
        assert_eq!(find_crash(xml, 5), None);
        for junk in ["", "<Event ", "<Event <Data>Minecraft.Windows.exe</Data>", "<Event <Data"] {
            assert_eq!(find_crash(junk, 5), None);
        }
    }

    #[test]
    fn this_computer_answers() {
        assert!(about_computer().len() == 3, "{:?}", about_computer());
        let me = Watch::open(std::process::id()).unwrap();
        assert!(me.exit_code().is_none() && me.memory().unwrap().0 > 100_000 && me.program().unwrap().is_file());
        let mut child = Command::new("cmd").args(["/c", "exit 7"]).creation_flags(CREATE_NO_WINDOW).spawn().unwrap();
        let w = Watch::open(child.id()).unwrap();
        child.wait().unwrap();
        assert_eq!(w.exit_code(), Some(7));
        assert_eq!(crash_record(std::process::id()), None);
        assert_eq!([span(Duration::from_millis(4200)), span(Duration::from_secs(127)), span(Duration::from_secs(3900))], ["4.2 s", "2 min 07 s", "1 h 05 min"]);
    }
}
