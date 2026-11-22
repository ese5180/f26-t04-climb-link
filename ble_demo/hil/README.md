# Logic 2 自动采集与 GPIO 时序分析

## imu13 默认指令编码布局

新固件使用 `--layout coded`（脚本默认），接线仍为通道 0→D0、通道 1→D1、GND。
D1 为识别过程高电平，成功后低电平间隔 20 ms，再追加以下高电平尾码：

| 尾脉宽 | 本地识别结果 |
|---|---|
| 10 ms | 唤醒 |
| 20 ms | TAKE |
| 30 ms | SLACK |
| 40 ms | LOWER |
| 50 ms | SAFE |

解码容差为标称尾脉宽 ±3 ms，低电平间隔允许 15-25 ms。报告列出各指令次数
和每次过程耗时。失败不追加尾码，BLE 发送失败仍可能有本地成功尾码。
旧 imu10-12 须显式指定 `--layout combined`；新旧编码的 20/40 ms 含义不同。

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --seconds 30 --serial-port COM32 --layout coded --output .\ble_demo\hil\runs\coded-001
```

## imu10-12 历史合并布局

imu10-12 使用 `--layout combined`，只录制通道0→D0、通道1→D1，另接GND。
D1 第一段高电平是识别尝试过程；间隔20 ms后，尾随20 ms表示唤醒成功，
尾随40 ms表示本机指令识别成功。失败不追加尾脉冲，固定尾码不计入识别耗时。
解码接受15–25 ms低间隔、16–24 ms唤醒尾码、36–44 ms指令尾码；
其他波形不视为成功。固件每帧后保护100 ms，期间不开始新识别，避免失败候选
被误当成成功尾码。GPIO读取仍继续。

报告的成功耗时只统计带有效尾码的过程，未确认成功的尝试单独计数。
即使本机识别成功，BLE仍可能失败；仍需串口和对端回执验证送达。
采集结尾可能截断成功尾码，须保留足够录制余量，不能将未确认一律解释为失败。
旧数据必须明确指定布局：imu9为 `--layout process`（三通道），imu8及以前为
`--layout legacy`。下文对应旧布局的历史说明不能套用于imu10。

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --seconds 30 --serial-port COM32 --layout combined --output .\ble_demo\hil\runs\combined-001
```

## imu9 三通道计时更新

默认 `--layout process` 用于 imu9：通道0接D0，通道1接D1，**新增通道2接D2**。
D0仍测读取间隔/耗时；D1高电平表示双点头唤醒尝试正在进行，D2表示指令识别尝试
正在进行。脉宽是真实的尝试过程时长，不再按50/100 ms猜测事件类型。
可能包含动作、保持、回正、暂停和超时；不是纯CPU计算耗时，也不代表物理动作起点。
串口新增 `IMU TIMING ... BEGIN/END` 和 `result`，需用它区分成功、候选退出或取消。
报告中的计数和时长包括取消的尝试，不能全部当作成功样本。

下文旧的双通道50/100 ms标记说明只适用于 imu8及更早版本，采集或离线分析旧数据时
加 `--layout legacy`。原始波形和旧报告无需改写。新旧布局不可混用。

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --seconds 30 --serial-port COM32 --layout process --output .\ble_demo\hil\runs\process-001
```

本目录准备作业 3.7 的仪器反馈环节：Codex/脚本启动采集，你完成物理动作，
脚本保存波形和测量报告，再根据结果决定是否调整固件。
该工具不修改或烧录固件，也不自动执行头部动作。

## 当前验证范围

- 在本机 Python 3.12.6 独立环境中安装 `logic2-automation==1.0.11`、`pyserial==3.5`。
- 自动启动并连接 Logic 2，实际查询到软件版本 2.4.41。
- 使用显式模拟设备运行采集、SAL 保存、CSV 导出及报告生成。
- 离线测试覆盖 change-only CSV、脉宽、漏周期、截断脉冲、无信号及错误输入。
- **没有实机分析仪测量结果。模拟结果不证明开发板性能或动作识别正确率。**

## 安装与环境

项目根目录可使用以下命令创建独立环境，避免影响 NCS：

```powershell
C:\Python312\python.exe -m venv .\ble_demo\hil\.venv
.\ble_demo\hil\.venv\Scripts\python.exe -m pip install -r .\ble_demo\hil\requirements.txt
```

本次已配置的环境位于 `D:\ncs\tmp\climblink-hil-venv`。
以下示例在项目根目录执行，使用该环境。换电脑时替换 Python 和 Logic 安装路径。

## 连接检查

自动启动一个由脚本管理的 Logic 实例，执行完成后关闭该实例：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py probe --launch
```

默认只列出真实设备。加入 `--demo` 才会列出模拟设备。
若要连接你手动打开的 Logic，先在 Preferences 中启用 Automation Server，
默认端口 10430，然后省略 `--launch`。使用已有实例时脚本只关闭 API 连接，
不负责退出用户的软件。`--logic-path` 可指定其他 Logic.exe 路径。

