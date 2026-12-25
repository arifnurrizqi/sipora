# SIPORA v1.1.2 — pengingat mobilisasi ESP32-C3

Durasi demo 60 detik dan pengingat saat tersisa 15 detik hanya untuk uji meja. Sesuaikan keenam timer melalui portal sesuai protokol yang disetujui sebelum penggunaan pada pasien. Nilai awal di `include/Config.h` dipakai saat belum ada pengaturan tersimpan atau saat memulihkan bawaan.

## Portal lokal

Untuk diagnosis SSID, kirim huruf kecil `w` di Serial Monitor 115200. Saat siaga, `l` memilih batas daya uji 8,5 dBm, `m` memilih 13 dBm, dan `h` memulihkan batas bawaan radio. Perubahan melalui serial tidak disimpan. Firmware uji mulai pada 8,5 dBm. Bandingkan hasil pemindaian WiFi dari jarak dekat pada posisi yang sama.

1. Build dan Upload firmware dari PlatformIO. Halaman `data/index.html` disertakan dalam firmware. Tidak perlu Upload Filesystem.
2. Kata sandi awal hotspot adalah `sipora123`. Saat pertama kali memperbarui konfigurasi versi 1, kata sandi lama diganti sekali tanpa mengubah timer. Kirim `?` melalui Serial Monitor USB 115200 untuk melihat kredensial tersimpan. Semua orang yang terhubung ke hotspot dapat mengendalikan alat.
3. Hubungkan HP ke WiFi SIPORA, pilih tetap terhubung tanpa internet, lalu buka http://192.168.4.1/ jika portal tidak muncul otomatis. Hotspot aktif selama perangkat menyala.
4. Saat siaga, buka Pengaturan. Isi durasi tahap dan sisa waktu pengingat dalam HH:MM:SS. Durasi per tahap antara 00:00:02 dan 99:59:59. Sisa pengingat minimal 00:00:01 dan harus kurang dari durasi. Pilih Demo atau salin tahap pertama bila perlu, lalu tekan Simpan. Dasbor dan total juga memakai HH:MM:SS. Matriks memakai HHhMM mulai satu jam dan MM:SS di bawahnya.
   Konfigurasi lama dimigrasikan dari NVS ke format dengan detik 32-bit. Versi sebelumnya tetap dapat membaca pengaturan terakhir dari format lamanya saat rollback.
5. Menu pengaturan hotspot sudah dihapus. Perangkat lama tetap memakai SSID dan kata sandi yang tersimpan. Pemulihan bawaan hanya mereset timer dan pengaturan perangkat. Hindari memutus daya selama sesi.
6. Di Diagnostik, sinkronkan jam dari HP dan uji matriks serta 13 trek. Hentikan uji sebelum memulai sesi. Pantau tombol, koneksi dan memori. Riwayat berisi 16 peristiwa terakhir di RAM, dengan waktu relatif sejak boot.
7. Uji mulai dari Dasbor, putuskan WiFi HP, lalu sambungkan kembali. Timer harus terus berjalan di alat. Bandingkan countdown dan tahap di kedua tampilan. Uji konfirmasi dari tombol dan web. Nyalakan ulang setelah selesai untuk memeriksa persistensi.

`src/Portal.cpp` menangani SoftAP, DNS, HTTP dan riwayat. `src/Settings.cpp` memvalidasi dan menyimpan konfigurasi. Jalankan `node test/portal.cjs` untuk simulasi JavaScript tanpa perangkat keras.

## Baterai 2 × 18650 (1S2P)

Firmware v1.1.2 menjalankan CPU di 80 MHz. Matriks mulai di kecerahan minimum dan kembali ke pengaturan pengguna sekitar 350 ms setelah portal selesai inisialisasi. Batas daya WiFi tetap 8,5 dBm. Perubahan ini mengurangi beban CPU dan membantu memisahkan lonjakan saat boot. Penyebab reset terakhir tersedia di Diagnostik atau lewat perintah `r` di Serial Monitor. Jika daya benar-benar putus, boot dapat tercatat sebagai POWER ON. Uji baterai dengan proteksi aktif. Gunakan suplai yang stabil selama OTA.

