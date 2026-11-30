param(
    [Parameter(Mandatory=$true)][ValidateSet('central','peripheral')][string]$Role,
    [string]$SdkDir = 'C:\ncs\v3.4.0',
    [string]$ToolchainDir = $env:NCS_TOOLCHAIN_DIR,
    [switch]$Fota,
    [switch]$Fleet,
    [switch]$FleetDemo,
    [switch]$CloudOta,
    [switch]$Imu,
    [switch]$Throat,
    [switch]$VoiceDirect,
    [string]$MemfaultConfig,
    # Optional short output root for Windows hosts with a deeply nested repo.
    [string]$BuildRoot,
    # Compatibility flag: all FOTA builds now use the proven USB boot layout.
    [switch]$UsbInstall,
    [string]$SigningKey,
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$ImageVersion = '1.0.0'
)
$ErrorActionPreference = 'Stop'
if ($Throat -and ($Role -ne 'central' -or !$Fota -or $Imu)) { throw '-Throat requires central FOTA and already includes its own IMU confirmation.' }
if ($VoiceDirect -and !$Throat) { throw '-VoiceDirect requires -Throat.' }
if ($Imu -and $Role -ne 'central') { throw '-Imu requires the CLIMBER/central role.' }
if ($UsbInstall -and !$Fota) { throw '-UsbInstall requires -Fota.' }
if ($CloudOta -and (!$Fota -or !$Fleet)) { throw '-CloudOta requires both -Fota and -Fleet.' }
if ($FleetDemo -and !$Fleet) { throw '-FleetDemo requires -Fleet.' }
if ($MemfaultConfig -and !$Fleet) { throw '-MemfaultConfig requires -Fleet.' }
if ($Fleet) {
    if ($Role -eq 'central' -and !$Fota) { throw 'CLIMBER Fleet requires -Fota for the phone maintenance mode.' }
    if (!$MemfaultConfig -or !(Test-Path -LiteralPath $MemfaultConfig -PathType Leaf)) {
        throw '-Fleet requires -MemfaultConfig pointing to a local Kconfig file with your Memfault Project Key.'
    }
    $fleetLocal = Get-Content -LiteralPath $MemfaultConfig -Raw
    if ($fleetLocal -notmatch '(?m)^CONFIG_MEMFAULT_NCS_PROJECT_KEY="[A-Za-z0-9]{32}"\s*$') {
        throw 'Memfault config must contain a 32-character alphanumeric Project Key; do not use a personal API token or signing key.'
    }
    $fleetLocalPath = (Resolve-Path -LiteralPath $MemfaultConfig).Path.Replace('\','/')
}
# Use an explicit Nordic bundle or an already activated NCS terminal.
# Never select an arbitrary bundle just because it happens to be installed.
$saved = @{}
try {
    if ($ToolchainDir) {
        $bundle = Get-Content (Join-Path $ToolchainDir 'environment.json') -Raw | ConvertFrom-Json
        foreach ($item in $bundle.env_vars) {
            $saved[$item.key] = [Environment]::GetEnvironmentVariable($item.key, 'Process')
            if ($item.type -eq 'relative_paths') {
                $value = ($item.values | ForEach-Object { Join-Path $ToolchainDir $_ }) -join ';'
                if ($item.existing_value_treatment -eq 'prepend_to') { $value += ';' + $saved[$item.key] }
            } elseif ($item.type -eq 'string') { $value = $item.value }
            else { throw "Unsupported bundle environment entry: $($item.type)" }
            [Environment]::SetEnvironmentVariable($item.key, $value, 'Process')
        }
    }
    $version = Get-Content (Join-Path $SdkDir 'nrf\VERSION') -Raw
    if ($version -notmatch '(?m)^VERSION_MAJOR\s*=\s*3\s*$' -or $version -notmatch '(?m)^VERSION_MINOR\s*=\s*4\s*$' -or $version -notmatch '(?m)^PATCHLEVEL\s*=\s*0\s*$') {
        throw 'Team baseline is NCS 3.4.0. Use the matching SDK or deliberately update the team baseline.'
    }
    $saved['ZEPHYR_BASE'] = $env:ZEPHYR_BASE
    $env:ZEPHYR_BASE = Join-Path $SdkDir 'zephyr'
    $python = (Get-Command python -ErrorAction Stop).Source
    & $python -m west --version
    if ($LASTEXITCODE) { throw 'Activate the NCS terminal or pass -ToolchainDir with its Nordic bundle.' }
    $buildDir = "$PSScriptRoot/build_$Role"
    $cmakeArgs = @("-DEXTRA_CONF_FILE=$Role.conf")
    $boardTarget = 'xiao_ble/nrf52840'
    if ($Imu) {
        $boardTarget = 'xiao_ble/nrf52840/sense'
        $buildDir = "$PSScriptRoot/build_central_imu"
        $imuOverlay = "$PSScriptRoot/imu/hil.overlay".Replace('\','/')
        $cmakeArgs = @("-DEXTRA_CONF_FILE=$Role.conf;imu/app.conf", "-DEXTRA_DTC_OVERLAY_FILE=$imuOverlay")
    }
    if ($Fota) {
        if (!$SigningKey -or !(Test-Path -LiteralPath $SigningKey)) {
            throw 'FOTA requires an existing team ECDSA-P256 signing key outside the repository.'
        }
        $keyPath = (Resolve-Path -LiteralPath $SigningKey).Path.Replace('\','/')
        $repoPath = (Split-Path $PSScriptRoot -Parent).Replace('\','/') + '/'
        if ($keyPath.StartsWith($repoPath, [StringComparison]::OrdinalIgnoreCase)) {
            throw 'Keep private signing keys outside the repository.'
        }
        # One FOTA layout only; keep existing artifact paths and short Windows paths.
        $buildDir = "$PSScriptRoot/build_usb_$ImageVersion"
        # Keep BELAYER paths compatible; central images must never overwrite them.
        if ($Role -eq 'central') { $buildDir = "$PSScriptRoot/build_usb_central_$ImageVersion" }
        $fotaDir = "$PSScriptRoot/fota".Replace('\','/')
        # Kconfig strings need literal quotes. Files avoid Windows native
        # argument parsing stripping quotes from -DCONFIG_... assignments.
        $settingsDir = "$PSScriptRoot/build_fota_settings_$ImageVersion".Replace('\','/')
        if ($Role -eq 'central') { $settingsDir += '_central' }
        New-Item -ItemType Directory -Force -Path $settingsDir | Out-Null
        $utf8 = [System.Text.UTF8Encoding]::new($false)
        $sysText = (Get-Content "$fotaDir/sysbuild.conf" -Raw) + "`nSB_CONFIG_BOOT_SIGNATURE_KEY_FILE=`"$keyPath`"`n"
        [IO.File]::WriteAllText("$settingsDir/sysbuild.conf", $sysText, $utf8)
        [IO.File]::WriteAllText("$settingsDir/version.conf", "CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION=`"$ImageVersion`"`n", $utf8)
        $cmakeArgs = @(
            "-DEXTRA_CONF_FILE=$Role.conf;fota/app.conf;$settingsDir/version.conf",
            "-DEXTRA_DTC_OVERLAY_FILE=$fotaDir/usb_partitions.overlay",
            "-DSB_CONF_FILE=$settingsDir/sysbuild.conf",
            "-Dmcuboot_EXTRA_CONF_FILE=$fotaDir/mcuboot.conf",
            "-Dmcuboot_DTC_OVERLAY_FILE=$fotaDir/usb_mcuboot.overlay"
        )
        if ($Imu) {
            $cmakeArgs[0] += ';imu/app.conf'
            $cmakeArgs[1] += ";$imuOverlay"
        }

    }
    if ($Fleet) {
        # Separate artifacts from the existing known-good OTA demonstration.
        $buildDir += '_fleet'
        $fleetSettings = "$PSScriptRoot/build_fleet_settings_$ImageVersion".Replace('\','/')
        if ($Role -eq 'central') { $fleetSettings += '_central' }
        New-Item -ItemType Directory -Force -Path $fleetSettings | Out-Null
        [IO.File]::WriteAllText("$fleetSettings/version.conf",
            "CONFIG_MEMFAULT_NCS_FW_VERSION=`"$ImageVersion`"`n",
            [System.Text.UTF8Encoding]::new($false))
        $cmakeArgs[0] += ";fleet/app.conf;$fleetSettings/version.conf;$fleetLocalPath"
        if ($FleetDemo) { $cmakeArgs[0] += ';fleet/demo.conf' }
        if ($CloudOta) {
            $buildDir += '_cloud'
            # Last overlay enables the official cloud metadata group.
            $cmakeArgs[0] += ';fleet/cloud_ota.conf'
        }
        if ($Role -eq 'central') {
            # Oberon dependency paths exceed Windows' limit under the longer
            # build_usb_central_*_fleet_cloud name. BELAYER paths stay unchanged.
            $buildDir = "$PSScriptRoot/build_cf_$ImageVersion"
            if ($CloudOta) { $buildDir += '_ota' }
            # Keep BELAYER's proven identity untouched. Memfault associates a
            # primary software type with each hardware version, so give the
            # CLIMBER product role its own cloud target (same physical board).
            $identity = "CONFIG_MEMFAULT_NCS_FW_TYPE=`"climblink-climber`"`n" +
                        "CONFIG_MEMFAULT_NCS_HW_VERSION=`"xiao-nrf52840-sense-climber-v1`"`n"
            [IO.File]::WriteAllText("$fleetSettings/identity.conf", $identity,
                [System.Text.UTF8Encoding]::new($false))
            $cmakeArgs[0] += ";$fleetSettings/identity.conf"
        }
    }
    if ($Imu -and $Fota) { $buildDir += '_imu' }
    if ($Throat) {
        $boardTarget = 'xiao_ble/nrf52840/sense'
        $cmakeArgs[0] += ';throat/app.conf'
        $cmakeArgs[1] += ';' + "$PSScriptRoot/throat/board.overlay".Replace('\','/')
        $buildDir += '_voice'
        if ($VoiceDirect) {
            $cmakeArgs[0] += ';throat/direct.conf'
            $cmakeArgs[1] += ';' + "$PSScriptRoot/throat/direct.overlay".Replace('\','/')
            $buildDir += '_direct'
        }
    }
    if ($BuildRoot) {
        $buildDir = Join-Path ([IO.Path]::GetFullPath($BuildRoot)) (Split-Path $buildDir -Leaf)
    }
    if ($Role -eq 'peripheral') {
        $feedbackOverlay = "$PSScriptRoot/belayer/feedback.overlay".Replace('\','/')
        if ($Fota) {
            $cmakeArgs[1] += ";$feedbackOverlay"
        } else {
            $cmakeArgs += "-DEXTRA_DTC_OVERLAY_FILE=$feedbackOverlay"
        }
    }
    # Explicit sysbuild keeps the application/bootloader subdirectories stable.
    Push-Location $SdkDir
    try {
        & $python -m west build --sysbuild -p always -b $boardTarget $PSScriptRoot -d $buildDir -- @cmakeArgs
        if ($LASTEXITCODE) { throw "Build failed: $Role" }
    } finally { Pop-Location }
    $artifact = Join-Path $buildDir 'ble_demo/zephyr/zephyr.uf2'
    if ($Fota) { $artifact = Join-Path $buildDir 'ble_demo/zephyr/zephyr.signed.bin' }
    if (!(Test-Path $artifact)) { throw "Missing build artifact: $artifact" }
    Write-Host "Built $Role : $artifact"
} finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key], 'Process') }
}
