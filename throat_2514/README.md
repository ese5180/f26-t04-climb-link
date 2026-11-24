# Throat sensing（FS-2513P）

目前有两种运行方式。电脑版让板子通过 USB 发送 ADC 采样，由电脑校准和识别。板端实验版在 XIAO 上完成采样、校准和识别，将模板保存在板载 Flash；手机通过蓝牙提示用户，电脑波形窗口可选。

## Windows 启动入口

从仓库根目录 `f26-t04-climb-link` 打开 PowerShell，根据板子当前的固件选择一条命令。三个入口都使用 `matching_algorithm/.venv`，首次安装见[电脑版说明](matching_algorithm/README.md)。

| 运行方式 | PowerShell 命令 | 用途 |
| --- | --- | --- |
| 电脑版 · 四词校准 | `.\throat_2514\matching_algorithm\Start_Calibrated.cmd` | TS14 采样固件；电脑提示录入 LOWER、STOP、TAKE、BEGIN 各 6 遍，然后实时识别。 |
| 电脑版 · V1 固定模板 | `.\throat_2514\matching_algorithm\Start_V1.cmd` | 同一 TS14 固件；使用三份参考录音识别 TAKE、LOWER、STOP。新克隆需另行放入这三份录音。 |
| 板端实验版 · USB 监测 | `.\throat_2514\offline_calibration\Start_Monitor.cmd` | 需先刷板端实验固件；显示波形、板端切词窗口和上次判定。关闭窗口后板子仍能识别。 |

**板端只用手机也可以。** 给板子供电，在 Bluefruit Connect 打开 **ClimbLink Throat → UART**，发送 `START`，按提示每词说 6 遍。看到 `Ready` 即已保存；重启后可以直接使用。结果为四个词之一或 `UNKNOWN`。当前实验版独立运行，与正式 CLIMBER 向 BELAYER 转发指令的功能尚待集成。[板端构建、安装和使用说明](offline_calibration/README.md)

启动脚本只打开电脑程序。电脑版使用 TS14 数据流，板端监测使用 THM2 数据流；两者需要匹配各自的固件。同一 USB 串口一次只开一个窗口。更早的采集及 LOWER 验证工具见 [waveform_acquisition](waveform_acquisition/README.md)。
