# PCLink (Link ECU) di MacBook Apple Silicon lewat Wine

Panduan ini menjalankan software tuning **PCLink** dari Link Engine Management di MacBook Apple Silicon memakai Wine, **sampai bisa connect ke ECU lewat USB**. Tidak perlu VM Windows.

🇬🇧 **[Read in English →](README.md)**

| Jenis ECU | Chip USB | Versi PCLink | Koneksi USB di macOS | Status |
|---|---|---|---|---|
| **G4 / G4+** | Silicon Labs CP210x, `12B8:EC60` | PCLink G4+ 5.6.8 (atau G4 4.10.2) | **`cp210x-bridge`** (repo ini) | ✅ Tersambung: kalibrasi terbaca penuh, data live mengalir (M1, macOS 26) |
| G5 / G4X | FTDI FT232H, `0403:7069` | PCLink 7.x | `ftdi-bridge` dari [link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning) | PCLink jalan; koneksi ke ECU belum dikonfirmasi di macOS |

![PCLink G4+ berjalan di MacBook (Apple M1), tersambung ke ECU Link G4+ Monsoon lewat USB](docs/pclink-g4plus-macos.jpg)
<sub>PCLink G4+ di MacBook M1, tersambung ke G4+ Monsoon lewat USB memakai cp210x-bridge. Nomor serial ECU disensor.</sub>

## Instal cepat

Tempel perintah ini di **Terminal**:

```bash
curl -fsSL https://raw.githubusercontent.com/andikasulis/link-ecu-macos/main/install.sh | zsh
```

Installer memeriksa Mac Anda, lalu mengunduh semuanya dari sumber resmi. Setiap file dicek dengan SHA-256 yang sudah ditetapkan. Setelah itu installer memasang Wine, PCLink G4+ dan G4, runtime VC6, dan bridge USB. Terakhir, installer membuat launcher yang tinggal diklik dua kali di `~/Applications`. Prosesnya sekitar 10 menit, sebagian besar untuk mengunduh. Installer aman dijalankan ulang, karena langkah yang sudah selesai akan dilewati.

