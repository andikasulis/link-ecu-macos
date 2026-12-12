# Link ECU PCLink on an Apple Silicon Mac (Wine)

Run Link Engine Management's **PCLink** tuning software on an Apple Silicon MacBook with Wine, **and connect to the ECU over USB**, with no Windows VM.

🇮🇩 **[Baca dalam Bahasa Indonesia →](README.id.md)**

| ECU family | USB chip | PCLink version | USB link on macOS | Status |
|---|---|---|---|---|
| **G4 / G4+** | Silicon Labs CP210x, `12B8:EC60` | PCLink G4+ 5.6.8 (or G4 4.10.2) | **`cp210x-bridge`** (this repo) | ✅ Connected: full calibration read, live data streaming (M1, macOS 26) |
| G5 / G4X | FTDI FT232H, `0403:7069` | PCLink 7.x | `ftdi-bridge` from [link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning) | PCLink runs; ECU connection not confirmed on macOS |

![PCLink G4+ running on a MacBook (Apple M1) and connected to a Link G4+ Monsoon ECU over USB](docs/pclink-g4plus-macos.jpg)
<sub>PCLink G4+ on an M1 MacBook, connected to a G4+ Monsoon over USB through cp210x-bridge. The ECU serial number is blanked out.</sub>

## Quick install

Paste this into **Terminal**:

```bash
curl -fsSL https://raw.githubusercontent.com/andikasulis/link-ecu-macos/main/install.sh | zsh
```

The installer checks your Mac, downloads everything from the official sources, verifies each download against a pinned SHA-256, and sets it all up. That's Wine, PCLink G4+ and G4, the VC6 runtime and the USB bridge. It finishes with double-click launchers in `~/Applications`. It takes about 10 minutes, mostly downloading. It is safe to run again: steps that are already done are skipped.

