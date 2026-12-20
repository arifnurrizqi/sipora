# SIPORA — firmware uji ESP32-C3

Durasi demo 60 detik dan pengingat saat tersisa 15 detik hanya untuk uji meja. Sesuaikan keenam timer melalui portal sesuai protokol yang disetujui sebelum penggunaan pada pasien. Nilai awal di `include/Config.h` dipakai saat belum ada pengaturan tersimpan atau saat memulihkan bawaan.

## Portal lokal

Untuk diagnosis SSID, kirim huruf kecil `w` di Serial Monitor 115200. Saat siaga, `l` memilih batas daya uji 8,5 dBm, `m` memilih 13 dBm, dan `h` memulihkan batas bawaan radio. Perubahan melalui serial tidak disimpan. Firmware uji mulai pada 8,5 dBm. Bandingkan hasil pemindaian WiFi dari jarak dekat pada posisi yang sama.

1. Build dan Upload firmware dari PlatformIO. Halaman `data/index.html` disertakan dalam firmware. Tidak perlu Upload Filesystem.
2. Kata sandi awal hotspot adalah `sipora123`. Saat pertama kali memperbarui konfigurasi versi 1, kata sandi lama diganti sekali tanpa mengubah timer. Kirim `?` melalui Serial Monitor USB 115200 untuk melihat kredensial tersimpan. Semua orang yang terhubung ke hotspot dapat mengendalikan alat.
3. Hubungkan HP ke WiFi SIPORA, pilih tetap terhubung tanpa internet, lalu buka http://192.168.4.1/ jika portal tidak muncul otomatis. Hotspot aktif selama perangkat menyala.
4. Saat siaga, buka Pengaturan. Isi MM:SS (00:02 sampai 99:59) dan sisa waktu pengingat dalam detik (minimal 1 dan kurang dari durasi). Pilih Demo atau salin tahap pertama bila perlu. Tekan Simpan. Pengaturan tersimpan di NVS. Volume di Dasbor hanya mengatur suara saat ini.
5. Perubahan nama dan kata sandi hotspot berlaku setelah alat dinyalakan ulang. Pemulihan bawaan mempertahankan kata sandi. Hindari memutus daya selama sesi.
6. Di Diagnostik, sinkronkan jam dari HP dan uji matriks serta 13 trek. Hentikan uji sebelum memulai sesi. Pantau tombol, koneksi dan memori. Riwayat berisi 16 peristiwa terakhir di RAM, dengan waktu relatif sejak boot.
7. Uji mulai dari Dasbor, putuskan WiFi HP, lalu sambungkan kembali. Timer harus terus berjalan di alat. Bandingkan countdown dan tahap di kedua tampilan. Uji konfirmasi dari tombol dan web. Nyalakan ulang setelah selesai untuk memeriksa persistensi.

`src/Portal.cpp` menangani SoftAP, DNS, HTTP dan riwayat. `src/Settings.cpp` memvalidasi dan menyimpan konfigurasi. Jalankan `node test/portal.cjs` untuk simulasi JavaScript tanpa perangkat keras.

## Koneksi

- DS3231 SDA 4, SCL 5. MAX7219 FC16 empat modul DIN 7, CLK 6, CS 10.
- Tombol normally open ke GND bersama dengan INPUT_PULLUP. VOL+ GPIO0, VOL- GPIO1, NEXT GPIO3.
- DFPlayer TX ke GPIO20 (RX), DFPlayer RX melalui resistor seri 1 kΩ ke GPIO21 (TX). Satukan GND. UART 9600. Gunakan board dengan USB native untuk Serial Monitor 115200. Periksa apakah pin 20/21 terhubung juga ke konverter USB-UART sebelum memasang DFPlayer.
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

Gunakan audio lebih dari 150 ms. Batas tunggu pembuka dan pengingat 5 menit, beep 15 detik. DFPlayer harus mengirim notifikasi selesai via TX. Jika muncul ERROR AUDIO, cek kartu, berkas, daya dan UART lalu nyalakan ulang. ERROR RTC menandakan inisialisasi RTC gagal.

## Uji meja

1. Jalankan PlatformIO Build, lalu Upload dengan board tersambung. Build juga menjalankan pemeriksaan logika di `src/Checks.cpp`.
2. Pastikan jam dan nama tahap bergantian. Tekan NEXT singkat enam kali untuk kembali ke tahap 1. Tahan 2 detik untuk memulai.
3. Pastikan timer baru berjalan setelah pembuka selesai. Uji volume dan pastikan NEXT terkunci selama latihan. Cek pengingat hanya sekali dan beep menggantikan pengingat yang masih berbunyi.
4. Tunggu KONFIRMASI, lalu tekan NEXT satu kali. Tahap berikutnya langsung memutar pembuka. Setelah beep tahap 6, pastikan SELESAI tetap tampil sampai daya dimatikan.
5. Ulangi dari tahap 6 untuk menguji pemilihan langsung. Uji juga dengan kartu dilepas saat daya mati dan pastikan sesi tidak berjalan tanpa audio.

## Modul

`main.cpp` menghubungkan modul. `Session.h` mengatur transisi dan waktu, `Buttons.h` membaca tekanan, `Audio.cpp` menangani DFPlayer, dan `Screen.cpp` mengatur RTC dan animasi matriks.
