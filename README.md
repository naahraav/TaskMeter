# TaskMeter

Pantau suhu CPU, kecepatan jaringan, penggunaan RAM, dan kondisi baterai langsung dari taskbar Windows 11. Pilih metrik yang ingin dilihat, susun urutannya, lalu tutup jendela Settings. TaskMeter tetap berjalan di system tray.

[**Unduh TaskMeter 0.1.5 untuk Windows x64**](https://github.com/naahraav/TaskMeter/releases/download/v0.1.5/TaskMeter-0.1.5-x64.zip) · [Semua rilis](https://github.com/naahraav/TaskMeter/releases) · [Panduan lengkap](docs/panduan.md)

![Contoh taskbar dua baris dengan kecepatan jaringan, suhu CPU dan GPU, penggunaan RAM, serta ruang kosong drive](docs/taskbar.png)

## Mulai menggunakan TaskMeter

1. Ekstrak seluruh isi `TaskMeter-0.1.5-x64.zip` ke satu folder. Biarkan ketiga file EXE dan DLL di folder yang sama.
2. Jalankan **TaskMeter.exe**. Untuk membuka Settings, komputer perlu **Windows App Runtime 1.7 x64**. Jika belum terpasang, pilih **Installer (x64)** di bagian [Windows App SDK 1.7 dari Microsoft](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/downloads-archive#windows-app-sdk-17).
3. Di **Metrics**, aktifkan metrik yang dibutuhkan. Tarik pegangan titik di kiri kartu untuk mengubah urutan. Pratinjau di atas daftar akan mengikuti pilihan Anda.
4. Tutup Settings dengan tombol **X**. Klik kiri ikon TaskMeter di system tray untuk membukanya kembali. Klik kanan untuk menjeda pemantauan, membuka dashboard, atau memilih **Exit TaskMeter**.

Secara bawaan, **Lock taskbar monitor** aktif agar klik diteruskan ke Windows. Ubah opsi ini di **Layout** jika ingin membuka dashboard dengan mengeklik indikator.

![Halaman Metrics dengan pratinjau taskbar, pilihan satuan jaringan, dan sakelar metrik](docs/metrics.png)

## Metrik yang tersedia

| Metrik | Yang ditampilkan |
| --- | --- |
| Jaringan | Kecepatan unggah dan unduh dalam bit atau byte per detik |
| CPU | Persentase penggunaan dan suhu dari sensor yang tersedia |
| GPU NVIDIA | Persentase penggunaan, suhu, dan pemakaian VRAM |
| RAM | Persentase dan jumlah RAM terpakai. Home juga menampilkan total yang dapat dipakai Windows |
| Disk | Aktivitas dan ruang kosong pada drive yang dipilih |
| Baterai | Persentase, sumber daya, dan warna hijau saat pengisian aktif |
| Uptime | Lama sistem berjalan sejak terakhir dimulai |

**BAT hijau** berarti baterai sedang diisi. Saat pengisian berhenti, termasuk ketika laptop mencapai batas 80%, BAT kembali putih pada tema gelap. Tulisan **AC power** tetap muncul selama adaptor terhubung. TaskMeter hanya membaca status daya dan tidak mengatur batas pengisian.

## Sesuaikan tampilan

- **Layout** mengatur layar, posisi, jarak, serta tampilan satu atau dua baris. Jika ruang taskbar sempit, letakkan metrik terpenting di urutan awal.
- **Typography** dan **Appearance** mengatur huruf, warna, transparansi, dan kontras.
- **Notifications** menyediakan peringatan suhu tinggi, penggunaan RAM, ruang disk, dan baterai lemah.
- **System** mengatur interval pembaruan dari 0,5 hingga 10 detik dan opsi menjalankan aplikasi saat masuk Windows.

## Dukungan sensor

TaskMeter berjalan di **Windows 11 x64** dengan antarmuka berbahasa Inggris. Monitor utama dan Settings dapat dijalankan sebagai pengguna biasa. Untuk akses sensor CPU tambahan, buka **Sensors → Read CPU temperature → Enable access**. Windows akan meminta izin administrator untuk `TaskMeter.Sensors.exe`.

- Pembacaan suhu paket dan core Intel memerlukan [PawnIO](https://pawnio.eu/) yang kompatibel. TaskMeter tidak memasang driver ini.
- Beberapa laptop Acer menyediakan suhu CPU dan kecepatan kipas melalui sensor bawaan.
- TaskMeter juga dapat membaca suhu dari LibreHardwareMonitor atau OpenHardwareMonitor melalui WMI jika sudah berjalan.
- Metrik GPU memakai NVML dari driver NVIDIA. Pembacaan berkala dapat membuat GPU diskret tetap aktif. Matikan **Read NVIDIA sensors** bila tidak diperlukan.

`N/A` berarti belum ada pembacaan yang valid. Dukungan sensor bergantung pada perangkat.

<details>
<summary>Lihat contoh suhu per core dan kecepatan kipas</summary>

![Halaman Sensors dengan suhu paket Intel, sepuluh core, serta kipas CPU dan GPU](docs/sensors.png)

</details>

## Data lokal

TaskMeter menyimpan pengaturan di `%LOCALAPPDATA%\TaskMeter\settings.json`. Monitor dan Settings bertukar sampel melalui memori bersama di komputer yang sama. Data pemantauan tidak dikirim ke server.

## Build dari kode sumber

Gunakan Windows x64, PowerShell 7 dan Visual Studio 2022 dengan toolset MSVC C++ x64 v143. Build pertama mengunduh dependensi NuGet dan modul sensor. Tutup TaskMeter terlebih dahulu jika menjalankan aplikasi dari folder `bin`.

```powershell
git clone https://github.com/naahraav/TaskMeter.git
Set-Location TaskMeter
.\build.ps1
.\tools\package.ps1
```

Build menjalankan unit test dan menghasilkan aplikasi di `bin`. Skrip pengemasan membuat ZIP di `dist`. Lihat [panduan pengujian](docs/panduan.md#build-dari-kode-sumber) untuk menjalankan tes tampilan dan diagnostik secara terpisah.

Monitor menggunakan C++20, Win32, Direct2D, dan DirectWrite. Settings menggunakan WinUI 3 dan XAML. Lihat [pemberitahuan komponen pihak ketiga](THIRD-PARTY.txt) untuk dependensi dan lisensinya.
