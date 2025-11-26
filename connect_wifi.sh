#!/bin/bash
#
# WiFi Connection Manager
# Connects to specified WiFi network using NetworkManager or wpa_supplicant
#

set -e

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

connect_with_nmcli() {
    local SSID="$1"
    local PASSWORD="$2"
    local INTERFACE="$3"
    
    log_info "Attempting to connect using NetworkManager..."
    
    # Check if NetworkManager is running
    if ! systemctl is-active --quiet NetworkManager; then
        log_warn "NetworkManager is not running"
        return 1
    fi
    
    # Delete existing connection if it exists
    nmcli connection delete "$SSID" 2>/dev/null || true
    
    # Create new WiFi connection
    log_info "Creating WiFi connection for $SSID..."
    nmcli device wifi connect "$SSID" password "$PASSWORD" ifname "$INTERFACE" || {
        log_error "Failed to connect with NetworkManager"
        return 1
    }
    
    log_success "Connected to $SSID using NetworkManager"
    return 0
}

connect_with_wpa_supplicant() {
    local SSID="$1"
    local PASSWORD="$2"
    local INTERFACE="$3"
    
    log_info "Attempting to connect using wpa_supplicant..."
    
    # Create wpa_supplicant config
    local WPA_CONF="/tmp/wpa_supplicant_${INTERFACE}.conf"
    
    log_info "Generating wpa_supplicant configuration..."
    cat > "$WPA_CONF" << EOF
ctrl_interface=/var/run/wpa_supplicant
update_config=1

network={
    ssid="$SSID"
    psk="$PASSWORD"
    key_mgmt=WPA-PSK
}
EOF
    
    # Kill existing wpa_supplicant for this interface
    sudo killall wpa_supplicant 2>/dev/null || true
    sleep 1
    
    # Start wpa_supplicant
    log_info "Starting wpa_supplicant..."
    sudo wpa_supplicant -B -i "$INTERFACE" -c "$WPA_CONF" -D nl80211,wext || {
        log_error "Failed to start wpa_supplicant"
        return 1
    }
    
    # Wait for connection
    log_info "Waiting for association..."
    sleep 3
    
    # Request DHCP
    log_info "Requesting IP address via DHCP..."
    sudo dhclient -r "$INTERFACE" 2>/dev/null || true
    sudo dhclient "$INTERFACE" || {
        log_error "Failed to get IP address"
        return 1
    }
    
    log_success "Connected to $SSID using wpa_supplicant"
    return 0
}

check_connection() {
    local INTERFACE="$1"
    local SSID="$2"
    
    log_info "Verifying WiFi connection..."
    
    # Check if interface has IP
    if ! ip addr show "$INTERFACE" | grep -q "inet "; then
        log_error "No IP address assigned"
        return 1
    fi
    
    local IP=$(ip addr show "$INTERFACE" | grep "inet " | awk '{print $2}' | cut -d/ -f1)
    log_success "IP Address: $IP"
    
    # Check SSID
    if command -v iwgetid &>/dev/null; then
        local CURRENT_SSID=$(iwgetid -r "$INTERFACE" 2>/dev/null || echo "")
        if [ "$CURRENT_SSID" == "$SSID" ]; then
            log_success "Connected to SSID: $CURRENT_SSID"
        else
            log_warn "Expected SSID: $SSID, Got: $CURRENT_SSID"
        fi
    fi
    
    # Test connectivity
    log_info "Testing internet connectivity..."
    if ping -c 3 -W 5 8.8.8.8 &>/dev/null; then
        log_success "Internet connectivity verified"
    else
        log_warn "No internet connectivity (local network may still work)"
    fi
    
    return 0
}

main() {
    if [ $# -lt 2 ]; then
        echo "Usage: $0 <SSID> <PASSWORD> [INTERFACE]"
        echo ""
        echo "Example:"
        echo "  $0 UnitreeEdu_2025 'Unitree#9035'"
        echo "  $0 UnitreeEdu_2025 'Unitree#9035' wlan0"
        exit 1
    fi
    
    local SSID="$1"
    local PASSWORD="$2"
    local INTERFACE="${3:-wlan0}"
    
    echo "======================================"
    echo " WiFi Connection Manager"
    echo "======================================"
    echo ""
    log_info "SSID: $SSID"
    log_info "Interface: $INTERFACE"
    echo ""
    
    # Ensure interface exists and is up
    if ! ip link show "$INTERFACE" &>/dev/null; then
        log_error "Interface $INTERFACE does not exist"
        exit 1
    fi
    
    sudo ip link set "$INTERFACE" up
    
    # Try NetworkManager first, fall back to wpa_supplicant
    if connect_with_nmcli "$SSID" "$PASSWORD" "$INTERFACE"; then
        check_connection "$INTERFACE" "$SSID"
        exit 0
    fi
    
    log_warn "NetworkManager method failed, trying wpa_supplicant..."
    if connect_with_wpa_supplicant "$SSID" "$PASSWORD" "$INTERFACE"; then
        check_connection "$INTERFACE" "$SSID"
        exit 0
    fi
    
    log_error "Failed to connect to WiFi"
    exit 1
}

main "$@"
