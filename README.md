# Unitree Go2 反作弊系统

中文版 | [English](README_EN.md)

本项目为腾讯 AI Arena Go2 机器人赛事打造了一套可靠的反作弊监控系统，通过持续检测并上报 MCF（Motion Control Framework）服务状态，防止选手在比赛过程中启用内置 MCF，从而确保只运行选手训练的策略。

## 目录

- [概览](#概览)
- [系统架构](#系统架构)
- [功能特性](#功能特性)
- [硬件要求](#硬件要求)
- [安装](#安装)
- [配置](#配置)
- [使用方法](#使用方法)
- [遥控器指令](#遥控器指令)
- [监控与告警](#监控与告警)
- [故障排查](#故障排查)
- [技术细节](#技术细节)

---

## 概览

### 竞赛规则

为保证公平竞赛，参赛者需要：
- 比赛开始前 **关闭 MCF**（仅使用训练好的 RL 策略）
- 比赛期间 **不得重新开启 MCF**（系统会自动告警）
- 比赛结束后 **重新开启 MCF**（保障机器人安全）

### 系统目标

该反作弊系统能够：
1. 通过遥控器按键组合手动控制 MCF 开关
2. 在比赛期间每 10 秒检测一次 MCF 服务状态
3. 通过 TCP 向裁判端广播状态
4. 自动检测并上报违规（比赛期间 MCF 运行）

---

## 系统架构

```
┌─────────────────────────────────────────────────────────────┐
│                  Unitree Go2 Robot                          │
│  ┌────────────────────────────────────────────────────────┐ │
│  │           Jetson Orin Nano (192.168.123.222)           │ │
│  │                                                          │ │
│  │  ┌─────────────────────────────────────────────────┐   │ │
│  │  │        Anti-Cheat Daemon (C++)                  │   │ │
│  │  │  - Remote Controller Monitor                    │   │ │
│  │  │  - MCF Status Checker (10s during competition)  │   │ │
│  │  │  - TCP Status Broadcaster (10s heartbeat)       │   │ │
│  │  └─────────────────────────────────────────────────┘   │ │
│  │                        ↓↑                               │ │
│  │  ┌─────────────────────────────────────────────────┐   │ │
│  │  │       Unitree SDK2 (DDS Communication)          │   │ │
│  │  │  - Robot State Client                           │   │ │
│  │  │  - Wireless Controller Subscriber               │   │ │
│  │  └─────────────────────────────────────────────────┘   │ │
│  │                                                          │ │
│  │  ┌─────────────────────────────────────────────────┐   │ │
│  │  │  Tenda AX300 WiFi Adapter (wlan0)               │   │ │
│  │  │  SSID: UnitreeEdu_2025_2.4G                     │   │ │
│  │  │  Driver: aic8800_fdrv                           │   │ │
│  │  └─────────────────────────────────────────────────┘   │ │
│  └───────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────┘
                          │ Network TCP
                          │ (Port 18888, WiFi or Ethernet)
                          ↓
┌─────────────────────────────────────────────────────────────┐
│               Judge Terminal (Python)                       │
│  ┌────────────────────────────────────────────────────────┐ │
│  │   Referee Server (referee_server.py)                   │ │
│  │   - Receives heartbeats (10s)                          │ │
│  │   - Logs competition events                            │ │
│  │   - Displays violation alerts                          │ │
│  └────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────┘
```

---

## 功能特性

### ✅ 遥控器集成
- **L1+R1 组合**（按住 500ms）：关闭 MCF → 进入比赛
- **L2+R2 组合**（按住 500ms）：开启 MCF → 结束比赛
- 实时按键状态检测，带防抖

### ✅ MCF 监控
- 比赛期间每 10 秒检查一次状态（使用 ServiceList 接口）
- 只读查询，避免影响 App 通道
- 若比赛期间 MCF 运行则自动判违规
- 可选自动关闭模式（可配置）

### ✅ WiFi 通信
- 自动安装驱动（Tenda AX300，aic8800_fdrv）
- 自动连接赛事 WiFi
- 10 秒 TCP 心跳广播
- JSON 格式状态消息
- 支持 WiFi 与以太网双模式

### ✅ 裁判端展示
- 实时心跳监控
- 比赛开始/结束事件日志
- 带时间戳的关键违规告警
- 连接统计信息

---

## 硬件要求

### 机器人端（Jetson Orin Nano）
- **系统**：Ubuntu 20.04 ARM64
- **网络**：以太网（eth0）+ 可选 USB WiFi 网卡
- **WiFi 网卡**：Tenda AX300（aic8800_fdrv 驱动）
- **内存**：可用 2GB+
- **存储**：可用 500MB

### 裁判端
- **系统**：Ubuntu/macOS/Windows 均可
- **网络**：与机器人同网段 WiFi
- **Python**：3.6+，使用标准库

---

## 安装

### 前置条件

确保 Jetson 已具备：
- Unitree SDK2 安装在 `~/unitree_sdk2`
- Python 3.8+
- 构建工具：`cmake`、`g++`、`make`

### 快速安装（自动化）

```bash
# 1. 将文件传到 Jetson
scp -r anticheat_src unitree@192.168.123.222:~/
scp anticheat_config.json unitree@192.168.123.222:~/

# 2. SSH 登录
ssh unitree@192.168.123.222

# 3. 一键安装
cd ~/anticheat_src
chmod +x *.sh
sudo ./setup_all.sh
```

脚本将自动：
1. ✅ 检测并安装 WiFi 驱动（如需）
2. ✅ 连接赛事 WiFi
3. ✅ 构建反作弊守护进程
4. ✅ 拷贝配置文件

### 手动安装

若自动化失败，按以下步骤：

#### 步骤 1：安装 WiFi 驱动

```bash
cd ~/anticheat_src
chmod +x install_wifi_driver.sh
sudo ./install_wifi_driver.sh
```

确认网卡存在：
```bash
ip link show wlan0
```

#### 步骤 2：连接 WiFi

```bash
chmod +x connect_wifi.sh
./connect_wifi.sh "UnitreeEdu_2025_2.4G" "Unitree#9035"
```

验证连接：
```bash
iwgetid -r wlan0        # 预期：UnitreeEdu_2025_2.4G
ip addr show wlan0      # 应获得 IP
ping 8.8.8.8            # 测试连通性
```

#### 步骤 3：构建守护进程

```bash
cd ~/anticheat_src
mkdir build && cd build
cmake ..
make -j$(nproc)
```

生成的可执行文件位于：`./build/go2_anticheat`

#### 步骤 4：拷贝配置

```bash
cp ~/anticheat_config.json ~/anticheat_src/build/
```

---

## 配置

在 `anticheat_config.json` 中可调整：

```json
{
    "wifi": {
        "ssid": "UnitreeEdu_2025_2.4G",
        "password": "Unitree#9035",
        "interface": "wlan0"
    },
    "referee": {
        "mode": "ethernet",
        "ip": "192.168.123.144",
        "port": 18888,
        "heartbeat_interval_ms": 10000
    },
    "mcf_monitor": {
        "check_interval_ms": 10000,
        "enable_auto_disable": false,
        "debug_mode": true
    },
    "remote_control": {
        "disable_combo": ["L1", "R1"],
        "enable_combo": ["L2", "R2"],
        "combo_hold_duration_ms": 500
    }
}
```

### 配置项说明

| Section | Parameter | 描述 | 默认值 |
|---------|-----------|------|--------|
| **wifi** | `ssid` | 赛事 WiFi SSID | `UnitreeEdu_2025_2.4G` |
| | `password` | WiFi 密码 | `Unitree#9035` |
| | `interface` | WiFi 网卡名称 | `wlan0` |
| **referee** | `mode` | 连接模式（`wifi` / `ethernet`） | `ethernet` |
| | `ip` | 裁判端 IP | `192.168.123.144` |
| | `port` | TCP 端口 | `18888` |
| | `heartbeat_interval_ms` | 心跳周期 | `10000`（10 秒） |
| **mcf_monitor** | `check_interval_ms` | 比赛时的 MCF 检测周期 | `10000`（10 秒） |
| | `enable_auto_disable` | 违规时是否自动关闭 MCF | `false` |
| | `debug_mode` | 是否打印调试日志 | `true` |
| **remote_control** | `disable_combo` | 关闭 MCF（开始比赛）的按键组合 | `["L1", "R1"]` |
| | `enable_combo` | 开启 MCF（结束比赛）的按键组合 | `["L2", "R2"]` |
| | `combo_hold_duration_ms` | 按住判定时间 | `500` |

---

## 使用方法

### 机器人端（Jetson）

#### 启动反作弊守护进程

```bash
cd ~/anticheat_src/build
sudo ./go2_anticheat
```

典型输出：
```
============================================
 Unitree Go2 Anti-Cheat System
 Competition MCF Monitor
============================================

[Main] Loading configuration from: anticheat_config.json
[Main] Configuration loaded successfully:
  - WiFi SSID: UnitreeEdu_2025_2.4G
  - Referee: 192.168.123.144:18888 (ethernet)
  - MCF check interval: 10000ms (10s)
  - Heartbeat interval: 10000ms (10s)

[AntiCheat] Initializing...
[MCFController] Initialized with interface: eth0
[AntiCheat] Setting up remote controller subscriber...
[AntiCheat] Connecting to referee server: 192.168.123.144:18888
[TCPClient] Connected to 192.168.123.144:18888
[AntiCheat] Initialization complete
[AntiCheat] Press L1+R1 to DISABLE MCF (start competition)
[AntiCheat] Press L2+R2 to ENABLE MCF (end competition)

[Main] Anti-cheat daemon running...
[Main] Press Ctrl+C to stop
```

### 裁判端

#### 启动裁判服务器

```bash
python3 referee_server.py --host 0.0.0.0 --port 18888
```

典型输出：
```
[18:30:00] 🏁 Starting Referee Server...
[18:30:00] Listening on 0.0.0.0:18888
[18:30:00] ✅ Server started, waiting for connections...

[18:30:05] 📥 New connection from ('192.168.1.50', 58324)
[18:30:05] ✅ Heartbeat: MCF=stopped [COMPETITION ACTIVE]
```

---

## 遥控器指令

### 比赛前

1. **开启机器人**与遥控器
2. **连接网络**（以太网 + WiFi）
3. 在 Jetson 上 **启动反作弊守护进程**
4. 在裁判端 **启动裁判服务器**

### 开始比赛

1. **按住 L1+R1** 0.5 秒
2. 等待确认：
   ```
   [AntiCheat] ⚠️  DISABLE COMBO DETECTED: L1+R1
   [AntiCheat] Disabling MCF...
   [AntiCheat] ✅ MCF DISABLED - COMPETITION STARTED
   ```
3. 裁判端显示：
   ```
   ============================================================
   [18:30:10] 🏁 COMPETITION STARTED
       Description: MCF disabled via remote controller
   ============================================================
   ```

### 结束比赛

1. **按住 L2+R2** 0.5 秒
2. 等待确认：
   ```
   [AntiCheat] ✅ ENABLE COMBO DETECTED: L2+R2
   [AntiCheat] Enabling MCF...
   [AntiCheat] ✅ MCF ENABLED - COMPETITION ENDED
   ```
3. 裁判端显示：
   ```
   ============================================================
   [18:45:30] 🏁 COMPETITION ENDED
       Description: MCF re-enabled via remote controller
   ============================================================
   ```

---

## 监控与告警

### 心跳消息

比赛时每 10 秒发送：
```json
{
    "type": "heartbeat",
    "timestamp": "2025-11-26 18:30:05.123",
    "mcf_status": "stopped",
    "competition_active": true
}
```

### 比赛事件

当 MCF 关闭/开启时：
```json
{
    "type": "event",
    "event_type": "competition_start",
    "timestamp": "2025-11-26 18:30:10.456",
    "description": "MCF disabled via remote controller",
    "mcf_status": "disabled",
    "competition_active": true
}
```

### 违规告警

若比赛期间检测到 MCF 运行：
```json
{
    "type": "violation",
    "timestamp": "2025-11-26 18:35:22.789",
    "description": "MCF running during competition",
    "severity": "critical"
}
```

裁判端会显示：
```
!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
[18:35:22] ⚠️⚠️⚠️  VIOLATION DETECTED ⚠️⚠️⚠️
    Description: MCF running during competition
    Severity: CRITICAL
    Source: ('192.168.1.50', 58324)
!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
```

---

## 故障排查

### WiFi 驱动问题

**问题**：找不到 `wlan0` 网卡

**解决**：
```bash
# 检查驱动是否加载
lsmod | grep aic8800

# 未加载则手动加载
sudo modprobe aic8800_fdrv

# 模块不存在则重新安装驱动
cd ~/anticheat_src
sudo ./install_wifi_driver.sh
```

### WiFi 连接问题

**问题**：无法连接 WiFi

**解决**：
```bash
# 确认网卡已启用
sudo ip link set wlan0 up

# 扫描网络
sudo iwlist wlan0 scan | grep -i unitree

# 手动重连
./connect_wifi.sh "UnitreeEdu_2025_2.4G" "Unitree#9035"

# 查看连接状态
iwgetid -r wlan0
ip addr show wlan0
```

### 编译错误

**问题**：找不到 `unitree_sdk2`

**解决**：
```bash
# 检查 SDK 路径
ls ~/unitree_sdk2/include/unitree/robot

# 若路径不同，在 CMakeLists.txt 中指定
cmake -DUNITREE_SDK_PATH=/path/to/your/sdk ..
```

**问题**：找不到 `nlohmann/json.hpp`

**解决**：
```bash
# 头文件应在现有反作弊目录内
ls /home/unitree/tencent_ai_arena_anticheat/go2_judge_core/include/nlohmann/

# 如有需要，更新 CMakeLists.txt
```

### 运行时错误

**问题**：无法初始化 MCF 控制器

**解决**：
```bash
# 检查 SDK 初始化
sudo ./go2_anticheat

# 检查网络接口
ip link show eth0

# 如需切换接口
# 修改 config.json 或通过参数传入
```

**问题**：TCP 连接失败

**解决**：
```bash
# 确认裁判服务已运行
# 在裁判端执行：
netstat -an | grep 18888

# 检查防火墙
sudo ufw allow 18888/tcp

# 测试连通
telnet 192.168.1.100 18888
```

### 遥控器无响应

**问题**：按键组合无效

**解决**：
```bash
# 检查遥控器连接
# 按键时应有输出

# 验证 DDS 话题
# 在另一个终端执行：
sudo ~/unitree_sdk2/example/wireless_controller/wireless_controller eth0

# 核对 config.json 中按键映射
```

---

## 技术细节

### MCF 服务控制

系统使用 Unitree SDK2 的两个接口：

**ServiceSwitch()** —— 开/关 MCF：
```cpp
int32_t status;
int32_t result = client.ServiceSwitch("mcf", 0, status);
// 0 = disable, 1 = enable
// status: 0 = running, 1 = stopped
```

**ServiceList()** —— 只读状态查询（推荐监控使用）：
```cpp
std::vector<unitree::robot::go2::ServiceState> serviceList;
int32_t result = client.ServiceList(serviceList);
// 遍历 serviceList 查找 MCF 服务
// service.status: 0 = running, 1 = stopped
```

**为何监控用 ServiceList()?**
- 纯查询，无副作用
- 不干扰 App/SDK 通道
- 比赛期间可高频调用
- ServiceSwitch() 既查询又改状态，易产生冲突

错误码：
- `0`：成功
- `5201`：服务切换执行错误
- `5202`：服务被保护

### 遥控器协议

按键组合检测逻辑：
1. **状态跟踪**：检测按下/抬起
2. **组合校验**：组合内按键需全部按下
3. **持续计时**：按住达设定时间（默认 500ms）
4. **防抖**：防止重复触发

### TCP 协议

消息为换行分隔的 JSON：
```
{"type":"heartbeat",...}\n
{"type":"event",...}\n
{"type":"violation",...}\n
```

连接处理：
- 断线自动重连
- 5 秒超时
- 非阻塞发送

---

## 许可证

本软件为腾讯 AI Arena 2025 赛事专用，禁止未经授权的其他用途。

## 支持

如有问题：
- 先查看本 README
- 查看日志输出定位错误
- 联系赛事组织方

---

**公平竞赛**：该系统确保参赛者在比赛中仅运行自己训练的 RL 策略，维护公平与公正。
