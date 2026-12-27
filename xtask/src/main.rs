//! xtask — cross-platform build tool for BDD3-NX.
//!
//! No shell scripts, no PowerShell. Works on Windows, Linux and macOS.
//! Only needs a Rust toolchain and devkitPro (DEVKITPRO env var or a default path).

use std::collections::BTreeMap;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

const APP_TITLE: &str = "BDD3-NX";
const APP_AUTHOR: &str = "Bizzero";
const APP_VERSION: &str = "1.0.0";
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
    "snd_vorbis_nx.c", "snd_voip.c", "snd_sdl.c", "cd_sdl.c",
    // input / platform
    "in_sdl.c", "pl_nx.c", "sys_sdl_nx.c", "main_sdl_nx.c",
    // net
    "net_bsd.c", "net_udp.c", "net_dgrm.c", "net_loop.c", "net_main.c",
    // client / server / game
    "chase.c", "cl_demo.c", "cl_input.c", "cl_main.c", "cl_parse.c", "cl_tent.c",
    "console.c", "iplog.c", "keys.c", "location.c", "menu.c", "bdd3_text.c", "sbar.c", "view.c",
    "wad.c", "cmd.c", "common.c", "json.c", "fs_zip.c", "crc.c", "cvar.c",
    "cfgfile.c", "host.c", "host_cmd.c", "mathlib.c", "mdfour.c",
    "pr_cmds.c", "pr_ext.c", "pr_edict.c", "pr_exec.c", "pmove.c", "pmovetst.c",
    "sv_main.c", "sv_move.c", "sv_phys.c", "sv_user.c", "world.c", "zone.c",
    "strlcat.c", "strlcpy.c", "nx_stubs.c", "nx_log.c",
];

/// Shaders of the deko3d renderer: id, file in engine/shaders, uam stage, define.
const SHADERS: &[(&str, &str, &str, &str)] = &[
    ("FF_VERT", "ff.vert", "vert", ""),
    ("FF_FRAG", "ff.frag", "frag", ""),
    ("GAMMA_VERT", "gamma.vert", "vert", ""),
    ("GAMMA_FRAG", "gamma.frag", "frag", ""),
    ("WORLD_VERT", "world.vert", "vert", ""),
    ("WORLD_FRAG", "world.frag", "frag", ""),
    ("WATER_FRAG", "water.frag", "frag", ""),
    ("WATERLIT_FRAG", "water.frag", "frag", "LIT"),
    ("SKY_VERT", "sky.vert", "vert", ""),
    ("SKY_FRAG", "sky.frag", "frag", ""),
    ("FASTSKY_FRAG", "sky.frag", "frag", "FASTSKY"),
    ("ALIAS_VERT", "alias.vert", "vert", ""),
    ("ALIASSKEL_VERT", "alias.vert", "vert", "SKELETAL"),
    ("ALIAS_FRAG", "alias.frag", "frag", ""),
];

