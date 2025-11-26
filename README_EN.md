# Unitree Go2 Anti-Cheat System

[中文](README.md) | English

A robust anti-cheat monitoring system for Tencent AI Arena Go2 robot competitions. This system prevents competitors from using the built-in MCF (Motion Control Framework) during competitions by continuously monitoring and reporting the MCF service status to a remote judge terminal.

## Table of Contents

- [Overview](#overview)
- [System Architecture](#system-architecture)
- [Features](#features)
- [Hardware Requirements](#hardware-requirements)
- [Installation](#installation)
- [Configuration](#configuration)
- [Usage](#usage)
- [Remote Controller Commands](#remote-controller-commands)
- [Monitoring & Alerts](#monitoring--alerts)
- [Troubleshooting](#troubleshooting)
- [Technical Details](#technical-details)

---

## Overview

### Competition Rules

To ensure fair competition, participants must:
- **DISABLE MCF** before competition starts (using trained RL policy only)
- **NOT re-enable MCF** during competition (automatic violation alert)
- **RE-ENABLE MCF** after competition ends (for robot safety)

### System Purpose

The anti-cheat system:
1. Allows manual MCF control via remote controller button combos
2. Continuously monitors MCF service status (10-second intervals during competition)
3. Broadcasts status to referee terminal over network TCP connection
4. Automatically detects and reports violations (MCF running during competition)

---

## System Architecture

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

## Features

### ✅ Remote Controller Integration
- **L1+R1 combo** (hold 500ms): Disable MCF → Start competition
- **L2+R2 combo** (hold 500ms): Enable MCF → End competition
- Real-time button state detection with debouncing

### ✅ MCF Monitoring
- Status checks every 10 seconds during competition (using ServiceList API)
- Read-only status queries to avoid jamming App channels
- Automatic violation detection if MCF runs during competition
- Optional auto-disable mode (configurable)

### ✅ WiFi Communication
- Automatic driver installation (Tenda AX300 with aic8800_fdrv driver)
- Auto-connect to competition WiFi
- TCP heartbeat broadcasting (10-second interval)
- JSON-formatted status messages
- Supports both WiFi and Ethernet modes

### ✅ Referee Dashboard
- Real-time heartbeat monitoring
- Competition start/end event logging
- Critical violation alerts with timestamps
- Connection statistics

---

## Hardware Requirements

### On Go2 Robot (Jetson Orin Nano)
- **OS**: Ubuntu 20.04 ARM64
- **Network**: Ethernet (eth0) + WiFi USB adapter (optional)
- **WiFi Adapter**: Tenda AX300 (aic8800_fdrv driver)
- **Memory**: 2GB+ available
- **Storage**: 500MB free space

### On Judge Terminal
- **OS**: Any (Ubuntu/macOS/Windows)
- **Network**: WiFi connection to same network
- **Python**: 3.6+ with standard library

---

## Installation

### Prerequisites

Ensure the following are available on the Jetson:
- Unitree SDK2 installed at `~/unitree_sdk2`
- Python 3.8+
- Build tools: `cmake`, `g++`, `make`

### Quick Install (Automated)

```bash
# 1. Transfer files to Jetson
scp -r anticheat_src unitree@192.168.123.222:~/
scp anticheat_config.json unitree@192.168.123.222:~/

# 2. SSH into Jetson
ssh unitree@192.168.123.222

# 3. Run automated setup
cd ~/anticheat_src
chmod +x *.sh
sudo ./setup_all.sh
```

The automated script will:
1. ✅ Detect and install WiFi driver (if needed)
2. ✅ Connect to competition WiFi
3. ✅ Build anti-cheat daemon
4. ✅ Copy configuration files

### Manual Installation

If automated setup fails, follow these steps:

#### Step 1: Install WiFi Driver

```bash
cd ~/anticheat_src
chmod +x install_wifi_driver.sh
sudo ./install_wifi_driver.sh
```

Verify WiFi interface exists:
```bash
ip link show wlan0
```

#### Step 2: Connect to WiFi

```bash
chmod +x connect_wifi.sh
./connect_wifi.sh "UnitreeEdu_2025_2.4G" "Unitree#9035"
```

Verify connection:
```bash
iwgetid -r wlan0        # Should show: UnitreeEdu_2025_2.4G
ip addr show wlan0      # Should have IP address
ping 8.8.8.8            # Test connectivity
```

#### Step 3: Build Anti-Cheat Daemon

```bash
cd ~/anticheat_src
mkdir build && cd build
cmake ..
make -j$(nproc)
```

Should produce: `./build/go2_anticheat`

#### Step 4: Copy Configuration

```bash
cp ~/anticheat_config.json ~/anticheat_src/build/
```

---

## Configuration

Edit `anticheat_config.json` to customize settings:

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

### Configuration Options

| Section | Parameter | Description | Default |
|---------|-----------|-------------|---------|
| **wifi** | `ssid` | Competition WiFi network name | `UnitreeEdu_2025_2.4G` |
| | `password` | WiFi password | `Unitree#9035` |
| | `interface` | WiFi interface name | `wlan0` |
| **referee** | `mode` | Connection mode (`wifi` or `ethernet`) | `ethernet` |
| | `ip` | Referee server IP address | `192.168.123.144` |
| | `port` | TCP port | `18888` |
| | `heartbeat_interval_ms` | Heartbeat frequency | `10000` (10 seconds) |
| **mcf_monitor** | `check_interval_ms` | MCF status check frequency (active during competition only) | `10000` (10 seconds) |
| | `enable_auto_disable` | Auto-disable MCF if violation detected | `false` |
| | `debug_mode` | Enable verbose logging | `true` |
| **remote_control** | `disable_combo` | Buttons to disable MCF (start competition) | `["L1", "R1"]` |
| | `enable_combo` | Buttons to enable MCF (end competition) | `["L2", "R2"]` |
| | `combo_hold_duration_ms` | Required button hold duration | `500` |

---

## Usage

### On Go2 Robot (Jetson)

#### Start Anti-Cheat Daemon

```bash
cd ~/anticheat_src/build
sudo ./go2_anticheat
```

Expected output:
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

### On Judge Terminal

#### Start Referee Server

```bash
python3 referee_server.py --host 0.0.0.0 --port 18888
```

Expected output:
```
[18:30:00] 🏁 Starting Referee Server...
[18:30:00] Listening on 0.0.0.0:18888
[18:30:00] ✅ Server started, waiting for connections...

[18:30:05] 📥 New connection from ('192.168.1.50', 58324)
[18:30:05] ✅ Heartbeat: MCF=stopped [COMPETITION ACTIVE]
```

---

## Remote Controller Commands

### Before Competition

1. **Power on robot** and remote controller
2. **Connect robot** to network (ethernet + WiFi)
3. **Start anti-cheat daemon** on Jetson
4. **Start referee server** on judge terminal

### Start Competition

1. **Hold L1+R1** for 0.5 seconds
2. Wait for confirmation:
   ```
   [AntiCheat] ⚠️  DISABLE COMBO DETECTED: L1+R1
   [AntiCheat] Disabling MCF...
   [AntiCheat] ✅ MCF DISABLED - COMPETITION STARTED
   ```
3. Referee terminal shows:
   ```
   ============================================================
   [18:30:10] 🏁 COMPETITION STARTED
       Description: MCF disabled via remote controller
   ============================================================
   ```

### End Competition

1. **Hold L2+R2** for 0.5 seconds
2. Wait for confirmation:
   ```
   [AntiCheat] ✅ ENABLE COMBO DETECTED: L2+R2
   [AntiCheat] Enabling MCF...
   [AntiCheat] ✅ MCF ENABLED - COMPETITION ENDED
   ```
3. Referee terminal shows:
   ```
   ============================================================
   [18:45:30] 🏁 COMPETITION ENDED
       Description: MCF re-enabled via remote controller
   ============================================================
   ```

---

## Monitoring & Alerts

### Heartbeat Messages

Every 10 seconds, the daemon sends:
```json
{
    "type": "heartbeat",
    "timestamp": "2025-11-26 18:30:05.123",
    "mcf_status": "stopped",
    "competition_active": true
}
```

### Competition Events

When MCF is disabled/enabled:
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

### Violation Alerts

If MCF is detected running during competition:
```json
{
    "type": "violation",
    "timestamp": "2025-11-26 18:35:22.789",
    "description": "MCF running during competition",
    "severity": "critical"
}
```

Referee terminal displays:
```
!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
[18:35:22] ⚠️⚠️⚠️  VIOLATION DETECTED ⚠️⚠️⚠️
    Description: MCF running during competition
    Severity: CRITICAL
    Source: ('192.168.1.50', 58324)
!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
```

---

## Troubleshooting

### WiFi Driver Issues

**Problem**: `wlan0` interface not found

**Solution**:
```bash
# Check if driver module is loaded
lsmod | grep aic8800

# If not loaded, load manually
sudo modprobe aic8800_fdrv

# If module doesn't exist, reinstall driver
cd ~/anticheat_src
sudo ./install_wifi_driver.sh
```

### WiFi Connection Issues

**Problem**: Cannot connect to WiFi

**Solution**:
```bash
# Check WiFi is up
sudo ip link set wlan0 up

# Scan for networks
sudo iwlist wlan0 scan | grep -i unitree

# Reconnect manually
./connect_wifi.sh "UnitreeEdu_2025_2.4G" "Unitree#9035"

# Check connection
iwgetid -r wlan0
ip addr show wlan0
```

### Compilation Errors

**Problem**: `unitree_sdk2` not found

**Solution**:
```bash
# Verify SDK path
ls ~/unitree_sdk2/include/unitree/robot

# If not found, set custom path in CMakeLists.txt
cmake -DUNITREE_SDK_PATH=/path/to/your/sdk ..
```

**Problem**: `nlohmann/json.hpp` not found

**Solution**:
```bash
# The header should be in the existing anti-cheat directory
ls /home/unitree/tencent_ai_arena_anticheat/go2_judge_core/include/nlohmann/

# Update CMakeLists.txt if needed
```

### Runtime Errors

**Problem**: Cannot initialize MCF controller

**Solution**:
```bash
# Check SDK initialization
sudo ./go2_anticheat

# Check network interface
ip link show eth0

# Try different interface
# Edit config.json or pass as argument
```

**Problem**: TCP connection failed

**Solution**:
```bash
# Verify referee server is running
# On judge terminal:
netstat -an | grep 18888

# Check firewall
sudo ufw allow 18888/tcp

# Test connection
telnet 192.168.1.100 18888
```

### Remote Controller Not Working

**Problem**: Button combos not detected

**Solution**:
```bash
# Check remote controller connection
# Should see output when pressing buttons

# Verify DDS topic
# In separate terminal:
sudo ~/unitree_sdk2/example/wireless_controller/wireless_controller eth0

# Check button mappings in config.json
```

---

## Technical Details

### MCF Service Control

The system uses two Unitree SDK2 APIs:

**ServiceSwitch()** - Enable/Disable MCF:
```cpp
int32_t status;
int32_t result = client.ServiceSwitch("mcf", 0, status);
// 0 = disable, 1 = enable
// status: 0 = running, 1 = stopped
```

**ServiceList()** - Read-only status query (recommended for monitoring):
```cpp
std::vector<unitree::robot::go2::ServiceState> serviceList;
int32_t result = client.ServiceList(serviceList);
// Iterate through serviceList to find MCF service
// service.status: 0 = running, 1 = stopped
```

**Why ServiceList() for monitoring?**
- Read-only operation, no side effects
- Does not interfere with App/SDK control channels
- Safe to call frequently during competition
- ServiceSwitch() both queries AND changes state, causing conflicts

Error codes:
- `0`: Success
- `5201`: Service switch execution error
- `5202`: Service is protected

### Remote Controller Protocol

Button combo detection uses:
1. **State tracking**: Detect press/release transitions
2. **Combo validation**: All buttons in combo must be pressed
3. **Duration timer**: Hold for configured duration (default 500ms)
4. **Debouncing**: Prevent multiple triggers

### TCP Protocol

Messages are newline-delimited JSON:
```
{"type":"heartbeat",...}\n
{"type":"event",...}\n
{"type":"violation",...}\n
```

Connection handling:
- Auto-reconnect on disconnect
- 5-second timeout
- Non-blocking sends

---

## License

This is proprietary software for Tencent AI Arena 2025 competition use only.

## Support

For issues or questions:
- Check this README first
- Review log output for errors
- Contact competition organizers

---

**Competition Fair Play**: This system ensures all competitors use only their trained RL policies during competition, maintaining fairness and integrity.
