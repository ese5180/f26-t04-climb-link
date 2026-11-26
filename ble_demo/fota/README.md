# BLE FOTA · BELAYER and CLIMBER

Windows 构建脚本支持两个角色。CLIMBER 可加 `-Imu`，将 Sense 板的手势输入与手机 OTA、Fleet 编进同一份应用固件。
实机结果与证据范围见 [FOTA 验证记录](../validation/FOTA.md)。

## 选择正确的文件

- `BELAYER-<version>-signed.bin`：BELAYER 的日常 BLE 更新。
- `CLIMBER-<version>-signed.bin`：CLIMBER 的日常 BLE 更新。
- `<ROLE>-<version>-usb-install.uf2`：对应角色的完整 USB 安装包。
- 应用 ELF：云端诊断解析使用，不是手机 OTA payload。

团队共享的固件位于仓库根目录的 [firmware_releases](../../firmware_releases/README.txt)，包含历史 OTA 演示包和两端的 1.1.2 语音集成版。
历史 [BELAYER 1.0.3 发布包](../releases/1.0.3/README.md) 不包含后续 Fleet/低功耗功能。
两端使用同一团队签名密钥；签名验证不等于角色检查，手动上传必须选对角色。

## 日常 BLE 更新

1. BELAYER：让 CLIMBER 释放业务连接，再用手机连接 BELAYER。
2. CLIMBER：串口发送 `/ota on`，暂停业务扫描并广播给手机；手机连接 CLIMBER。
3. 在 Device Manager 选择签名 BIN，或使用 [云端 OTA](../fleet/CLOUD_OTA.md) 下载匹配更新。
4. 更新后读取目标板 `/version`；手机 Success 或文件名不证明正在运行新版。
5. 手机断开后恢复两板业务连接。CLIMBER 使用 `/ota off`；检查 `/status` 和业务命令。

`/ota on` 是 CLIMBER 的维护模式，不会把固件上传云端。该模式跨重启保存；
手机更新期间暂停与 BELAYER 通信，之后需要 `/ota off` 恢复。

| 更新模式 | 行为 |
|---|---|
| Test Only | 新版试运行。检查功能后手动 `/confirm`；未确认就再次 Reset 会回退。 |
| Test & Confirm | 新版启动、升级 App 重连后由 App 确认；不会代替业务功能检查。 |
| Confirm Only | 永久更新，没有未确认试运行的回退窗口。 |

`/confirm` 确认当前运行镜像。已确认后重启不会自动恢复旧版；需要重新安装
合适的旧版签名镜像，并满足当前 bootloader 的版本策略。

## 构建签名更新

BELAYER 从 `1.1.1` 起，补丁号只用一位数字。补丁号到 9 后再发版，
次版本加 1，补丁号回到 0，例如 `1.1.9` → `1.2.0`。

在 `ble_demo` 中执行；使用已有团队私钥及本地 Project Key 配置。
不要重新生成密钥替换正在使用的密钥。下面是命令模板，并非要求重新烧录 demo。

```powershell
$tc = "C:\ncs\toolchains\4f5b6ad6dd"
$key = "C:\path\outside-repo\climblink-signing.pem"
$role = "peripheral"  # BELAYER
$version = "1.0.8"    # Example only: use a new version for a new release
.\build.ps1 $role -Fota -Fleet -CloudOta -FleetDemo -ImageVersion $version -SigningKey $key -MemfaultConfig .\fleet\local.conf -SdkDir "C:\ncs\v3.4.0" -ToolchainDir $tc -BuildRoot "C:\ncs\climblink-build"
```

同一环境下，带手势的 CLIMBER 使用：

```powershell
.\build.ps1 central -Imu -Fota -Fleet -CloudOta -FleetDemo -ImageVersion $version -SigningKey $key -MemfaultConfig .\fleet\local.conf -SdkDir "C:\ncs\v3.4.0" -ToolchainDir $tc -BuildRoot "C:\ncs\climblink-build"
```

带这些选项的输出目录：

| 角色 | BuildRoot 下的目录 |
|---|---|
| BELAYER | `build_usb_<version>_fleet_cloud` |
| CLIMBER | `build_cf_<version>_ota` |
| CLIMBER 加 IMU | `build_cf_<version>_ota_imu` |

每次构建发布版后，在清理或复用构建目录前，将同一应用目录 `ble_demo/zephyr/` 下的两个产物一起复制到 [firmware_releases](../../firmware_releases/README.txt)。

| 构建产物 | 归档文件名 | 云端用途 |
|---|---|---|
| `zephyr.signed.bin` | `<ROLE>-<version>-signed.bin` | OTA Releases，手机下发给对应角色 |
| `zephyr.elf` | `<ROLE>-<version>.elf` | Software → Symbol Files，解析该次构建的崩溃记录 |

按角色分别归档，并核对 BIN 和应用 ELF 的 GNU Build ID 一致。
不带 Fleet 的构建不会保留云端诊断/更新元数据功能。

## 首次 USB 安装 MCUboot

Windows 上可以用 `flash_belayer.py` 安装本机构建的签名 BELAYER 固件。使用
装有 `pyserial` 和 `intelhex` 的 Python 3.12 或更新版本，从 `ble_demo` 运行：

```powershell
python .\fota\flash_belayer.py "D:\ncs\build_usb_1.1.1_fleet_cloud" --port COM13
```

旧固件首次安装时加 `--manual`，并只双击 BELAYER 的 RESET。之后使用新的
固件版本号运行上述命令，脚本会通过串口让 BELAYER 进入 UF2 模式，烧录后检查
设备角色、版本和 BLE 更新槽。如果应用重启后的串口号改变，可传入 `--verify-port`。

新板或需要完整 USB 重装时使用；已具备 FOTA 的板子通常只需日常 BLE 更新。
保留原厂启动链 → `0x27000` 的 MCUboot → 签名应用。
原厂 USB 重刷入口不受团队签名策略约束。

1. 只让目标板进入 UF2 模式：双击 RST，核对 `INFO_UF2.TXT`。已验证布局为
   XIAO UF2 0.6.1 / S140 7.3.0；其他布局需要先核对。
2. 对上述构建目录打包，例如 BELAYER：

```powershell
& "$tc\opt\bin\python.exe" .\fota\package_usb.py "C:\ncs\climblink-build\build_usb_1.0.8_fleet_cloud"
```

3. 将输出的 `usb_install.uf2` 复制到目标 UF2 盘。包内包含 MCUboot 和签名应用，
   打包器检查写入地址并排除 UICR；不要用普通 Wireless UF2 代替。
4. 重启后检查 `/version`、`/diag`、`/status`，核对角色和外部更新槽，再测试通信。

PPK2 测量板接 USB 前先断开 PPK2 的 VOUT 供电线，避免并接两个电源。
原厂 `CURRENT.UF2` 不是完整 Flash/UICR 备份。

### 当前分区

| 存储 | 起始地址 / 偏移 | 大小 |
|---|---|---|
| 内部 MCUboot | `0x27000` | 64 KiB |
| 内部运行槽 slot0 | `0x37000` | 512 KiB |
| 内部 swap scratch | `0xB7000` | 4 KiB |
| 内部配对/设置存储 | `0xB8000` | 32 KiB |
| 外部 QSPI 更新槽 slot1 | `0x0` | 512 KiB |

内部 `0x0–0x27000` 与 `0xC0000` 以上区域不分配给本方案写入，保留原厂启动区域。应用和 MCUboot 共用 `usb_partitions.overlay`。
