# 室内环境监测与智能调节系统

2026 秋季学期《Qt 应用程序开发》课程设计（题库第 2 题）。

- 学号：2023415100130
- 姓名：翁丞贤
- 开发环境：Windows 11 + Qt 6.11.2（MinGW 64-bit）+ C++17 + qmake

本系统由两个独立可执行程序组成：

| 程序 | 作用 |
| --- | --- |
| `envmonitor.exe` | Qt 桌面监控端：QTcpServer 监听 `127.0.0.1:9527`，接收模拟设备遥测，展示界面、存入 SQLite、下发控制命令 |
| `simulator.exe` | 设备模拟器：模拟客厅 / 卧室 / 书房三个环境节点，每个节点一条独立 TCP 连接，周期上报温湿光数据并响应控制命令 |

无硬件条件下采用“主程序 QTcpServer + 独立模拟器 exe + 真实本机 TCP 回环”的纯软件路线，数据必须经过 socket 传输、JSON 解析、业务处理和入库，界面中不直接生成随机遥测值。

## 功能清单

1. **登录与权限**：管理员 `admin / admin123` 可控制设备与修改阈值；访客 `guest / guest123` 只读查看。
2. **实时监控**：左侧设备列表（状态、温度、湿度、光照、风扇、灯光及越限着色），右侧选中节点的数值卡片、阈值提示、在线徽标与执行器控制按钮；下方两张 Qt Charts 曲线（温湿度双轴曲线、光照曲线）。
3. **自动调节**：开启后温度超过上限自动下发开风扇命令（回落至上限以下 2℃ 自动关闭）；光照低于下限自动开灯（回升 100lx 以上自动关闭）。手动操作后的执行器不会再被自动逻辑关闭。
4. **历史查询**：按房间和起止时间查询 SQLite 遥测记录，`QSqlTableModel` + `QTableView` 展示，支持排序与 CSV 导出（UTF-8 BOM）。
5. **阈值配置**：按房间与监测项编辑上下限，输入范围与大小关系校验，保存后立即影响告警判断与自动调节；右侧表格总览九项配置，点击行可回填表单。
6. **通信日志**：展示上行 / 下行 / 系统日志（时间、方向、设备、类型、说明、原始报文），支持按方向过滤与清空。
7. **设备模拟**：三个房间节点各自建立 TCP 连接；可调温度 / 湿度 / 光照基准与上报周期、自动波动；支持单节点在线/离线切换、暂停上报（模拟心跳丢失）、关闭自动应答（模拟命令超时）。

## 技术模块与实现位置

| 类别 | 使用内容 | 实现位置 |
| --- | --- | --- |
| 界面与数据展示 | Qt Widgets、`QAbstractTableModel`、`QSortFilterProxyModel`、`QSqlTableModel` + `QTableView` | `app/ui/*`、`app/models/*` |
| 网络通信 | `QTcpServer` / `QTcpSocket`，JSON 行协议 | `app/net/tcpserver.*`、`simulator/simulatorwindow.*`、`common/protocol.*` |
| 数据持久化 | Qt SQL / SQLite（WAL 模式，三张表） | `app/core/database.*`、`app/core/databaseworker.*`、`app/ui/historypage.*` |
| 异步与并发 | `QThread` + 工作线程写库对象、`QTimer` 心跳看门狗与命令超时重发 | `app/main.cpp`、`app/core/databaseworker.*`、`app/net/tcpserver.*` |
| 数据可视化 | Qt Charts（`QChart`、`QLineSeries`、`QDateTimeAxis`、`QValueAxis`） | `app/ui/monitorpage.*` |

## 目录结构

```text
qt_env_monitor/
├── qt_env_monitor.pro        顶层 subdirs 工程
├── common/
│   ├── protocol.h/.cpp       JSON 行协议编解码与字段校验（主程序与模拟器共用）
├── app/
│   ├── main.cpp              入口：打开数据库、启动写库线程、监听 TCP、登录、主窗口
│   ├── core/                 database（建表/种子数据）、databaseworker（写库线程）、thresholdservice（阈值业务规则）
│   ├── net/                  tcpserver（会话管理、设备状态、命令重发与超时、离线检测）
│   ├── models/               devicetablemodel、thresholdtablemodel、logmodel
│   └── ui/                   logindialog、mainwindow、monitorpage、historypage、thresholdpage、logpage
├── simulator/                模拟器（simulatorwindow、main）
├── tools/                    协议联调脚本（可选）
├── docs/                     协议说明等文档
└── README.md
```

