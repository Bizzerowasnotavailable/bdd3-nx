//! xtask — cross-platform build tool for BDD3-NX.
//!
//! No shell scripts, no PowerShell. Works on Windows, Linux and macOS.
//! Only needs a Rust toolchain and devkitPro (DEVKITPRO env var or a default path).

use std::collections::BTreeMap;
use std::env;
use std::ffi::OsString;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

const APP_TITLE: &str = "BDD3-NX";
const APP_AUTHOR: &str = "Bizzero";
const APP_VERSION: &str = "0.1.0";
const TARGET_NAME: &str = "bdd3-nx";

/// Engine sources (QSS-M 1.6.5 core + Switch platform layer).
/// Mirrors the QSS-M Makefile object list, with the Switch platform files.
const ENGINE_SOURCES: &[&str] = &[
    // renderer / GL
    "gl_refrag.c", "gl_rlight.c", "gl_rmain.c", "gl_fog.c", "gl_rmisc.c",
    "r_part.c", "r_part_fte.c", "r_world.c", "gl_screen.c", "gl_sky.c", "gl_warp.c",
    "gl_vidsdl.c", "gl_draw.c", "image.c", "gl_texmgr.c", "gl_mesh.c",
    "r_sprite.c", "r_alias.c", "r_brush.c", "gl_model.c", "glad/glad.c",
    // sound
    "bgmusic.c", "snd_codec.c", "snd_wave.c", "snd_dma.c", "snd_mix.c", "snd_mem.c",
    "snd_voip.c", "snd_sdl.c", "cd_sdl.c",
    // input / platform
    "in_sdl.c", "pl_nx.c", "sys_sdl_nx.c", "main_sdl_nx.c",
    // net
    "net_bsd.c", "net_udp.c", "net_dgrm.c", "net_loop.c", "net_main.c",
    // client / server / game
    "chase.c", "cl_demo.c", "cl_input.c", "cl_main.c", "cl_parse.c", "cl_tent.c",
    "console.c", "iplog.c", "keys.c", "location.c", "menu.c", "sbar.c", "view.c",
    "wad.c", "cmd.c", "common.c", "json.c", "fs_zip.c", "crc.c", "cvar.c",
    "cfgfile.c", "host.c", "host_cmd.c", "mathlib.c", "mdfour.c",
    "pr_cmds.c", "pr_ext.c", "pr_edict.c", "pr_exec.c", "pmove.c", "pmovetst.c",
    "sv_main.c", "sv_move.c", "sv_phys.c", "sv_user.c", "world.c", "zone.c",
    "strlcat.c", "strlcpy.c", "nx_stubs.c",
];

/// Engine defines for the Switch build. Music codecs (Vorbis/MP3/FLAC/Opus) are
/// enabled when the matching devkitPro portlibs are present (see `codec_flags`).
const BASE_DEFINES: &[&str] = &[
    "__SWITCH__",
    "USE_SDL2",
    "SDL_FRAMEWORK",
    "USE_ZLIB",
    "USE_CODEC_WAVE",
];

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let cmd = args.first().map(String::as_str).unwrap_or("help");
    let rest = &args[args.len().min(1)..];
    let result = match cmd {
        "build" | "build-nro" => cmd_build(rest),
        "env" => cmd_env(),
        "help" | "--help" | "-h" => {
            print_help();
            Ok(())
        }
        other => Err(format!("unknown command `{other}` (try `xtask help`)")),
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("error: {e}");
            ExitCode::FAILURE
        }
    }
}

fn print_help() {
    println!(
        "BDD3-NX xtask — cross-platform build tool

USAGE:
  cargo run -p xtask -- env
  cargo run -p xtask -- build [--debug] [--jobs N] [--no-link]

COMMANDS:
  env           Show detected devkitPro paths and tool versions.
  build         Cross-compile the engine and produce dist/bdd3-nx.nro.
"
    );
}

