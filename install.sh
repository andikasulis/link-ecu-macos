#!/bin/zsh
# link-ecu-macos installer: Link ECU PCLink on macOS under Wine, ready to connect.
#
#   curl -fsSL https://raw.githubusercontent.com/andikasulis/link-ecu-macos/main/install.sh | zsh
#   ./install.sh [--with-g5] [--no-g4]
#
# Installs (each step is skipped when already done, so re-running is safe):
#   Wine 11.18 (Gcenx) as "Wine PCLink.app", patched for Rosetta on Apple Silicon
#   a Wine prefix with PCLink G4+ and G4, the VC6 MFC42 runtime, font + OpenGL fixes
#   cp210x-bridge (USB for G4/G4+ ECUs) and PCLink apps in ~/Applications
#   with --with-g5: PCLink G5 7.8.2 and ftdi-bridge for G5/G4X ECUs (FTDI)
#
# Every download comes from its official source and is checked against a
# pinned SHA-256 (or git commit) before use.
#
# Environment overrides: LINK_ECU_HOME, WINE_APP, WINEPREFIX, LAUNCHER_DIR,
# CACHE_DIR, COM_PORT, PCLINK_DESKTOP.
emulate -R zsh
setopt err_exit pipe_fail no_unset

# ---------- pinned sources ----------
REPO_URL=https://github.com/andikasulis/link-ecu-macos.git
REF_URL=https://github.com/hardparking/link-ecu-linux-tuning.git
REF_COMMIT=b0bf6edf21738858b91a7ae48296905517378dc1

WINE_URL=https://github.com/Gcenx/macOS_Wine_builds/releases/download/11.18/wine-devel-11.18-macos-x64.tar.xz
WINE_SHA=aa0ea4c82e636ae7bca2076387cb0a5affa26509ad13f119ecd0d62bd7ba6f82
G4PLUS_URL=https://downloads.linkecu.com/software/pclink/5.6.8.3669/PCLink-G4plus-EN-JP-V5.6.8.3669-Setup.exe
G4PLUS_SHA=486d39def0bacb02098a060c659f725a9970983d32331516d9f2c839ea50d32c
G4_URL=https://downloads.linkecu.com/software/pclink/4.10.2.1784/PCLink-V4.10.2.1784-Setup.exe
G4_SHA=a87ee8b747ad38d2d85ee47da29d98b49566319ccd78cca96d5ddbdbe4f0c5ce
G5_URL=https://downloads.linkecu.com/software/pclink/7.8.2/PCLink-EN-7.8.2.exe
G5_SHA=9fd36747025accff7d5a74be31506ee20f43ed64c74514dabc8f0567fe713b7e
VC6_URL=https://download.microsoft.com/download/vc60pro/Update/2/W9XNT4/EN-US/VC6RedistSetup_deu.exe
VC6_SHA=c2eb91d9c4448d50e46a32fecbcc3b418706d002beab9b5f4981de552098cee7

MIN_FREE_GB=3
SETUP_TIMEOUT=900      # seconds a PCLink setup may run in total
SETUP_GRACE=120        # seconds it may keep running once PCLink.exe is in place
# Windows driver installers bundled with PCLink, e.g. "C:\Link G4\Link USB Drivers\Link USB Driver Install_x64.exe"
DRIVER_WIZARD='(Driver Install|CP210x|DPInst|CDM)[^/]*\.exe'
HOMEBREW_GUIDE='https://github.com/andikasulis/link-ecu-macos/blob/main/docs/homebrew.md'

# ---------- settings ----------
here=${0:A:h}
if [[ -z ${LINK_ECU_HOME:-} && -f $here/cp210x-bridge/Makefile ]]; then
    LINK_ECU_HOME=$here # running from a checkout: use it as is
fi
: ${LINK_ECU_HOME:="$HOME/Library/Application Support/link-ecu-macos"}
: ${WINE_APP:="$HOME/Applications/Wine PCLink.app"}
: ${WINEPREFIX:="$HOME/.wine-pclink"}
: ${LAUNCHER_DIR:="$HOME/Applications"}
: ${CACHE_DIR:="$HOME/Library/Caches/link-ecu-macos"}
: ${COM_PORT:=COM9}
: ${PCLINK_DESKTOP:=1400x860}
export WINEPREFIX WINEDEBUG=-all

