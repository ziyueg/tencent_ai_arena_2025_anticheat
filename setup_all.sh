#!/bin/bash
#
# Complete Setup Script for Go2 Anti-Cheat System
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
COLOR_GREEN='\033[0;32m'
COLOR_BLUE='\033[0;34m'
COLOR_YELLOW='\033[1;33m'
COLOR_RED='\033[0;31m'
COLOR_RESET='\033[0m'

log_info() { echo -e "${COLOR_BLUE}[INFO]${COLOR_RESET} $1"; }
log_success() { echo -e "${COLOR_GREEN}[SUCCESS]${COLOR_RESET} $1"; }
log_warn() { echo -e "${COLOR_YELLOW}[WARN]${COLOR_RESET} $1"; }
log_error() { echo -e "${COLOR_RED}[ERROR]${COLOR_RESET} $1"; }

echo "============================================"
echo " Go2 Anti-Cheat System - Complete Setup"
echo "============================================"
echo ""

# Step 1: Install WiFi driver
log_info "Step 1: Installing WiFi driver..."
bash "${SCRIPT_DIR}/install_wifi_driver.sh"
echo ""

# Step 2: Connect to WiFi
log_info "Step 2: Connecting to WiFi..."
if [ -f "${SCRIPT_DIR}/../anticheat_config.json" ]; then
    WIFI_SSID=$(python3 -c "import json; print(json.load(open('${SCRIPT_DIR}/../anticheat_config.json'))['wifi']['ssid'])")
    WIFI_PASSWORD=$(python3 -c "import json; print(json.load(open('${SCRIPT_DIR}/../anticheat_config.json'))['wifi']['password'])")
    bash "${SCRIPT_DIR}/connect_wifi.sh" "$WIFI_SSID" "$WIFI_PASSWORD"
else
    log_warn "Config file not found, skipping WiFi connection"
fi
echo ""

# Step 3: Build anti-cheat daemon
log_info "Step 3: Building anti-cheat daemon..."
cd "${SCRIPT_DIR}"
mkdir -p build
cd build
cmake ..
make -j$(nproc)
log_success "Build complete: ./build/go2_anticheat"
echo ""

# Step 4: Copy config
log_info "Step 4: Setting up configuration..."
if [ -f "${SCRIPT_DIR}/../anticheat_config.json" ]; then
    cp "${SCRIPT_DIR}/../anticheat_config.json" "${SCRIPT_DIR}/build/"
    log_success "Configuration copied to build directory"
else
    log_error "Configuration file not found!"
    exit 1
fi
echo ""

log_success "Setup complete!"
echo ""
echo "To run the anti-cheat daemon:"
echo "  cd ${SCRIPT_DIR}/build"
echo "  sudo ./go2_anticheat"
echo ""
echo "To start the referee server (on judge machine):"
echo "  python3 ${SCRIPT_DIR}/referee_server.py"
