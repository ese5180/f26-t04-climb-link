# 作业 3.6 第 1 项：云端 OTA 管理与版本信息

状态：代码及配置已编写；这次修改尚未编译、安装或完成云端更新验证。
现有 1.0.4 的诊断演示不代表云端 OTA 已通过。

## 实现

保持现有 MCUboot、团队 ECDSA-P256 密钥、Flash 分区、试运行/确认机制。
新增 `-CloudOta` 选项，依赖 `-Fota -Fleet`，启用 SDK 自带的
`CONFIG_MEMFAULT_MCUMGR_GRP`。不自己重写 SMP/CBOR，也不开发手机 App。

官方命令组 128 向 iPhone nRF Connect Device Manager 提供：

| 查询 | 返回 |
|---|---|
| command 0 | device_serial、hardware_version、software_type、current_version |
| command 1 | Memfault Project Key |

手机联网查询云端、下载固件，再用现有 BLE SMP 上传。板子不需要联网。
MDS 仍负责诊断转发；SMP 的更新与元数据访问继续要求加密连接。
构建时检查 Memfault 版本与 MCUboot 签名头版本一致。`/fleet` 可检查元数据
接口是否启用，但不会冒充云端查询结果。

## 1. 后续构建（这次没有执行）

在已进入 NCS 工具链环境的 PowerShell 中执行。先确认本地 Project Key 已配置，
不要再用 example 覆盖 `fleet/local.conf`。

```powershell
cd D:\ncs\climblink-fleet\ble_demo
.\build.ps1 peripheral -Fota -Fleet -CloudOta -ImageVersion 1.0.5 -MemfaultConfig .\fleet\local.conf -SigningKey "C:\Users\Haibara Ai\Desktop\climblink-signing.pem" -SdkDir D:\ncs\v3.4.0
```

这是安装到设备的基线，输出：

```text
build_usb_1.0.5_fleet_cloud/ble_demo/zephyr/zephyr.signed.bin
build_usb_1.0.5_fleet_cloud/ble_demo/zephyr/zephyr.elf
```

再使用完全相同选项，将 `-ImageVersion` 改为 `1.0.6`，得到云端候选版本。
本次不需要启用 `-FleetDemo`；如果要保留主动崩溃/重启演示命令，可在两次构建中
都加上它。每个 ELF 必须对应实际安装的那份 BIN。
不要重新生成签名私钥；公钥不能替代现有私钥。

## 2. 先安装 1.0.5 基线

现有 1.0.4 没启用元数据组，因此首次仍用手机手动选择签名 BIN 更新至 1.0.5。
只让 BELAYER 保持与手机连接，CLIMBER 暂时断开。选择 Test Only，启动后核对
串口 `/version` 与 `/fleet`。预期版本 1.0.5、metadata=enabled。
在功能检查通过后 `/confirm`；确认以前不要再次复位。

App 可能缓存了 1.0.4 的 UNSUPPORTED 状态：返回扫描页，断开旧会话，再选择
BELAYER，发 Echo 完成连接/配对，再看 nRF Cloud OTA。不要通过删除设备云端
记录来解决 App 缓存问题。若仍为 UNSUPPORTED，先核对新版本与构建配置，并记录
手机 App 版本；不同 App 版本对 group 128 的支持需要实机确认。

## 3. 网页上传符号与发布 1.0.6

在同一个 nRF Cloud/Memfault 项目中操作：

1. 左侧 **Symbol Files → Upload Symbol File**：分别上传两次构建对应的应用
   `zephyr.elf`，不要上传 MCUboot ELF。
2. 左侧 **OTA Releases → Create Release**：填写候选软件类型与版本。
3. 在新 Release 中 **Add OTA payload**，选择 1.0.6 的应用 `zephyr.signed.bin`。
   不是 UF2、不是 ELF、不是未签名 BIN。使用 Full/普通完整镜像，不用 Delta。
4. 填写下表的精确匹配值；不要照通用教程把 Hardware Version 填为板名默认值。
5. **Create activation / Activate**，选择演示设备所在的 `default` cohort，使用
   Normal 发布。不要启用 A/B、分阶段发布或必须经由某版本的额外限制。

| 字段 | 当前固件的值 |
|---|---|
| Hardware Version | `xiao-nrf52840-sense-v1` |
| Software Type | `climblink-belayer` |
| Release/Software Version | `1.0.6` |
| 基线 Current Version | `1.0.5` |
| 演示设备 serial | `4ACA5CAC462F1B76` |
| Cohort | `default`（以网页当前设备归属为准） |

Project Key 仅让手机查询/转发；网页发布使用已登录账号权限，不要把签名私钥
上传网页，也不要把 Project Key 当管理账号密码。

## 4. 手机云端升级与保留/回退

1. 手机现有 **nRF Connect Device Manager** 连接 1.0.5 BELAYER；完成配对。
2. 进入 **Image** 页，选择 **Check for Updates**，应发现 1.0.6。
   不再使用 Open Document Picker 手动选择本地文件。
3. 点击 **Download**，等待下载并选入固件，选择 **Test Only** 再 **Start**。
   UI 文字以实际安装的 App 为准。不要同时反复切换诊断转发和升级操作。
4. 重启后串口 `/version` 应显示 1.0.6 / Trial。手机 Success 本身不是升级证据。
5. 手机断开，接回 CLIMBER，检查 LINK READY 与 TAKE 等真实指令通信。
6. 正常则在 BELAYER 串口 `/confirm`；再次 `/version` 检查 Confirmed。
   若要演示回退，应另做一次 Test Only 更新，在确认前复位，检查回到基线版本。
   已确认的镜像不用于演示未确认回退。
7. 断开 CLIMBER，手机重连并开启 **Observability**，等待新心跳转发。
8. 电脑网页 **Devices → 设备 → Timeline/Overview** 核对软件版本为 1.0.6。
   **OTA Releases** 的 adoption/coverage 更新可能有处理延迟，不以按钮点击代替
   实际设备版本和心跳验证。

Test & Confirm 可由 App 重连后确认，但它不执行双板业务自检。本演示使用 Test
Only 加人工检查。设备代码没有加入开机自动确认或无人值守自动安装。

## 5. 问题定位

- **UNSUPPORTED**：检查板上实际版本、`/fleet` 的 metadata 行、App 是否重新建立会话，
  以及 App 版本是否支持 Memfault MCUmgr 命令组。
- **Up to date / 无更新**：核对相同项目、cohort、已激活发布、软件类型、硬件型号、
  候选版本确实较新，以及云端发布/配额限制。
- **更新后仍旧版本**：读 `/version`，检查签名密钥匹配、文件选对和是否发生回退。
- **版本反复被推荐**：发布版本、签名版本、Memfault 上报版本必须一致。
- **指标解析失败**：上传这个版本精确匹配的应用 ELF，查 Processing Log。

## 6. 作业证据

- 基线 1.0.5 的 `/version` 和云端版本。
- OTA Release 1.0.6、匹配字段、候选文件与 cohort activation。
- 手机云端发现版本、下载和 BLE 更新过程。
- 1.0.6 / Trial → 业务验证 → Confirmed，以及云端新版本。
- 若展示回退，另保存试运行与回退版本的记录，勿与成功保留混为一谈。

目前只完成代码准备；必须完成真实发布和上述验证后才能声称云端 OTA 通过。

参考：[官方 MCUmgr 元数据接口](https://docs.memfault.com/docs/mcu/mcumgr)、
[云端发布和激活](https://docs.memfault.com/docs/platform/ota)、
[Nordic BLE Quickstart](https://docs.memfault.com/docs/mcu/quickstart-bluetooth)。
