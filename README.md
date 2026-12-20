# SIPORA — firmware uji ESP32-C3

Durasi 60 detik dan pengingat saat tersisa 15 detik di setiap tahap hanya untuk uji meja. Sesuaikan enam baris di `include/Config.h` dengan protokol yang disetujui sebelum penggunaan pada pasien. Urutan kolom adalah nama, durasi dalam detik, sisa detik ketika pengingat berbunyi, nomor pembuka, dan nomor pengingat. Maksimum 99:59.

## Koneksi

- DS3231 SDA 4, SCL 5. MAX7219 FC16 empat modul DIN 7, CLK 6, CS 10.
- Tombol normally open ke GND bersama dengan INPUT_PULLUP. VOL+ GPIO0, VOL- GPIO1, NEXT GPIO3.
- DFPlayer TX ke GPIO20 (RX), DFPlayer RX melalui resistor seri 1 kΩ ke GPIO21 (TX). Satukan GND. UART 9600. Gunakan board dengan USB native untuk Serial Monitor 115200. Periksa apakah pin 20/21 terhubung juga ke konverter USB-UART sebelum memasang DFPlayer.
- Sakelar ON/OFF memutus daya. RTC yang kehilangan daya memakai waktu kompilasi. Periksa jam setelah upload.

## microSD

Siapkan folder `/MP3` dan berkas berikut. Salin 13 rekaman ke kartu sesuai tabel. Serial Monitor mencatat waktu dari perintah putar hingga notifikasi selesai. Jika pengingat terpotong oleh beep, naikkan angka ketiga pada baris tahap terkait di `include/Config.h`. Selama pengingat, matriks menampilkan hitung mundur sampai 00:00.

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
