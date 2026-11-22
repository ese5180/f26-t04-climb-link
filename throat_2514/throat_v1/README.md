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

## 每次佩戴后先校准（新增）

原三口令、四口令入口保持原行为。新增入口只替换模板来源：

| 模式 | Windows | macOS（本机环境） |
|---|---|---|
| LOWER / STOP / TAKE，每词十次 | `Start_Calibrated.cmd` | `Start_Calibrated.command` |
| 再加入 WATCH ME，每词十次 | `Start_Calibrated_Four.cmd` | `Start_Calibrated_Four.command` |

1. 关闭其他占用串口的窗口，接好开发板，固定传感器。
2. 打开新增入口，点击“开始校准 / 继续”。
3. 顺序为 LOWER → STOP → TAKE → WATCH ME（仅四口令模式）。界面显示词名、1–10 次数和原始实时波形。
4. 只在显示“现在说一次”后读一次。发声结束并保持静音后自动保存，无需手动停止；等待下一次提示。词间自动预留准备时间，并要求安静后才提示。
5. 每词成功十次才进入下一个词。无完整事件、过大采样缺口或饱和不计数。WATCH ME 必须仍满足原算法的两段事件、间隔不超过 180 ms；这不是新增的词语判断规则。
6. 全部完成后自动进入识别，不再读固定历史模板。可以暂停采集或点击“全部重新校准”；旧数据仍保留在磁盘。

三口令特征仍调用 `paired_features.event_vectors(...)["subtracted"]`，十次取均值，时长取中位数。比较仍调用原 `waveform.classify`；四口令继续用原 `PairModel.decide` 和原分组流程，所有比较阈值不变。WATCH ME 的整体特征及两段描述符改由本轮十次采集生成。

本轮数据保存在 `sessions/calibration/时间-编号/`：每次 NPZ 含原始 ADC、时间戳、检测区间和特征；完成后另存 `models.npz`、`manifest.json`。当前每次打开都重新采集，不自动恢复旧校准。`models.npz` 保存三口令均值；WATCH ME 的原始样本保留在对应 NPZ，运行时模型在内存中。

仅增加校准流程，未修改固件、原始显示方式、发声检测器、原比较函数或判定阈值。原窗口构造函数只新增可选模板参数，原启动方式不受影响。

离线回归检查：`python -B test_calibrated_live.py`。涵盖静音结束、WATCH ME 双段要求、与原特征一致性、40 次校准推进，以及原判定函数未变；不代表真实发声识别率验证。

### 当前模式更新

新增校准流程暂时关闭 WATCH ME，只采 LOWER → STOP → TAKE，各十次，共三十次。请使用 `Start_Calibrated.command`（Mac）或 `Start_Calibrated.cmd`（Windows）。旧的 Calibrated_Four 启动器及 `--four` 参数暂时也进入三口令校准；队友原来的 `Start_Four_Commands.cmd` 不作修改。上面的四口令校准说明仅记录预留实现，当前不启用。