- **Before you start:** Homebrew (step-by-step for Apple Silicon and Intel: **[Installing Homebrew](docs/homebrew.md)**) and the Command Line Tools (`xcode-select --install`). On Apple Silicon you also need Rosetta 2 (`softwareupdate --install-rosetta --agree-to-license`). The installer checks these and tells you what is missing.
- **G5 / G4X ECU too?** Add `--with-g5`, i.e. `curl -fsSL …/install.sh | zsh -s -- --with-g5`. It also installs `libftdi` from Homebrew. On an Intel Mac with macOS 15, Homebrew has to compile some of its dependencies, which can add an hour.
- **Then:** turn the ignition on, plug in the USB cable and open **PCLink G4+** (see [Opening PCLink](#opening-pclink)). In PCLink choose **COM9**, then **Connect to ECU**.

The rest of this README explains what the installer does, step by step, so you can also do it by hand.

> **Not affiliated with Link Engine Management.** This repo contains no Link or Microsoft software: you download those from the official sites. Tuning an engine can destroy it. Save a copy of your map before writing anything to the ECU, and only write maps once you have seen the link stay stable.

## Opening PCLink

The installer adds **PCLink G4+**, **PCLink G4** (and **PCLink G5** with `--with-g5`) as apps in `~/Applications`. Open one in any of these ways:

- **Spotlight:** press **⌘ Space**, type `PCLink`, then press Return.
- **Launchpad:** click the PCLink icon.
- **Finder:** press **⌘⇧H** to open your home folder, go to **Applications**, then double-click **PCLink G4+**. You can drag it to the Dock for one-click access next time.
- **Terminal:** `open ~/Applications/"PCLink G4+.app"`

Each time, in this order:
1. Turn the ignition on.
2. Plug in the USB cable.
3. Open **PCLink G4+**.
4. Choose **COM9**, then **Connect to ECU**.

Use **PCLink G4** instead if PCLink G4+ refuses the ECU because of its firmware version. The app starts the USB bridge and PCLink and quits right away, so it doesn't stay in the Dock; PCLink opens in its own Wine window.

## Contents

- [Quick install](#quick-install)
- [Opening PCLink](#opening-pclink)
- [Which ECU do I have?](#which-ecu-do-i-have)
- [Requirements](#requirements) (Intel Macs too)
- [Step 1: Patched Wine 11.18](#step-1-patched-wine-1118)
- [Step 2: A Wine prefix for PCLink](#step-2-a-wine-prefix-for-pclink)
- [G4 / G4+ ECUs (CP210x)](#g4--g4-ecus-cp210x)
- [G5 / G4X ECUs (FTDI)](#g5--g4x-ecus-ftdi)
- [How cp210x-bridge works](#how-cp210x-bridge-works)
- [Troubleshooting](#troubleshooting)
- [Uninstall](#uninstall)
- [Credits](#credits)

## Which ECU do I have?

Plug the ECU into the Mac and run:

```bash
ioreg -p IOUSB -l -w0 | grep -E '"USB Product Name"|"idVendor"|"idProduct"'
```

| You see | ECU | Follow |
|---|---|---|
| `"Link ElectroSystems USB ECU"`, `idVendor = 4792`, `idProduct = 60512` | G4 / G4+ (CP210x) | [G4 / G4+](#g4--g4-ecus-cp210x) |
| `idVendor = 1027`, `idProduct = 28777` (`"Link ECU"`) | G5 / G4X (FTDI) | [G5 / G4X](#g5--g4x-ecus-ftdi) |

The G4/G4+ USB chip runs on USB power alone, so it shows up even with the ignition off. The ECU itself only answers with 12 V applied.

## Requirements

- A Mac with Apple Silicon or **Intel**:
  - **Apple Silicon:** needs Rosetta 2 (`softwareupdate --install-rosetta --agree-to-license`) and the `wow64cpu.dll` patch from step 1. This setup was tested on an M1 with macOS 26.
  - **Intel:** Wine runs natively, so neither Rosetta nor the patch is needed, and the installer skips the patch. Everything else is the same, and `cp210x-bridge` builds natively for x86_64. GitHub Actions tests the installer on every change, on Intel Macs with macOS 15 and 26 and on Apple Silicon: install, re-run, then start PCLink G4+ and G4 and check that COM9 is there. Testing with a real ECU has only been done on Apple Silicon so far, so please open an issue with your results from an Intel Mac.
- [Homebrew](https://brew.sh) ([how to install it](docs/homebrew.md); on Intel it needs macOS 11 or newer) and Command Line Tools (`xcode-select --install`)
- The reference repo, which provides the Wine patch and the OpenGL fix:

```bash
mkdir -p ~/Developer && cd ~/Developer
git clone https://github.com/hardparking/link-ecu-linux-tuning.git
git clone https://github.com/andikasulis/link-ecu-macos.git
```

## Step 1: Patched Wine 11.18

PCLink and its installer are 32-bit Delphi programs. Under stock Wine on Apple Silicon (for example Homebrew's Wine Stable 11.0) they crash within seconds with `Exception frame is not in stack limits`. The cause is a Rosetta 2 bug: the switch to 64-bit mode inside Wine's WoW64 layer sometimes doesn't take effect. A small patch to `wow64cpu.dll` detects this and retries. The patch only matches **Gcenx wine-devel 11.18**.

```bash
cd ~/Downloads
gh release download 11.18 -R Gcenx/macOS_Wine_builds -p 'wine-devel-11.18-macos-x64.tar.xz'   # ~191 MB
mkdir -p ~/Applications /tmp/winex
tar -xf wine-devel-11.18-macos-x64.tar.xz -C /tmp/winex
mv "/tmp/winex/Wine Devel.app" ~/Applications/"Wine PCLink.app"
xattr -dr com.apple.quarantine ~/Applications/"Wine PCLink.app"
python3 -I ~/Developer/link-ecu-linux-tuning/macos/wine-patch/patch_wow64cpu.py \
  ~/Applications/"Wine PCLink.app"/Contents/Resources/wine/lib/wine/x86_64-windows/wow64cpu.dll
```

The correct result is one line, `patched …/wow64cpu.dll`. If you get an `AssertionError` instead, it's the wrong Wine build. Don't update `Wine PCLink.app` later, because a different Wine build won't have the patch.

## Step 2: A Wine prefix for PCLink

```bash
W=~/Applications/"Wine PCLink.app"/Contents/Resources/wine/bin
export WINEPREFIX=$HOME/.wine-pclink
"$W/wineboot" -i
# Gauges need this font, otherwise they show scales with no titles or values
"$W/wine" reg add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Franklin Gothic Medium' /d 'Arial' /f
# Fixes "Error initializing OpenGL! invalid enumerant" in the 3D views
make -C ~/Developer/link-ecu-linux-tuning/macos/gl-legacy-fix
```

## G4 / G4+ ECUs (CP210x)

PCLink G5 doesn't recognise these ECUs. They need **PCLink G4+** (or PCLink G4 for old G4 firmware), plus `cp210x-bridge` to turn the CP210x chip into a Wine COM port.

**G4-1. Download PCLink** from Link's official [Legacy Software page](https://support.linkecu.com/pclink/latest/legacy-software):

```bash
mkdir -p ~/Downloads/link-legacy && cd ~/Downloads/link-legacy
curl -fLO https://downloads.linkecu.com/software/pclink/5.6.8.3669/PCLink-G4plus-EN-JP-V5.6.8.3669-Setup.exe   # ~102 MB
curl -fLO https://downloads.linkecu.com/software/pclink/4.10.2.1784/PCLink-V4.10.2.1784-Setup.exe             # ~35 MB, only for G4 firmware
```

**G4-2. Install them silently** into the prefix. They install to `C:\Link G4\PCLink G4+` and `C:\Link G4\PCLink G4`. The bundled USB driver installer fails with exit code 256, which is expected: Windows kernel drivers can't load in Wine, and the bridge replaces them.

```bash
"$W/wine" PCLink-G4plus-EN-JP-V5.6.8.3669-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
"$W/wine" PCLink-V4.10.2.1784-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```

**G4-3. Add MFC42** from Microsoft's Visual C++ 6 runtime. Without it PCLink exits immediately with `Library MFC42.DLL (which is needed by ST10FLASHER.DLL) not found`. This copies only the DLLs and never runs the installer:

```bash
brew install cabextract
mkdir -p ~/Downloads/link-legacy/vc6 && cd ~/Downloads/link-legacy/vc6
curl -fLO https://download.microsoft.com/download/vc60pro/Update/2/W9XNT4/EN-US/VC6RedistSetup_deu.exe   # 1.8 MB
echo "c2eb91d9c4448d50e46a32fecbcc3b418706d002beab9b5f4981de552098cee7  VC6RedistSetup_deu.exe" | shasum -a 256 -c -
cabextract -q -d x VC6RedistSetup_deu.exe && cabextract -q -d x/v x/vcredist.exe
cp x/v/mfc42.dll x/v/mfc42u.dll ~/.wine-pclink/drive_c/windows/syswow64/
```

**G4-4. Build the bridge** (native arm64, libusb):

```bash
brew install libusb pkg-config
make -C ~/Developer/link-ecu-macos/cp210x-bridge
make -C ~/Developer/link-ecu-macos/cp210x-bridge test    # optional: unit tests
```

**G4-5. Register COM9 and create the apps** `~/Applications/PCLink G4+.app` and `PCLink G4.app`:

```bash
~/Developer/link-ecu-macos/scripts/setup-com-port
```

**G4-6. Connect:**

1. Turn the ignition on (12 V to the ECU) and plug in the USB cable.
2. Open **PCLink G4+** (Spotlight, Launchpad or `~/Applications`). This starts the bridge, then opens PCLink in a Wine virtual desktop window.
3. In PCLink, choose **COM9**, then **Connect to ECU**.
4. If PCLink refuses the ECU because of its firmware version, close it and use **PCLink G4** instead.

You can change the window size with `PCLINK_DESKTOP` (default `1400x860`; for example `1900x1040` on a 1080p monitor). [scripts/pclink-g4](scripts/pclink-g4) lists all the settings.

## G5 / G4X ECUs (FTDI)

These ECUs use PCLink 7.x and an FTDI chip that PCLink drives through `ftd2xx.dll`. Follow [MACOS.md in link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning/blob/main/MACOS.md), using the same Wine and prefix as steps 1 and 2. In outline:

1. Install `PCLink-EN-7.x.exe` silently. It goes to `C:\Link G5\PCLink G5`.
2. Run `brew install mingw-w64 libftdi`, then `make -C …/macos/ftdi-bridge`.
3. Replace `ftd2xx.dll` in the PCLink folder with the bridge DLL, keeping the original as `ftd2xx.dll.orig`.
4. Launch with `PCLINK_EXE='C:\Link G5\PCLink G5\PCLink.exe' …/macos/pclink`.

## How cp210x-bridge works

```
PCLink G4+ ──COM9──▶ Wine ──▶ ~/.wine-pclink/cp210x-tty ──▶ /dev/ttysNNN (pty)
                                                                  │
                                                           cp210x-bridge
                                                                  │ libusb (bulk + vendor requests)
                                                                  ▼
                                                  CP210x in the ECU (USB 12B8:EC60)
```

- **COM port.** The bridge opens a pseudo terminal and keeps `~/.wine-pclink/cp210x-tty` pointing at it. `HKLM\Software\Wine\Ports` maps COM9 to that path. PCLink G4+ lists ports from `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` and looks for the Silicon Labs driver name, so the launcher adds `\Device\Silabser0 = COM9` each session.
- **Serial settings.** The baud rate, data bits, parity and stop bits that PCLink sets end up in the pty's termios. The bridge mirrors them to the chip with `SET_BAUDRATE` / `SET_LINE_CTL`.
- **No data loss.** A macOS pty buffers only about 1 KB, while a single ECU reply can be 5–16 KB. Bytes from the ECU go into a 256 KB queue, so USB reads never stall, and a separate thread feeds the pty as fast as PCLink reads it. Without this queue, PCLink fails with *"Unable to connect to the ECU"*.
- **Hot-plug.** If the USB cable is unplugged and plugged back in, the bridge reconnects on its own.

**Test the link without PCLink.** With PCLink closed, the bridge running and the ECU powered, run `cp210x-bridge/tests/ecu-smoke-test.py ~/.wine-pclink/cp210x-tty`. It sends only the read-only requests PCLink G4+ sends while connecting: a ping, the ECU ID, and a 5.8 KB block read three times. It should print `RESULT: PASS`, with each block taking about 520 ms at 115200 baud.

To log every byte in both directions, close PCLink first. Then run:

```bash
pkill -x cp210x-bridge
~/Developer/link-ecu-macos/cp210x-bridge/cp210x-bridge -d -l ~/.wine-pclink/cp210x-tty 2>&1 | tee ~/Library/Logs/cp210x-bridge.log
```

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| Installer or PCLink dies within seconds; log shows `Exception frame is not in stack limits` | Unpatched or updated Wine | Use `Wine PCLink.app` and redo step 1 |
| `patch_wow64cpu.py` raises `AssertionError` | Wrong Wine build | Use Gcenx wine-devel 11.18 |
| PCLink G4/G4+ exits at once, `MFC42.DLL … not found` | VC6 runtime missing | Step G4-3 |
| PCLink runs but no window is visible | Window opened off-screen | Start it through the **PCLink G4+** app, which uses a virtual desktop |
| `Error initializing OpenGL! invalid enumerant` | OpenGL fix not built | Step 2, `make … gl-legacy-fix` |
| Gauges have no titles or values | Font missing | Font replacement in step 2 |
| PCLink G5 finds no ECU, `ioreg` shows `12B8:EC60` | It's a G4/G4+ ECU | Use PCLink G4+ |
| COM9 missing from PCLink's list | Port not registered | Run `scripts/setup-com-port`, then restart PCLink |
| *Unable to connect to the ECU* | ECU has no 12 V, or the bridge isn't running | Check ignition; check `~/Library/Logs/cp210x-bridge.log` for `ECU connected` |
| Bridge log says `claim interface failed` | Another program holds the chip (for example a second bridge) | `pkill -x cp210x-bridge`, then start PCLink again |

## Uninstall

```bash
pkill -x cp210x-bridge; pkill -f ftdi-bridge
WINEPREFIX=~/.wine-pclink ~/Applications/"Wine PCLink.app"/Contents/Resources/wine/bin/wineserver -k
rm -rf ~/.wine-pclink ~/Applications/"Wine PCLink.app" ~/Applications/PCLink*.app ~/Applications/PCLink*.command
rm -rf ~/Developer/link-ecu-macos ~/Developer/link-ecu-linux-tuning ~/Downloads/link-legacy
```

## Credits

- [hardparking/link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning) (MIT): the `wow64cpu.dll` Rosetta patch, `gl-legacy-fix` and `ftdi-bridge` for G5/G4X.
- [Gcenx/macOS_Wine_builds](https://github.com/Gcenx/macOS_Wine_builds): Wine builds for macOS.
- The CP210x request codes follow Silicon Labs AN571 and the Linux `cp210x` driver, which lists `12B8:EC60` as the Link G4 ECU.

License: [MIT](LICENSE).