## 构建

1. 使用 Qt Creator 打开顶层 `qt_env_monitor.pro`，选择 Qt 6.11.2 MinGW 64-bit 套件，构建 `app` 与 `simulator` 两个目标（CONFIG 为 Release）。
2. 命令行构建示例（Git Bash）：

```bash
export PATH="/d/donwload/Qt/6.11.2/mingw_64/bin:/d/donwload/Qt/Tools/mingw1310_64/bin:$PATH"
mkdir -p build/app build/simulator
cd build/app && qmake ../../app/app.pro CONFIG+=release && mingw32-make -j4
cd ../simulator && qmake ../../simulator/simulator.pro CONFIG+=release && mingw32-make -j4
```

主程序依赖模块：`core gui widgets network sql charts`；模拟器依赖：`core gui widgets network`。不依赖第三方库。

## 运行

1. 启动主程序（默认在程序同目录生成 `envmonitor.db`，监听 `127.0.0.1:9527`）：

```text
envmonitor.exe
```

使用登录框输入 `admin / admin123`（管理员）或 `guest / guest123`（访客）。

2. 启动模拟器：

```text
simulator.exe
```

点击“连接”（或 `simulator.exe --autoconnect` 自动连接），三个房间节点分别建立 TCP 连接并开始上报，默认 2000 ms 一帧。

主程序可选命令行参数（用于演示与自动化验证）：

- `--port <端口>`：覆盖监听端口（默认 9527）
- `--db <路径>`：覆盖 SQLite 文件路径
- `--login admin:admin123`：跳过登录对话框（格式 `用户名:密码`，供自动化验证使用）

### 演示步骤（自测推荐）

1. 启动主程序并登录，再启动模拟器并连接，观察“实时监控”三个节点在线及曲线刷新。
2. 在模拟器把客厅温度基准调到 33℃：主程序出现红色越限、系统告警日志，并自动下发 `set_fan` 命令，模拟器风扇状态变为“开启（运行中）”，反馈“风扇命令执行成功”。
3. 把温度调回 27℃：自动下发关闭风扇命令。
4. 取消模拟器客厅“在线”勾选：主程序显示离线；再开启恢复在线。取消“自动应答控制命令”后触发控制可验证 3 秒重发两次与超时失败。
5. 勾选“暂停上报（模拟心跳丢失）”，约 6 秒后主程序判定离线；取消勾选恢复上报后自动恢复在线。
6. 切换到“历史查询”按房间/时间筛选并导出 CSV；“阈值配置”修改湿度下限为 40 观察校验与生效；“通信日志”按方向过滤查看原始报文。

## 协议联调脚本（可选）

启动主程序后（管理员自动登录、自动调节默认开启），可用仓库内脚本模拟一个房间节点自检核心链路：

```bash
python tools/protocol_smoke_test.py --port 9527
```

脚本会依次验证：hello 与正常遥测、超温自动开风扇、31℃ 不重复下发、温度回落自动关风扇、光照偏低自动开灯与回升关灯、重复 `seq` 被忽略、非法 JSON 与越界遥测被忽略，全部通过输出 `ALL PASS`。

## 通信协议（摘要）

UTF-8 编码的 JSON，按换行符 `\n` 分帧（一条消息一行）。所有消息包含 `type`、`device_id`、`seq`、`timestamp`（毫秒时间戳）。

| 方向 | type | 主要字段 | 说明 |
| --- | --- | --- | --- |
| 设备 → Qt | `hello` | `data.name`、`data.version` | 连接建立后注册上线，服务端重置该设备序号 |
| 设备 → Qt | `telemetry` | `data.temperature` / `humidity` / `light` | 温湿光遥测，温度 -50~100℃，湿度 0~100%，光照 0~200000lx |
| 设备 → Qt | `heartbeat` | `seq` | 心跳，超 6 秒无任何上行判定离线 |
| 设备 → Qt | `offline` | `seq` | 设备主动上报离线 |
| Qt → 设备 | `control` | `command`（`set_fan` / `set_light`）、`params.on` | 控制命令，等待 3 秒无应答则重发，最多重发 2 次 |
| 设备 → Qt | `ack` | `command`、`status`（`ok` / `error`）、`detail` | 与 `control` 相同 `seq` 的应答；失败/超时都会记录到 `command_log` |

