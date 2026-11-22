# Climblink FS-2513P

FS-2513P 经 MCP6002 接 XIAO nRF52840 的 D0/A0，XIAO 通过 USB 发送 8 kHz TS14 数据。固件与早期 LOWER 匹配程序位于历史目录 [Throat_FS2514](../Throat_FS2514/README.md)，接线见[交接文档](../Throat_FS2514/HANDOFF_中文.md)。

## Windows 实时运行

插入已运行 TS14 固件的板子，一次打开一个串口窗口。

| 用途 | 双击启动 |
|---|---|
| TAKE、STOP、LOWER 三口令基线 | [Start_V1.cmd](Start_V1.cmd) |
| 增加 WATCH ME 的四口令实验版 | [Start_Four_Commands.cmd](Start_Four_Commands.cmd) |
| 每段五次的带标签录制 | [Record_Words.cmd](Record_Words.cmd) |
| STOP、TAKE 每段十次录制 | [Record_Stop_Take.cmd](Record_Stop_Take.cmd) |

在四口令窗口中，单窗口沿用三口令模型。相邻两个振动窗口才进入 WATCH ME 判定。要切回基线，关闭四口令窗口并启动三口令版。日常保存的数据写入本地 `sessions/`；只有固定选定的录音参与实时模板计算。

启动器可复用 `../Throat_FS2514/.venv`。在新环境中，从本目录运行：

```powershell
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
```

## 离线回放

在本目录使用上述 Python 环境运行 `watch_me_replay.py`，可复查三声 WATCH ME 和 25 对人工缩短停顿的相邻指令。该压力测试参与过门槛选择，结果用于回归核对。