fn find_devkitpro() -> Result<PathBuf, String> {
    let mut candidates: Vec<PathBuf> = Vec::new();
    if let Some(v) = env::var_os("DEVKITPRO") {
        let p = PathBuf::from(v);
        // Git Bash may export the MSYS path "/opt/devkitpro" or "/c/devkitPro".
        if p.is_dir() {
            candidates.push(p);
        } else {
            // Try the Windows spelling of /c/devkitPro and /opt/devkitpro.
            let s = p.to_string_lossy().replace('\\', "/");
            if let Some(rest) = s.strip_prefix("/c/") {
                candidates.push(PathBuf::from(format!("C:/{rest}")));
            } else if s == "/opt/devkitpro" || s == "/opt/devkitPro" {
                candidates.push(PathBuf::from("C:/devkitPro"));
            }
        }
    }
    candidates.push(PathBuf::from("C:/devkitPro"));
    candidates.push(PathBuf::from("/opt/devkitpro"));
    candidates.push(PathBuf::from("/opt/devkitPro"));
    for c in candidates {
        if c.join("devkitA64").is_dir() && c.join("libnx").is_dir() {
            return Ok(fs::canonicalize(&c)
                .map(|p| strip_verbatim(&p))
                .unwrap_or(c));
        }
    }
    Err("devkitPro not found. Set DEVKITPRO to your devkitPro folder.".into())
}

fn strip_verbatim(p: &Path) -> PathBuf {
    let s = p.to_string_lossy();
    if let Some(rest) = s.strip_prefix(r"\\?\") {
        PathBuf::from(rest)
    } else {
        p.to_path_buf()
    }
}

struct Toolchain {
    dkp: PathBuf,
    gcc: PathBuf,
    gpp: PathBuf,
    nacptool: PathBuf,
    elf2nro: PathBuf,
    portlibs: PathBuf,
    libnx: PathBuf,
}

impl Toolchain {
    fn detect() -> Result<Self, String> {
        let dkp = find_devkitpro()?;
        let exe = |name: &str| -> PathBuf {
            let p = dkp.join(name);
            if cfg!(windows) && p.with_extension("exe").exists() {
                p.with_extension("exe")
            } else {
                p
            }
        };
        let tc = Self {
            gcc: exe("devkitA64/bin/aarch64-none-elf-gcc"),
            gpp: exe("devkitA64/bin/aarch64-none-elf-g++"),
            nacptool: exe("tools/bin/nacptool"),
            elf2nro: exe("tools/bin/elf2nro"),
            portlibs: dkp.join("portlibs/switch"),
            libnx: dkp.join("libnx"),
            dkp,
        };
        for t in [&tc.gcc, &tc.gpp, &tc.nacptool, &tc.elf2nro] {
            if !t.exists() {
                return Err(format!("missing tool: {}", t.display()));
            }
        }
        Ok(tc)
    }
}

fn cmd_env() -> Result<(), String> {
    let tc = Toolchain::detect()?;
    println!("DEVKITPRO = {}", tc.dkp.display());
    println!("gcc       = {}", tc.gcc.display());
    for tool in [&tc.gcc, &tc.gpp] {
        let out = Command::new(tool).arg("--version").output();
        match out {
            Ok(o) => println!("{}", String::from_utf8_lossy(&o.stdout).lines().next().unwrap_or("")),
            Err(e) => println!("{}: {e}", tool.display()),
        }
    }
    Ok(())
}

fn workspace_root() -> Result<PathBuf, String> {
    // xtask lives in <root>/xtask; CARGO_MANIFEST_DIR points at it.
    let manifest = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    manifest
        .parent()
        .map(Path::to_path_buf)
        .ok_or_else(|| "cannot find workspace root".to_string())
}

/// Codec libraries that are only enabled when the matching portlib is installed.
fn codec_defines(tc: &Toolchain) -> Vec<String> {
    let lib = &tc.portlibs.join("lib");
    let inc = &tc.portlibs.join("include");
    let mut defs = Vec::new();
    let has = |p: &str| lib.join(p).exists();
    // Vorbis (OGG music)
    if has("libvorbisfile.a") && inc.join("vorbis/vorbisfile.h").exists() {
        defs.push("USE_CODEC_VORBIS".to_string());
    }
    // MP3 via libmpg123
    if has("libmpg123.a") && inc.join("mpg123.h").exists() {
        defs.push("USE_CODEC_MP3".to_string());
    }
    if has("libFLAC.a") && inc.join("FLAC/stream_decoder.h").exists() {
        defs.push("USE_CODEC_FLAC".to_string());
    }
    if has("libopusfile.a") {
        defs.push("USE_CODEC_OPUS".to_string());
    }
    defs
}

