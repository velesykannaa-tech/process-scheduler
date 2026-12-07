# Makes all GUI screenshots for the report and the presentation.
# Run from any folder:  powershell -ExecutionPolicy Bypass -File experiments\make_screenshots.ps1
# Output: results\screenshots\*.png
# (ASCII-only file on purpose: Windows PowerShell 5.1 reads scripts without BOM as ANSI.)

$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root "scheduler_gui.exe"
$out = Join-Path $root "results\screenshots"
New-Item -ItemType Directory -Force $out | Out-Null
$io = Join-Path $root "data\io_example.txt"
$mixed = Join-Path $root "data\experiments\e2_mixed_s1.txt"

function Shot($name, $argsLine) {
    $file = Join-Path $out $name
    Start-Process $exe -ArgumentList "$argsLine --shot `"$file`"" -Wait
    "  $name"
}

"GUI screenshots:"
Shot "s01_main_start.png"        ""
Shot "s04_anim_rr_t5.png"        "--algo 3 --run --frame 5"
Shot "s05_anim_srtf_t1.png"      "--algo 2 --run --frame 1"
Shot "s06_anim_mlfq_switch.png"  "--algo 6 --switch 1 --run --frame 7"
Shot "s07_anim_cfs_t3.png"       "--algo 7 --run --frame 3"
Shot "s08_anim_io_rr.png"        "--file `"$io`" --algo 3 --run --frame 3"
Shot "s09_anim_final.png"        "--algo 3 --run --frame -1"
Shot "s10_results_cfs.png"       "--algo 7 --run --tab 1"
Shot "s11_compare_waiting.png"   "--file `"$mixed`" --compare --metric 0"
Shot "s12_compare_response.png"  "--file `"$mixed`" --compare --metric 2"
Shot "s13_compare_switches.png"  "--file `"$mixed`" --switch 1 --compare --metric 3"
Shot "s14_anim_big30.png"        "--random 30,1,10,2,5,30,7 --algo 3 --run --frame 60"

# ---- Modal forms (Add process / Random set): opened by posting a button click ----
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class Wnd {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  public struct RECT { public int L, T, R, B; }
}
"@
[Wnd]::SetProcessDPIAware() | Out-Null

function Find($cls) {
    for ($i = 0; $i -lt 50; $i++) {
        $h = [Wnd]::FindWindow($cls, [NullString]::Value)
        if ($h -ne [IntPtr]::Zero) { return $h }
        Start-Sleep -Milliseconds 100
    }
    return [IntPtr]::Zero
}

function SaveWindow($h, $file) {
    $r = New-Object Wnd+RECT; [Wnd]::GetWindowRect($h, [ref]$r) | Out-Null
    $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
    $g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
    [Wnd]::PrintWindow($h, $hdc, 2) | Out-Null
    $g.ReleaseHdc($hdc); $g.Dispose(); $bmp.Save($file); $bmp.Dispose()
}

function FormShot($name, $buttonId) {
    $p = Start-Process $exe -WorkingDirectory $root -PassThru
    $main = Find "SchedMainWnd"
    Start-Sleep -Milliseconds 600
    [Wnd]::PostMessage($main, 0x0111, [IntPtr]$buttonId, [IntPtr]::Zero) | Out-Null
    $form = Find "SchedFormWnd"
    Start-Sleep -Milliseconds 700
    SaveWindow $form (Join-Path $out $name)
    Stop-Process -Id $p.Id -Force
    "  $name"
}

FormShot "s02_form_add.png" 1002
FormShot "s03_form_random.png" 1008
"Done: $out"
