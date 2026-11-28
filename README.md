# 🤖 Discord Bot C++ Edition (High Performance)

Implementasi ulang bot Discord dari **Node.js (Discord.js)** ke **C++20** menggunakan library **D++ (DPP)** untuk performa tinggi, efisiensi memori maksimal, dan latensi ultra-rendah.

---

## ⚡ Fitur Utama (C++)

1. **Performa Tinggi & Hemat Memori**:
   - Berjalan sebagai native binary hasil kompilasi C++20.
   - Menggunakan asynchronous event-loop dari **D++ (DPP)**.
   - Konsumsi RAM jauh lebih hemat dibanding runtime Node.js / V8.

2. **Perintah Slash Command (/ Perintah)**:
   - **Utilitas**:
     - `/ping`: Cek latensi WebSocket & REST API Discord.
     - `/say <teks>`: Mengulangi pesan pengguna.
     - `/avatar [target]`: Menampilkan avatar pengguna dalam embed.
     - `/bot`: Status informasi arsitektur bot C++.
     - `/serverinfo`: Informasi statistik server Discord.
     - `/userinfo [target]`: Informasi profil pengguna dan tanggal bergabung.
     - `/coinflip`: Lempar koin (Angka / Gambar).
     - `/dadu [sisi]`: Lempar dadu (D2 - D100).
     - `/help`: Daftar bantuan lengkap perintah bot.
   - **Moderasi**:
     - `/clear <jumlah>`: Hapus massal pesan 1 - 100 dengan izin *Manage Messages*.
     - `/kick <target>`: Kick member dari server (*Kick Members*).
     - `/ban <target>`: Ban member dari server (*Ban Members*).
     - `/jail <target> <durasi> <alasan>`: Mencabut role, memasang role penjara, mencatat di database, dan mengaktifkan timer rilis otomatis.
     - `/unjail <target>`: Membebaskan member dari penjara dan mengembalikan role aslinya.
     - `/warn tambah|lihat|hapus`: Sistem pencatatan peringatan (warning) member.
   - **Sistem Verifikasi (In-Discord Captcha & Web OAuth2)**:
     - `/setup-verify [channel] [tipe]`: Mengirim panel verifikasi ke channel Discord dengan opsi tipe `otomatis`, `captcha`, `web`, atau `keduanya` (*Administrator Only*).
     - `/toggle-verify <metode> <status>`: Menyalakan atau mematikan sistem verifikasi `web` atau `captcha` secara realtime (*Administrator Only*). Saat verifikasi web dimatikan, web server port 3000 benar-benar ditutup dan mati total (socket unbind & close).
     - `/verify [kode]`: Memulai verifikasi captcha langsung di Discord atau memasukkan kode verifikasi 5 karakter tanpa perlu membuka web browser.
   - **Ekonomi & Kasino**:
     - `/eco balance [user]`: Cek saldo dompet, bank, dan total kekayaan.
     - `/eco daily`: Klaim reward harian (Cooldown 24 jam).
     - `/eco work`: Bekerja dan dapat gaji acak (Cooldown 1 jam).
     - `/eco deposit <jumlah>`: Simpan uang dompet ke bank.
     - `/eco withdraw <jumlah>`: Tarik uang dari bank ke dompet.
     - `/eco transfer <target> <jumlah>`: Transfer saldo ke teman.
     - `/eco leaderboard`: Peringkat member terkaya di server.
     - `/judi coinflip`: Taruhan tebak koin (Menang 2x).
     - `/judi slots`: Taruhan mesin slot dengan berbagai multiplier hadiah.
     - `/shop`: Daftar item toko eksklusif server.
   - **Game Interaktif**:
     - `/suit <pilihan>`: Batu Gunting Kertas melawan bot.
     - `/tebak_angka <tebakan>`: Tebak angka rahasia 1 - 10.
     - `/math_quiz`: Kuis hitung cepat dengan jawaban terselubung spoiler.
     - `/slotmachine`: Mini game putar slot kasual.
     - `/minesweeper`: Generator grid Minesweeper 6x6 interaktif dengan spoiler Discord.
     - `/tod`: Truth or Dare dengan tombol interaktif Discord UI.
     - `/russian`: Simulator Russian Roulette dengan silinder revolver acak.

