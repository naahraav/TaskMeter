# TaskMeter

TaskMeter shows CPU and GPU temperatures, network speeds, memory usage, and battery status on the Windows 11 taskbar. Choose your readings and close Settings. TaskMeter keeps running in the system tray.

[**Latest Windows x64 release**](https://github.com/naahraav/TaskMeter/releases/latest) · [All releases](https://github.com/naahraav/TaskMeter/releases) · [User guide (Indonesian)](docs/panduan.md)

![Two rows of taskbar readings showing network speeds, CPU and GPU temperatures, RAM usage, and free disk space](docs/taskbar.png)

## Getting started

1. Extract the `TaskMeter-*-x64.zip` release archive into a single folder. Keep all three executables and the DLL together.
2. Run **TaskMeter.exe**. The Settings window requires **Windows App Runtime 1.7 x64**. If it's missing, select **Installer (x64)** under [Windows App SDK 1.7 on Microsoft's downloads page](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/downloads-archive#windows-app-sdk-17).
3. Open **Metrics** and enable the readings you want. Drag the dotted handle on the left of a card to reorder it. The preview updates as you make changes.
4. Close Settings with **X**. Left-click the tray icon for **Quick View**. Right-click it to open Settings, view the dashboard, pause monitoring, or select **Exit TaskMeter**.

**Lock taskbar monitor** is on by default, so clicks pass through the readings to Windows. Turn it off under **Layout** to open the dashboard by clicking the readings.

![The Metrics page with a live taskbar preview, network speed units, and toggles for individual readings](docs/metrics.png)

## Quick View and smart colors in 0.3.0

**Quick View** shows the last 60 seconds of CPU and GPU utilization, current temperatures, memory, upload and download speeds, free disk space and battery status. The monitor keeps recent samples in memory while the panel is closed. Gaps reflect pauses or unavailable readings. Click the gear for Settings, choose **Open dashboard** for more detail, or press **Esc** to dismiss the panel. Use **Tab** and **Enter** to navigate by keyboard.

Use **Task Manager** at the bottom of Quick View to open Windows Task Manager. The same shortcut is in the tray icon's right-click menu.

Choose **System → Tray click action** to open Quick View, Dashboard or Settings on left-click. All three remain available from the right-click menu.

![Quick View in dark mode with example readings and 60-second CPU and GPU graphs](docs/quick-view.png)

Under **Appearance → Smart colors**, select a reading and adjust its yellow, orange and red thresholds. The taskbar, preview and Quick View share these rules. Temperature and usage colors change at or above each limit. Free disk space and battery colors change at or below each limit. Battery warnings only apply while running on battery power. You can disable smart colors without changing notification settings or the green charging indicator.

## Available metrics

| Metric | What you can see |
| --- | --- |
| Network | Upload and download speeds in bits or bytes per second |
| CPU | Utilization and temperature |
| NVIDIA GPU | Utilization, temperature, and video memory usage |
| RAM | Memory in use as a percentage and in GB. The Home page also shows total usable memory |
| Disk | Activity and free space on the selected drive |
| Battery | Charge level, power source, and charging status |
| Uptime | Time since Windows started |

**BAT turns green while the battery is charging.** When charging stops, the text returns to white on dark backgrounds and dark gray on light backgrounds. This also happens when your laptop reaches a charge limit such as 80%. **AC power** (or **AC** in the vertical layout with extra details) means the adapter is connected. TaskMeter reads the charging status from Windows and leaves the laptop's charge limit unchanged.

## Adaptive layout in 0.2.0

TaskMeter follows the taskbar on your selected display. Open **Settings → Layout** and choose **Follow Windows** to see the current edge. Select **Top**, **Bottom**, **Left**, or **Right** to preview another edge and edit its settings. Changing the preview leaves the Windows taskbar in place.

- **Top and bottom** share one layout. Choose one or two rows and a preferred end of the taskbar.
- **Left and right** share a separate layout. Readings stack vertically with upright text. Choose the top or bottom end and turn on **Extra details** to include memory usage in GB, free disk space and power source when space allows. Network rates use **b** for bits per second and **B** for bytes per second.
- Adjust spacing, offsets and dividers for each layout. Set both text sizes in **Typography**.

TaskMeter looks for a free gap between Windows controls. If space runs low, it tightens spacing, drops optional details, and reduces text size before hiding lower-priority readings. Drag your most important cards to the top of **Metrics**. Readings return as space opens up. If no reading fits, you can still open TaskMeter from the tray.

![Layout settings with a live preview of eight readings stacked along the left edge](docs/adaptive-layout.png)

## Customization

- **Layout** lets you choose a display. TaskMeter falls back to the primary taskbar while the selected display is disconnected.
- **Typography** and **Appearance** control fonts, colors, transparency, and contrast.
- In **Notifications**, set alerts for high temperatures, high memory usage, low disk space, and low battery.
- **System** lets you choose a refresh interval from 0.5 to 10 seconds and start TaskMeter when you sign in to Windows.

## Hardware sensors

TaskMeter runs on **Windows 11 x64**. The monitor and Settings run with standard user permissions. For additional CPU sensor access, open **Sensors**, turn on **Read CPU temperature**, and select **Enable access**. Windows will request administrator permission for `TaskMeter.Sensors.exe`.

- Intel package and per-core temperature readings require a compatible [PawnIO](https://pawnio.eu/) installation. TaskMeter does not install the driver.
- Some Acer laptops expose CPU temperature and fan speeds through built-in sensors.
- TaskMeter can also read temperatures through WMI when LibreHardwareMonitor or OpenHardwareMonitor is running.
- GPU readings use NVML from the NVIDIA driver. Polling can keep a discrete GPU awake. Turn off **Read NVIDIA sensors** if you don't need these readings.

Sensor availability depends on your hardware. `N/A` means TaskMeter has no valid reading.

<details>
<summary>View per-core temperatures and fan speeds</summary>

![The Sensors page showing Intel CPU package temperature, ten core temperatures, and CPU and GPU fan speeds](docs/sensors.png)

</details>

## Local data and privacy

TaskMeter saves settings in `%LOCALAPPDATA%\TaskMeter\settings.json`. The monitor and Settings exchange readings through shared memory on your computer. TaskMeter does not send monitoring data to a server.

## Building from source

Use Windows x64, PowerShell 7, and Visual Studio 2022 with the MSVC v143 C++ x64 toolset. The first build downloads NuGet dependencies and the sensor module. If you're running TaskMeter from `bin`, exit it from the system tray before rebuilding.

```powershell
git clone https://github.com/naahraav/TaskMeter.git
Set-Location TaskMeter
.\build.ps1
.\tools\package.ps1
```

The build runs the unit tests and writes the application files to `bin`. The packaging script creates a ZIP archive in `dist`.

### Running additional checks

```powershell
Start-Process .\bin\TaskMeter.Settings.exe -ArgumentList '--smoke' -Wait
Start-Process .\bin\TaskMeter.exe -ArgumentList '--probe' -Wait
Get-Content .\bin\probe.txt
```

The smoke test opens each Settings page, switches between the four preview edges and checks metric reordering without saving changes. The probe writes a local report with the readings, taskbar coordinates, widget bounds and number of groups that fit on each display.

After building the tests, run `.\.build\tests.exe --render` in a Windows desktop session to check the live overlay as a simulated taskbar moves between edges. The test uses an off-screen window and leaves Explorer in place.

Run `.\.build\tests.exe --quick` to check that Quick View reuses one window, supports keyboard navigation and closes when it loses focus.

With the monitor running and Settings closed, run `.\tests\settings-instance.ps1` to verify that rapid launches open one Settings window and subsequent requests reuse it.

The monitor uses C++20, Win32, Direct2D, and DirectWrite. Settings uses WinUI 3 and XAML. See [third-party notices](THIRD-PARTY.txt) for dependency and license information.