## 实机接线与采集

| 分析仪通道 | 开发板 | 作用 |
|---|---|---|
| Digital 0 | D0 / P0.02 | 每次尝试读取 IMU 的高电平标记 |
| Digital 1 | D1 / P0.03 | 唤醒约 50 ms、指令识别约 100 ms 标记 |
| GND | GND | 共地 |

使用兼容 3.3 V 的数字输入。默认关闭模拟采集，不添加分析仪侧毛刺滤波。
并非所有型号都支持选择电平阈值；仅支持的型号才传 `--threshold 3.3`。

先只连接一台真实分析仪；多台设备时，通过 `--device-id` 明确选择。
下面自动采集 15 秒，显示 `CAPTURING hardware` 后开始做标记好的动作：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --seconds 15 --output .\ble_demo\hil\runs\take-001 --note "双点头唤醒，再抬头保持并回正；期望一次TAKE"
```

每次使用新的输出目录，脚本拒绝覆盖已有采集目录。采集时长限定在 60 秒以内。
默认采样率 1 MS/s；实际型号不支持时通过 `--rate` 改为 Logic 界面支持的值。
通道接法改变时，分别传 `--sample-channel` 与 `--event-channel`。

### 同步保存串口信息

先关闭 VS Code Serial Monitor，释放 COM32，然后加入 `--serial-port COM32`：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --seconds 15 --serial-port COM32 --output .\ble_demo\hil\runs\slack-001 --expected-wakes 1 --expected-commands 1 --note "双点头唤醒，再低头保持并回正"
```

脚本关闭连续样本打印，查询设备状态和版本，再后台记录事件及回复，不重置开发板、
不改变 pitch 方向。串口日志的时间来自电脑单调时钟，与 Saleae 采集时钟没有精确同步；
不能用它们直接计算毫秒级跨设备延迟。脚本结束后串口监视器可重新打开。

## 输出与分析范围

| 文件 | 内容 |
|---|---|
| `capture.sal` | Logic 可重新打开的原始采集 |
| `digital.csv` | 两通道原始电平变化数据 |
| `session.json` | 设备、软件版本、配置、操作者说明及错误状态 |
| `report.json` | 可供 Codex/脚本读取的测量统计及检查结果 |
| `report.md` | 可直接阅读的时序报告 |
| `serial.jsonl` | 可选串口信息与主机接收时间 |

报告计算 D0 相邻上升沿间隔、读取高电平宽度的最小/最大/均值/中位数/P95/标准差，
并统计偏离选定目标的周期。初始目标为 20 ms、容差为 ±5 ms；**这是可调整的候选
验收条件，不是老师规定的容差，也不代表当前固件已经满足。**
可使用 `--period-ms`、`--tolerance-ms` 调整。

D1 的 30–75 ms 脉冲记为唤醒候选，80–140 ms 脉冲记为指令候选，其他宽度标记为未分类。
这些只是脉宽候选；主线程阻塞可能拉长脉冲，必须结合串口确认事件。
`--expected-wakes` 和 `--expected-commands` 比较的是候选数量。
采集边界上未完整录制的脉冲不计入完整脉宽和数量，并明确警告。

限制：

- D0 包括读取失败的尝试，不能证明每次成功获取了新样本或 I²C 数据正确。
- D1 不能区分 TAKE 与 SLACK，也不能证明 BLE 投递或真人确认。
- 仅凭这两条波形不能测出物理动作角度或证明 300 ms 保持要求正确。
- 还需要已知角度/动作标签、串口数据、重复试验及误触发试验。
- 报告的 PASS/FAIL 仅针对列出的检查项，没有“整个功能已通过”的自动结论。

## 无分析仪时的软件演练

先 `probe --launch --demo` 查询模拟设备 ID。示例：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py capture --launch --demo --device-id F4243 --seconds 1 --output .\ble_demo\hil\runs\simulation-001
```

所有输出标记 `simulation`。模拟波形不是我们的固件信号，时序检查不通过也属正常，
不能纳入作业的实测结果。未传 `--demo` 时，脚本绝不会自动退回模拟设备。

## 离线重新分析

无需 Logic 或分析仪即可重新分析导出的 CSV：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe .\ble_demo\hil\logic_hil.py analyze --csv .\ble_demo\hil\runs\take-001\digital.csv --output .\ble_demo\hil\runs\take-001\analysis
```

离线来源默认标记 `unverified`；确认是实际仪器数据后才使用 `--evidence hardware`。
重新分析不能覆盖已有来源的真实性判断。CSV 必须为时间升序的 Logic 原始导出格式。

运行离线测试：

```powershell
D:\ncs\tmp\climblink-hil-venv\Scripts\python.exe -m unittest discover -s .\ble_demo\hil -p "test_*.py" -v
```

官方接口参考：

- https://saleae.github.io/logic2-automation/getting_started.html
- https://saleae.github.io/logic2-automation/automation.html
- https://github.com/saleae/logic2-automation