3. **Event Listener Otomatis**:
   - **Auto-Moderasi Kata Kasar (`kasar`)**:
     - Normalisasi teks leet-speak (`4` -> `a`, `3` -> `e`, `@` -> `a`, dll.) dan pembersihan karakter non-alfabet.
     - Deteksi otomatis kata-kata kasar/makian.
     - Penghapusan pesan otomatis dan peringatan di chat.
   - **Respon Sapaan Ramah (`botbaik`)**:
     - Mendeteksi sapaan bahasa Indonesia (`halo`, `hai`, `pagi`, `assalamualaikum`, dll.) dan bahasa Inggris (`hello`, `hi`, `morning`, dll.).
     - Otomatis memberi reaction lambaian tangan 👋 dan membalas dengan kalimat ramah.
   - **Channel Counting (`counting_otak`)**:
     - Validasi urutan angka di channel khusus counting.
     - Anti-maruk (mencegah member yang sama menghitung 2x berturut-turut).
     - Otomatis reset ke 0 dan react 🤡 / 💀 jika terjadi kesalahan.
     - React ✅ jika angka benar.
   - **Sistem Leveling Chat (`event_level`)**:
     - Cooldown 60 detik per pengguna untuk mencegah spam XP.
     - Mendapat 10 - 25 XP per pesan yang lolos cooldown.
     - Pengumuman naik level otomatis dengan embed perayaan (`level * 200 XP`).
   - **Auto-Role Member Baru (`Auto_Role`)**:
     - Memberikan role otomatis saat member bergabung.
     - Mencegah bypass penjara (jika user sedang berstatus napi di `jail.json`, role normal tidak diberikan).
   - **Auto-Unjail Background Worker**:
     - Timer internal C++ yang memeriksa masa tahanan napi setiap 15 detik dan otomatis membebaskan user jika waktunya telah habis.

4. **Web Server OAuth2 (Embedded C++)**:
   - Web server bawaan C++ ringan di port 3000 (dapat diubah via `.env`).
   - Landing page modern dengan CSS gradient.
   - Terintegrasi dengan status toggle verifikasi (menampilkan indikator status 🟢 Aktif / 🔴 Nonaktif).
   - Endpoint `/callback` untuk proses integrasi otentikasi.

---

## 🛡️ Panduan Setup & Toggle Verifikasi (In-Discord Captcha & Web)

Bot C++ mendukung 2 metode verifikasi:
1. **Captcha In-Discord (Tanpa Buka Web)**:
   - Member menekan tombol **🧩 Verifikasi Captcha** pada panel verifikasi atau mengetik `/verify`.
   - Bot menampilkan kode acak 5 karakter secara ephemeral. Member menekan **📝 Ketik Kode** (Modal Dialog pop-up) atau mengetik `/verify kode:XXXXX`.
   - Role Verified langsung diberikan dan role Unverified dicabut.
2. **Web OAuth2**:
   - Member diarahkan ke web portal via link OAuth2 browser.
   - Saat dimatikan via toggle atau `.env`, port web server (3000) ditutup total.

Kedua metode menggunakan pengaturan role yang sama (`VERIFIED_ROLE_ID` dan `UNVERIFIED_ROLE_ID`).

### 1. Persiapan Role Server
1. Buat role `Verified` (misal untuk member yang sudah lolos verifikasi).
2. (Opsional) Buat role `Unverified`.
3. **Penting**: Pastikan urutan Role Bot berada **di atas** role `Verified` / `Unverified` di pengaturan server Discord (Server Settings $\rightarrow$ Roles).