示例（实际报文均带时间戳与序号）：

```json
{"type":"telemetry","device_id":"living","seq":3,"timestamp":1798116440123,"data":{"temperature":26.4,"humidity":55.2,"light":326}}
{"type":"control","device_id":"living","seq":1,"timestamp":1798116441500,"command":"set_fan","params":{"on":true}}
{"type":"ack","device_id":"living","seq":1,"timestamp":1798116441540,"command":"set_fan","status":"ok","detail":"风扇已开启"}
```

异常处理：

- 非 JSON / 缺少字段 / 字段类型错误：记录“解析错误”，不影响服务继续运行；
- 未发送 `hello` 或 `device_id` 与已注册连接不一致：记录“拒绝”并忽略报文；
- 遥测字段超出合理范围：记录“非法遥测”并丢弃；
- `seq` 不大于该设备已处理的最大序号：记录“重复报文”并忽略，避免重复入库；
- 控制命令：应答超时后每隔 3 秒重发（最多 2 次），共约 9 秒后标记失败；设备离线时命令直接失败；设备离线/断线时所有未完成命令立即失败。

更完整的字段与报文说明见 `docs/协议说明.md`。

## 数据库设计（SQLite）

| 表 | 字段 | 用途 |
| --- | --- | --- |
| `telemetry` | `id`、`ts`、`device_id`、`temperature`、`humidity`、`light` | 遥测历史记录（按 `device_id, ts` 建索引） |
| `threshold_config` | `device_id`、`sensor`、`low`、`high`、`updated_at`（复合主键） | 三房间 × 三监测项阈值配置 |
| `command_log` | `id`、`ts`、`device_id`、`command`、`params`、`seq`、`status`、`detail` | 命令下发结果（`ok` / `error` / `timeout` / `offline`） |

数据库启用 WAL 与 5 秒 busy_timeout：主线程使用 `envmonitor_main` 连接负责查询与阈值配置；独立 `QThread` 中的 `DatabaseWorker` 使用 `envmonitor_worker` 连接负责遥测与命令记录的异步写入，避免磁盘 I/O 阻塞界面。

## 开发过程记录（用于报告与答辩）

- 初始方案：先做保底版（四页签 + 登录、三房间节点、TCP + JSON、SQLite + Charts + QThread），跑通后再考虑拓展。
- 联调中发现并修复的真实问题：
  1. 头文件包含路径与 `INCLUDEPATH` 未包含 `common`，导致 `protocol.h` 找不到；已修正工程配置。
  2. 模拟器最初用单一 TCP 连接发送三个 `device_id`，但服务端按“一条连接对应一个设备”绑定会话，仅最后一个节点上线（联调时数据库中只有 `study` 的数据）；随后改为每个房间节点各自建立独立 `QTcpSocket`（对应三块 ESP32 各自联网的真实形态），修正后三房间均可同时在线入库。
  3. 超时场景排查：设备无应答时若停止发送心跳，会被心跳看门狗先判定离线（状态记为 `offline` 而非 `timeout`）；联调脚本持续发送心跳后验证了 3 秒重发 2 次、第 9 秒标记 `timeout` 的完整流程。
- 验证记录：通过本机联调脚本验证三房间遥测入库、自动开关风扇/灯光闭环、重复报文过滤、非法遥测丢弃、无应答重发超时、心跳超时离线/恢复；管理员界面手动点击验证风扇命令 `seq=1` 成功应答与界面反馈。

## 后续可拓展项（未包含在当前保底版）

- 多房间对比曲线（同一图表叠加三房间温度）；
- 断线重连可视化（连接状态时间线）；
- 数据回放与告警规则自定义。

## 说明

- 所有遥测值由独立模拟器生成并通过真实本机 TCP 传输，主程序界面与数据库均来自接收解析结果；
- `simulator.exe` 中的随机波动只存在于模拟设备一侧，属于题目允许的模拟数据源；
- 代码与文档由本人使用 AI 编程工具辅助完成，关键决策与验证过程记录在报告“AI Coding 工具使用记录”章节。
