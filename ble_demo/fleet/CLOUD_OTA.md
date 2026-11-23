# Fleet · Cloud OTA workflow

更新：2026-11-16。BELAYER 云端 OTA 闭环已由用户现场确认；CLIMBER 本地固件
也已完成云端 1.0.6 更新、确认及业务检查，详见 [验证记录](../validation/FOTA.md)。
本页记录的是当时两块板的测试。当前源码支持双端构建，带 IMU 的 CLIMBER 配置见[构建说明](../fota/README.md)。

## 工作流

开发电脑修改代码 → 构建并签名 → 在 Memfault/nRF Cloud 发布签名 BIN →
手机查询匹配更新并下载 → BLE SMP 上传到板子 → MCUboot 验证并启动 →
检查业务功能、确认版本 → 手机转发新心跳，云端更新设备状态。

本地 build 不会自动发布固件。手机负责联网，XIAO 不直接连接互联网。
`/ota on` 也不会上传固件，它只让 CLIMBER 进入可连接手机的维护模式。

## 两端必须区分

| 字段 | BELAYER | CLIMBER |
|---|---|---|
| Software Type | `climblink-belayer` | `climblink-climber` |
| Hardware Version | `xiao-nrf52840-sense-v1` | `xiao-nrf52840-sense-climber-v1` |
| 本机 demo serial | `BE086B1433A8BB39` | `4ACA5CAC462F1B76` |
| 手机接入 | 释放业务连接后连接 BELAYER | `/ota on` 后连接 CLIMBER |
| 恢复业务通信 | 断开手机、恢复 CLIMBER 扫描 | 断开手机并 `/ota off` |

serial 属于物理板，不随 BELAYER/CLIMBER 固件角色改变。
`4ACA5CAC462F1B76` 以前运行过 BELAYER，不能继续沿用旧角色标注。
以目标板 `/fleet` 上报的 serial、software、hardware 为发布与排查依据。
云端目标匹配不替代签名校验；两端共享团队密钥，手动 BIN 更新仍需选对角色。

## 构建与云端发布

1. 使用 [FOTA 构建命令](../fota/README.md)，保留 `-Fota -Fleet -CloudOta`，
   两端选择各自角色；修改后用新版本号。沿用团队私钥和本地 Project Key。
2. **Symbol Files**：上传与该应用 BIN 同次构建的 `zephyr.elf`，用于解析诊断
   地址和指标。ELF 不是 OTA payload；不要上传 MCUboot ELF 代替应用 ELF。
3. **OTA Releases**：建立目标发布，添加相应角色的 `zephyr.signed.bin`。
   核对 software type、hardware version、版本号及文件角色。不要上传 UF2 或 ELF。
4. 为目标设备所在 cohort 激活发布，核对设备能被该发布覆盖。
   同一个版本号可以用于两端，但 payload 与目标身份必须各自匹配。
5. 手机连接目标板，使用 **Check for Updates** 查询并下载。实际界面以 App 为准。

SDK MCUmgr group 128 提供设备更新元数据及 Project Key；手机用这些信息
访问对应项目。Project Key 用于设备数据/更新接口，不是网页管理账号密码，
也不是固件签名私钥。构建时保持 Memfault 上报版本与签名镜像版本一致。

## 试运行、确认与云端版本

- 演示人工验证窗口：选择 **Test Only**，启动后检查 `/version` 为 Trial，
  手机断开后测试两板业务功能，再 `/confirm`。未确认就再次复位会回退。
- **Test & Confirm** 由升级 App 在新版启动并重连后确认，不会替代业务检查。
- 已确认后的重启不会回退；主动降级与未确认自动回退是不同操作。
- 手机 Success 或 Up to date 不是全部证据：核对板上版本、确认状态和业务功能。

云端 Devices 版本来自设备上传的数据，不是仅由发布或烧录动作改变。
连接手机并开启 Observability，使 MDS 数据通过手机互联网转发；可发送
`/fleet heartbeat` 请求心跳。默认周期为 60 秒，云端处理也可能有延迟。
CLIMBER 需要 `/ota on` 接入手机，此时暂停与 BELAYER 通信。

## 排查与证据

| 现象 | 优先检查 |
|---|---|
| Unsupported | 板上版本、`/fleet` 的 metadata 状态、手机重新建立会话 |
| Up to date / 无更新 | 项目、软件类型、硬件版本、cohort、已激活候选版本 |
| 网页仍是旧版本 | 设备实际版本、手机 Observability/MDS 转发、最新心跳 |
| 改角色后网页仍显示旧身份 | 相同硬件 serial 的历史记录与新 metadata 是否一致；记录后再处理，不把删设备当通用步骤 |
| Symbol file missing | 上传实际运行 BIN 对应的应用 ELF；不要只看版本号相同 |

保留目标字段、发布激活、手机发现更新、板上 Trial/Confirmed、升级后业务功能、
新心跳后的云端版本等证据。当前已保存的证据和用户报告范围见验证记录；
本文不把全部排查情形写成已通过的测试。