/// Engine defines for the Switch build. Vorbis is always on: the decoder is
/// bundled (`thirdparty/stb_vorbis.c`) and the game's soundtrack is Ogg Vorbis only.
const BASE_DEFINES: &[&str] = &[
    "__SWITCH__",
    "USE_SDL2",
    "SDL_FRAMEWORK",
    "USE_ZLIB",
    "USE_CODEC_WAVE",
    "USE_CODEC_VORBIS",
];

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let cmd = args.first().map(String::as_str).unwrap_or("help");
    let rest = &args[args.len().min(1)..];
    let result = match cmd {
        "build" | "build-nro" => cmd_build(rest),
        "test" => cmd_test(rest),
        "symbolize" => cmd_symbolize(rest),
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
  cargo run -p xtask -- build [--renderer deko3d|gl] [--gpu-checks] [--debug]
                              [--jobs N] [--no-link]
  cargo run -p xtask -- test <script.cfg> --emu <emulator> --sd <sdmc folder>
                             [--timeout SECS] [--args \"...\"]

  cargo run -p xtask -- symbolize <run-*.log>

COMMANDS:
  env           Show detected devkitPro paths and tool versions.
  build         Cross-compile the engine and produce dist/bdd3-nx.nro (deko3d) or
                dist/bdd3-nx-gl.nro (Mesa OpenGL). --gpu-checks links the checking
                build of deko3d, which reports wrong API use in the log.
  symbolize     Name the functions in a crash log from logs/ on the SD card.
  test          Run dist/bdd3-nx.nro in an emulator with a console script and
                collect its screenshots and log in target/tests/<script>/.
                BDD3_EMU and BDD3_SD can replace --emu and --sd. The script
                ends the run with `echo NXTEST_DONE`.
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
    addr2line: PathBuf,
    uam: PathBuf,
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
            addr2line: exe("devkitA64/bin/aarch64-none-elf-addr2line"),
            uam: exe("tools/bin/uam"),
            nacptool: exe("tools/bin/nacptool"),
            elf2nro: exe("tools/bin/elf2nro"),
            portlibs: dkp.join("portlibs/switch"),
            libnx: dkp.join("libnx"),
            dkp,
        };
        for t in [&tc.gcc, &tc.gpp, &tc.uam, &tc.nacptool, &tc.elf2nro] {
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

fn cmd_build(args: &[String]) -> Result<(), String> {
    let mut debug = false;
    let mut link = true;
    let mut deko3d = true;
    let mut gpu_checks = false;
    let mut jobs = std::thread::available_parallelism().map(|n| n.get()).unwrap_or(4);
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--debug" => debug = true,
            "--no-link" => link = false,
            "--gpu-checks" => gpu_checks = true,
            "--renderer" => {
                i += 1;
                deko3d = match args.get(i).map(String::as_str) {
                    Some("deko3d") => true,
                    Some("gl") => false,
                    _ => return Err("--renderer needs deko3d or gl".into()),
                };
            }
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
    let target_name = if deko3d { TARGET_NAME.to_string() } else { format!("{TARGET_NAME}-gl") };
    let build_dir = root
        .join("target/switch-build")
        .join(if debug { "debug" } else { "release" })
        .join(if deko3d { "deko3d" } else { "gl" });
    let obj_dir = build_dir.join("obj");
    let gen_dir = build_dir.join("gen");
    for d in [&obj_dir, &gen_dir] {
        fs::create_dir_all(d).map_err(|e| format!("mkdir {}: {e}", d.display()))?;
    }
    let build_id = build_id(&root, &target_name);

    let mut defines = BASE_DEFINES.to_vec();
    if deko3d {
        defines.push("NX_DEKO3D");
    }

    let mut sources: Vec<PathBuf> = Vec::new();
    for s in ENGINE_SOURCES {
        let p = src_dir.join(s);
        if !p.exists() {
            return Err(format!("missing engine source: {}", p.display()));
        }
        sources.push(p);
    }
    if deko3d {
        build_shaders(&tc, &engine.join("shaders"), &gen_dir)?;
        sources.push(src_dir.join("nx_dk.c"));
    }
    let id_source = gen_dir.join("nx_build.c");
    write_if_changed(&id_source, &format!("const char nx_build_id[] = \"{build_id}\";\n"))?;
    sources.push(id_source);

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
        "-fno-omit-frame-pointer".into(), // backtraces in crash logs
        "-ffunction-sections".into(),
        // `__FILE__` and debug info must not carry the builder's folder names.
        format!("-ffile-prefix-map={}=.", root.display()),
        "-std=gnu11".into(),
        "-I".into(), src_dir.display().to_string(),
        "-I".into(), gen_dir.display().to_string(),
        "-I".into(), tc.portlibs.join("include").display().to_string(),
        "-I".into(), tc.libnx.join("include").display().to_string(),
        "-D__SWITCH__".into(),
    ]
    .into_iter()
    .chain(defines.iter().map(|d| format!("-D{d}")))
    .collect();

    // Objects are reused when neither the flags, the source nor any header it
    // included (gcc -MMD dependency file) changed since the last build.
    let stamp = obj_dir.join("flags.txt");
    let flags_text = common.join("\n");
    let flags_same = fs::read_to_string(&stamp).map(|s| s == flags_text).unwrap_or(false);
    if !flags_same {
        let _ = fs::remove_file(&stamp);
    }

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
                if flags_same && up_to_date(&obj) {
                    done.fetch_add(1, Ordering::SeqCst);
                    continue;
                }
                let mut cmd = Command::new(&tc.gcc);
                cmd.args(&common).arg("-MMD").arg("-c").arg(src).arg("-o").arg(&obj);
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

    fs::write(&stamp, &flags_text).map_err(|e| format!("write {}: {e}", stamp.display()))?;

    if !link {
        return Ok(());
    }

    // Collect objects in source order.
    let mut objs = Vec::new();
    for (idx, src) in sources.iter().enumerate() {
        let stem = src.file_stem().unwrap().to_string_lossy().replace(['.', '-'], "_");
        objs.push(obj_dir.join(format!("{idx}_{stem}.o")));
    }
    let elf = build_dir.join(format!("{target_name}.elf"));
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
        .arg(format!("-Wl,-Map,{}", build_dir.join(format!("{target_name}.map")).display()))
        .arg("-o").arg(&elf);
    for o in &objs {
        link_cmd.arg(o);
    }
    link_cmd
        .arg(format!("-L{}", tc.portlibs.join("lib").display()))
        .arg(format!("-L{}", tc.libnx.join("lib").display()))
        .args(if !deko3d { None } else if gpu_checks { Some("-ldeko3dd") } else { Some("-ldeko3d") })
        .arg("-lSDL2").arg("-lEGL").arg("-lglapi").arg("-ldrm_nouveau")
        .arg("-lz").arg("-lnx").arg("-lm");
    let out = link_cmd.output().map_err(|e| format!("link: {e}"))?;
    if !out.status.success() {
        return Err(format!("link failed:\n{}", String::from_utf8_lossy(&out.stderr)));
    }

    // NACP + NRO
    let dist = root.join("dist");
    fs::create_dir_all(&dist).map_err(|e| format!("mkdir dist: {e}"))?;
    let nacp = build_dir.join(format!("{target_name}.nacp"));
    run(Command::new(&tc.nacptool).args(["--create", APP_TITLE, APP_AUTHOR, APP_VERSION]).arg(&nacp))?;
    let nro = dist.join(format!("{target_name}.nro"));
    let mut nro_cmd = Command::new(&tc.elf2nro);
    nro_cmd.arg(&elf).arg(&nro).arg(format!("--nacp={}", nacp.display()));
    let icon = tc.libnx.join("default_icon.jpg");
    if icon.exists() {
        nro_cmd.arg(format!("--icon={}", icon.display()));
    }
    run(&mut nro_cmd)?;
    // Kept per build, so that `symbolize` can name addresses in an older log.
    let symbols = root.join("target/symbols");
    fs::create_dir_all(&symbols).map_err(|e| format!("mkdir {}: {e}", symbols.display()))?;
    fs::copy(&elf, symbols.join(format!("{build_id}.elf"))).map_err(|e| format!("copy symbols: {e}"))?;
    let size = fs::metadata(&nro).map(|m| m.len()).unwrap_or(0);
    println!("built {} ({} bytes), build {build_id}", nro.display(), size);
    Ok(())
}

/// Name, commit and UTC time, e.g. `bdd3-nx-1a82d15+-20261227-143000`; `+` marks
/// uncommitted changes. Printed at the top of every log.
fn build_id(root: &Path, name: &str) -> String {
    let git = |args: &[&str]| {
        Command::new("git").arg("-C").arg(root).args(args).output().ok()
            .filter(|o| o.status.success())
            .map(|o| String::from_utf8_lossy(&o.stdout).trim().to_string())
    };
    let commit = git(&["rev-parse", "--short", "HEAD"]).unwrap_or_else(|| "nogit".into());
    let changed = git(&["diff", "--shortstat", "HEAD"]).is_some_and(|s| !s.is_empty());
    let secs = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0);
    // Days since 1970 to a calendar date (Howard Hinnant's civil_from_days).
    let (days, s) = (secs / 86400 + 719468, secs % 86400);
    let (era, doe) = (days / 146097, days % 146097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let (d, m) = (doy - (153 * mp + 2) / 5 + 1, if mp < 10 { mp + 3 } else { mp - 9 });
    let y = yoe + era * 400 + i64::from(m <= 2);
    format!(
        "{name}-{commit}{}-{y:04}{m:02}{d:02}-{:02}{:02}{:02}",
        if changed { "+" } else { "" }, s / 3600, s / 60 % 60, s % 60
    )
}

fn write_if_changed(path: &Path, text: &str) -> Result<(), String> {
    if fs::read_to_string(path).is_ok_and(|old| old == text) {
        return Ok(());
    }
    fs::write(path, text).map_err(|e| format!("write {}: {e}", path.display()))
}

/// Compile engine/shaders with uam and embed the results in nx_shaders.h.
fn build_shaders(tc: &Toolchain, dir: &Path, gen_dir: &Path) -> Result<(), String> {
    let read = |name: &str| {
        fs::read_to_string(dir.join(name)).map_err(|e| format!("{}: {e}", dir.join(name).display()))
    };
    let common = read("common.glsl")?;
    let mut ids = String::new();
    let mut data = String::new();
    let mut table = String::new();
    for (id, file, stage, define) in SHADERS {
        let define = if define.is_empty() { String::new() } else { format!("#define {define}\n") };
        let source = format!("#version 460\n{define}{common}\n#line 1\n{}", read(file)?);
        let glsl = gen_dir.join(format!("{id}.glsl"));
        let dksh = gen_dir.join(format!("{id}.dksh"));
        let same = fs::read_to_string(&glsl).is_ok_and(|old| old == source);
        if !same || !dksh.exists() {
            let _ = fs::remove_file(&dksh);
            fs::write(&glsl, &source).map_err(|e| format!("write {}: {e}", glsl.display()))?;
            run(Command::new(&tc.uam).args(["-s", stage, "-o"]).arg(&dksh).arg(&glsl))
                .map_err(|e| format!("shader {file}: {e}"))?;
        }
        let bytes = fs::read(&dksh).map_err(|e| format!("{}: {e}", dksh.display()))?;
        if uses_pret(&bytes) {
            return Err(format!(
                "shader {file} ({id}) compiles to PRET, which emulators can't translate (Eden closes). \
                 Remove early `return`s from main()."
            ));
        }
        ids += &format!("\tSH_{id},\n");
        table += &format!("\t{{ sh_{id}, sizeof (sh_{id}) }},\n");
        data += &format!("static const unsigned char sh_{id}[] =\n{{");
        for (i, b) in bytes.iter().enumerate() {
            data += &format!("{}{b},", if i % 24 == 0 { "\n\t" } else { "" });
        }
        data += "\n};\n";
    }
    write_if_changed(
        &gen_dir.join("nx_shaders.h"),
        &format!(
            "/* Generated by xtask from engine/shaders. */\nenum\n{{\n{ids}\tSH_COUNT\n}};\n{data}\
             static const struct {{ const unsigned char *data; unsigned size; }} nx_shaders[SH_COUNT] =\n{{\n{table}}};\n"
        ),
    )
}

/// True when a compiled shader has a PRET instruction. uam emits it for a `return`
/// that is not at the end of main(). Real hardware runs it; yuzu-based emulators
/// throw an exception while handling the exception and close.
fn uses_pret(dksh: &[u8]) -> bool {
    const CODE: usize = 0x180; // DKSH control block (0x100), then the padded program header
    dksh.get(CODE..)
        .unwrap_or_default()
        .chunks_exact(8)
        .enumerate()
        .filter(|(i, _)| i % 4 != 0) // every fourth word holds scheduling data
        .map(|(_, w)| u64::from_le_bytes(w.try_into().unwrap()))
        .take_while(|&w| w & 0xffff_ffff_fff0_0000 != 0xe240_0fff_fff0_0000) // branch to itself: the end
        .any(|w| w >> 52 == 0xe27)
}

/// Print a crash log with function names and lines after every `+0x...` offset.
fn cmd_symbolize(args: &[String]) -> Result<(), String> {
    let log = args.first().ok_or("symbolize needs a log file")?;
    let text = String::from_utf8_lossy(&fs::read(log).map_err(|e| format!("{log}: {e}"))?).into_owned();
    let id = text
        .lines()
        .find_map(|l| l.split_once("] build ").map(|(_, id)| id.trim().to_string()))
        .ok_or("no build line in this log")?;
    let elf = workspace_root()?.join("target/symbols").join(format!("{id}.elf"));
    if !elf.exists() {
        return Err(format!("no symbols for build {id} ({})", elf.display()));
    }
    let tc = Toolchain::detect()?;
    let start = text.find("*** CRASH ***").ok_or("this log has no crash")?;
    for line in text[start..].lines() {
        println!("{line}");
        for word in line.split_whitespace().filter_map(|w| w.strip_prefix("+0x")) {
            let out = Command::new(&tc.addr2line).args(["-f", "-p", "-i", "-e"]).arg(&elf).arg(format!("0x{word}")).output();
            if let Ok(o) = out {
                for l in String::from_utf8_lossy(&o.stdout).lines() {
                    println!("        {l}");
                }
            }
        }
    }
    Ok(())
}

/// Run the built NRO in an emulator, driven by a console script.
///
/// The engine takes the screenshots itself (`screenshot` command), so nothing is
/// captured from the desktop. Everything placed on the SD folder is removed again.
fn cmd_test(args: &[String]) -> Result<(), String> {
    let mut script = None;
    let mut emu = env::var_os("BDD3_EMU").map(PathBuf::from);
    let mut sd = env::var_os("BDD3_SD").map(PathBuf::from);
    let mut timeout = 60u64;
    let mut extra = String::new();
    let mut it = args.iter();
    while let Some(a) = it.next() {
        let mut value = || it.next().cloned().ok_or(format!("{a} needs a value"));
        match a.as_str() {
            "--emu" => emu = Some(value()?.into()),
            "--sd" => sd = Some(value()?.into()),
            "--timeout" => timeout = value()?.parse().map_err(|_| "--timeout needs a number")?,
            "--args" => extra = value()?,
            other if script.is_none() && !other.starts_with("--") => script = Some(PathBuf::from(other)),
            other => return Err(format!("unknown test flag `{other}`")),
        }
    }
    let script = script.ok_or("test needs a console script (.cfg)")?;
    let emu = emu.ok_or("set --emu or BDD3_EMU to the emulator executable")?;
    let sd = sd.ok_or("set --sd or BDD3_SD to the emulator's sdmc folder")?;
    let game = sd.join("switch/bdd3");
    if !game.join("id1/pak0.pak").exists() {
        return Err(format!("no game data in {}", game.display()));
    }
    let root = workspace_root()?;
    let name = script.file_stem().unwrap_or_default().to_string_lossy().into_owned();
    let out = root.join("target/tests").join(&name);
    let _ = fs::remove_dir_all(&out);
    fs::create_dir_all(&out).map_err(|e| format!("mkdir {}: {e}", out.display()))?;

    let text = fs::read(&script).map_err(|e| format!("{}: {e}", script.display()))?;
    let nro = sd.join("switch/bdd3-nx-test.nro");
    let cfg = game.join("id1/nx_test.cfg");
    let cmdline = game.join("cmdline.txt");
    let log = game.join("qconsole.log");
    let shots = game.join("id1/screenshots");
    let old_cmdline = fs::read(&cmdline).ok();
    let old_log = fs::read(&log).ok();
    let settings = game.join("settings.txt");
    let old_settings = fs::read(&settings).ok();
    let list = || -> Vec<PathBuf> {
        fs::read_dir(&shots).map(|d| d.flatten().map(|e| e.path()).collect()).unwrap_or_default()
    };
    let old_shots = list();

    let io = |e: std::io::Error| format!("preparing the SD folder: {e}");
    fs::copy(root.join("dist").join(format!("{TARGET_NAME}.nro")), &nro).map_err(io)?;
    fs::write(&cfg, text).map_err(io)?;
    fs::write(&cmdline, format!("-condebug {extra} +nx_script nx_test.cfg\n")).map_err(io)?;
    let _ = fs::remove_file(&log);

    let mut child = Command::new(&emu)
        .arg(&nro)
        .stdout(std::process::Stdio::null())
        .stderr(std::process::Stdio::null())
        .spawn()
        .map_err(|e| format!("{}: {e}", emu.display()));
    let start = std::time::Instant::now();
    let mut finished = false;
    if let Ok(child) = &mut child {
        while start.elapsed().as_secs() < timeout {
            std::thread::sleep(std::time::Duration::from_millis(250));
            finished = fs::read(&log)
                .is_ok_and(|b| String::from_utf8_lossy(&b).contains("NXTEST_DONE"));
            if finished || !matches!(child.try_wait(), Ok(None)) {
                break;
            }
        }
        let _ = child.kill();
        let _ = child.wait();
    }

    // Collect results, then leave the SD folder as it was.
    let _ = fs::copy(&log, out.join("console.log"));
    let _ = fs::copy(game.join("error.log"), out.join("error.log"));
    let mut taken = 0;
    for shot in list().into_iter().filter(|p| !old_shots.contains(p)) {
        if fs::copy(&shot, out.join(shot.file_name().unwrap())).is_ok() {
            let _ = fs::remove_file(&shot);
            taken += 1;
        }
    }
    let _ = fs::remove_file(&nro);
    let _ = fs::remove_file(&cfg);
    let _ = match old_cmdline {
        Some(b) => fs::write(&cmdline, b),
        None => fs::remove_file(&cmdline),
    };
    let _ = match old_log {
        Some(b) => fs::write(&log, b),
        None => fs::remove_file(&log),
    };
    let _ = match old_settings {
        Some(b) => fs::write(&settings, b),
        None => fs::remove_file(&settings),
    };
    child?;
    println!(
        "{name}: {} after {:.0}s, {taken} screenshots in {}",
        if finished { "finished" } else { "TIMED OUT or crashed" },
        start.elapsed().as_secs_f32(),
        out.display()
    );
    if finished { Ok(()) } else { Err(format!("{name} did not reach NXTEST_DONE")) }
}

/// True when `obj` is newer than every file listed in its gcc dependency file.
fn up_to_date(obj: &Path) -> bool {
    let modified = |p: &Path| fs::metadata(p).and_then(|m| m.modified()).ok();
    let Some(built) = modified(obj) else { return false };
    let Ok(deps) = fs::read_to_string(obj.with_extension("d")) else { return false };
    let deps = deps.replace("\\\r\n", " ").replace("\\\n", " ");
    // "<obj>: dep dep ..." with spaces inside paths escaped as "\ ".
    let Some((_, list)) = deps.split_once(": ") else { return false };
    let list = list.replace("\\ ", "\u{1}");
    list.split_whitespace()
        .map(|d| PathBuf::from(d.replace('\u{1}', " ")))
        .all(|d| modified(&d).is_some_and(|t| t <= built))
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
