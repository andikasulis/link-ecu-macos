# Memasang Homebrew (Apple Silicon dan Intel)

🇬🇧 **[Read in English →](homebrew.md)**

Installer PCLink memakai [Homebrew](https://brew.sh) untuk mengambil beberapa alat open-source kecil: `cabextract`, `libusb`, `pkg-config`, dan `libftdi` kalau Anda memakai `--with-g5`. Homebrew cukup dipasang sekali. Halaman ini menjelaskan langkahnya untuk kedua jenis Mac.

## 1. Mac saya jenis apa?

Klik menu Apple  → **About This Mac** (Tentang Mac Ini):

- **Chip: Apple M1 / M2 / M3 / M4 …** → **Apple Silicon**
- **Processor: … Intel …** → **Intel**

## 2. Apakah Homebrew sudah terpasang?

Buka **Terminal** (⌘ Space, ketik `Terminal`, Return), lalu jalankan:

```bash
brew --version
```

Kalau keluar tulisan `Homebrew` dan nomor versinya, Homebrew sudah terpasang. Kembali ke [Instal cepat](../README.id.md#instal-cepat).

Kalau keluar `command not found` di Mac Apple Silicon, bisa jadi Homebrew sudah terpasang tetapi belum ada di PATH. Cek dengan `/opt/homebrew/bin/brew --version`. Kalau perintah itu jalan, cukup kerjakan [langkah 5](#5-khusus-apple-silicon-tambahkan-homebrew-ke-path).

## 3. Pasang Command Line Tools

```bash
xcode-select --install
```

Akan muncul jendela. Klik **Install** dan tunggu sampai selesai (5–15 menit). Kalau muncul pesan bahwa tools sudah terpasang, tidak apa-apa.

Mac Intel tidak bisa memasang apa pun dari Homebrew tanpa tools ini. Mac Apple Silicon juga tetap membutuhkannya untuk installer PCLink.

## 4. Pasang Homebrew

Perintahnya sama untuk kedua jenis Mac:

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
```

- Anda akan diminta **password login Mac**. Tidak ada yang muncul di layar saat mengetik, dan itu normal. Tekan Return.
- Installer menampilkan apa saja yang akan dilakukan, lalu meminta Anda menekan **Return** untuk lanjut.
- Prosesnya beberapa menit. Di akhir muncul **Installation successful!** dan bagian **Next steps**.

Akun Mac Anda harus berstatus administrator (System Settings → Users & Groups).

**Alternatif untuk Apple Silicon:** kalau tidak mau memakai Terminal untuk langkah ini, unduh `Homebrew-….pkg` dari [rilis terbaru Homebrew](https://github.com/Homebrew/brew/releases/latest), lalu klik dua kali. Cara ini butuh macOS 15 (Sequoia) atau lebih baru dan tidak bisa dipakai di Mac Intel. Setelah itu, langkah 5 tetap harus dikerjakan.

## 5. Khusus Apple Silicon: tambahkan Homebrew ke PATH

Di Apple Silicon, Homebrew ada di `/opt/homebrew`, folder yang tidak dicari Terminal secara default. Jalankan dua baris ini sekali saja:

```bash
echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
```

```bash
eval "$(/opt/homebrew/bin/brew shellenv)"
```

**Intel:** lewati langkah ini. Homebrew ada di `/usr/local`, yang sudah ada di PATH.

## 6. Cek hasilnya

Buka jendela Terminal **baru**, lalu jalankan:

```bash
brew --version
```

Versi Homebrew akan tampil. Sekarang jalankan installer PCLink dari bagian [Instal cepat](../README.id.md#instal-cepat).

## Ringkasan

| | Apple Silicon | Intel |
|---|---|---|
| Lokasi Homebrew | `/opt/homebrew` | `/usr/local` |
| Langkah 5 (PATH) | perlu | tidak perlu |
| Installer `.pkg` | ada (macOS 15+) | tidak ada |
| macOS tertua yang bisa menjalankan Homebrew | 11 (Big Sur); disarankan 15+ | 11 (Big Sur) |
| Dukungan Homebrew | didukung penuh (macOS 15 ke atas) | "Tier 3": jalan, tetapi tidak didukung resmi |

## Catatan untuk Mac Intel

macOS terakhir untuk Intel adalah macOS 26 (Tahoe), dan Homebrew sedang mengakhiri dukungan Intel ([Support Tiers](https://docs.brew.sh/Support-Tiers)):

- **macOS 10.15 (Catalina) ke bawah tidak bisa menjalankan Homebrew.** Anda butuh macOS 11 (Big Sur) atau lebih baru. Installer PCLink mengecek ini.
- Homebrew tidak lagi membuat paket siap pakai ("bottle") untuk Intel, jadi sebagian alat di-compile di Mac Anda. Hasilnya lebih lambat, tetapi tetap jalan. Instalasi G4/G4+ hanya butuh alat kecil dan selesai dalam hitungan menit. `--with-g5` di macOS 15 bisa butuh tambahan sekitar satu jam.
- Homebrew berencana **berhenti berjalan di Mac Intel pada atau setelah September 2027**. Setelah itu, installer PCLink mungkin tidak bisa lagi mengambil alat-alatnya dari Homebrew. Kalau Anda memakai Mac Intel, pasang dari sekarang.

## Kalau ada masalah

- **`brew: command not found` setelah instalasi.** Apple Silicon: kerjakan langkah 5, lalu buka jendela Terminal baru. Intel: buka jendela Terminal baru.
- **"Need sudo access" / "not an administrator".** Masuk dengan akun administrator, atau minta pengelola Mac menjadikan akun Anda administrator.
- **Installer berhenti karena masalah akses file.** Homebrew harus berada di disk internal. Homebrew menolak drive eksternal atau folder terlindung seperti Desktop, Documents, atau Downloads.
- **Unduhan sangat lambat atau gagal.** Cek koneksi internet, lalu jalankan perintahnya lagi. Aman dijalankan ulang.
- **Masalah lain.** Jalankan `brew doctor`. Perintah ini menjelaskan sebagian besar masalah beserta cara memperbaikinya.

Sumber: [dokumentasi instalasi Homebrew](https://docs.brew.sh/Installation).
