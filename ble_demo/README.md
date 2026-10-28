# 双 XIAO nRF52840 BLE 业务通信原型

使用 nRF Connect SDK **v3.4.1**，目标 `xiao_ble/nrf52840`。两块板子分别运行 central 和 peripheral，无需手机、路由器或云端。Sense 板子也可使用此基础目标，本例不启用 IMU/麦克风。

本例支持预设业务指令和通用 BLE 文本，两边均可发送。单独输入 1–5 发送对应指令；其他文本按下文规则发送。每行最多 **160 字节**（UTF-8 中文通常每字占 3 字节），支持空格、数字、标点、制表符及 UTF-8 文本；空行忽略，超长或含不支持控制字符的行拒绝，不会静默截断。回车/换行是消息分隔符。尚未接入传感器、真人确认、震动马达或 OTA。绿色 LED 代表业务通道准备好。

## 业务指令与封装接口

| 数字 input | 指令 |
|---|---|
| 1 | TAKE |
| 2 | SLACK |
| 3 | STOP |
| 4 | LOWER |
| 5 | SAFE |

串口输入单个数字 `1` 到 `5` 并回车，调用业务指令接口；例如输入 `4`，假设 CLIMBER 发送，发送端输出 `ID：CLIMBER command LOWER sent input=4`，接收端输出 `ID：BELAYER received command LOWER input=4 from=CLIMBER`。其他文本使用通用接口。直接输入 `TAKE` 仍是普通文本，而不是业务指令。

要把数字 `1` 作为普通文本发送，输入 `/send 1`；要发送本地命令字面文本，可输入 `/send /status`。`/send ` 后面的内容最多 160 字节，原样作为文本发送。空文本拒绝。

- `src/ble_transport.c/.h`：BLE 连接、GATT、分包重组、接收回执和重连；`ble_send_text("hello")` 保留通用文本发送接口。
- `src/app_commands.c/.h`：预设业务指令；`app_send_input(1)` 和 `app_send_command(APP_COMMAND_TAKE)` 都可发送 TAKE。无效业务编号/枚举返回 `-EINVAL`，不调用发送。
- `src/main.c`：串口输入路由和接收显示；收到业务指令后可在 `received()` 中接入震动或 LED。

例如未来分类器输出编号后，可从主线程调用：

```c
app_send_input(4);                       // LOWER
app_send_command(APP_COMMAND_SAFE);      // SAFE
ble_send_text("sensor status: normal"); // 通用文本
```

每次发送需检查返回值，等待上条设备回执完成后再发送。接口只在应用主线程使用；传感器 ISR/其他线程应先投递事件给主线程。收到设备回执不等于真人确认。

业务指令使用独立的消息类型 3 和一字节指令编号，通用文本使用类型 1。因而普通文本 `TAKE` 或数字 `1` 与业务指令在接收端不会混淆。双方需烧录本版本才能识别新增业务指令；之前的通用文本帧格式保留。

## 参考 example

