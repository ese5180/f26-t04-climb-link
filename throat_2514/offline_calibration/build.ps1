param([string]$Sdk='C:\ncs\v3.4.0',[string]$Toolchain='C:\ncs\toolchains\4f5b6ad6dd',[string]$BuildDir="$env:TEMP\throat-offline-build")
$ErrorActionPreference='Stop'
$spec=Get-Content (Join-Path $Toolchain 'environment.json') -Raw | ConvertFrom-Json
foreach($item in $spec.env_vars){
    if($item.type -eq 'string'){ $v=$item.value }
    else { $v=(($item.values | ForEach-Object { Join-Path $Toolchain $_ }) -join ';') }
    if($item.existing_value_treatment -eq 'prepend_to'){ $v+=';'+[Environment]::GetEnvironmentVariable($item.key) }
    [Environment]::SetEnvironmentVariable($item.key,$v,'Process')
}
Push-Location $Sdk
try {
    west build --no-sysbuild -b xiao_ble/nrf52840 -d $BuildDir (Join-Path $PSScriptRoot 'firmware')
    if($LASTEXITCODE){throw "west failed ($LASTEXITCODE)"}
    Get-Item (Join-Path $BuildDir 'zephyr\zephyr.uf2')
} finally { Pop-Location }
