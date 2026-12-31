# Used by the build: installs Meghdoot, runs it receive-only against a local fake server, takes pictures, removes it.
$ErrorActionPreference = 'Stop'
mkdir shots -Force | Out-Null
Start-Process -Wait (Get-Item "dist\*-setup.exe").FullName '/S'
$dir = "$env:LOCALAPPDATA\Programs\Meghdoot"
$cfg = "$env:APPDATA\Meghdoot"; mkdir $cfg -Force | Out-Null
@('call=N0CALL','lat=28.6139','lon=77.2090','symbol=/-','iface=internet|127.0.0.1|24580|0|no|yes|') -join "`n" | Set-Content -NoNewline "$cfg\meghdoot.conf"
$srv = Start-Job {
    $l = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 24580); $l.Start()
    $c = $l.AcceptTcpClient(); $s = $c.GetStream(); $r = [IO.StreamReader]::new($s)
    "login: " + $r.ReadLine()
    foreach ($t in '# fake 1.0', '# logresp N0CALL unverified, server FAKE', 'N1CALL>APRS,TCPIP*:=2840.00N/07700.00E>Test car') {
        $b = [Text.Encoding]::ASCII.GetBytes("$t`r`n"); $s.Write($b, 0, $b.Length)
    }
    Start-Sleep 60
}
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class U {
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
 [DllImport("user32.dll")] public static extern void mouse_event(uint f,int x,int y,int d,UIntPtr e);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out R r);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 public struct R { public int l,t,r,b; } }'
function Shot($n) {
    $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = [Drawing.Bitmap]::new($b.Width, $b.Height)
    $g = [Drawing.Graphics]::FromImage($i); $g.CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save("$PWD\shots\$n.png")
}
$env:MEGHDOOT_AUTOCONNECT = '1'
$p = Start-Process "$dir\meghdoot.exe" -PassThru
Start-Sleep 8
if ($p.HasExited) { "exited with $($p.ExitCode)"; exit 1 }
$p.Refresh(); $r = [U+R]::new(); [U]::GetWindowRect($p.MainWindowHandle, [ref]$r) | Out-Null
"window '$($p.MainWindowTitle)' $($r.l),$($r.t) to $($r.r),$($r.b)"
Shot 1-start
[U]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
[U]::SetCursorPos($r.l + 700, $r.t + 400) | Out-Null
1..3 | ForEach-Object { [U]::mouse_event(0x800, 0, 0, 120, [UIntPtr]::Zero); Start-Sleep -Milliseconds 400 }
Start-Sleep 10; Shot 2-streets
"tiles: $((Get-ChildItem -Recurse -File "$env:LOCALAPPDATA\Meghdoot\tiles" -ErrorAction SilentlyContinue).Count)"
"memory MB: $([int]($p.WorkingSet64 / 1MB)), CPU s: $($p.CPU)"
$p.CloseMainWindow() | Out-Null
if ($p.WaitForExit(8000)) { "closed, exit $($p.ExitCode)" } else { $p.Kill(); 'did not close'; exit 1 }
Receive-Job $srv; Stop-Job $srv
Start-Process -Wait "$dir\uninstall.exe" '/S'; Start-Sleep 4
"left after removal: $((Get-ChildItem -Recurse $dir -ErrorAction SilentlyContinue).Count) files"
