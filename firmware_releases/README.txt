ClimbLink 固件选择说明

做 OTA 演示时，用 CLIMBER 1.0.5 作为起点，升级到 CLIMBER 1.0.6。
使用当前集成功能时，CLIMBER 选 1.0.8，BELAYER 选 1.1.1，并按板子的角色选文件。

1.0.5  历史演示起点
  CLIMBER 和 BELAYER 各有自己的 OTA 包和 USB 首装包。CLIMBER 1.0.5 是演示
  手机升级的起点。BELAYER 1.0.5 是保留的历史版本，已有 Fleet 心跳和手机转发记录。

1.0.6  CLIMBER 历史演示目标
  本目录保留的是原版 CLIMBER-1.0.6-signed.bin。在 1.0.5 的 CLIMBER 上开启
  手机维护模式后，用这个文件演示 OTA 升级。本目录中 1.0.6 只有 CLIMBER 的 OTA 包。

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

怎么选文件
  *-usb-install.uf2   全新板通过电脑 USB 首次安装。一个 UF2 包含引导程序和应用。
  *-signed.bin       已支持 OTA 的板子，通过手机更新时选择对应角色的签名固件。
  例如，全新的 CLIMBER 板要做历史演示，先用 CLIMBER-1.0.5-usb-install.uf2 首装，
  再通过手机选择 CLIMBER-1.0.6-signed.bin。全新板安装当前集成版时，
  CLIMBER 选 CLIMBER-1.0.8-usb-install.uf2，BELAYER 选 BELAYER-1.1.1-usb-install.uf2。
