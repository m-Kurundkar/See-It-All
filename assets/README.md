# Capturing Screenshots & Demo GIF

All visual assets referenced by the root `README.md` live in this directory:

- `assets/demo.gif`
- `assets/dashboard.png`
- `assets/disk-analysis.png`
- `assets/process-tree.png`
- `assets/compare.png`

---

## Prerequisites

- Built and deployed `SeeItAllApp.exe` (e.g., `.\build\dist\bin\SeeItAllApp.exe`)
- [`ffmpeg`](https://ffmpeg.org/) on `PATH` (`winget install Gyan.FFmpeg`)
- Optional GUI recorder: [ScreenToGif](https://www.screentogif.com/) (`winget install NickeManarin.ScreenToGif`)

---

## 1. Launch `SeeItAllApp.exe` on a Sample Workload

Start `SeeItAllApp.exe` alongside an active workload (for example, a build or browser session) so live charts, correlation events, and process subtrees populate:

```powershell
Start-Process -FilePath ".\build\dist\bin\SeeItAllApp.exe"
```

1. In the **Controls** toolbar, select a multi-process application from the `Process:` dropdown.
2. Check **Detect Duplicates (SHA-256)** if you want duplicate groups populated, then click **Analyze Disk** (or **Scan Folder...**).
3. Wait a few seconds for the 1000 ms `QCustomPlot` time-series charts and Correlation Events to accumulate data.

---

## 2. Capture Individual Tab Screenshots (PowerShell)

Focus the `See-It-All` window, switch to each tab (**Dashboard**, **Disk Analysis**, **Process Tree**, **Compare**), and run the helper below to capture the exact window client/frame into `assets/*.png`:

```powershell
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

Add-Type @"
using System;
using System.Runtime.InteropServices;
public struct RECT { public int Left, Top, Right, Bottom; }
public static class Win32Capture {
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
}
"@

function Save-SeeItAllWindow {
    param([Parameter(Mandatory)][string]$OutFile)
    $proc = Get-Process -Name "SeeItAllApp" -ErrorAction Stop | Select-Object -First 1
    [Win32Capture]::SetForegroundWindow($proc.MainWindowHandle) | Out-Null
    Start-Sleep -Milliseconds 300

    $rect = New-Object RECT
    [Win32Capture]::GetWindowRect($proc.MainWindowHandle, [ref]$rect) | Out-Null
    $width  = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top

    $bmp = New-Object System.Drawing.Bitmap($width, $height)
    $gfx = [System.Drawing.Graphics]::FromImage($bmp)
    $gfx.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bmp.Size)
    $bmp.Save($OutFile, [System.Drawing.Imaging.ImageFormat]::Png)
    $gfx.Dispose()
    $bmp.Dispose()
    Write-Host "Saved $OutFile (${width}x${height})"
}

# Switch to each tab in the UI, then run:
# Save-SeeItAllWindow "assets\dashboard.png"
# Save-SeeItAllWindow "assets\disk-analysis.png"
# Save-SeeItAllWindow "assets\process-tree.png"
# Save-SeeItAllWindow "assets\compare.png"
```

---

## 3. Record `assets/demo.gif` (`ffmpeg` gdigrab)

Capture a 12-second walkthrough switching across **Dashboard**, **Disk Analysis**, **Process Tree**, and **Compare** directly from the `See-It-All` window title using `ffmpeg` two-pass palette generation:

```powershell
# Record 12s of the See-It-All window at 15 fps
ffmpeg -y -f gdigrab -framerate 15 -t 12 -i title="See-It-All: Process and Disk Resource Analyzer" `
  -vf "scale=850:-1:flags=lanczos,split[s0][s1];[s0]palettegen=stats_mode=diff[p];[s1][p]paletteuse=dither=bayer" `
  assets\demo.gif
```

*(Alternatively, use **ScreenToGif** to record the `SeeItAllApp.exe` window region and export directly to `assets\demo.gif` at 850 px width.)*
