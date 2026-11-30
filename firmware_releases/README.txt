ClimbLink 固件选择说明

做 OTA 演示时，用 CLIMBER 1.0.5 作为起点，升级到 CLIMBER 1.0.6。
使用带点头确认和按钮回执的板端语音识别时，CLIMBER 和 BELAYER 都选 1.1.5，并按角色选文件。

1.1.5  USB 命令回显与手机重新配对
  延续 1.1.4 的 CLIMBER 语音指令点头确认与 BELAYER 按钮人工回执。
  CLIMBER 的 USB 命令直接回显；OTA 模式主动请求手机链路加密，
  配对密钥计算优先于喉部识别线程运行。
  iPhone 忽略设备后，可在对应板子的 USB 命令口输入 /unpair phone，
  再用 Device Manager 配对并发送 Hello。CLIMBER 先输入 /ota on。
  已知手机记录会被删除；只有一条记录时直接删除；多条且无法区分时全部保留。
  测完手机后，CLIMBER 输入 /ota off 恢复与 BELAYER 的业务连接。

1.0.5  历史演示起点
  CLIMBER 和 BELAYER 各有自己的 OTA 包和 USB 首装包。CLIMBER 1.0.5 是演示
  手机升级的起点。BELAYER 1.0.5 是保留的历史版本，已有 Fleet 心跳和手机转发记录。

1.0.6  CLIMBER 历史演示目标
  本目录保留的是原版 CLIMBER-1.0.6-signed.bin。在 1.0.5 的 CLIMBER 上开启
  手机维护模式后，用这个文件演示 OTA 升级。此版本仅归档 CLIMBER 的 BIN 和 ELF。

1.0.8  双端集成版
  CLIMBER 含 IMU 手势输入、手机 OTA 和 Fleet。串口输入 /ota on 进入手机维护模式，
  输入 /ota off 恢复与 BELAYER 通信。
  BELAYER 含业务指令接收与回执、低功耗控制、手机 OTA 和 Fleet。
  两端的 1.0.8 均已编译、验签，集成后的整套功能仍待上板验证。

1.1.1  BELAYER 指令反馈与自动 USB 烧录
  收到 CLIMBER 指令后，RGB 按指令颜色双闪，DRV2605L 马达随每次亮灯震动。
  保留手机 BLE OTA 和 Fleet。已在 BELAYER 上验证串口自动进入 UF2、USB 烧录，
  以及重启后显示 1.1.1 且 BLE 更新槽可用。
  USB 安装选 BELAYER-1.1.1-usb-install.uf2，手机 BLE OTA 选
  BELAYER-1.1.1-signed.bin。从旧版经 USB 首次安装时，手动双击 RESET。
  装入 1.1.1 后，后续 USB 更新可用 ble_demo/fota/flash_belayer.py
  通过串口让板子进入 UF2 模式。脚本用法见 ble_demo/fota/README.md。

1.1.2  板端语音校准与识别
  CLIMBER 通过手机蓝牙 UART 引导校准，在板上保存模板并识别 LOWER、STOP、
  TAKE、BEGIN。UNKNOWN 仅在本地显示。此构建关闭 IMU 手势输入，保留 Fleet 和 OTA。
  BELAYER 新增 BEGIN（协议值 6）的接收、反馈与 ACK，保留原有指令和低功耗控制。
  同一集成方案此前以测试版本号 1.2.0 验证了语音发送和对端接收。测试中
  CLIMBER USB 命令口能接收输入，但文字回显异常。1.1.2 发布包尚未上板复测。

怎么选文件
  *-usb-install.uf2   全新板通过电脑 USB 首次安装。一个 UF2 包含引导程序和应用。
  *-signed.bin       已支持 OTA 的板子，通过手机更新时选择对应角色的签名固件。
  <角色>-<版本>.elf   在 nRF Cloud 的 Software → Symbol Files 上传，用于解析该固件的崩溃记录。
  例如，全新的 CLIMBER 板要做历史演示，先用 CLIMBER-1.0.5-usb-install.uf2 首装，
  再通过手机选择 CLIMBER-1.0.6-signed.bin。全新板安装当前集成版时，
  CLIMBER 选 CLIMBER-1.1.2-usb-install.uf2，BELAYER 选 BELAYER-1.1.2-usb-install.uf2。

每次发布时一起归档 BIN 和 ELF
  在清理构建目录之前，从同一次构建的 ble_demo/zephyr/ 复制 zephyr.signed.bin 和
  zephyr.elf 到本目录，分别命名为 <角色>-<版本>-signed.bin 和 <角色>-<版本>.elf。
  核对两者的 GNU Build ID 一致。ELF 选应用的 ble_demo/zephyr/zephyr.elf。

已归档的应用符号（角色、版本和 GNU Build ID）
  CLIMBER 1.0.5  b10767767f2af97242381b8e91385f455a0eb8b5
  BELAYER 1.0.5  ca3dc8489f2407fe01ad913c54f4e169594fd7be
  CLIMBER 1.0.6  9e9ab72c331bd96ef645f0d389883181ed990b83
  CLIMBER 1.0.8  85682dea8bcc6ff4057c3c80dd296200fd6c022e
  BELAYER 1.0.8  b209a30ec27d51497c5b5bb6cde450d83e777f6f
  CLIMBER 1.1.2  e9846d2030fb9506332f724bb82f5628a0358c77
  BELAYER 1.1.2  7cb4bd4bb711b894226b0360a0c5e71e8d9eb75d
  BELAYER 1.0.5 的 ELF 从团队 nRF Cloud Symbol Files 按完整 Build ID 取回。
  BELAYER 1.1.1 已归档 BIN 和 UF2，该次构建的应用 ELF 待补。
