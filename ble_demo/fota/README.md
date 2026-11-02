# BELAYER · BLE FOTA

无需本地签名即可安装：[1.0.3 发布文件与队友使用说明](../releases/1.0.3/README.md)。

当前运行已确认的 1.0.3，已验证 BLE 更新、确认和试运行回退；[验证摘要](../validation/FOTA.md)。CLIMBER 的 FOTA 尚未启用。

## 构建更新固件

在 `ble_demo` 目录运行，使用首次安装时对应的团队私钥；替换示例密钥路径和版本号：

```powershell
.\build.ps1 peripheral -Fota -UsbInstall -ImageVersion 1.0.4 -SigningKey C:\path\outside-repo\climblink-signing.pem -ToolchainDir C:\ncs\toolchains\4f5b6ad6dd
```

手机上传文件：`build_usb_1.0.4/ble_demo/zephyr/zephyr.signed.bin`。

所有 `-Fota` 构建均使用当前二级启动布局；`-UsbInstall` 保留为兼容参数，可省略。该命令只构建，不会烧录。私钥保存在仓库外，不要重新生成替换已有密钥。

## 手机操作

1. 断开 CLIMBER，保持 BELAYER 供电；手机连接 BELAYER。
2. 导入签名 BIN，选择模式并 Start。
3. 更新后用串口 `/version` 核对实际版本和状态。
4. 手机断开后接回 CLIMBER，测试业务通信。

| 模式 | 行为 |
|---|---|
| Test Only | 新版试运行；检查功能后手动 `/confirm`。未确认就 Reset 会回退。 |
| Test & Confirm | 新版试运行，升级 App 重连后自动确认；不替你检查业务功能。 |
| Confirm Only | 启动前将更新设为永久，没有未确认试运行的回退窗口。 |

`/confirm` 确认当前运行版本；`/diag` 查看配对持久化和外部 Flash。手机 Success 后仍应核对设备实际版本。

首次安装见下方；日常更新只需上面的 BLE 流程。

代码入口：`src/fota_support.c`、`fota/app.conf`、`fota/sysbuild.conf`、`fota/mcuboot.conf`。分区由 `usb_partitions.overlay` 定义；旧 SWD 构建分支已移除。

## 首次 USB 安装 MCUboot

**仅用于尚未安装 FOTA 的 BELAYER。现有 BELAYER 已安装完成，日常更新只需 BLE 上传签名 BIN。**

此方案保留原厂启动链，由它启动位于 `0x27000` 的 MCUboot，再启动签名应用。原厂 USB 重刷入口不受团队签名策略约束。

### 操作

1. 只连接目标 BELAYER，双击 RESET。核对启动盘 `INFO_UF2.TXT` 的 XIAO 型号及原厂布局，并保存可读取的原厂文件备份。本方案实测原厂 UF2 0.6.1 / S140 7.3.0；其他布局需重新核对。
2. 在 `ble_demo` 构建并打包，替换团队私钥路径：

```powershell
.\build.ps1 peripheral -Fota -UsbInstall -ImageVersion 1.0.0 -SigningKey C:\path\outside-repo\climblink-signing.pem -ToolchainDir C:\ncs\toolchains\4f5b6ad6dd
python fota/package_usb.py build_usb_1.0.0
```

3. 将 `build_usb_1.0.0/usb_install.uf2` 复制到目标启动盘。该包包含 MCUboot 和签名应用；打包器检查地址范围并排除 UICR。
4. 自动重启后读取 `/version` 和 `/diag`，检查版本和外部槽状态，再确认角色并测试无线通信。版本号由构建参数指定；当前源代码均使用这套串口命令。

不要用普通 Wireless UF2 或旧 SWD 布局产物代替安装包。原厂 `CURRENT.UF2` 备份不是整片 Flash/UICR 备份。

### 当前分区

| 存储 | 起始地址 / 偏移 | 大小 |
|---|---|---|
| 内部 MCUboot | `0x27000` | 64 KiB |
| 内部运行槽 slot0 | `0x37000` | 512 KiB |
| 内部 swap scratch | `0xB7000` | 4 KiB |
| 内部配对/设置存储 | `0xB8000` | 32 KiB |
| 外部 QSPI 更新槽 slot1 | `0x0` | 512 KiB |

内部 `0x0–0x27000` 与 `0xC0000` 以上区域不分配给本方案写入，保留原厂启动区域。应用和 MCUboot 共用 `usb_partitions.overlay`。
