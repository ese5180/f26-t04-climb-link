# FS-2513P 离线校准实验版

目标硬件为有 UF2 启动器的 XIAO nRF52840 / Sense 和原 FS-2513P 模拟前端。前端输出接 D0/A0 (P0.02/AIN0)，与板子共地。电池或 USB 可单独供电。识别不向 BELAYER 发送任何指令；无业务链路或维护模式。请使用实验板。

## iPhone 首次校准

无需 Mac 的方式：提前安装 Adafruit **Bluefruit Connect**。到现场后可关闭 Wi-Fi 和蜂窝数据，保留蓝牙。打开 App，选择 **ClimbLink Throat → UART → Text/ASCII**。手机只传送控制和状态文本，录音、检测和模板都在板上处理。

1. 等待 `NOT Calibrated`。终端没有提示时发送 `STATUS`。
2. 戴好贴片，保持安静，发送一次 `START`。看到 **SAY LOWER once now (1/6)** 后才说一遍，随后安静。下一次提示自动出现。
3. 依次录 LOWER、STOP、TAKE、BEGIN，每词六个有效样本。`Saved n/24` 表示本轮进度。超时或无效只重试当前遍。校准时断开手机会暂停，重连后发送 `GO`。发送 `CANCEL` 放弃本轮，保留以前完整保存的模板；校准中途掉电也只恢复此前的完整模板。
4. 收到 `Ready` 后，四个词的模板和时长已整体写入板载 flash。正式识别时手机可以断开，接受一个词会短闪板载红灯，不确定的结果记为 UNKNOWN。重连后发送 `STATUS` 可查看最近一次结果。

**断电验收**：完成校准看到 Ready → 断开手机 → 给板子断电并重新上电 → 等约 1 秒保持安静 → 不连手机，说一次已校准的词 → 重连 UART 并发 STATUS。记录是否直接回到 Ready、Last 是否与实说词相符。Last 本身只在本次上电期间保留。分别验证四个词；保存成功、能检测发声、能够正确分类是三项不同检查。

## 构建与安装

开发环境为 Windows PowerShell 和 Nordic NCS 3.4.0。从仓库根目录执行：

```powershell
.\throat_2514\offline_calibration\build.ps1 -BuildDir C:\ncs\tmp\throat-lab-v2
```

脚本只构建。检查启动盘 INFO_UF2.TXT 型号和目标设备身份后，把输出的 `zephyr/zephyr.uf2` 复制到备用板 UF2 启动盘。实验版提供只读 USB 波形接口，重新进入 UF2 可双击 RESET。这个镜像只更新应用分区。

## 专用 iPhone 界面

`iphone/ThroatCalibration.xcodeproj` 提供 SwiftUI / CoreBluetooth 界面，扫描同一服务，显示固件给出的词、次数和重试提示，可开始、继续、取消。工程无第三方包。自编译安装需要在 Mac 上用 Xcode 选择签名团队、唯一 Bundle ID 和 iPhone 目标设备；Windows 下提供的是源码。两种手机入口使用同一固件、同一套模板和 Nordic UART Service，无需网络服务。

## 板端行为及限制

- 8 kHz、12 位 ADC 分块采集。按桌面版在最近五秒内插值，双向带通、滑窗 RMS 和自适应门控定位词；有声后等待约 350 ms 静默。ADC 分块采集可能引入间隙，按提示分开说词。
- 256 点 Hann 频谱、80 点步长、侧翼背景扣除、12 个频带、32 个时间点；归一化模板与时长确认用于拒绝不确定候选。重新佩戴可能需要重新录制。
- 每 24 个有效样本生成一个带版本的模型，单记录写入 NVS，配置记录 CRC。没有训练好的模型时不执行词分类。单样本 Accepted 表明信号通过质量门控，不代表核实了用户说的是提示词。
- 实验 BLE 服务允许附近一部手机连接并发起校准。此版不含用户绑定；实际设备集成前须明确进入和授权校准的交互。
- 新版使用不同格式的模板，第一次使用须重新校准。在电脑上运行相同的板端 C 算法，对已有 24 段校准录音逐条留一，和 Python 基准比较。两者切词边界和分类结果 24/24 相同。两者对真实标签的正确数均为 LOWER 6/6、STOP 6/6、TAKE 0/6、BEGIN 0/6。本结果只覆盖这批历史片段。

## Windows USB 波形

从仓库根目录运行以下命令，手机可同时保持 Bluefruit UART 连接。

```powershell
.\throat_2514\offline_calibration\Start_Monitor.cmd
```

电脑显示 ADC 电压、板端标记和识别状态。校准通过手机启动。断开电脑后，用电池给板子供电即可继续使用已保存的模型。