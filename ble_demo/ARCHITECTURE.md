# 核心框架

## 代码分工

| 文件 | 核心职责 |
|---|---|
| `src/main.c` | USB 串口输入、命令分流、主循环、接收显示和 LED。UART 回调先收进队列，主循环再处理。 |
| `src/app_commands.c` | 将 1–5 映射为 TAKE、SLACK、STOP、LOWER、SAFE。 |
| `src/ble_transport.c` | BLE 连接、GATT 收发、分包重组、设备回执、重连；FOTA 配置下加载保存的配对信息。 |
| `src/peer_identity.c` | 检查 CLIMBER/BELAYER 角色是否互相匹配；这是业务检查，不是密码学认证。 |
| `src/fota_support.c` | BLE 更新服务发现、`/version`、`/confirm`、`/diag`。镜像接收由 Zephyr MCUmgr 处理。 |

## 无线数据流

```text
串口输入 → main → 业务指令或普通文本 → BLE transport
另一块板 → 重组消息 → main 显示/蓝灯 → 自动设备回执
```

CLIMBER 扫描并连接，用 GATT write 发送；BELAYER 广播等待连接，用 notification 发送。两端都能发送业务。20 字节帧承载最多 14 字节消息负载，长消息分包，单条最多 160 字节。

## 固件更新

```text
手机 → BLE SMP/MCUmgr → 应用写入外部更新槽
Reset → 原厂启动链 → MCUboot 验证/切换 → 签名应用
```

MCUboot 是二级启动程序。签名验证负责来源与完整性；试运行、功能检查和确认负责决定是否保留新版。未确认试运行在下一次复位时回退。

配置入口：`fota/app.conf`（更新服务）、`fota/sysbuild.conf`（MCUboot/签名）、`fota/mcuboot.conf`（启动程序配置）、`fota/usb_partitions.overlay`（当前分区）。完整启动图见 [CHECKOFF.md](CHECKOFF.md)。