WINE_BIN=$WINE_APP/Contents/Resources/wine/bin
WINE=$WINE_BIN/wine
REF_DIR=$LINK_ECU_HOME/vendor/link-ecu-linux-tuning
GL_FIX=$REF_DIR/macos/gl-legacy-fix/gl_legacy_fix.dylib
LOG=$CACHE_DIR/install.log
PATCH_MARKER=$WINE_APP/Contents/Resources/.link-ecu-macos-patched

want_g4=1
want_g5=0
total_steps=0

# ---------- output ----------
step_no=0
step() { step_no=$((step_no + 1)); print -P "\n%B%F{blue}==> [$step_no/$total_steps] $*%f%b"; }
info() { print "    $*"; }
ok()   { print -P "    %F{green}✓%f $*"; }
warn() { print -P "    %F{yellow}!%f $*"; }
die()  { print -P "\n%F{red}✗ $*%f" >&2; print "  Log: $LOG" >&2; exit 1; }

usage() {
    cat <<'EOF'
Usage: install.sh [--with-g5] [--no-g4]
  (default)   PCLink G4+ and G4 with cp210x-bridge, for Link G4/G4+ ECUs
  --with-g5   also PCLink G5 7.8.2 and ftdi-bridge, for G5/G4X ECUs (adds libftdi)
  --no-g4     skip the G4/G4+ part (use with --with-g5)
EOF
}

parse_args() {
    local a
    for a in "$@"; do
        case $a in
            --with-g5) want_g5=1 ;;
            --no-g4) want_g4=0 ;;
            -h|--help) usage; exit 0 ;;
            *) usage >&2; exit 2 ;;
        esac
    done
    (( want_g4 || want_g5 )) || { usage >&2; exit 2; }
    total_steps=$(( 4 + 3 * want_g4 + want_g5 )) # base: check, sources, wine, prefix
    return 0
}

# ---------- helpers ----------
# The hardware, not the current process: under Rosetta `uname -m` says x86_64.
is_apple_silicon() { [[ $(sysctl -n hw.optional.arm64 2>/dev/null) == 1 ]]; }

run_logged() { "$@" >>"$LOG" 2>&1; }

sha_ok() { [[ -f $1 ]] && [[ $(shasum -a 256 "$1" | cut -d' ' -f1) == $2 ]]; }

# fetch URL SHA256 -> prints the cached path; downloads only when missing or bad
fetch() {
    local url=$1 sha=$2 dest=$CACHE_DIR/${1:t}
    if sha_ok "$dest" "$sha"; then print -r -- "$dest"; return 0; fi
    info "downloading ${url:t} ..." >&2
    curl -fL --retry 3 --progress-bar -o "$dest.part" "$url" >&2 || die "download failed: $url"
    sha_ok "$dest.part" "$sha" || die "checksum mismatch for ${url:t}; not using it"
    mv -f "$dest.part" "$dest"
    print -r -- "$dest"
}

find_brew() {
    local b
    for b in ${commands[brew]:-} /opt/homebrew/bin/brew /usr/local/bin/brew; do
        [[ -n $b && -x $b ]] && { eval "$("$b" shellenv)"; return 0; }
    done
    return 1
}

