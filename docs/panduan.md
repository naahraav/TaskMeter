# Panduan TaskMeter 0.3.0

Monitor lokal untuk Windows 11 x64. Antarmuka memakai bahasa Inggris.

## Menjalankan

1. Jika memakai ZIP, ekstrak semua isinya ke satu folder. Simpan ketiga EXE dan DLL bootstrap bersama.
2. Buka **TaskMeter.exe**. Windows App Runtime 1.7 x64 diperlukan untuk jendela WinUI 3. Jika belum tersedia, pilih **Installer (x64)** di bagian [Windows App SDK 1.7](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/downloads-archive#windows-app-sdk-17).
3. Tutup Settings dengan tombol X untuk tetap memantau lewat taskbar dan tray. Klik kiri ikon tray untuk membuka Quick View, klik kanan untuk menu. Ikon mungkin ada di menu ikon tersembunyi.
4. **Lock taskbar monitor** aktif secara default, sehingga klik pada indikator diteruskan ke Windows. Buka **Settings → Layout** atau klik kanan ikon tray untuk mengubah Lock. Jika Lock dimatikan, klik kiri indikator membuka Home dan klik kanan membuka menu. Pilih **Exit TaskMeter** di tray untuk menghentikan monitor dan proses pendampingnya.

**Start with Windows** nonaktif secara default. Sakelar di System hanya mengubah entri TaskMeter milik pengguna saat ini di HKCU\Software\Microsoft\Windows\CurrentVersion\Run. Jika memindahkan folder, matikan fitur ini dahulu dan aktifkan kembali dari lokasi baru. Untuk menghapus aplikasi, matikan startup dan pilih Exit, lalu hapus folder hasil ekstraksi.

## Suhu CPU

Klik ikon tray, buka **Sensors**, nyalakan **Read CPU temperature**, lalu klik **Enable access**. Windows meminta persetujuan UAC untuk TaskMeter.Sensors.exe. Pastikan lokasinya di folder TaskMeter milik Anda. Monitor utama dan Settings tidak memerlukan elevasi. Menutup Settings tetap membiarkan sensor berjalan. Pilih **Exit TaskMeter** atau matikan pembacaan suhu CPU untuk menghentikan pembaca sensor. Saat **Pause monitoring** aktif, pembacaan dihentikan sementara.

**Ask for access when TaskMeter starts** nonaktif secara default. Aktifkan jika ingin Windows meminta izin setiap kali aplikasi mulai. Tanpa opsi ini, ulangi **Enable access** setelah keluar dan membuka kembali TaskMeter. TaskMeter tidak memasang driver atau layanan. Jika akses tidak diberikan, fungsi lain tetap tersedia.

- Pada Intel dengan [PawnIO](https://pawnio.eu/) yang kompatibel dan aktif, proses sensor membaca suhu paket CPU dan satu sensor untuk tiap core fisik yang mendukungnya, maksimal 64 core. Angka core mengikuti urutan topologi Windows. Angka paket memakai pembacaan tersendiri.
- Pada Acer yang kompatibel, TaskMeter dapat mengambil suhu CPU dari GetGamingSysInfo jika suhu paket tidak ada. Kecepatan kipas CPU dan GPU muncul di Sensors jika tersedia. Sensor Acer tidak dilabeli sebagai suhu paket Intel.
- Jika kedua sumber di atas tidak tersedia, aplikasi mencoba suhu core tertinggi yang terukur dan kemudian WMI LibreHardwareMonitor atau OpenHardwareMonitor jika sudah aktif. Suhu tidak diperkirakan dari beban CPU. N/A berarti tidak ada pembacaan yang valid.
- Sampel dari helper diperbarui sekitar satu detik sekali. Monitor mengambil sampel terbaru sesuai **Refresh interval**. Pembacaan helper yang berumur lebih dari 4,5 detik diabaikan pada pengambilan berikutnya.

## Pengaturan

- **Home** diperbarui saat monitor mengirim sampel baru dan menampilkan grafik hingga 60 sampel selama Settings terbuka.
- **Memory** menampilkan RAM fisik terpakai dibandingkan total yang bisa dipakai Windows. Misalnya, dari RAM 16 GB dengan 296 MB dicadangkan untuk perangkat keras, Windows bisa memakai sekitar 15,7 GB. Persentase dihitung sebelum angka GB dibulatkan. Waktu pengambilan sampel bisa berbeda dari Task Manager.
- **Disk activity and free space** menampilkan aktivitas dan ruang kosong drive yang dipilih. Home juga menampilkan kapasitasnya. TaskMeter memakai format ukuran Windows seperti File Explorer. Batas peringatan diperiksa dalam byte.
- **Battery** menampilkan BAT dan persentase berwarna hijau saat Windows melaporkan baterai sedang diisi. Setelah penuh atau pengisian berhenti pada batas laptop (misalnya 80%), teks kembali putih pada latar gelap atau gelap pada latar terang. AC power berarti adaptor terhubung. TaskMeter tidak mengubah batas pengisian.
- **Metrics** mengatur tampilan dan urutan 10 jenis pembacaan. Tarik pegangan titik di kiri kartu untuk mengubah urutan. Tahan di tepi atas atau bawah daftar saat menyeret untuk menggulir. Lepaskan di dalam daftar untuk menyimpan, atau di luar daftar untuk membatalkan. Anda juga bisa membuka kartu dan memakai panah naik dan turun. Pilih bit atau byte per detik di Network speed. Pilih drive lokal di Disk.
- **Layout** mengikuti posisi taskbar pada layar pilihan. **Follow Windows** menampilkan posisi saat ini. Pilih **Top**, **Bottom**, **Left** atau **Right** untuk melihat pratinjau dan mengedit pengaturan tanpa memindahkan taskbar Windows. Jika layar terputus, TaskMeter beralih ke layar utama.
- **Horizontal taskbar** berlaku untuk sisi atas dan bawah. Pilih satu atau dua baris, lalu atur posisi kiri atau kanan. **Vertical taskbar** berlaku untuk sisi kiri dan kanan. Angka ditumpuk dengan teks tetap tegak. Pilih posisi atas atau bawah. **Extra details** menambahkan pemakaian memori dalam GB, ruang kosong drive dan sumber daya saat ada ruang. Satuan jaringan disingkat menjadi **b** untuk bit per detik dan **B** untuk byte per detik.
- Jarak, garis pemisah, offset dan ukuran huruf disimpan terpisah untuk kedua orientasi. Jika ruang terbatas, TaskMeter mengutamakan metrik teratas di **Metrics**. Metrik lainnya muncul kembali saat ruang bertambah.
- **Typography** dan **Appearance** mengatur huruf, tema, palet, transparansi dan kontras. Pratinjau memakai data lokal dengan ilustrasi latar bawaan. Ukuran akhir mengikuti DPI dan ruang taskbar.
- **Sensors** mengatur akses serta menampilkan sumber suhu CPU, detail core, kipas yang didukung dan GPU.
- Suhu, penggunaan dan VRAM GPU berasal dari GPU NVIDIA pertama melalui NVML dari driver yang terpasang. Pembacaan ini bisa membuat GPU diskret tetap aktif. Matikan Read NVIDIA sensors untuk menghentikannya. GPU Intel/AMD belum didukung.
- **Notifications** menyediakan batas suhu CPU/GPU, pemakaian RAM, ruang kosong dan baterai. Peringatan nonaktif secara default. Windows dapat membatasi notifikasi. Jeda antarperingatan sejenis minimal 5 menit.
- **System** mengatur refresh, startup dan reset. **About** membuka folder pengaturan. Perubahan disimpan otomatis di %LOCALAPPDATA%\TaskMeter\settings.json. Tidak ada pengiriman data atau riwayat aktivitas ke server.

## Quick View dan warna otomatis

Klik kiri ikon TaskMeter untuk melihat grafik penggunaan CPU dan GPU selama 60 detik terakhir, suhu, RAM, jaringan, ruang kosong drive dan baterai. Data grafik tersimpan sementara di memori. Garis terputus saat pemantauan dijeda atau data tidak tersedia. Tekan **Esc** atau klik di luar panel untuk menutupnya. Gunakan tombol roda gigi untuk membuka Settings atau **Open dashboard** untuk melihat detail.

Klik **Task Manager** di bagian bawah Quick View untuk membuka Task Manager bawaan Windows. Pintasan yang sama juga tersedia di menu klik kanan ikon tray.

Di **System → Tray click action**, pilih **Quick View**, **Dashboard** atau **Settings**. Ketiganya tetap tersedia lewat klik kanan.

Di **Appearance → Smart colors**, pilih metrik dan atur ambang kuning, oranye serta merah. Warna suhu dan penggunaan berubah saat nilai mencapai atau melewati batas. Ruang kosong drive dan baterai menggunakan batas bawah. Peringatan warna baterai hanya berlaku saat laptop memakai daya baterai. Mengubah warna tidak memengaruhi pengaturan notifikasi.

## Cara kerja

TaskMeter.exe memakai C++20, Win32, Direct2D dan DirectWrite. Widget merupakan jendela anak transparan pada taskbar yang dipilih. Widget mengikuti taskbar ketika Start dibuka atau fokus berpindah. Jika Windows menyembunyikan taskbar, misalnya saat aplikasi memakai layar penuh, widget juga ikut tersembunyi. Bila taskbar menolak jendela anak, TaskMeter memakai jendela terpisah dan memeriksa apakah aplikasi layar penuh menutupi area taskbar.

TaskMeter membaca batas tombol lewat UI Automation. Jika Explorer sementara tidak melaporkan posisi tombol, TaskMeter memakai posisi terakhir hingga enam detik selama lokasi taskbar dan DPI tetap sama. Jika ruang sempit, aplikasi memperkecil jarak, menurunkan ukuran huruf, lalu membatasi jumlah kelompok yang tampil. Ikon tray tetap dapat dipakai.

TaskMeter.Settings.exe memakai WinUI 3 dan XAML pada proses terpisah. Proses membaca sampel terkini dari shared memory yang dilindungi mutex. Perubahan konfigurasi memicu pesan lokal ke monitor. CPU dihitung dari selisih GetSystemTimes, RAM dari GlobalMemoryStatusEx, jaringan dari selisih oktet adaptor fisik aktif, aktivitas drive dari LogicalDisk % Idle Time, kapasitas dari GetDiskFreeSpaceEx dan baterai dari GetSystemPowerStatus. Angka kapasitas menggunakan basis 1024. Metrik berbasis selisih membutuhkan dua sampel.

## Build dari kode sumber

Gunakan Windows x64, PowerShell 7, Visual Studio 2022 dengan komponen MSVC C++ x64 v143 atau toolset lokal yang ada di .build/Contents/VC/Tools/MSVC. Folder .build lokal tidak disertakan dalam ZIP aplikasi. Build pertama mengambil paket NuGet yang versinya dikunci dalam tools/restore.ps1 untuk Windows SDK, Windows App SDK, C++/WinRT, metadata WebView2 dan nlohmann JSON. WebView2 hanya metadata saat kompilasi. Tidak ada browser di aplikasi.

Keluar lewat tray sebelum menimpa executable. Dari root proyek jalankan:

~~~powershell
.\build.ps1
.\tools\package.ps1
.\bin\TaskMeter.exe
~~~

Untuk membangun satu komponen, jalankan `.\build.ps1 monitor`, `.\build.ps1 settings`, `.\build.ps1 sensors` atau `.\build.ps1 test`. tools/thermal-assets.ps1 memverifikasi SHA-256 arsip PawnIO.Modules 0.2.12, mengekstrak modul IntelMSR.bin untuk resource pembaca dan menyertakan sumber serta lisensi pada paket. Build sensor tidak memerlukan akses administrator. Unit test mencakup decoding suhu, data kedaluwarsa, komunikasi antarproses, format, pengelompokan, batas konfigurasi dan penempatan. Untuk menguji tampilan dan pengambilan sampel, jalankan perintah berikut.

~~~powershell
Start-Process .\bin\TaskMeter.Settings.exe -ArgumentList '--smoke' -Wait
Start-Process .\bin\TaskMeter.exe -ArgumentList '--probe' -Wait
Get-Content .\bin\probe.txt
~~~

Smoke test membuka dan menutup semua halaman tanpa menulis pengaturan. Probe mengambil dua sampel sensor tanpa elevasi dan merekam ringkasan lokal beserta koordinat taskbar ke probe.txt. Probe mandiri tidak memakai sesi sensor milik proses lain. Lihat Sensors pada aplikasi aktif untuk menguji suhu Intel. File diagnostik tidak disertakan dalam ZIP.
