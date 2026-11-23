# Bot Discord Ngobrol :robot:
Bot Discord multifungsi buat nemenin server tongkrongan lu. Sekarang hadir dalam dua versi: **Node.js (Discord.js)** dan **C++20 (D++ / DPP - Performa Tinggi)**!

---

## :rocket: Cara Install dan Pakai

### 1. Persiapan Awal
* Untuk versi **Node.js**: Pastiin kalian udah install **Node.js (v18+)** di perangkat kalian.
* Untuk versi **C++ (Performa Tinggi)**: Pastiin compiler C++ modern (`g++` / GCC 10+) dan `make` sudah terinstall.

### 2. Download Source Code
Kalian bisa *download* code bot ini dengan cara klik tombol hijau **Code** di atas lalu pilih **Download ZIP**, atau lewat terminal/CMD:
```bash
git clone https://github.com/sunandar3221/Bot-Server-Discord.git
cd Bot-Server-Discord-main
```

### 3. Install Dependencies & Build
* **Versi JS**:
  ```bash
  npm install
  ```
* **Versi C++**:
  ```bash
  make
  ```
  *(Library D++ beserta runtime dependensi sudah dibundel di dalam `cpp/deps` sehingga langsung dapat dikompilasi tanpa perlu install paket sistem tambahan)*

### 4. Setting Token (.env)
Buka file `.env` di folder utama bot:
```env
TOKEN=masukin_token_rahasia_bot_kalian_di_sini
CLIENT_ID=masukin_client_id_bot_kalian_di_sini
GUILD_ID=masukin_id_server_kalian (biar slash command langsung muncul seketika)
```

### 5. Menjalankan Bot
* **Versi JS**:
  ```bash
  npm start
  # atau: node index.js
  ```
* **Versi C++**:
  ```bash
  make run
  # atau: npm run start:cpp
  # atau: ./cpp/discord_bot
  ```

---

## 🛡️ Panduan Lengkap Setup Verifikasi Server (Captcha In-Discord & Web OAuth2)

Bot ini dilengkapi 2 metode verifikasi fleksibel yang dapat dinyalakan/dimatikan secara independen:
1. **Verifikasi Captcha In-Discord (Cepat, Tanpa Buka Web)**:
   - Member langsung memasukkan kode captcha di dalam Discord via modal dialog popup atau perintah `/verify <kode>`.
   - Tidak perlu membuka web browser sama sekali.
2. **Verifikasi Web OAuth2 (Anti-Alt & Anti-Raid)**:
   - Member diarahkan untuk otorisasi akun Discord via portal web resmi bot.
   - Jika dimatikan (`toggle off`), web server port 3000 **benar-benar ditutup mati total** (socket unbind & close).

Kedua metode verifikasi menggunakan role yang sama: memberikan role **Verified** (Warga) dan mencabut role **Unverified**.

---

### 1. Pengaturan Role di Server Discord
1. Buka **Server Settings** $\rightarrow$ **Roles** di Discord Anda.
2. Buat role untuk member yang telah sukses verifikasi (contoh nama: `Verified` atau `Warga`).
3. (Opsional) Buat role untuk member yang belum verifikasi (contoh nama: `Unverified`).
4. **PENTING (Role Hierarchy)**: Taruh posisi role Bot **di atas** role `Verified` dan `Unverified` dalam daftar role. Jika role bot di bawahnya, bot tidak memiliki izin untuk memberikan role.
5. Klik kanan role `Verified` $\rightarrow$ pilih **Copy Role ID** (aktifkan *Developer Mode* di pengaturan akun Discord Anda).

---

