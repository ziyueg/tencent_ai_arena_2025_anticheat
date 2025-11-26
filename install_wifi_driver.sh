#!/bin/bash
#
# WiFi Driver Auto-Installer for Tenda AX300 USB WiFi Adapter
# Detects if driver is installed and installs if needed
#

set -e

DRIVER_DEB="ax300-wifi-driver.deb"
DRIVER_NAME="aic8800_fdrv"
WIFI_INTERFACE="wlan0"

COLOR_GREEN='\033[0;32m'
COLOR_YELLOW='\033[1;33m'
COLOR_RED='\033[0;31m'
COLOR_BLUE='\033[0;34m'
COLOR_RESET='\033[0m'

log_info() {
    echo -e "${COLOR_BLUE}[INFO]${COLOR_RESET} $1"
}

log_success() {
    echo -e "${COLOR_GREEN}[SUCCESS]${COLOR_RESET} $1"
}

log_warn() {
    echo -e "${COLOR_YELLOW}[WARN]${COLOR_RESET} $1"
}

log_error() {
    echo -e "${COLOR_RED}[ERROR]${COLOR_RESET} $1"
}

check_driver_installed() {
    log_info "Checking if WiFi driver is already installed..."
    
    # Check if driver module exists
    if lsmod | grep -q "$DRIVER_NAME"; then
        log_success "Driver module $DRIVER_NAME is loaded"
        return 0
    fi
    
    # Check if module file exists
    if modinfo "$DRIVER_NAME" &>/dev/null; then
        log_success "Driver module $DRIVER_NAME exists but not loaded"
        log_info "Attempting to load module..."
        sudo modprobe "$DRIVER_NAME" || log_warn "Failed to load module, may need reinstall"
        return 0
    fi
    
    log_warn "Driver $DRIVER_NAME not found"
    return 1
}

check_wifi_interface() {
    log_info "Checking for WiFi interface $WIFI_INTERFACE..."
    
    if ip link show "$WIFI_INTERFACE" &>/dev/null; then
        log_success "WiFi interface $WIFI_INTERFACE exists"
        
        # Show interface status
        WIFI_STATE=$(cat /sys/class/net/$WIFI_INTERFACE/operstate 2>/dev/null || echo "unknown")
        log_info "Interface state: $WIFI_STATE"
        
        return 0
    else
        log_warn "WiFi interface $WIFI_INTERFACE not found"
        log_info "Available network interfaces:"
        ip link show | grep -E "^[0-9]+:" | awk '{print "  - " $2}' | sed 's/:$//'
        return 1
    fi
}

install_driver() {
    log_info "Installing WiFi driver from $DRIVER_DEB..."
    
    if [ ! -f "$DRIVER_DEB" ]; then
        log_error "Driver file $DRIVER_DEB not found!"
        log_error "Please ensure the driver package is in the current directory"
        exit 1
    fi
    
    log_info "Installing debian package..."
    sudo dpkg -i "$DRIVER_DEB" || {
        log_warn "dpkg install failed, attempting to fix dependencies..."
        sudo apt-get install -f -y
    }
    
    log_info "Loading driver module..."
    sudo modprobe "$DRIVER_NAME" || {
        log_error "Failed to load driver module"
        exit 1
    }
    
    log_success "Driver installed successfully"
    
    # Wait for interface to appear
    log_info "Waiting for WiFi interface to appear..."
    for i in {1..10}; do
        if check_wifi_interface; then
            return 0
        fi
        sleep 1
    done
    
    log_warn "WiFi interface did not appear, may need reboot"
}

bring_up_interface() {
    log_info "Bringing up WiFi interface..."
    
    sudo ip link set "$WIFI_INTERFACE" up || {
        log_error "Failed to bring up interface"
        return 1
    }
    
    log_success "WiFi interface is up"
}

main() {
    echo "======================================"
    echo " Tenda AX300 WiFi Driver Installer"
    echo "======================================"
    echo ""
    
    # Check if driver is already installed
    if check_driver_installed && check_wifi_interface; then
        log_success "WiFi driver is already installed and working!"
        bring_up_interface
        exit 0
    fi
    
    # Driver not installed or not working, proceed with installation
    log_info "Driver installation required"
    echo ""
    
    install_driver
    bring_up_interface
    
    echo ""
    log_success "WiFi driver installation complete!"
    log_info "You can now configure WiFi connection"
}

main "$@"
