# Installing Homebrew (Apple Silicon and Intel)

🇮🇩 **[Baca dalam Bahasa Indonesia →](homebrew.id.md)**

[Homebrew](https://brew.sh) is the package manager the PCLink installer uses to fetch a few small open-source tools: `cabextract`, `libusb`, `pkg-config` and, with `--with-g5`, `libftdi`. You install it once. This page walks through it for both kinds of Mac.

## 1. Which Mac do I have?

Click the Apple menu  → **About This Mac**:

- **Chip: Apple M1 / M2 / M3 / M4 …** → **Apple Silicon**
- **Processor: … Intel …** → **Intel**

## 2. Is Homebrew already installed?

Open **Terminal** (⌘ Space, type `Terminal`, Return) and run:

```bash
brew --version
```

If it prints `Homebrew` and a version number, Homebrew is already installed. Go back to the [Quick install](../README.md#quick-install).

If it says `command not found` on an Apple Silicon Mac, Homebrew may be installed but not on your PATH. Check with `/opt/homebrew/bin/brew --version`. If that works, do only [step 5](#5-apple-silicon-only-add-homebrew-to-your-path).

## 3. Install the Command Line Tools

```bash
xcode-select --install
```

A window pops up. Click **Install** and wait until it finishes (5–15 minutes). If it says the tools are already installed, that's fine.

Intel Macs can't install anything from Homebrew without these tools. Apple Silicon Macs need them for the PCLink installer anyway.

## 4. Install Homebrew

The command is the same for both kinds of Mac:

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
```

- It asks for your **Mac login password**. Nothing appears on screen while you type: this is normal. Press Return.
- It lists what it will do and asks you to press **Return** to continue.
- It takes a few minutes. It ends with **Installation successful!** and a **Next steps** section.

Your Mac account has to be an administrator (System Settings → Users & Groups).

**Apple Silicon alternative:** if you'd rather not use Terminal for this step, download the `Homebrew-….pkg` from [Homebrew's latest release](https://github.com/Homebrew/brew/releases/latest) and double-click it. It needs macOS 15 (Sequoia) or newer, and it doesn't work on Intel Macs. Afterwards, still do step 5.

## 5. Apple Silicon only: add Homebrew to your PATH

On Apple Silicon, Homebrew lives in `/opt/homebrew`, which Terminal doesn't search by default. Run these two lines once:

```bash
echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
```

```bash
eval "$(/opt/homebrew/bin/brew shellenv)"
```

**Intel:** skip this step. Homebrew lives in `/usr/local`, which is already on your PATH.

## 6. Check it

Open a **new** Terminal window and run:

```bash
brew --version
```

It should print the Homebrew version. Now run the PCLink installer from the [Quick install](../README.md#quick-install).

## At a glance

| | Apple Silicon | Intel |
|---|---|---|
| Homebrew location | `/opt/homebrew` | `/usr/local` |
| Step 5 (PATH) | needed | not needed |
| `.pkg` installer | yes (macOS 15+) | no |
| Oldest macOS Homebrew runs on | 11 (Big Sur); 15+ recommended | 11 (Big Sur) |
| Homebrew support | fully supported (macOS 15 and newer) | "Tier 3": works, but not supported |

## Notes for Intel Macs

Apple's last macOS for Intel is macOS 26 (Tahoe), and Homebrew is winding down Intel support ([Support Tiers](https://docs.brew.sh/Support-Tiers)):

- **macOS 10.15 (Catalina) and older can't run Homebrew.** You need macOS 11 (Big Sur) or newer. The PCLink installer checks this.
- Homebrew no longer builds ready-made packages ("bottles") for Intel, so some tools are compiled on your Mac. That's slower but works. The G4/G4+ install only needs small tools and takes minutes. `--with-g5` on macOS 15 can take an extra hour.
- Homebrew plans to **stop working on Intel Macs in or after September 2027**. After that, the PCLink installer may not be able to get its tools from Homebrew. If you have an Intel Mac, install now.

## Troubleshooting

- **`brew: command not found` right after installing.** Apple Silicon: do step 5, then open a new Terminal window. Intel: open a new Terminal window.
- **"Need sudo access" / "not an administrator".** Sign in with an administrator account, or ask whoever manages the Mac to make yours one.
- **The installer stops because of file access.** Homebrew has to be on the internal disk. It refuses an external drive or a protected folder such as Desktop, Documents or Downloads.
- **Downloads are very slow or fail.** Check your internet connection and run the command again. It is safe to re-run.
- **Something else.** Run `brew doctor`: it explains most problems and how to fix them.

Source: [Homebrew installation docs](https://docs.brew.sh/Installation).