- [Zephyr central_hr](https://github.com/zephyrproject-rtos/zephyr/tree/main/samples/bluetooth/central_hr)：扫描、连接、发现 GATT 服务和订阅通知。本例采用相同 API 模式，使用自己的业务 UUID。
- [Zephyr peripheral](https://github.com/zephyrproject-rtos/zephyr/tree/main/samples/bluetooth/peripheral)：GATT server 与广播。
- [Nordic peripheral_uart](https://github.com/nrfconnect/sdk-nrf/tree/main/samples/bluetooth/peripheral_uart) 与 [central_uart](https://github.com/nrfconnect/sdk-nrf/tree/main/samples/bluetooth/central_uart)：NUS 双向数据示例，可作为另一条学习路径。本例没有直接复制 NUS sample，避免引入 DK 按键及异步 UART 等板级依赖。
- [Zephyr XIAO 文档](https://docs.zephyrproject.org/latest/boards/seeed/xiao_ble/doc/index.html)：板型、UF2 下载方法。

本机对应源码位于 `/opt/nordic/ncs/v3.4.1/zephyr/samples/bluetooth/` 和 `/opt/nordic/ncs/v3.4.1/nrf/samples/bluetooth/`；学习时优先看已安装 SDK 的版本。

## 编译

在本目录运行：

```sh
./build.sh peripheral
./build.sh central
```

脚本使用本机已安装的 SDK/toolchain，其他组员可通过 `NCS_SDK_DIR`、`NCS_TOOLCHAIN_DIR` 指定对应目录。在已激活的 nRF Connect SDK terminal 内也可直接运行：

```sh
west build -b xiao_ble/nrf52840 . -d build_central -- -DEXTRA_CONF_FILE=central.conf
west build -b xiao_ble/nrf52840 . -d build_peripheral -- -DEXTRA_CONF_FILE=peripheral.conf
```

Sysbuild 生成的 UF2 分别在 `build_central/ble_demo/zephyr/zephyr.uf2` 和 `build_peripheral/ble_demo/zephyr/zephyr.uf2`。构建目录不纳入 Git。

## 烧录（保留原厂 UF2 bootloader）

1. 快速双击其中一块板的 RESET，使它出现为 XIAO UF2 U 盘。
2. 查看该 U 盘中的 `INFO_UF2.TXT`，确认硬件身份。
3. 将 central UF2 拷贝到该盘，板子自动重启。另一块重复操作，烧 peripheral。

可以使用带检查的辅助脚本，卷名按 Finder 实际名称填写：

```sh
python3 flash_uf2.py central '/Volumes/XIAO-SENSE'
python3 flash_uf2.py peripheral '/Volumes/XIAO-SENSE 1'
```

U 盘名称和后缀不代表设备身份，可能每次变化。为了固定物理板的角色，应先用 `system_profiler SPUSBDataType` 获取 USB serial 和 BSD disk，再用 `diskutil info diskN` 查对应挂载点。最近一次已验证的分配：USB serial `BE086B1433A8BB39` 为 CLIMBER，`507BEA72820D742A` 为 BELAYER。烧录后用 `/status` 核对角色和 ID；串口号也可能变化。

UF2 完成后板子会自动重启，macOS 有时报告 EIO；这不能单独证明成功或失败，应以串口 ID、LINK READY 和真实通信验证结果为准。

本例使用板级 UF2 分区，应用起始地址应为 `0x27000`。不要用整片擦除或随意写入其他 bootloader。

## 手动操作

两个 USB 串口各开一个终端，115200 baud、DTR 开启，命令以回车结束。串口编号可能变化，可用 `python3 -m serial.tools.list_ports -v` 查找。

ID 确认完成、LINK READY 后，输入通用文本并回车，例如从 CLIMBER 发送 `hello 123`：

发送端：`ID：CLIMBER data hello 123 sent`

接收端：`ID：BELAYER received data hello 123 from=CLIMBER`

保留两个完整匹配的本地命令：`/status` 查看角色、连接和待确认状态；`/disconnect` 主动断开以测试自动重连。无斜杠的 `status`、`disconnect` 都作为普通文本发送。

central 通过 GATT write without response 发送，peripheral 通过 notification 发送。长文本按 14 字节数据片段传输，接收端按序重组，仅收到完整消息后打印；UTF-8 字符跨包也会原样重组。发送成功输出表示本地 BLE API 接受了全部数据包；应用层接收回执在后台处理，成功发送后，`pending` 从 1 恢复为 0 表示已收到回执；但初始空闲、发送失败或超时也可能为 0，因此不能仅凭 `pending=0` 判断送达。超时显示 `DELIVERY_UNKNOWN`，不自动重发；等待回执期间新的发送返回 `-EBUSY`，串口显示 `send failed err=...`。

## 自动硬件验证

需要 pyserial；本机 Nordic toolchain Python 已安装。关闭占用这两个串口的其他程序：

```sh
python3 smoke_test.py /dev/cu.CENTRAL_PORT /dev/cu.PERIPHERAL_PORT
```

脚本检查本机和伙伴 ID、五个数字指令的双向收发、通用文本与指令的区分、`/send` 转义、中文、14/15/160 字节分包、161 字节输入拒绝、设备接收回执，以及断线重连后先打印 `pair device confirmed` 再进入 LINK READY 和继续收发。必须看到最终 PASS 才能认定这些硬件测试通过。

## 协议

自定义 service UUID：`e5180001-2026-4000-8000-00000000d004`。RX write UUID 将首段改为 `e5180002`；TX notify UUID 为 `e5180003`。

每个 BLE 数据帧不超过 20 字节，不依赖 MTU 协商。数据帧：类型 1（1 字节）、消息 ID（4 字节小端）、片段序号及最后一包标志（1 字节）、最多 14 字节原始文本。回执帧：类型 2（1 字节）、消息 ID（4 字节小端）。发送端与接收端都需更新到此版本，不兼容之前的 ASCII 命令协议。

本例只建立一个连接，并按自定义 service UUID 自动选择对端。**尚未实现可信身份绑定、强制加密/认证或唯一设备配对**；SMP 支持并不代表链路已经安全。多组相同固件同时上电时可能连错设备。角色 ID 检查已经实现；后续仍需可信身份认证、真人 ACK、传感器输入和输出反馈，并按实际环境测量距离、延迟、丢包和断线行为。OTA 的 MCUboot、签名、外部 Flash 分区属于后续独立工作。

## 伙伴 ID 确认

central.conf 定义本机 `CLIMBER`、目标 `BELAYER`；peripheral.conf 反过来定义，并将 BLE 广播名称分别设置为 CLIMBER 和 BELAYER。所有 ID 集中在角色配置中。

BLE 连接、服务发现和订阅完成后，只说明 CHANNEL READY。随后双方交换本机 ID 和预期伙伴 ID，并互发确认；只有收到匹配的伙伴声明和确认后，才打印：

```text
pair device confirmed
LINK READY self=CLIMBER partner=BELAYER
```

另一端的 self 和 partner 相反。绿色 LED 和 `ble_transport_ready()` 均在 ID 确认后才变为可用。未确认时拒绝收发业务数据；身份不符或 5 秒未确认则断开，之后自动重试。断线重连时重新确认，不跳过握手。握手帧是独立类型 4（ID 声明）和 5（确认），包含两个 8 字节零填充的 ID 字段，不占用业务文本内容。

这里是明文角色 ID 检查，没有安全配对、绑定或密码学认证；多组同名设备仍可能互连。

`tests/peer_identity_test.c` 可在宿主机编译运行，覆盖相反角色、错误伙伴、错误来源、错误长度和非规范字段；硬件 smoke_test.py 在重连后检查确认信息先于业务 READY。

启动时以及输入 `/status` 时均打印 `current device id: CLIMBER` 或 `current device id: BELAYER`。串口编号受插拔及枚举顺序影响，以此输出确认实际角色。

## 日志 ID 前缀

业务发送/接收日志以本机 `ID：CLIMBER` 或 `ID：BELAYER` 开头。接收行额外标注 `from=伙伴ID`，例如 `ID：CLIMBER received command SLACK input=2 from=BELAYER`。发送失败日志也带本机 ID。

## 当前验证结果

最新双板验证全部通过，记录见 `validation/id_prefix_test.log`；其他测试记录及说明在 `validation/`。目前本机串口分配为 CLIMBER `/dev/cu.usbmodem101`、BELAYER `/dev/cu.usbmodem1101`，请以实际 `/status` 为准。代码和文档仍在本地仓库，尚未由助手提交或推送到 GitHub。
