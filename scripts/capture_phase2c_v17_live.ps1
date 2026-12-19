$ErrorActionPreference = 'Continue'
$env:ADB_SERVER_SOCKET = $null
$serial = '14d4136e'
$cap = '\\wsl.localhost\Debian-13\home\kokomi\projects\k90kernel\out_phase2_boot\phase2c_v17_capture\live_adb'
$snapDir = Join-Path $cap 'snapshots'
New-Item -ItemType Directory -Force -Path $snapDir | Out-Null
$mon = Join-Path $cap 'v17_monitor.log'
function Note([string]$m) {
  $line = '[{0}] {1}' -f (Get-Date).ToString('HH:mm:ss.fff'), $m
  Add-Content -LiteralPath $mon -Value $line -Encoding utf8
  Write-Output $line
}
function ShellText([string]$c) {
  $o = & adb -s $serial shell $c 2>&1 | Out-String
  return $o.TrimEnd()
}
Note 'monitor start: waiting for ADB device'
$online = $false
for($i=0; $i -lt 600; $i++) {
  $d = & adb devices 2>$null | Out-String
  if($d -match '14d4136e\s+device') { $online = $true; break }
  Start-Sleep -Milliseconds 500
}
if(-not $online) { Note 'ADB_TIMEOUT'; exit 2 }
Note 'ADB_ONLINE'
$log = Join-Path $cap 'v17_logcat.txt'
$errfile = Join-Path $cap 'v17_logcat_stderr.txt'
$lc = Start-Process -FilePath 'adb.exe' -ArgumentList @('-s',$serial,'logcat','-b','all','-v','threadtime') -RedirectStandardOutput $log -RedirectStandardError $errfile -PassThru -WindowStyle Hidden
Note ('logcat_pid=' + $lc.Id)
$props = & adb -s $serial shell getprop 2>&1 | Out-String
Set-Content -LiteralPath (Join-Path $cap 'v17_props_first.txt') -Value $props -Encoding utf8
$mods = & adb -s $serial shell cat /proc/modules 2>&1 | Out-String
Set-Content -LiteralPath (Join-Path $cap 'v17_modules_first.txt') -Value $mods -Encoding utf8
$bootid = ShellText 'cat /proc/sys/kernel/random/boot_id'
Note ('boot_id=' + $bootid)
$dm = ShellText 'timeout 5 su -c dmesg'
Set-Content -LiteralPath (Join-Path $cap 'v17_dmesg_su_000.txt') -Value $dm -Encoding utf8
$statefile = Join-Path $snapDir 'v17_state_snapshots.txt'
$lastDmesg = -999
for($step=0; $step -lt 120; $step++) {
  $bc = ShellText 'getprop sys.boot_completed'
  $ba = ShellText 'getprop init.svc.bootanim'
  $block = @()
  $block += ('=== step={0} time={1} boot_completed={2} bootanim={3} ===' -f $step,(Get-Date).ToString('HH:mm:ss.fff'),$bc,$ba)
  if(($step % 2) -eq 0) {
    $block += 'qrtr_modules: ' + (ShellText "grep -E 'qrtr|qcom_glink|qcom_smd' /proc/modules")
    $block += 'sys_module: ' + (ShellText 'ls -ld /sys/module/qrtr_smd 2>&1')
  }
  Add-Content -LiteralPath $statefile -Value ($block -join [Environment]::NewLine) -Encoding utf8
  if($step -ge ($lastDmesg + 6)) {
    $lastDmesg = $step
    $dm2 = ShellText 'timeout 5 su -c dmesg'
    Set-Content -LiteralPath (Join-Path $cap ('v17_dmesg_su_{0:d3}.txt' -f $step)) -Value $dm2 -Encoding utf8
  }
  if($lc.HasExited) { Note ('logcat exited code=' + $lc.ExitCode + ' at step ' + $step); break }
  Start-Sleep -Seconds 5
}
Note 'monitor loop end'