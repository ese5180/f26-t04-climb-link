# Throat 采集与识别 2.0

当前入口：`Start_Calibrated.command`（macOS）或 `Start_Calibrated.cmd`（Windows）。

- 顺序：LOWER → STOP → TAKE → BEGIN，每词六次，共二十四次。
- 提示“现在说一次”后读一次，自动检测发声结束；全部完成后进入实时识别。
- 整词边界：前留 250 ms，词内间隔不足 350 ms 合并，连续静音 350 ms 后结束，后留 100 ms。校准与实时比较一致；绿色显示整词范围。
- 特征仍使用队友的背景扣除时频特征，模板取六次均值；比较分数、领先幅度和时长辅助公式不变。
- 纵轴固定 1.4–1.9 V；WATCH ME 不参与当前采集。
- 数据保存到 `sessions/calibration/`，仅本机保留，不纳入 Git。换人、换佩戴或重新开窗口后重新校准。

## 独立运行环境

在本目录创建环境，已不依赖仓库根目录的旧 Throat 文件夹。

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python -B calibrated_live.py
```

Windows 使用 `py -3 -m venv .venv`，然后 `.venv\Scripts\python.exe -m pip install -r requirements.txt`。

只打开一个占用 USB 串口的窗口。开发板需运行 8 kHz TS14 固件，原始波形来自喉部传感器而非电脑麦克风。启动窗口不会烧录固件。

## 文件

- `calibrated_live.py`：逐词校准界面与模板构建。
- `whole_word.py`：当前整词分段。
- `waveform.py`、`paired_features.py`：波形界面与原特征/分类逻辑。
- `ts14.py`、`activity.py`：USB 数据读取与原振动核心检测。
- `test_calibrated_live.py`：离线回归检查。
- `../waveform_acquisition/`：保留的采样固件与队友历史工具。

原三口令和 WATCH ME 实验入口保留供对照，继续使用其固定模板；并非当前 2.0 采集入口。

## 版本

- `1508e40`：采集版本 1.0，每词十次，原窄区间截取。
- 2.0：整词截取，新增 BEGIN，每词改为六次。

运行 `.venv/bin/python -B test_calibrated_live.py` 检查流程。识别仍为个人模板实验，没有确认跨人准确率，也不发送 BLE 命令，不能替代标准攀岩保护流程。
