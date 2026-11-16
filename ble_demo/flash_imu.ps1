param(
    [Parameter(Mandatory=$true)][string]$Firmware,
    [string]$Port = 'COM32',
    [string]$ExpectedBuild = 'imu7',
    [string]$VerifyPort,
    [switch]$WaitForBootloader
)
$ErrorActionPreference = 'Stop'
if (!$VerifyPort) { $VerifyPort = $Port }
if ($Port -notmatch '^COM[0-9]+$' -or $VerifyPort -notmatch '^COM[0-9]+$') {
    throw 'Use Windows serial port names such as COM32.'
}
$source = (Resolve-Path -LiteralPath $Firmware).Path
if ([IO.Path]::GetExtension($source) -ne '.uf2') { throw 'Firmware must be a UF2 application image.' }
# Validate every UF2 block before rebooting or writing to hardware. Reject
# bootloader/SoftDevice images: this helper only updates the application slot.
$bytes = [IO.File]::ReadAllBytes($source)
if (!$bytes.Length -or $bytes.Length % 512) { throw 'Invalid UF2 size.' }
$blocks = $bytes.Length / 512
for ($offset=0; $offset -lt $bytes.Length; $offset+=512) {
    $flags = [BitConverter]::ToUInt32($bytes,$offset+8)
    $address = [BitConverter]::ToUInt32($bytes,$offset+12)
    $size = [BitConverter]::ToUInt32($bytes,$offset+16)
    if ([BitConverter]::ToUInt32($bytes,$offset) -ne 0x0a324655 -or
        [BitConverter]::ToUInt32($bytes,$offset+4) -ne 0x9e5d5157L -or
        [BitConverter]::ToUInt32($bytes,$offset+508) -ne 0x0ab16f30 -or
        ($flags -band 0x2000) -eq 0 -or ($flags -band 1) -ne 0 -or
        [BitConverter]::ToUInt32($bytes,$offset+28) -ne 0xada52840L -or
        $size -ne 256 -or $address -lt 0x27000 -or ($address+$size) -gt 0xec000 -or
        [BitConverter]::ToUInt32($bytes,$offset+20) -ne ($offset/512) -or
        [BitConverter]::ToUInt32($bytes,$offset+24) -ne $blocks) {
        throw "Invalid or unsupported application UF2 block at offset $offset."
    }
}
function Open-Console([string]$Name) {
    if ($Name -notin [IO.Ports.SerialPort]::GetPortNames()) { throw "Serial port $Name is not present." }
    $serial = [IO.Ports.SerialPort]::new($Name,115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
    $serial.DtrEnable=$false; $serial.RtsEnable=$false
    $serial.ReadTimeout=500; $serial.WriteTimeout=1000
    try { $serial.Open() } catch { $serial.Dispose(); throw }
    return $serial
}
function Read-For($Serial, [int]$Milliseconds) {
    $buffer = [Text.StringBuilder]::new()
    $watch = [Diagnostics.Stopwatch]::StartNew()
    while ($watch.ElapsedMilliseconds -lt $Milliseconds) {
        [void]$buffer.Append($Serial.ReadExisting())
        Start-Sleep -Milliseconds 40
    }
    return $buffer.ToString()
}
function Find-XiaoVolume {
    foreach ($drive in [IO.DriveInfo]::GetDrives()) {
        $infoPath = Join-Path $drive.Name 'INFO_UF2.TXT'
        if (Test-Path -LiteralPath $infoPath -PathType Leaf) {
            $identity = [IO.File]::ReadAllText($infoPath)
            if ($identity -match '(?i)XIAO' -and $identity -match '(?i)nRF52840') {
                [PSCustomObject]@{ Root=$drive.Name; Identity=$identity }
            }
        }
    }
}
if (!$WaitForBootloader) {
    $serial = $null
    try {
        $serial=Open-Console $Port
        $serial.Write("/imu stream off`n/status`n/imu diag`n")
        $reply=Read-For $serial 900
        if ($reply -notmatch 'STATUS role=central .*self=CLIMBER partner=BELAYER' -or
            $reply -notmatch 'bootloader_cmd=1') {
            throw 'Selected board is not a CLIMBER with software UF2 entry. For imu6 or older, double RESET and use -WaitForBootloader once.'
        }
        $serial.Write("/bootloader`n")
        Write-Host "Requested software UF2 entry on $Port."
    } finally {
        if ($serial) { $serial.Close(); $serial.Dispose() }
    }
} else { Write-Host 'Waiting for manual double RESET (initial installation only).' }
$watch=[Diagnostics.Stopwatch]::StartNew()
$targets=@()
while ($watch.Elapsed.TotalSeconds -lt 30) {
    $targets=@(Find-XiaoVolume)
    if ($targets.Count -gt 1) { throw 'Multiple XIAO bootloader volumes: connect only the intended CLIMBER.' }
    if ($targets.Count -eq 1) { break }
    Start-Sleep -Milliseconds 300
}
if ($targets.Count -ne 1) { throw 'No XIAO nRF52840 UF2 volume appeared within 30 seconds; nothing written.' }
Write-Host $targets[0].Identity
$destination=Join-Path $targets[0].Root 'climblink-imu.uf2'
$copyError=$null
try { [IO.File]::WriteAllBytes($destination,$bytes) }
catch { $copyError=$_.Exception.Message; Write-Warning "USB write ended with an error; checking running firmware: $copyError" }
Write-Host "Checking application on $VerifyPort for build=$ExpectedBuild."
$watch.Restart()
$verified=$false
$lastError='No matching status reply.'
while ($watch.Elapsed.TotalSeconds -lt 25 -and !$verified) {
    $serial=$null
    try {
        $serial=Open-Console $VerifyPort
        $serial.Write("/imu stream off`n/status`n/imu diag`n/imu`n")
        $reply=Read-For $serial 700
        if ($reply -match 'STATUS role=central .*self=CLIMBER partner=BELAYER' -and
            $reply -match ('IMU diag build='+[regex]::Escape($ExpectedBuild)+'\s') -and
            $reply -match 'IMU ready=1') {
            Write-Host $reply
            $verified=$true
        }
    } catch { $lastError=$_.Exception.Message }
    finally { if ($serial) { $serial.Close(); $serial.Dispose() } }
    if (!$verified) { Start-Sleep -Milliseconds 300 }
}
if (!$verified) { throw "Flash status unconfirmed. Expected $ExpectedBuild on $VerifyPort; serial port may be busy or changed. $lastError" }
Write-Host "PASS: CLIMBER reports $ExpectedBuild and IMU ready=1. This verifies startup, not gesture accuracy."
