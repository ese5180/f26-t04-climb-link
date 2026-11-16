# Climblink · 使用说明

两块 XIAO nRF52840 Sense：**CLIMBER = central，BELAYER = peripheral**。当前 BELAYER 为 **1.0.3 / Confirmed**，支持 BLE FOTA；CLIMBER 运行普通无线固件。

## 1. 使用现有板子

1. 两块板接 USB，分别打开串口：115200、UTF-8、LF 换行。
2. 输入 `/status` 确认角色。上次端口为 CLIMBER **COM6**、BELAYER **COM3**；端口可能变化，以设备回复为准。
3. 等待两侧 `LINK READY`、绿灯亮。在任一端输入 `1`，另一端应收到 TAKE 并亮蓝灯约 0.5 秒。

| 输入 | 功能 |
|---|---|
| `1` / `2` / `3` / `4` / `5` | TAKE / SLACK / STOP / LOWER / SAFE |
| `hello` 或 `TAKE` | 发送普通文本；只有单个编号触发业务指令 |
| `/send 1` | 将数字 1 作为普通文本发送 |
| `/status` | 查看本机角色、伙伴、业务连接和待回执数量 |
| `/disconnect` | 断开连接，随后自动重连 |
| `/version` | FOTA 版：当前版本、是否已确认 |
| `/confirm` | FOTA 版：保留当前运行版本 |
| `/diag` | FOTA 版：配对存储、外部更新槽信息 |

绿灯表示业务握手完成；蓝灯表示收到业务指令。自动回执只代表设备收到，不代表真人确认。文本每行最多 160 字节。

## 2. 构建和烧录普通 Wireless 固件

环境：**NCS 3.4.0**，目标 `xiao_ble/nrf52840`。在本目录的 NCS terminal 中运行：

```powershell
.\build.ps1 central
.\build.ps1 peripheral
```

普通 PowerShell 可指定工具链，例如：

```powershell
.\build.ps1 central -SdkDir C:\ncs\v3.4.0 -ToolchainDir C:\ncs\toolchains\4f5b6ad6dd
```

macOS：设置 `NCS_SDK_DIR`、`NCS_TOOLCHAIN_DIR`，运行 `bash build.sh central` 或 `bash build.sh peripheral`。

烧录时只接目标板，双击 RESET 进入 UF2 启动盘；核对 `INFO_UF2.TXT` 中的 XIAO 型号，将 `E:/` 换成实际盘符：

```powershell
python flash_uf2.py central E:/
```

另一角色使用 `peripheral`。重启后用 `/status` 确认角色。产物位于 `build_<role>/ble_demo/zephyr/zephyr.uf2`。

**这些命令生成普通 Wireless 固件，不含 MCUboot/FOTA。已安装 FOTA 的 BELAYER 日常更新请用下面的 BLE 流程。**

## 3. 更新 BELAYER 固件

1. 暂时断开 CLIMBER，保持 BELAYER 供电，让手机使用 BLE 连接。
2. 手机升级 App 连接 BELAYER，使用 **Open Document Picker** 导入团队签名的 `.bin`。
3. 选择 **Test Only**，上传后检查 `/version`，测试功能。
4. 满意时输入 `/confirm`；如果尚未确认，Reset 可回退。若选择 **Test & Confirm**，App 重连后会自动确认。
5. 手机 Disconnect，重新接入 CLIMBER，验证双板业务。

构建新的签名 BIN：[FOTA 使用说明](fota/README.md)。尚未安装 MCUboot 的板子：[首次 USB 安装](fota/README.md#首次-usb-安装-mcuboot)。

## 参考

- [Logic 自动采集与分析](hil/README.md)：控制 Logic 2、保存波形与可选串口日志、生成时序报告；imu8/imu10 已完成实机采集，原始记录保存在开发机。
- [IMU 手势检测与 HIL 测试](imu/README.md)：可选 CLIMBER Sense 固件；本地 imu11 整合低功耗开关，低功耗时关闭 IMU 测量，退出后恢复。imu11 模式切换尚待实机验证。
- [Fleet Management 第 2–4 项](fleet/README.md)：Memfault 诊断、供电状态和业务指标，包含 1.0.4 会话验证范围。
- [云端 OTA 第 1 项](fleet/CLOUD_OTA.md)：现有 nRF Manager 查询、下载和更新；新增配置尚未编译或实机验证。

- [核心框架](ARCHITECTURE.md)：代码职责与数据流。
- [Checkoff](CHECKOFF.md)：演示顺序、启动图、说明答案。
- [FOTA 验证摘要](validation/FOTA.md)；[无线自动测试日志](validation/wireless_current_both_boards.log)。