fn cmd_build(args: &[String]) -> Result<(), String> {
    let mut debug = false;
    let mut link = true;
    let mut jobs = std::thread::available_parallelism().map(|n| n.get()).unwrap_or(4);
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--debug" => debug = true,
            "--no-link" => link = false,
            "--jobs" | "-j" => {
                i += 1;
                jobs = args.get(i).and_then(|s| s.parse().ok()).ok_or("--jobs needs a number")?;
            }
            other => return Err(format!("unknown build flag `{other}`")),
        }
        i += 1;
    }
    let tc = Toolchain::detect()?;
    let root = workspace_root()?;
    let engine = root.join("engine");
    let src_dir = engine.join("Quake");
    let build_dir = root.join("target/switch-build").join(if debug { "debug" } else { "release" });
    let obj_dir = build_dir.join("obj");
    fs::create_dir_all(&obj_dir).map_err(|e| format!("mkdir {}: {e}", obj_dir.display()))?;

    let codecs = codec_defines(&tc);
    if codecs.is_empty() {
        println!("note: no music codec portlibs found (Vorbis/MP3); building with WAV only");
    } else {
        println!("music codecs enabled: {}", codecs.join(", "));
    }

    let mut defines: Vec<String> = BASE_DEFINES.iter().map(|s| s.to_string()).collect();
    defines.extend(codecs.iter().cloned());

    let mut sources: Vec<PathBuf> = Vec::new();
    for s in ENGINE_SOURCES {
        let p = src_dir.join(s);
        if !p.exists() {
            return Err(format!("missing engine source: {}", p.display()));
        }
        sources.push(p);
    }

    let opt = if debug { "-O0" } else { "-O2" };
    let common: Vec<String> = vec![
        "-march=armv8-a+crc+crypto".into(),
        "-mtune=cortex-a57".into(),
        "-mtp=soft".into(),
        "-fPIE".into(),
        opt.into(),
        "-g".into(),
        "-Wall".into(),
        "-Wno-trigraphs".into(),
        "-Wno-unused-variable".into(),
        "-Wno-unused-but-set-variable".into(),
        "-fno-strict-aliasing".into(),
        "-fomit-frame-pointer".into(),
        "-ffunction-sections".into(),
        "-std=gnu11".into(),
        "-I".into(), src_dir.display().to_string(),
        "-I".into(), tc.portlibs.join("include").display().to_string(),
        "-I".into(), tc.libnx.join("include").display().to_string(),
        "-D__SWITCH__".into(),
    ]
    .into_iter()
    .chain(defines.iter().map(|d| format!("-D{d}")))
    .collect();

    // Compile in parallel.
    let queue = Mutex::new(sources.iter().enumerate().collect::<Vec<_>>());
    let errors: Mutex<BTreeMap<usize, String>> = Mutex::new(BTreeMap::new());
    let done = AtomicUsize::new(0);
    let total = sources.len();
    let threads = jobs.max(1).min(total);
    std::thread::scope(|scope| {
        for _ in 0..threads {
            scope.spawn(|| loop {
                let Some((idx, src)) = queue.lock().unwrap().pop() else { break };
                let obj = obj_dir.join(format!(
                    "{}_{}.o",
                    idx,
                    src.file_stem().unwrap().to_string_lossy().replace(['.', '-'], "_")
                ));
                let mut cmd = Command::new(&tc.gcc);
                cmd.args(&common).arg("-c").arg(src).arg("-o").arg(&obj);
                let out = cmd.output();
                let n = done.fetch_add(1, Ordering::SeqCst) + 1;
                match out {
                    Ok(o) if o.status.success() => {
                        if o.stderr.iter().any(|&b| b != 0) {
                            let s = String::from_utf8_lossy(&o.stderr);
                            // Keep warnings visible but short.
                            for line in s.lines().filter(|l| l.contains("warning:") || l.contains("error:")) {
                                eprintln!("[{}] {}: {}", n, src.file_name().unwrap().to_string_lossy(), line);
                            }
                        }
                    }
                    Ok(o) => {
                        errors.lock().unwrap().insert(idx, String::from_utf8_lossy(&o.stderr).into_owned());
                    }
                    Err(e) => {
                        errors.lock().unwrap().insert(idx, format!("failed to run gcc: {e}"));
                    }
                }
            });
        }
    });
    if !errors.lock().unwrap().is_empty() {
        let errs = errors.into_inner().unwrap();
        for (idx, msg) in &errs {
            eprintln!("--- FAILED: {} ---\n{}", sources[*idx].display(), msg);
        }
        return Err(format!("{} of {total} engine sources failed to compile", errs.len()));
    }

    if !link {
        return Ok(());
    }

    // Collect objects in source order.
    let mut objs = Vec::new();
    for (idx, src) in sources.iter().enumerate() {
        let stem = src.file_stem().unwrap().to_string_lossy().replace(['.', '-'], "_");
        objs.push(obj_dir.join(format!("{idx}_{stem}.o")));
    }
    let elf = build_dir.join(format!("{TARGET_NAME}.elf"));
    let specs = tc.libnx.join("switch.specs");
    let mut link_cmd = Command::new(&tc.gpp);
    // switch.specs reads DEVKITPRO from the environment; make sure it is the
    // real Windows/Unix path, not an MSYS-style path inherited from Git Bash.
    link_cmd.env("DEVKITPRO", &tc.dkp);
    link_cmd
        .arg("-march=armv8-a+crc+crypto")
        .arg("-mtune=cortex-a57")
        .arg("-mtp=soft")
        .arg("-fPIE")
        .arg("-specs").arg(&specs)
        .arg("-g")
        .arg(format!("-Wl,-Map,{}", build_dir.join(format!("{TARGET_NAME}.map")).display()))
        .arg("-o").arg(&elf);
    for o in &objs {
        link_cmd.arg(o);
    }
    link_cmd
        .arg(format!("-L{}", tc.portlibs.join("lib").display()))
        .arg(format!("-L{}", tc.libnx.join("lib").display()))
        .arg("-lSDL2").arg("-lEGL").arg("-lglapi").arg("-ldrm_nouveau")
        .arg("-lz").arg("-lnx").arg("-lm");
    if codecs.iter().any(|d| d == "USE_CODEC_VORBIS") {
        link_cmd.arg("-lvorbisfile").arg("-lvorbis").arg("-logg");
    }
    if codecs.iter().any(|d| d == "USE_CODEC_MP3") {
        link_cmd.arg("-lmpg123");
    }
    let out = link_cmd.output().map_err(|e| format!("link: {e}"))?;
    if !out.status.success() {
        return Err(format!("link failed:\n{}", String::from_utf8_lossy(&out.stderr)));
    }

    // NACP + NRO
    let dist = root.join("dist");
    fs::create_dir_all(&dist).map_err(|e| format!("mkdir dist: {e}"))?;
    let nacp = build_dir.join(format!("{TARGET_NAME}.nacp"));
    run(Command::new(&tc.nacptool).args(["--create", APP_TITLE, APP_AUTHOR, APP_VERSION]).arg(&nacp))?;
    let icon = if tc.libnx.join("default_icon.jpg").exists() {
        tc.libnx.join("default_icon.jpg")
    } else {
        PathBuf::new()
    };
    let nro = dist.join(format!("{TARGET_NAME}.nro"));
    let mut nro_cmd = Command::new(&tc.elf2nro);
    nro_cmd.arg(&elf).arg(&nro).arg(format!("--nacp={}", nacp.display()));
    if icon.as_os_str().is_empty() {
        nro_cmd.arg("--icon="); // placeholder, replaced below
        nro_cmd = Command::new(&tc.elf2nro);
        nro_cmd.arg(&elf).arg(&nro).arg(format!("--nacp={}", nacp.display()));
    } else {
        nro_cmd.arg(format!("--icon={}", icon.display()));
    }
    run(&mut nro_cmd)?;
    let size = fs::metadata(&nro).map(|m| m.len()).unwrap_or(0);
    println!("built {} ({} bytes)", nro.display(), size);
    Ok(())
}

fn run(cmd: &mut Command) -> Result<(), String> {
    let display = format!("{:?}", cmd);
    let out = cmd.output().map_err(|e| format!("{display}: {e}"))?;
    if !out.status.success() {
        return Err(format!(
            "command failed: {display}\nstdout: {}\nstderr: {}",
            String::from_utf8_lossy(&out.stdout),
            String::from_utf8_lossy(&out.stderr)
        ));
    }
    if !out.stderr.is_empty() {
        let s = String::from_utf8_lossy(&out.stderr);
        if !s.trim().is_empty() {
            eprintln!("{}", s.trim());
        }
    }
    Ok(())
}

#[allow(dead_code)]
fn _unused(_: OsString) {}