brew_need() {
    local p missing=()
    for p in "$@"; do brew list --versions "$p" >/dev/null 2>&1 || missing+=($p); done
    (( ${#missing} == 0 )) && return 0
    info "brew install ${missing[*]}"
    brew install "${missing[@]}" >>"$LOG" 2>&1 || die "brew install ${missing[*]} failed"
}

# ---------- steps ----------
preflight() {
    step "Checking this Mac"
    [[ $(uname -s) == Darwin ]] || die "This installer is for macOS."
    if is_apple_silicon; then
        /usr/bin/arch -x86_64 /usr/bin/true 2>/dev/null ||
            die "Rosetta 2 is required. Install it with:\n    softwareupdate --install-rosetta --agree-to-license\n  then run this installer again."
        ok "Apple Silicon, Rosetta 2 present"
    else
        local os=$(sw_vers -productVersion)
        (( ${os%%.*} >= 11 )) || die "Homebrew needs macOS 11 (Big Sur) or newer on an Intel Mac; this Mac has $os."
        ok "Intel Mac, macOS $os (no Rosetta needed)"
    fi
    xcode-select -p >/dev/null 2>&1 ||
        die "Xcode Command Line Tools are required. Install them with:\n    xcode-select --install\n  then run this installer again."
    ok "Command Line Tools"
    find_brew || die "Homebrew is required. Install it (steps for Apple Silicon and Intel):\n    $HOMEBREW_GUIDE\n  then run this installer again."
    ok "Homebrew ($(brew --prefix))"
    local free_gb=$(( $(df -k "$HOME" | awk 'NR==2 {print $4}') / 1024 / 1024 ))
    (( free_gb >= MIN_FREE_GB )) || die "Need at least ${MIN_FREE_GB} GB free in your home folder (have ${free_gb} GB)."
    ok "${free_gb} GB free"
}

get_sources() {
    step "Getting the bridge and the reference tools"
    if [[ ! -f $LINK_ECU_HOME/cp210x-bridge/Makefile ]]; then
        mkdir -p "${LINK_ECU_HOME:h}"
        run_logged git clone --depth 1 "$REPO_URL" "$LINK_ECU_HOME" || die "git clone $REPO_URL failed"
    elif [[ -d $LINK_ECU_HOME/.git && $LINK_ECU_HOME != "$here" ]]; then
        run_logged git -C "$LINK_ECU_HOME" pull --ff-only || warn "could not update $LINK_ECU_HOME; using it as is"
    fi
    ok "link-ecu-macos in $LINK_ECU_HOME"
    if [[ ! -d $REF_DIR/.git ]]; then
        run_logged git clone "$REF_URL" "$REF_DIR" || die "git clone $REF_URL failed"
    fi
    run_logged git -C "$REF_DIR" fetch --quiet origin || true
    run_logged git -C "$REF_DIR" -c advice.detachedHead=false checkout --quiet "$REF_COMMIT" ||
        die "reference repo commit $REF_COMMIT not found"
    [[ $(git -C "$REF_DIR" rev-parse HEAD) == $REF_COMMIT ]] || die "reference repo is not at the pinned commit"
    ok "link-ecu-linux-tuning at ${REF_COMMIT[1,7]}"
}

install_wine() {
    step "Installing Wine 11.18 as ${WINE_APP:t}"
    if [[ -f $PATCH_MARKER ]]; then ok "already installed"; return 0; fi
    [[ -e $WINE_APP ]] && die "$WINE_APP exists but wasn't set up by this installer.\n  Move it away (or set WINE_APP to another path) and run again."
    local tarball tmp
    tarball=$(fetch "$WINE_URL" "$WINE_SHA") || exit 1
    tmp=$(mktemp -d "$CACHE_DIR/wine.XXXXXX")
    tar -xf "$tarball" -C "$tmp" || die "could not unpack Wine"
    mkdir -p "${WINE_APP:h}"
    mv "$tmp/Wine Devel.app" "$WINE_APP"
    rmdir "$tmp"
    xattr -dr com.apple.quarantine "$WINE_APP" 2>/dev/null || true
    if is_apple_silicon; then
        python3 -I "$REF_DIR/macos/wine-patch/patch_wow64cpu.py" \
            "$WINE_APP/Contents/Resources/wine/lib/wine/x86_64-windows/wow64cpu.dll" >>"$LOG" 2>&1 ||
            die "patching wow64cpu.dll failed"
        ok "patched wow64cpu.dll for Rosetta"
    fi
    touch "$PATCH_MARKER"
    ok "installed"
}

setup_prefix() {
    step "Preparing the Wine prefix ${WINEPREFIX/#$HOME/~}"
    if [[ ! -f $WINEPREFIX/system.reg ]]; then
        info "first start of Wine, this takes a minute ..."
        run_logged "$WINE_BIN/wineboot" -i || die "wineboot failed"
    fi
    run_logged "$WINE" reg add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Franklin Gothic Medium' /d 'Arial' /f ||
        die "could not set the font replacement"
    ok "prefix ready, gauge font mapped"
    run_logged make -C "$REF_DIR/macos/gl-legacy-fix" || die "building gl-legacy-fix failed"
    ok "OpenGL fix built"
}

# install_pclink LABEL URL SHA "C:\path\PCLink.exe"
install_pclink() {
    local label=$1 url=$2 sha=$3 win_exe=$4
    local unix_exe=$WINEPREFIX/drive_c/${${win_exe#C:\\}//\\//}
    if [[ -f $unix_exe ]]; then ok "$label already installed"; return 0; fi
    local setup
    setup=$(fetch "$url" "$sha") || exit 1
    info "installing $label (silent) ..."
    # The setup also runs Silicon Labs' CP210x driver wizard, which waits for
    # "Next" and is useless under Wine (cp210x-bridge does its job): it is
    # closed as soon as it appears (see wait_for_setup).
    "$WINE" "$setup" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART >>"$LOG" 2>&1 &
    wait_for_setup $! "$unix_exe"
    [[ -f $unix_exe ]] || die "$label did not install (see log)"
    ok "$label installed"
}

# A setup can hang on a dialog under Wine (e.g. its USB driver installer).
# Stop it once PCLink.exe has been in place for SETUP_GRACE s, or after
# SETUP_TIMEOUT s in total.
wait_for_setup() {
    local pid=$1 exe=$2 t=0 since=-1 hinted=0
    while kill -0 $pid 2>/dev/null; do
        sleep 5; t=$((t + 5))
        if pkill -f -i "$DRIVER_WIZARD" 2>/dev/null; then
            info "skipped the Windows USB driver wizard (not needed on a Mac)"
        fi
        if [[ -f $exe ]] && (( since < 0 )); then since=$t; fi
        if (( t >= 90 && ! hinted )); then
            info "still running; if a Windows dialog is open, close it (OK/Cancel)"
            { print "Windows programs running ${t}s into the setup:"
              ps -axo pid=,command= | grep -i '\.exe' | grep -v grep; } >>"$LOG" 2>&1
            hinted=1
        fi
        if (( (since >= 0 && t - since >= SETUP_GRACE) || t >= SETUP_TIMEOUT )); then
            warn "setup still running after ${t}s; stopping it"
            print "setup stopped after ${t}s (exe present: $([[ -f $exe ]] && print yes || print no))" >>"$LOG"
            "$WINE_BIN/wineserver" -k >>"$LOG" 2>&1 || true
            break
        fi
    done
    wait $pid 2>/dev/null || true
}

install_g4() {
    step "Installing PCLink G4+ and G4"
    brew_need cabextract
    install_pclink "PCLink G4+ 5.6.8" "$G4PLUS_URL" "$G4PLUS_SHA" 'C:\Link G4\PCLink G4+\PCLink.exe'
    install_pclink "PCLink G4 4.10.2" "$G4_URL" "$G4_SHA" 'C:\Link G4\PCLink G4\PCLink.exe'
    local sys=$WINEPREFIX/drive_c/windows/syswow64
    if [[ -f $sys/mfc42.dll ]]; then ok "MFC42 already present"; return 0; fi
    local vc6 out=$CACHE_DIR/vc6
    vc6=$(fetch "$VC6_URL" "$VC6_SHA") || exit 1
    { run_logged cabextract -q -d "$out" "$vc6" && run_logged cabextract -q -d "$out/v" "$out/vcredist.exe"; } ||
        die "could not unpack the VC6 runtime"
    cp "$out/v/mfc42.dll" "$out/v/mfc42u.dll" "$sys/"
    ok "MFC42 (Visual C++ 6 runtime) added"
}

build_bridge() {
    step "Building cp210x-bridge"
    brew_need libusb pkg-config
    run_logged make -C "$LINK_ECU_HOME/cp210x-bridge" || die "building cp210x-bridge failed"
    run_logged make -C "$LINK_ECU_HOME/cp210x-bridge" test || die "cp210x-bridge self-test failed"
    ok "built and self-tested"
}

setup_launchers() {
    step "Registering $COM_PORT and creating launchers"
    WINE=$WINE WINEPREFIX=$WINEPREFIX COM_PORT=$COM_PORT LAUNCHER_DIR=$LAUNCHER_DIR \
        GL_LEGACY_FIX=$GL_FIX PCLINK_DESKTOP=$PCLINK_DESKTOP \
        "$LINK_ECU_HOME/scripts/setup-com-port" >>"$LOG" 2>&1 || die "setup-com-port failed"
    ok "$COM_PORT -> cp210x-bridge"
    ok "${LAUNCHER_DIR/#$HOME/~}/PCLink G4+.app and PCLink G4.app"
}

install_g5() {
    step "Installing PCLink G5 and ftdi-bridge (G5/G4X ECUs)"
    brew_need libftdi libusb pkg-config
    install_pclink "PCLink G5 7.8.2" "$G5_URL" "$G5_SHA" 'C:\Link G5\PCLink G5\PCLink.exe'
    # Only the native helper is built here. The Windows-side ftd2xx.dll comes
    # prebuilt from g5/ (CI checks it matches the pinned source), so no
    # mingw-w64 toolchain is needed.
    run_logged make -C "$REF_DIR/macos/ftdi-bridge" ftdi-bridge || die "building ftdi-bridge failed"
    local dll=$LINK_ECU_HOME/g5/ftd2xx.dll dir=$WINEPREFIX/drive_c/Link\ G5/PCLink\ G5
    [[ -f $dll ]] || die "missing $dll"
    if ! cmp -s "$dll" "$dir/ftd2xx.dll"; then
        [[ -f $dir/ftd2xx.dll.orig ]] || mv "$dir/ftd2xx.dll" "$dir/ftd2xx.dll.orig"
        cp "$dll" "$dir/ftd2xx.dll"
    fi
    ok "ftd2xx.dll replaced by the bridge DLL (original kept as ftd2xx.dll.orig)"
    source "$LINK_ECU_HOME/scripts/make-app.zsh"
    local app=$LAUNCHER_DIR/PCLink\ G5.app
    make_app "$app" io.github.andikasulis.link-ecu-macos.g5 "$WINE_APP/Contents/Resources/winehq.icns" \
        "export WINE=${(q)WINE} WINEPREFIX=${(q)WINEPREFIX} PCLINK_DESKTOP=${(q)PCLINK_DESKTOP}
export PCLINK_EXE='C:\\Link G5\\PCLink G5\\PCLink.exe'
nohup ${(q)REF_DIR}/macos/pclink >/dev/null 2>&1 &"
    remove_old_command "$LAUNCHER_DIR/PCLink G5.command"
    ok "${app/#$HOME/~}"
}

# Let this prefix's Wine session end, so the next PCLink start begins a fresh
# one that picks up COM9 (Wine lists its ports only when a session starts).
wine_idle() {
    "$WINE_BIN/wineserver" -w &
    local w=$! t=0
    while kill -0 $w 2>/dev/null && (( t < 30 )); do sleep 1; t=$((t + 1)); done
    kill $w 2>/dev/null || true
    return 0
}

summary() {
    print -P "\n%B%F{green}Done.%f%b"
    if (( want_g4 )); then
        print "  Link G4/G4+ ECU: ignition on, plug in USB, then open PCLink G4+"
        print "    (Spotlight: ⌘Space, type PCLink; or Launchpad; or ${LAUNCHER_DIR/#$HOME/~}/PCLink G4+.app)"
        print "    Use PCLink G4 instead for old G4 firmware."
        print "  In PCLink choose $COM_PORT, then Connect to ECU."
    fi
    if (( want_g5 )); then
        print "  Link G5/G4X ECU: open PCLink G5, then Options > Connection > USB > Connect."
    fi
    print "  Save a copy of your map before writing anything to the ECU."
    print "  Help: https://github.com/andikasulis/link-ecu-macos#troubleshooting"
}

main() {
    parse_args "$@"
    mkdir -p "$CACHE_DIR"
    print "link-ecu-macos installer, $(date)" >>"$LOG"
    print -P "%BLink ECU PCLink for macOS%b  (log: ${LOG/#$HOME/~})"
    preflight
    get_sources
    install_wine
    setup_prefix
    if (( want_g4 )); then
        install_g4
        build_bridge
        setup_launchers
    fi
    (( want_g5 )) && install_g5
    wine_idle
    summary
}

main "$@"