- **Sebelum mulai:** pasang Homebrew (langkah demi langkah untuk Apple Silicon dan Intel: **[Memasang Homebrew](docs/homebrew.id.md)**) dan Command Line Tools (`xcode-select --install`). Di Apple Silicon, pasang juga Rosetta 2 (`softwareupdate --install-rosetta --agree-to-license`). Installer akan memeriksa semuanya dan memberi tahu kalau ada yang kurang.
- **Punya ECU G5 / G4X juga?** Tambahkan `--with-g5`: `curl -fsSL …/install.sh | zsh -s -- --with-g5`. Opsi ini juga memasang `libftdi` dari Homebrew. Di Mac Intel dengan macOS 15, Homebrew harus meng-compile sebagian dependensinya, jadi bisa butuh tambahan sekitar satu jam.
- **Setelah selesai:** nyalakan kunci kontak, colokkan USB, lalu buka **PCLink G4+** (lihat [Membuka PCLink](#membuka-pclink)). Di PCLink pilih **COM9**, lalu **Connect to ECU**.

Bagian selanjutnya menjelaskan apa yang dikerjakan installer langkah demi langkah, jadi semuanya juga bisa dilakukan secara manual.

> **Repo ini tidak terafiliasi dengan Link Engine Management.** Di sini tidak ada software Link maupun Microsoft; semuanya diunduh dari situs resmi masing-masing. Tuning bisa merusak mesin. Simpan dulu salinan map sebelum menulis apa pun ke ECU, dan baru tulis map setelah koneksinya terbukti stabil.

## Membuka PCLink

Installer memasang **PCLink G4+** dan **PCLink G4** sebagai aplikasi di `~/Applications`. Kalau pakai `--with-g5`, ada juga **PCLink G5**. Cara membukanya:

- **Spotlight:** tekan **⌘ Space**, ketik `PCLink`, lalu Enter.
- **Launchpad:** klik ikon PCLink.
- **Finder:** tekan **⌘⇧H** untuk membuka folder Home, masuk ke **Applications**, lalu klik dua kali **PCLink G4+**. Seret ikonnya ke Dock supaya lain kali cukup satu klik.
- **Terminal:** `open ~/Applications/"PCLink G4+.app"`

Urutan setiap kali memakai:
1. Nyalakan kunci kontak.
2. Colokkan USB.
3. Buka **PCLink G4+**.
4. Pilih **COM9**, lalu **Connect to ECU**.

Kalau PCLink G4+ menolak ECU karena versi firmware, pakai **PCLink G4**. Aplikasi ini hanya menyalakan bridge USB dan PCLink, lalu langsung menutup diri, jadi tidak tinggal di Dock. PCLink terbuka di jendela Wine-nya sendiri.

## Isi

- [Instal cepat](#instal-cepat)
- [Membuka PCLink](#membuka-pclink)
- [ECU saya jenis apa?](#ecu-saya-jenis-apa)
- [Yang dibutuhkan](#yang-dibutuhkan) (termasuk Mac Intel)
- [Langkah 1: Wine 11.18 yang di-patch](#langkah-1-wine-1118-yang-di-patch)
- [Langkah 2: Prefix Wine untuk PCLink](#langkah-2-prefix-wine-untuk-pclink)
- [ECU G4 / G4+ (CP210x)](#ecu-g4--g4-cp210x)
- [ECU G5 / G4X (FTDI)](#ecu-g5--g4x-ftdi)
- [Cara kerja cp210x-bridge](#cara-kerja-cp210x-bridge)
- [Troubleshooting](#troubleshooting)
- [Menghapus](#menghapus)
- [Kredit](#kredit)

## ECU saya jenis apa?

Colokkan ECU ke Mac, lalu jalankan:

```bash
ioreg -p IOUSB -l -w0 | grep -E '"USB Product Name"|"idVendor"|"idProduct"'
```

| Yang muncul | ECU | Ikuti |
|---|---|---|
| `"Link ElectroSystems USB ECU"`, `idVendor = 4792`, `idProduct = 60512` | G4 / G4+ (CP210x) | [G4 / G4+](#ecu-g4--g4-cp210x) |
| `idVendor = 1027`, `idProduct = 28777` (`"Link ECU"`) | G5 / G4X (FTDI) | [G5 / G4X](#ecu-g5--g4x-ftdi) |

Chip USB di ECU G4/G4+ sudah hidup hanya dengan daya USB, jadi ECU tetap terdeteksi walaupun kunci kontak OFF. Tetapi ECU-nya sendiri baru menjawab kalau mendapat 12 V.

## Yang dibutuhkan

- Mac Apple Silicon atau **Intel**:
  - **Apple Silicon:** butuh Rosetta 2 (`softwareupdate --install-rosetta --agree-to-license`) dan patch `wow64cpu.dll` di langkah 1. Setup ini sudah diuji di M1 dengan macOS 26.
  - **Intel:** Wine berjalan langsung tanpa Rosetta, jadi patch tidak diperlukan dan installer melewatinya. Selebihnya sama, dan `cp210x-bridge` di-build langsung untuk x86_64. GitHub Actions menguji installer di setiap perubahan, di Mac Intel (macOS 15 dan 26) dan Apple Silicon: instal, jalankan ulang, lalu buka PCLink G4+ dan G4 dan cek bahwa COM9 ada. Tes dengan ECU sungguhan baru dilakukan di Apple Silicon, jadi kalau Anda mencobanya di Mac Intel, mohon laporkan hasilnya lewat issue.
- [Homebrew](https://brew.sh) ([cara memasangnya](docs/homebrew.id.md); di Intel butuh macOS 11 atau lebih baru) dan Command Line Tools (`xcode-select --install`)
- Repo referensi (patch Wine dan perbaikan OpenGL), plus repo ini:

```bash
mkdir -p ~/Developer && cd ~/Developer
git clone https://github.com/hardparking/link-ecu-linux-tuning.git
git clone https://github.com/andikasulis/link-ecu-macos.git
```

## Langkah 1: Wine 11.18 yang di-patch

PCLink dan installer-nya adalah program Delphi 32-bit. Di Wine biasa di Apple Silicon (misalnya Wine Stable 11.0 dari Homebrew), keduanya crash dalam hitungan detik dengan error `Exception frame is not in stack limits`. Penyebabnya bug Rosetta 2: perpindahan ke mode 64-bit di dalam lapisan WoW64 Wine kadang tidak terjadi. Patch kecil pada `wow64cpu.dll` mendeteksi hal ini lalu mengulanginya. Patch ini hanya cocok dengan **Gcenx wine-devel 11.18**.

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

Hasil yang benar hanya satu baris, `patched …/wow64cpu.dll`. Kalau yang muncul `AssertionError`, berarti build Wine-nya salah. Jangan update `Wine PCLink.app`, karena versi Wine lain tidak membawa patch ini.

## Langkah 2: Prefix Wine untuk PCLink

```bash
W=~/Applications/"Wine PCLink.app"/Contents/Resources/wine/bin
export WINEPREFIX=$HOME/.wine-pclink
"$W/wineboot" -i
# Tanpa font ini, gauge hanya menampilkan skala tanpa judul dan angka
"$W/wine" reg add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Franklin Gothic Medium' /d 'Arial' /f
# Memperbaiki "Error initializing OpenGL! invalid enumerant" di tampilan 3D
make -C ~/Developer/link-ecu-linux-tuning/macos/gl-legacy-fix
```

## ECU G4 / G4+ (CP210x)

PCLink G5 tidak mengenali ECU jenis ini. Yang dibutuhkan adalah **PCLink G4+** (atau PCLink G4 untuk firmware G4 lama), ditambah `cp210x-bridge` yang membuat chip CP210x muncul di Wine sebagai COM port.

**G4-1. Unduh PCLink** dari [halaman Legacy Software](https://support.linkecu.com/pclink/latest/legacy-software) resmi Link:

```bash
mkdir -p ~/Downloads/link-legacy && cd ~/Downloads/link-legacy
curl -fLO https://downloads.linkecu.com/software/pclink/5.6.8.3669/PCLink-G4plus-EN-JP-V5.6.8.3669-Setup.exe   # ~102 MB
curl -fLO https://downloads.linkecu.com/software/pclink/4.10.2.1784/PCLink-V4.10.2.1784-Setup.exe             # ~35 MB, khusus firmware G4
```

**G4-2. Instal tanpa klik (silent)** ke prefix. Hasilnya ada di `C:\Link G4\PCLink G4+` dan `C:\Link G4\PCLink G4`. Installer driver USB bawaannya akan gagal dengan exit code 256, dan itu normal: driver kernel Windows memang tidak bisa jalan di Wine, dan bridge yang menggantikannya.

```bash
"$W/wine" PCLink-G4plus-EN-JP-V5.6.8.3669-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
"$W/wine" PCLink-V4.10.2.1784-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```

**G4-3. Pasang MFC42** dari runtime Visual C++ 6 milik Microsoft. Tanpa ini PCLink langsung tertutup dengan pesan `Library MFC42.DLL (which is needed by ST10FLASHER.DLL) not found`. Yang disalin hanya DLL-nya; installer-nya tidak dijalankan.

```bash
brew install cabextract
mkdir -p ~/Downloads/link-legacy/vc6 && cd ~/Downloads/link-legacy/vc6
curl -fLO https://download.microsoft.com/download/vc60pro/Update/2/W9XNT4/EN-US/VC6RedistSetup_deu.exe   # 1,8 MB
echo "c2eb91d9c4448d50e46a32fecbcc3b418706d002beab9b5f4981de552098cee7  VC6RedistSetup_deu.exe" | shasum -a 256 -c -
cabextract -q -d x VC6RedistSetup_deu.exe && cabextract -q -d x/v x/vcredist.exe
cp x/v/mfc42.dll x/v/mfc42u.dll ~/.wine-pclink/drive_c/windows/syswow64/
```

**G4-4. Build bridge-nya** (native arm64, libusb):

```bash
brew install libusb pkg-config
make -C ~/Developer/link-ecu-macos/cp210x-bridge
make -C ~/Developer/link-ecu-macos/cp210x-bridge test    # opsional: unit test
```

**G4-5. Daftarkan COM9 dan buat aplikasi** `~/Applications/PCLink G4+.app` dan `PCLink G4.app`:

```bash
~/Developer/link-ecu-macos/scripts/setup-com-port
```

**G4-6. Connect:**

1. Nyalakan kunci kontak (ECU dapat 12 V), lalu colokkan kabel USB.
2. Buka **PCLink G4+** (lewat Spotlight, Launchpad, atau `~/Applications`). Aplikasi ini menyalakan bridge, lalu membuka PCLink di jendela virtual desktop Wine.
3. Di PCLink, pilih **COM9**, lalu **Connect to ECU**.
4. Kalau PCLink menolak karena versi firmware, tutup PCLink, lalu pakai **PCLink G4**.

Ukuran jendela bisa diubah lewat `PCLINK_DESKTOP` (default `1400x860`; misalnya `1900x1040` untuk monitor 1080p). Semua pengaturan lainnya ada di [scripts/pclink-g4](scripts/pclink-g4).

## ECU G5 / G4X (FTDI)

ECU ini memakai PCLink 7.x dan chip FTDI yang diakses lewat `ftd2xx.dll`. Ikuti [MACOS.md di link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning/blob/main/MACOS.md), dengan Wine dan prefix yang sama dari langkah 1 dan 2. Garis besarnya:

1. Instal `PCLink-EN-7.x.exe` secara silent. Hasilnya ada di `C:\Link G5\PCLink G5`.
2. Jalankan `brew install mingw-w64 libftdi`, lalu `make -C …/macos/ftdi-bridge`.
3. Di folder PCLink, simpan `ftd2xx.dll` asli sebagai `ftd2xx.dll.orig`, lalu ganti dengan DLL bridge.
4. Jalankan dengan `PCLINK_EXE='C:\Link G5\PCLink G5\PCLink.exe' …/macos/pclink`.

## Cara kerja cp210x-bridge

```
PCLink G4+ ──COM9──▶ Wine ──▶ ~/.wine-pclink/cp210x-tty ──▶ /dev/ttysNNN (pty)
                                                                  │
                                                           cp210x-bridge
                                                                  │ libusb (bulk + vendor request)
                                                                  ▼
                                                  CP210x di dalam ECU (USB 12B8:EC60)
```

- **COM port.** Bridge membuat port serial virtual (pty) dan menjaga symlink `~/.wine-pclink/cp210x-tty` agar selalu menunjuk ke situ. `HKLM\Software\Wine\Ports` memetakan COM9 ke path tersebut. PCLink G4+ membaca daftar port dari `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` dan mencari nama driver Silicon Labs, jadi launcher menambahkan `\Device\Silabser0 = COM9` di setiap sesi.
- **Setting serial.** Baud, data bit, parity, dan stop bit yang diatur PCLink tercatat di termios pty. Bridge meneruskannya ke chip lewat `SET_BAUDRATE` / `SET_LINE_CTL`.
- **Tanpa data hilang.** Pty di macOS hanya menampung sekitar 1 KB, padahal satu balasan ECU bisa 5–16 KB. Karena itu data dari ECU masuk dulu ke antrean 256 KB, supaya pembacaan USB tidak pernah tertahan, lalu thread terpisah mengisi pty secepat PCLink membacanya. Tanpa antrean ini, PCLink gagal dengan pesan *"Unable to connect to the ECU"*.
- **Cabut-colok.** Kalau kabel USB dicabut lalu dicolok lagi, bridge menyambung ulang sendiri.

**Tes koneksi tanpa PCLink.** Pastikan PCLink tertutup, bridge berjalan, dan ECU mendapat 12 V, lalu jalankan `cp210x-bridge/tests/ecu-smoke-test.py ~/.wine-pclink/cp210x-tty`. Script ini hanya mengirim permintaan baca yang juga dikirim PCLink G4+ saat connect: ping, ID ECU, dan pembacaan blok 5,8 KB sebanyak tiga kali. Hasil yang benar adalah `RESULT: PASS`, dengan tiap blok selesai dalam sekitar 520 ms di 115200 baud.

Untuk mencatat setiap byte di kedua arah, tutup PCLink dulu, lalu jalankan:

```bash
pkill -x cp210x-bridge
~/Developer/link-ecu-macos/cp210x-bridge/cp210x-bridge -d -l ~/.wine-pclink/cp210x-tty 2>&1 | tee ~/Library/Logs/cp210x-bridge.log
```

## Troubleshooting

| Gejala | Penyebab | Solusi |
|---|---|---|
| Installer atau PCLink mati dalam beberapa detik, log berisi `Exception frame is not in stack limits` | Wine belum di-patch, atau sudah ter-update | Pakai `Wine PCLink.app` dan ulangi langkah 1 |
| `patch_wow64cpu.py` berhenti dengan `AssertionError` | Build Wine salah | Pakai Gcenx wine-devel 11.18 |
| PCLink G4/G4+ langsung tertutup, `MFC42.DLL … not found` | Runtime VC6 belum terpasang | Langkah G4-3 |
| PCLink jalan tetapi jendelanya tidak terlihat | Jendela terbuka di luar layar | Buka lewat aplikasi **PCLink G4+** (memakai virtual desktop) |
| `Error initializing OpenGL! invalid enumerant` | Perbaikan OpenGL belum di-build | Langkah 2, `make … gl-legacy-fix` |
| Gauge tanpa judul dan angka | Font tidak ada | Pengganti font di langkah 2 |
| PCLink G5 tidak menemukan ECU, `ioreg` menampilkan `12B8:EC60` | ECU-nya G4/G4+ | Pakai PCLink G4+ |
| COM9 tidak ada di daftar PCLink | Port belum didaftarkan | Jalankan `scripts/setup-com-port`, lalu buka ulang PCLink |
| *Unable to connect to the ECU* | ECU belum dapat 12 V, atau bridge tidak berjalan | Cek kunci kontak; cek `~/Library/Logs/cp210x-bridge.log`, harus ada `ECU connected` |
| Log bridge: `claim interface failed` | Chip sedang dipakai program lain (misalnya bridge kedua) | `pkill -x cp210x-bridge`, lalu buka ulang PCLink |

## Menghapus

```bash
pkill -x cp210x-bridge; pkill -f ftdi-bridge
WINEPREFIX=~/.wine-pclink ~/Applications/"Wine PCLink.app"/Contents/Resources/wine/bin/wineserver -k
rm -rf ~/.wine-pclink ~/Applications/"Wine PCLink.app" ~/Applications/PCLink*.app ~/Applications/PCLink*.command
rm -rf ~/Developer/link-ecu-macos ~/Developer/link-ecu-linux-tuning ~/Downloads/link-legacy
```

## Kredit

- [hardparking/link-ecu-linux-tuning](https://github.com/hardparking/link-ecu-linux-tuning) (MIT): patch Rosetta `wow64cpu.dll`, `gl-legacy-fix`, dan `ftdi-bridge` untuk G5/G4X.
- [Gcenx/macOS_Wine_builds](https://github.com/Gcenx/macOS_Wine_builds): build Wine untuk macOS.
- Kode request CP210x mengikuti Silicon Labs AN571 dan driver `cp210x` di Linux, yang mencatat `12B8:EC60` sebagai ECU Link G4.

Lisensi: [MIT](LICENSE).