### 2. Persiapan Discord Developer Portal (Khusus Web OAuth2)
1. Buka [Discord Developer Portal](https://discord.com/developers/applications) $\rightarrow$ pilih aplikasi bot Anda.
2. Buka tab **OAuth2** $\rightarrow$ **General**.
3. Di bagian **Redirects**, klik **Add Redirect** dan isi:
   - Lokal: `http://localhost:3000/callback`
   - Hosting / VPS: `https://domain-kamu.com/callback` (atau IP publik server Anda)
4. Simpan perubahan (*Save Changes*).
5. Salin **Client ID** dan **Client Secret**.

### 3. Konfigurasi `.env`
Pastikan variabel berikut terisi di file `.env`:
```env
ENABLE_WEB_VERIFICATION=true
ENABLE_CAPTCHA_VERIFICATION=true
PORT=3000
CLIENT_ID=client_id_kamu
CLIENT_SECRET=client_secret_kamu
REDIRECT_URI=http://localhost:3000/callback
GUILD_ID=id_server_kamu
VERIFIED_ROLE_ID=id_role_verified
UNVERIFIED_ROLE_ID=id_role_unverified
```

### 4. Kirim Panel ke Channel
Jalankan perintah berikut di channel Discord:
```
/setup-verify
```
Opsi lanjutan:
```
/setup-verify tipe:captcha channel:#verifikasi
/setup-verify tipe:web channel:#verifikasi
/setup-verify tipe:keduanya channel:#verifikasi
```

### 5. Cara Menyalakan / Mematikan Verifikasi (Toggle)
* **Via Slash Command (Realtime tanpa restart)**:
  - Verifikasi Web:
    - `/toggle-verify metode:web status:🟢 Aktif (ON)`
    - `/toggle-verify metode:web status:🔴 Nonaktif (OFF)` *(Server HTTP port 3000 seketika dimatikan total)*
  - Verifikasi Captcha:
    - `/toggle-verify metode:captcha status:🟢 Aktif (ON)`
    - `/toggle-verify metode:captcha status:🔴 Nonaktif (OFF)`
  *(Status langsung tersimpan di `settings.json`)*
* **Via File `.env` (Startup)**:
  - `ENABLE_WEB_VERIFICATION=true` atau `false`
  - `ENABLE_CAPTCHA_VERIFICATION=true` atau `false`

---

## 📁 Struktur Direktori C++

```
cpp/
├── CMakeLists.txt              # Konfigurasi build CMake standar
├── Makefile                    # Makefile siap pakai (g++ / make)
├── README.md                   # Dokumentasi lengkap bot C++
├── deps/                       # Pustaka D++ (DPP) & dependensi yang dibundel
│   ├── include/dpp/            # Header C++ library DPP
│   └── lib/                    # Shared library (libdpp.so, OpenSSL 3 runtime)
├── include/
│   ├── config.hpp              # Loader konfigurasi .env & helper OAuth2 URL
│   ├── database.hpp            # Wrapper database JSON thread-safe & settings
│   ├── commands/
│   │   ├── utility_commands.hpp
│   │   ├── moderation_commands.hpp
│   │   ├── economy_commands.hpp
│   │   ├── game_commands.hpp
│   │   └── verification_commands.hpp
│   ├── events/
│   │   ├── message_events.hpp
│   │   ├── guild_events.hpp
│   │   └── interaction_events.hpp
│   └── web/
│       └── oauth_server.hpp
└── src/
    ├── main.cpp                # Titik masuk utama program bot
    ├── config.cpp              # Implementasi parsing .env & URL encoding
    ├── database.cpp            # I/O JSON economy, levels, jail, counting, settings
    ├── commands/
    │   ├── utility_commands.cpp
    │   ├── moderation_commands.cpp
    │   ├── economy_commands.cpp
    │   ├── game_commands.cpp
    │   └── verification_commands.cpp
    ├── events/
    │   ├── message_events.cpp
    │   ├── guild_events.cpp
    │   └── interaction_events.cpp
    └── web/
        └── oauth_server.cpp
```

---

## 🛠️ Cara Kompilasi dan Menjalankan

### 1. Kompilasi
```bash
cd cpp
make
```

### 2. Menjalankan Bot
```bash
./discord_bot
```
Executable ini sudah dikonfigurasi dengan rpath portable (`$ORIGIN/deps/lib`), sehingga dapat langsung dijalankan tanpa perlu setup `LD_LIBRARY_PATH`.

---

## 🔀 Pilih Versi Node.js atau C++?

Selain versi **C++20** di repositori ini, tersedia juga versi **Node.js (Discord.js)** di repositori terpisah:
👉 **[sunandar3221/Bot-Server-Discord (Versi Node.js)](https://github.com/sunandar3221/Bot-Server-Discord)**

### Perbandingan Kelebihan & Kekurangan

| Aspek | ⚡ Versi C++20 (Repo Ini) | 🟨 Versi Node.js (`Bot-Server-Discord`) |
| :--- | :--- | :--- |
| **Performa & RAM** | Sangat ringan (native binary), konsumsi RAM jauh lebih kecil, cocok untuk VPS spesifikasi rendah. | Lebih boros RAM karena berjalan di atas runtime Node.js / V8. |
| **Latensi** | Ultra-rendah (native event-loop D++). | Sedikit lebih tinggi dibanding native C++, namun tetap responsif. |
| **Kelengkapan Fitur** | Fokus pada core fitur server (Utilitas, Moderasi, Jail, Ekonomi, Game, Leveling, Counting, Captcha & Web OAuth2). | Lebih lengkap untuk fitur tambahan berbasis ekosistem npm (seperti AI chat, YouTube downloader, TTS, Modmail, Ticket, dll.). |
| **Kemudahan Modifikasi** | Perlu pemahaman C++20 dan kompilasi ulang (`make`) setiap kali ada perubahan kode. | Mudah diedit dan dijalankan langsung (`node index.js`) tanpa proses compile. |
| **Setup & Dependensi** | Sudah dibantu `Makefile` pintar yang otomatis mengecek & mengunduh library **D++ (DPP)** di Linux/WSL. | Cukup `npm install` dan bisa langsung jalan lintas OS (Windows/Linux/macOS) tanpa compiler. |

### 💡 Rekomendasi
- **Pilih Versi C++ (`bot-discord-cpp`)** jika kamu ingin bot berjalan **super ringan, hemat RAM, stabil 24/7 di VPS/container Linux spesifikasi kecil**, dan hanya membutuhkan fitur inti moderasi, ekonomi, game, serta verifikasi.
- **Pilih Versi Node.js (`Bot-Server-Discord`)** jika kamu ingin **langsung pakai tanpa compile**, mudah memodifikasi kode dengan JavaScript, atau membutuhkan fitur ekstra dari ekosistem npm (seperti AI, unduh media, TTS, dan lainnya).

---

## 📄 Lisensi
Proyek ini dilisensikan di bawah **GNU Affero General Public License v3.0 (AGPL-3.0)**. Lihat file [LICENSE](LICENSE) untuk detail lengkapnya.
