# FOTA validation — updated 2026-11-16

本文记录 2026-11-16 及以前的板上结果。当时的 CLIMBER 使用本地 OTA/Fleet 扩展。
当前双端固件的[构建说明](../fota/README.md)也包含新整合的 CLIMBER IMU 配置，该组合仍待独立实机验证。

## Latest observed demo configuration

| 设备 | 硬件 serial | 最近读取版本 | 依据 |
|---|---|---|---|
| BELAYER | `BE086B1433A8BB39` | 1.0.8 / Confirmed | 2026-11-16 USB 安装后的 `/version` 现场读取；低功耗命令返回 100 ms idle wait |
| CLIMBER | `4ACA5CAC462F1B76` | 1.0.5 | [HIL 回归日志](hil/2026-11-16/1.0.8-power-regression.log) 的 `/fleet`；此前已从 1.0.6 主动恢复 |

COM3/COM10 是本次电脑上的端口名，重插后可能改变；用硬件 serial 匹配板子。
BELAYER 1.0.8 本次通过 USB 安装，不能将这次安装算作 1.0.8 的 BLE OTA 测试。

## CLIMBER OTA and Fleet progress

| 项目 | 已有依据与结论 |
|---|---|
| 首次安装 | 本地安装记录：CLIMBER 1.0.5 成功启动，外部 QSPI 更新槽 Ready / 512 KiB；原厂 UF2 0.6.1 / S140 7.3.0 布局已核对 |
| 升级试运行 | 用户在会话中贴出 CLIMBER 1.0.6 的 `/version`：Trial，并提示未确认重启会回退 |
| 功能与确认 | 用户确认新业务功能正常且已确认保留；这是现场反馈，不冒充完整自动化测试报告 |
| 云端候选 | 会话中的发布截图显示 `climblink-climber`、`xiao-nrf52840-sense-climber-v1` 和 CLIMBER 1.0.6 signed BIN；用户报告升级后 Up to date |
| Fleet 元数据 | 用户贴出 `/fleet`：serial `4ACA5CAC462F1B76`，CLIMBER 专属 software/hardware，version 1.0.6，cloud OTA metadata enabled |
| 手机转发 | 用户报告 Observability online；心跳转发后云端版本可更新。相同物理板从 BELAYER 改为 CLIMBER 曾出现云端旧身份问题，不能仅靠旧网页标签识别当前角色 |
| 主动恢复旧版 | 会话操作恢复至 1.0.5；用户报告转发心跳后云端也恢复 1.0.5。这不是未确认 trial 的自动回退证明 |
| 维护模式切换 | 2026-11-16 现场串口 `/ota off` 后扫描、发现、LINK READY；随后低功耗 HIL 日志确认业务链路和 ACK |
| 更新后的业务回归 | [保存日志](hil/2026-11-16/1.0.8-power-regression.log)：CLIMBER 1.0.5 向 BELAYER 1.0.8 发五条命令，sent=5、acked=5，timeouts/unknown/failed 均为 0 |

CLIMBER 的 `/ota on` 将业务 central 切换为面向手机的 peripheral，暂停业务通信；
`/ota off` 恢复。该模式跨重启保存，不会自动发布固件或确认 trial。
带 Fleet/CloudOta 的本地构建已提供云端查询元数据；此前“仅支持本地 BIN”的说明已过时。

## Evidence limits / still not claimed

- 完整手机升级日志、逐步截图和所有版本的复位后串口记录没有全部归档到仓库。
  用户贴出的会话输出与口头确认按上表标注，不伪造为新采集日志。
- CLIMBER 未确认试运行后的自动回退、错误签名拒绝阶段、损坏下载和下载中断，
  这里不宣称已完成独立、可追溯的硬件验证。BELAYER 历史测试不自动覆盖 CLIMBER。
- 手机更新成功和云端 Up to date 不替代板上版本、确认状态和业务功能检查。
- 曾出现 `0x08` 间歇连接超时，根因未定位；短时成功回归不等于长期稳定性通过。
  [失败/重连日志](hil/2026-11-16/1.0.8-ack-test.log) 与 [HIL 总结](hil/README.md) 均保留。

## Build and installation provenance

早期非 Fleet CLIMBER 1.0.5/1.0.6 构建记录：NCS 3.4.0，应用 FLASH 253,680 B、
RAM 62,852 B；MCUboot FLASH 39,120 B、RAM 19,328 B；签名验证通过。
这些大小属于当时的非 Fleet 构建，不代表后续同版本 Fleet 文件的大小。
以角色和版本命名的团队交付文件见仓库根目录的 [firmware_releases](../../firmware_releases/README.txt)。
BELAYER 1.0.7/1.0.8 的签名 BIN 哈希见 [HIL manifest](hil/2026-11-16/manifest.json)。

## Historical BELAYER results — 2026-11-02

以下为当时的 BELAYER **1.0.3 / Confirmed** 基线记录，不代表目前板上版本。

**采用二级启动：保留原厂启动链 → MCUboot → 签名应用。MCUboot 验证 BLE 更新的签名；原厂 USB 重刷入口仍保留，因此不宣称物理写入路径已锁定。**

| 验证项 | 结果与证据 |
|---|---|
| 首次 USB 安装 | 1.0.0 成功启动；外部 QSPI 更新槽 ready，容量 512 KiB。 |
| BLE 更新与试运行 | 1.0.0 → 1.0.1，confirmed=0；见 [试运行日志](ble_fota_test_only_serial.log)。 |
| 未确认回退 | Reset 后返回 1.0.0；见 [回退日志](ble_fota_rollback_serial.log)。 |
| 手动确认后保留 | 用户串口日志确认：1.0.1 执行 `/confirm` 后，重启仍为 confirmed=1。 |
| 配对持久化 | 用户确认 1.0.2 重启后无需忽略设备或重新配对即可连接。 |
| 自动确认 | 用户通过 Test & Confirm 升级到 1.0.3，串口显示 Confirmed。 |
| 错误密钥候选 | 离线验证拒绝；手机上传测试报告 Success，板子仍为 1.0.3。未记录具体拒绝阶段。 |
| 升级后无线业务 | 用户确认功能正常；未重新运行自动化全套测试。 |

损坏候选已通过离线拒绝检查；损坏下载和下载中断未单独进行板上测试。未制造程序崩溃；已验证的是未确认镜像在下一次复位时回退。

1.0.3 构建统计：应用 FLASH **248,760 B** / RAM **62,788 B**；MCUboot FLASH **39,120 B** / RAM **19,328 B**。团队私钥保存在仓库外。

构建精简复核：移除旧 SWD 分支后，使用 `-Fota` 重新构建 1.0.3 成功；应用 payload 与原演示 BIN 逐字节一致，MCUboot/应用大小及签名、QSPI、scratch 回退配置保持不变。未烧录设备，原演示 BIN 未修改。