### 2. Pengaturan di Discord Developer Portal (Hanya jika pakai Web OAuth2)
1. Buka [Discord Developer Portal](https://discord.com/developers/applications) dan klik aplikasi bot Anda.
2. Pergi ke tab menu **OAuth2** $\rightarrow$ **General**.
3. Di bagian **Redirects**, klik tombol **Add Redirect**.
4. Masukkan URL callback bot Anda:
   * **Pengujian di PC/Lokal**: `http://localhost:3000/callback`
   * **Hosting VPS / Domain Publik**: `https://domain-kamu.com/callback` (atau `http://IP_VPS:3000/callback`)
5. Klik tombol hijau **Save Changes**.
6. Salin **Client ID** dan **Client Secret**.

---

### 3. Konfigurasi File `.env`
Buka file `.env` di folder utama bot dan atur parameter berikut:
```env
# ==========================================
# 🛡️ VERIFICATION SETTINGS
# ==========================================
# Toggle Verifikasi Web OAuth2 (true = Aktif, false = Nonaktif/Mati Total)
ENABLE_WEB_VERIFICATION=true

# Toggle Verifikasi Captcha In-Discord (true = Aktif, false = Nonaktif)
ENABLE_CAPTCHA_VERIFICATION=true

# Port web server (default: 3000)
PORT=3000

# Client Secret dari Developer Portal tab OAuth2
CLIENT_SECRET=masukin_client_secret_kamu_di_sini

# Redirect URI yang didaftarkan di Developer Portal tadi
REDIRECT_URI=http://localhost:3000/callback

# ID Server Discord Anda
GUILD_ID=123456789012345678

# ID Role yang diberikan setelah verifikasi sukses (Role Member / Warga)
VERIFIED_ROLE_ID=1247424846695235594

# ID Role unverified yang dicabut setelah sukses (Role Non Verified)
UNVERIFIED_ROLE_ID=1249295746935689246
```

---

### 4. Mengirim Panel Verifikasi ke Channel Server
Masuk ke channel tempat member baru verifikasi (misal `#verifikasi`), lalu jalankan:
```
/setup-verify
```
Pilihan parameter tambahan:
* `/setup-verify tipe:captcha` $\rightarrow$ Panel khusus Verifikasi Captcha In-Discord (tombol input kode langsung di Discord).
* `/setup-verify tipe:web` $\rightarrow$ Panel khusus Verifikasi Web OAuth2.
* `/setup-verify tipe:keduanya` $\rightarrow$ Panel lengkap berisi tombol Captcha dan tombol Web.
* `/setup-verify tipe:otomatis channel:#verifikasi` $\rightarrow$ Mengirim ke channel tertentu dan menyesuaikan tombol secara dinamis dengan metode yang sedang aktif.

---

### 5. Cara Menyalakan & Mematikan Verifikasi (Toggle ON / OFF)

Anda dapat menyalakan atau mematikan metode verifikasi kapan saja:

* **Cara 1: Lewat Slash Command Discord (Realtime tanpa perlu restart bot)**
  Perintah khusus Administrator:
  * **Toggle Verifikasi Web**:
    ```
    /toggle-verify metode:web status:🟢 Aktif (ON)
    /toggle-verify metode:web status:🔴 Nonaktif (OFF)
    ```
    > 💡 **Catatan**: Ketika Web Verification di-toggle `OFF`, Web Server (port 3000) **benar-benar dimatikan seketika** (socket ditutup), sehingga tidak membuka port dan tidak memakan port komputer/VPS. Ketika di-toggle `ON`, server otomatis menyala kembali.
  * **Toggle Verifikasi Captcha In-Discord**:
    ```
    /toggle-verify metode:captcha status:🟢 Aktif (ON)
    /toggle-verify metode:captcha status:🔴 Nonaktif (OFF)
    ```

* **Cara 2: Lewat File `.env` (Konfigurasi Permanen)**
  * `ENABLE_WEB_VERIFICATION=true` atau `false`
  * `ENABLE_CAPTCHA_VERIFICATION=true` atau `false`

---

### 6. Alur Verifikasi Captcha In-Discord
1. Member mengklik tombol **🧩 Verifikasi Captcha** pada panel verifikasi atau mengetik `/verify`.
2. Bot mengirim embed personal (ephemeral) yang menampilkan **Kode Captcha Acak 5 Karakter**.
3. Member mengklik tombol **📝 Ketik Kode** (akan membuka formulir Modal Dialog pop-up di Discord) atau mengetik `/verify kode:XXXXX`.
4. Jika kode benar, bot seketika memberikan role Verified/Warga, mencabut role Unverified, dan mengirim log ke channel log server.
5. Tanpa perlu browser web atau link keluar Discord!

---

## ⚡ Dokumentasi C++ Edition
Untuk detail arsitektur teknis C++, daftar seluruh 30+ slash command, event listener, dan modul C++, silakan baca [cpp/README.md](cpp/README.md).

---
Kalau ada *error* atau *bug*, feel free buat buka **Issues** di repo ini ya!
