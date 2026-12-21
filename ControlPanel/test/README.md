# TCP 压测服务端使用说明

> **此脚本（`tcp_stress_server.py`）由 deepseek 编写。**

`tcp_stress_server.py` 是用于机械臂上位机（Qt `ArmControlPanel`）的本地 TCP 压测服务端，仅使用 Python 标准库，无需安装第三方依赖。

## 文件说明

| 文件 | 说明 |
|---|---|
| `tcp_stress_server.py` | 本地 TCP 压测服务端脚本 |
| `TEST_REPORT.md` | 测试记录报告 |

## 环境要求

- Python 3.8 及以上（使用标准库 `asyncio`、`socket`、`struct` 等）
- 可以直接使用系统 Python，或使用项目虚拟环境：

```powershell
D:\OpenCode\doc-env\.venv\Scripts\python.exe -X utf8 test\tcp_stress_server.py --port 9000
```

## 快速开始

在项目根目录（`ControlPanel`）运行：

```powershell
python test/tcp_stress_server.py --port 9000
```

启动后终端会打印监听地址，例如：

```text
压测 TCP 服务端已启动: ('127.0.0.1', 9000)
```

然后启动 Qt 上位机 `ArmControlPanel.exe`：

1. IP 地址填 `127.0.0.1`
2. 端口填脚本 `--port` 对应的端口，例如 `9000`
3. 点击“连接”

服务端会开始解析控制帧和 Ping 帧，并按 `--stats-interval` 周期打印统计信息。按 `Ctrl+C` 结束服务端。

## 协议行为

脚本按上位机协议解析数据：

- 控制帧：12 字节
  - 帧头 `ar`
  - 4 个 `uint16` 大端角度（单位 0.1°）：底座、关节 1、关节 2、关节 3
  - 1 字节夹爪：`0` 闭合，`1` 张开
  - 帧尾 `m`
- Ping 帧：固定 12 字节 `ar ciallo! m`
- Ping 回应：收到 Ping 后回复固定 7 字节 `ciallo!`

脚本还支持 TCP 半包、粘包解析，以及假帧头重新同步；非法控制帧会被计数并在终端告警。

## 参数说明

| 参数 | 默认值 | 说明 |
|---|---|---|
| `--host` | `127.0.0.1` | 监听地址 |
| `--port` | `9000` | 监听端口 |
| `--ping-reply-delay-ms` | `0` | 收到 Ping 后固定延迟多少毫秒再回复 |
| `--jitter-ms` | `0` | Ping 回复额外增加 `0 ~ jitter` 毫秒随机延迟 |
| `--drop-ping-rate` | `0.0` | 丢弃 Ping 回应的概率（0~1），`1.0` 表示全部不回，用于触发 Ping 超时 |
| `--close-after` | `0` | 每个连接维持多少秒后由服务端主动断开（0 表示不主动断开），用于测试断线自动重连 |
| `--stats-interval` | `1.0` | 统计信息打印间隔（秒） |
| `--duration` | `0` | 运行多少秒后自动退出（0 表示一直运行，`Ctrl+C` 结束） |

## 常用测试示例

### 1. 正常运行压测

```powershell
python test/tcp_stress_server.py --port 9000
```

观察统计中的帧率应接近 20 帧/秒（控制帧约 18 帧/秒，Ping 约 2 帧/秒），间隔约 50ms。

### 2. 指定时长自动结束

```powershell
python test/tcp_stress_server.py --port 9000 --duration 30
```

### 3. 模拟高延迟与抖动

```powershell
python test/tcp_stress_server.py --port 9000 --ping-reply-delay-ms 200 --jitter-ms 100
```

### 4. 模拟 Ping 超时自动重连

```powershell
python test/tcp_stress_server.py --port 9000 --drop-ping-rate 1.0
```

### 5. 模拟服务端主动断开，测试自动重连

```powershell
python test/tcp_stress_server.py --port 9000 --close-after 3 --duration 18 --stats-interval 1
```

每 3 秒服务端主动断开一次连接，正常情况下客户端会自动重连并恢复 20 帧/秒收发。

## 统计输出说明

每秒输出一行，大致格式：

```text
[时间] 连接 当前=1 累计=1 | 帧 21.0/s (控制 19.0/s, ping 2.0/s) | 无效 0 | 流量 0.2 KB/s | 间隔 avg=50.0ms min=48.5ms max=51.7ms | 回复延迟 avg=102.6ms min=69.9ms max=135.3ms | 角度 底座=0.0° J1=0.0° J2=0.0° J3=0.0° 夹爪=闭合 | ping回复=2 ping丢弃=0 强制断开=0
```

字段含义：

- `连接 当前/累计`：当前活动连接数 / 本次运行累计连接数
- `帧 x/s`：所有有效帧速率；括号内分别为控制帧和 Ping 帧速率
- `无效`：帧尾不匹配、范围非法等无效帧数量
- `流量`：接收字节速率
- `间隔`：相邻有效帧之间的时间间隔统计
- `回复延迟`：本统计周期内成功发出 Ping 回复的实际延迟（固定延迟 + 随机抖动）的 avg / min / max；没有回复时显示 `-`
- `角度` / `夹爪`：最近一次合法控制帧解析结果
- `ping回复` / `ping丢弃` / `强制断开`：累计统计

使用 `--jitter-ms` 时，可以有效看到 `回复延迟` 每秒的 min / max / avg 随机变化。

## 注意事项

- Qt 上位机使用 `127.0.0.1` 连接时，本地回环不受 2.4GHz Wi-Fi 影响，帧间隔可能比真实 ESP32 无线环境更稳定。
- 使用 `--drop-ping-rate 1.0` 时客户端大约在 Ping 超时后断开并重连，此时日志中会出现连接数不断累加，这是预期现象，可用来验证超时重连流程。
- 脚本只监听本机时不会暴露到局域网；如需局域网其他设备访问，可显式指定 `--host 0.0.0.0`，注意仅在可信网络使用。