- Konfigurasi yang didokumentasikan menggunakan dua sel Li-ion 4,2 V penuh dalam **1S2P** dan satu BMS 1S dengan rating tertera 15 A. Tegangan paket tetap 4,2 V saat penuh. Gunakan paket 1S2P terproteksi dengan dua sel yang cocok dan memiliki spesifikasi jelas. Hindari sel copotan battery pack dan jangan paralelkan sel dengan tegangan berbeda. Cocokkan ambang proteksi arus BMS serta arus pengisian IP2312 dengan spesifikasi paket. [Peringatan CPSC untuk sel 18650 lepas](https://www.cpsc.gov/Newsroom/News-Releases/2021/CPSC-Issues-Consumer-Safety-Warning-Serious-Injury-or-Death-Can-Occur-if-Lithium-Ion-Battery-Cells-Are-Separated-from-Battery-Packs-and-Used-to-Power-Devices).
- Pasang R1 100 kΩ dari positif setelah sakelar dan sebelum boost ke GPIO4. Pasang R2 100 kΩ dari GPIO4 ke GND sistem (P−). Konfigurasi saat ini tanpa kapasitor divider. Jika nanti diperlukan, tambahkan 100 nF dari GPIO4 ke GND. Hindari memasukkan tegangan paket langsung ke GPIO4.
- v1.1.1 dapat diuji tanpa kapasitor tambahan. ADC1 GPIO4 dibaca setiap 50 ms. Untuk persentase di matriks dan header, firmware mengambil median 21 sampel (sekitar 1,05 detik), lalu memberi bobot 5% pada setiap median baru. Saat mulai atau berbalik arah, indikator menunggu selisih minimal dua poin kecuali untuk mencapai 0% atau 100%. Perubahan dibatasi satu poin setiap lima detik. Saat boot, setelah kalibrasi atau saat sinyal kembali valid, angka dimulai dari median pertama.
- Persentase adalah estimasi berdasarkan tegangan berbeban dan dapat tertinggal saat beban berubah cepat. Pembacaan di luar 2,0–4,4 V ditandai dengan tanda hubung. Gunakan rangkaian proteksi sel terpisah. Kalibrasi dan peringatan memakai jalur lebih cepat dengan median sembilan sampel, sehingga peringatan dapat muncul sebelum persentase turun. Utamakan peringatan baterai lemah.
- Tekan VOL+ dan VOL− bersamaan (selisih sekitar 0,1 detik atau kurang) untuk melihat persentase selama tiga detik di matriks. Lepaskan kedua tombol sebelum mengatur volume. Countdown tetap berjalan. Alarm akhir, kesalahan dan pembaruan firmware mendapat prioritas.
- Header portal menampilkan persentase. Saat tegangan tersaring ≤3,50 V selama sepuluh pembacaan median (sekitar 4,5 detik), header menunjukkan baterai lemah dan matriks menggulir LOW BATTERY paling sering sekali per menit ketika siaga atau latihan sebelum pengingat. Peringatan hilang pada ≥3,60 V. Tidak ada suara tambahan.
- Kalibrasi saat alat siaga. Masuk **Pengaturan → Pembaruan firmware → login administrator → Kalibrasi tegangan baterai**. Ukur tegangan di masukan R1 terhadap GND saat stabil, bukan di GPIO4. Masukkan nilai multimeter 2,500–4,250 V, misalnya 3,85, lalu simpan. Koreksi satu titik dibatasi ±20% dari rasio bawaan. Faktor tersimpan di NVS terpisah dan tidak dihapus oleh reset timer. Reset kalibrasi mengembalikan rasio 2:1. Kalibrasi tidak memerlukan upload firmware.
- Untuk uji meja kirim `b` ke Serial Monitor 115200. Bandingkan pembacaan dengan multimeter. Uji kombinasi tombol, volume satuan dan tekan tahan, lalu pastikan kalibrasi bertahan setelah restart. Modul utama ada di `src/Battery.cpp` dan kurva estimasi di `include/Battery.h`.

## Pembaruan firmware melalui WiFi (OTA)

### Akses dan keamanan

| Akses | Nilai |
| --- | --- |
| SSID bawaan | `SIPORA` |
| Kata sandi WiFi bawaan | `sipora123` |
| Portal | http://192.168.4.1/ |
| Kata sandi administrator OTA | `nerothecat` |

README ini memuat kredensial. Simpan proyek secara privat. Bagikan hanya paket rilis kepada operator. Gunakan hotspot di lingkungan tepercaya karena portal memakai HTTP lokal tanpa TLS. Pengguna WiFi dapat mengendalikan sesi, sedangkan update membutuhkan login administrator. Tidak ada kombinasi tombol untuk OTA.

ESP32 memeriksa kata sandi di `src/FirmwareOTA.cpp` menggunakan ringkasan SHA-256. Kata sandi administrator tidak disertakan dalam HTML. Lima kesalahan login berturut-turut memblokir percobaan selama 60 detik. Satu token acak disimpan dalam memori, berlaku selama lima menit tanpa aktivitas OTA. Login baru menggantikan sesi sebelumnya saat tidak ada unggahan. Tombol kembali menutup sesi admin. Untuk mengganti sandi, ubah `adminHash` di sumber, buat rilis baru dan perbarui catatan privat.

### Pemasangan pertama melalui USB

1. Siapkan PlatformIO, Node.js (diuji dengan Node 24) dan kabel USB data. Jalankan perintah berikut dari direktori proyek. Jika `pio` belum masuk PATH, pakai terminal PlatformIO atau `& "$HOME\.platformio\penv\Scripts\pio.exe"` di PowerShell.
2. Pastikan sesi selesai dan tidak ada audio aktif. Tutup Serial Monitor. Gunakan port USB ESP32 yang benar, misalnya COM8.

```powershell
pio run
node test/portal.cjs
node test/package.cjs
pio run -t upload --upload-port COM8
```

Firmware lama belum memiliki penerima OTA. Pemasangan versi ini melalui USB diperlukan sekali. Portal, program dan kunci publik terpasang bersama. Tidak perlu memformat flash, menghapus NVS, atau mengunggah filesystem. Nyalakan ulang perangkat, hubungkan ke WiFi dan cek versi pada kartu paling bawah tab **Pengaturan**.

### Update berikutnya dari HP

1. Salin paket `firmware/SIPORA_v1.1.2.bin` atau versi terbaru ke HP. Gunakan peramban biasa jika jendela captive portal tidak menyediakan pemilih berkas.
2. Saat alat siaga dan tidak sedang menguji audio, ketuk **Pengaturan → Pembaruan firmware**. Masukkan kata sandi administrator dan ketuk **Masuk**.
3. Periksa versi, pilih berkas `.bin`, periksa nama dan ukuran, lalu ketuk **Update firmware**. Jaga daya dan WiFi tetap stabil. Jangan tutup halaman.
4. Portal dan matriks menampilkan persentase. Alat mengunci tombol sesi dan perintah kontrol selama penulisan. Angka 100% muncul setelah validasi dan pemilihan slot boot berhasil.
5. ESP32 restart otomatis. HP mungkin perlu disambungkan kembali ke hotspot. Portal mencoba kembali ke dasbor. Periksa versi di Pengaturan, timer tersimpan, jam, suara dan tombol sebelum penggunaan.

### Pembuatan rilis dan cadangan kunci

- Ubah `SIPORA_VERSION` di `include/Version.h` setiap rilis, misalnya menjadi `1.0.1`. Jalankan Build, kemudian kedua uji Node di atas. `scripts/package.py` memanggil `scripts/sign.cjs` untuk menerbitkan `firmware/SIPORA_v1.0.1.bin` setelah image dibangun. Build versi yang sama dapat menimpa paket lama. Bila paket dihapus dan Build tidak melakukan kompilasi ulang, jalankan `node scripts/sign.cjs sign .pio/build/esp32-c3-devkitm-1/firmware.bin` hanya untuk image terbaru dari proyek ini.
- **Cadangkan `.sipora-private/ota.pem` secara aman dan terenkripsi di luar folder proyek.** Skrip membuat pasangan kunci saat build pertama. Kunci privat diabaikan Git. Jangan kirim ke HP, unggah ke repositori, atau bagikan bersama folder proyek. Pertahankan `include/OtaPublicKey.h` di sumber. Untuk pindah komputer, pulihkan kunci privat ke jalur yang sama. Jika kunci hilang, perangkat lama perlu dipasang ulang lewat USB untuk mempercayai pasangan kunci baru.
- Gunakan paket rilis khusus portal. File mentah `.pio/build/esp32-c3-devkitm-1/firmware.bin` dipakai oleh PlatformIO untuk USB. Jangan flash paket OTA langsung ke alamat flash. Jangan unggah bootloader atau tabel partisi lewat portal.
- Paket mempunyai header 96 byte berisi penanda `SIPORA-C3-V1`, panjang image dan tanda tangan ECDSA P-256 atas SHA-256 image. ESP32 menulis image ke slot pasif lalu memeriksa tanda tangan, validitas image dan target ESP32-C3 sebelum memilih slot boot. Kedua slot berukuran 1.310.720 byte masing-masing. Pertahankan layout flash yang sama untuk OTA. Versi lama yang ditandatangani kunci yang sama masih dapat dipasang.
- Pembaruan aplikasi tidak menulis microSD. Konfigurasi disimpan di NVS terpisah. Jika format Settings berubah pada versi mendatang, sediakan migrasi dan uji pemulihan terlebih dahulu.

### Gangguan dan pemulihan

- **Kartu nonaktif** — periksa koneksi, status siaga dan uji audio. Saat KONFIRMASI, sesi masih berlangsung. Setelah SELESAI, nyalakan ulang sesuai alur sesi.
- **Koneksi terputus** — setelah 30 detik tanpa potongan data, penulisan yang belum selesai dibatalkan. Sambungkan kembali dan periksa versi sebelum mencoba lagi. Slot lama tetap dipilih sampai verifikasi akhir berhasil.
- **Paket ditolak** — periksa target ESP32-C3, ukuran, kunci dan berkas dari folder `firmware`. Jangan mengedit isi berkas. Kesalahan 401 berarti akses ditolak, 409 status tidak sesuai, 422 paket gagal diverifikasi, 429 batas login, dan 500 kesalahan internal.
- **Gagal boot** — jika bootloader mendukung rollback dan image berstatus pending verification, firmware menunggu RTC, DFPlayer, DNS dan tugas server siap sebelum mengonfirmasi boot. Jika pemeriksaan gagal, perangkat meminta rollback. Ini tidak mendeteksi semua masalah setelah boot. Bila perangkat tidak pulih, gunakan USB dan proyek versi terakhir yang berfungsi. Jangan hapus flash jika ingin mempertahankan konfigurasi.
- **Uji meja OTA** — uji login salah dan benar, larangan saat sesi aktif, putus koneksi saat upload, paket rusak, update sah, restart dan persistensi. Lakukan uji pemulihan pada perangkat uji. Simulasi Node tidak membuktikan penulisan flash dan rollback fisik.

### Modul OTA

`src/FirmwareOTA.cpp` menangani login, validasi, penulisan slot dan boot. `src/Portal.cpp` meneruskan POST lokal `/ota/login`, `/ota/chunk`, `/ota/finish` dan `/ota/logout` ke loop perangkat. Browser mengirim potongan 4096 byte dalam Base64 dengan token dan offset. Navigasi pembaruan berada di `data/index.html`. `src/Screen.cpp` menampilkan progres. Tes portal memeriksa alur login dan pengiriman potongan simulasi. Tes paket membandingkan image dengan build, memeriksa HTML serta tanda tangan, lalu memastikan perubahan satu byte ditolak.

## Diagram blok dan wiring

### Diagram blok

![Diagram blok SIPORA, dari paket 1S2P dan charger hingga modul kendali](docs/diagram-blok-sipora.svg)

### Diagram wiring

![Diagram wiring SIPORA dengan terminal daya, pembagi tegangan, dan pemetaan GPIO](docs/wiring-sipora.svg)

Diagram mengasumsikan BMS **common-port** dengan terminal B+/B− untuk paket dan P+/P− untuk charger serta boost. Cocokkan label dengan modul fisik. Jika port pengisian terpisah, ikuti pinout pabrikan. Gunakan P− sebagai GND sistem dan pertahankan B− hanya di sisi paket. Jangan jembatani B− ke P−.

- Input IP2312 berasal dari USB-C 5 V. Output BAT+/BAT− terhubung ke sisi terlindung BMS. Sakelar hanya memutus jalur positif ke boost dan divider, sehingga pengisian dapat dilakukan saat beban mati. Matikan beban saat mengisi jika modul charger tidak mendukung penggunaan beban secara bersamaan. Rating pengisian hingga 3 A mengikuti konfigurasi modul dan bukan target wajib. [Datasheet IP2312](https://datasheet4u.com/pdf-down/I/P/2/IP2312-Injoinic.pdf).
- Distribusikan 5 V dari boost langsung ke pin 5V/VIN ESP32-C3 Mini, MAX7219 dan DFPlayer. DS3231 memakai 3V3, dengan pull-up I²C ke 3,3 V. Hindari memberi daya boost dan USB langsung ke ESP32 secara bersamaan kecuali skema board mendukungnya.
- Pin sinyal MAX7219 pada gambar mengikuti firmware. Jika memakai MAX7219 pada 5 V sesuai spesifikasi, gunakan buffer level 3,3 V ke 5 V seperti 74AHCT125 pada DIN, CLK, dan CS. [Datasheet MAX7219](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX7219-MAX7221.pdf).

- DS3231 SDA 8, SCL 9. MAX7219 FC16 empat modul DIN 7, CLK 6, CS 10.
- Tombol normally open ke GND bersama dengan INPUT_PULLUP. VOL+ GPIO0, VOL- GPIO1, NEXT GPIO3.
- DFPlayer TX 3,3 V ke GPIO20 (RX), DFPlayer RX melalui resistor seri 1 kΩ ke GPIO21 (TX). Jika TX modul berlevel 5 V, gunakan penurun level menuju ESP32. Hubungkan speaker hanya di antara SPK1 dan SPK2. UART 9600. Gunakan USB native untuk Serial Monitor 115200. Periksa apakah pin 20/21 juga terhubung ke konverter USB-UART sebelum memasang DFPlayer. [Panduan DFPlayer Mini](https://wiki.dfrobot.com/dfr0299/).
- Sakelar ON/OFF memutus daya. RTC yang kehilangan daya memakai waktu kompilasi. Periksa jam setelah upload.

## microSD

Letakkan 13 rekaman langsung di root microSD tanpa folder. DFPlayer memakai indeks kartu melalui `play(track)`. Urutan penyalinan dapat menentukan nomor trek meskipun nama berkas sudah benar. Uji setiap trek di Diagnostik sebelum penggunaan. Jika urutan salah, gunakan kartu kosong dan salin satu per satu dari 0001.mp3 hingga 0013.mp3 tanpa audio tambahan.

Serial Monitor mencatat waktu dari perintah putar hingga notifikasi selesai. Jika pengingat terpotong oleh beep, naikkan nilai Sisa untuk tahap terkait di Pengaturan portal. Selama pengingat, matriks menampilkan hitung mundur sampai 00:00.

| File | Isi |
| --- | --- |
| 0001.mp3 sampai 0006.mp3 | Pengumuman mulai dan instruksi dalam satu rekaman per tahap, sesuai nomor tahap |
| 0007.mp3 sampai 0011.mp3 | Pengingat tahap 1 sampai 5 |
| 0012.mp3 | Pengingat akhir rangkaian tahap 6 |
| 0013.mp3 | Beep akhir setiap tahap |

Gunakan audio lebih dari 150 ms. Batas tunggu pembuka dan pengingat 5 menit, beep 15 detik. Firmware membaca notifikasi selesai atau memeriksa status tiap 500 ms dan menunggu dua laporan berhenti setelah memutar. Jika muncul ERROR AUDIO, cek kartu, berkas, daya dan UART lalu nyalakan ulang. ERROR RTC menandakan inisialisasi RTC gagal. Kirim `t` melalui Serial Monitor untuk membaca fase, timer, trek, volume dan tombol.

## Uji meja

1. Jalankan PlatformIO Build, lalu Upload dengan board tersambung. Build juga menjalankan pemeriksaan logika di `src/Checks.cpp`.
2. Pastikan jam dan nama tahap bergantian. Tekan NEXT singkat enam kali untuk kembali ke tahap 1. Tahan 2 detik untuk memulai.
3. Pastikan timer baru berjalan setelah pembuka selesai. Uji volume dan pastikan NEXT terkunci selama latihan. Cek pengingat hanya sekali dan beep menggantikan pengingat yang masih berbunyi.
4. Tunggu KONFIRMASI, lalu tekan NEXT satu kali. Tahap berikutnya langsung memutar pembuka. Setelah beep tahap 6, pastikan SELESAI tetap tampil sampai daya dimatikan.
5. Ulangi dari tahap 6 untuk menguji pemilihan langsung. Uji juga dengan kartu dilepas saat daya mati dan pastikan sesi tidak berjalan tanpa audio.

## Modul

`main.cpp` menghubungkan modul. `Session.h` mengatur transisi dan waktu, `Buttons.h` membaca tekanan, `Audio.cpp` menangani DFPlayer, dan `Screen.cpp` mengatur RTC dan animasi matriks.
