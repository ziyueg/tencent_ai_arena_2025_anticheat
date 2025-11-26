#include <iostream>
#include <thread>
#include <chrono>
#include <csignal>
#include <iomanip>
#include <sstream>
#include <atomic>
#include <mutex>

#include <unitree/robot/channel/channel_subscriber.hpp>
#include <unitree/idl/go2/WirelessController_.hpp>

#include "config.hpp"
#include "gamepad.hpp"
#include "mcf_controller.hpp"
#include "tcp_client.hpp"
#include "nlohmann/json.hpp"

using namespace anticheat;
using namespace unitree::robot;
using json = nlohmann::json;

std::atomic<bool> g_running(true);

void SignalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\n[Main] Shutdown signal received, exiting..." << std::endl;
        g_running = false;
    }
}

std::string GetCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto now_c = std::chrono::system_clock::to_time_t(now);
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&now_c), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << now_ms.count();
    return ss.str();
}

class AntiCheatDaemon {
public:
    AntiCheatDaemon(const Config& config) 
        : config_(config),
          gamepad_(),
          mcf_controller_(),
          tcp_client_(config.referee.ip, config.referee.port),
          disable_combo_detector_(config.remote_control.combo_hold_duration_ms),
          enable_combo_detector_(config.remote_control.combo_hold_duration_ms),
          mcf_enabled_(true),
          competition_active_(false) {
        
        mcf_controller_.SetDebugMode(config.mcf_monitor.debug_mode);
    }

    bool Init() {
        std::cout << "[AntiCheat] Initializing..." << std::endl;

        // Initialize MCF controller
        if (!mcf_controller_.Init("eth0")) {
            std::cerr << "[AntiCheat] Failed to initialize MCF controller" << std::endl;
            return false;
        }

        // Initialize remote controller subscriber
        std::cout << "[AntiCheat] Setting up remote controller subscriber..." << std::endl;
        joystick_subscriber_.reset(
            new ChannelSubscriber<unitree_go::msg::dds_::WirelessController_>("rt/wirelesscontroller"));
        joystick_subscriber_->InitChannel(
            std::bind(&AntiCheatDaemon::JoystickHandler, this, std::placeholders::_1), 1);

        // Connect to referee server (non-blocking, will retry)
        std::cout << "[AntiCheat] Connecting to referee server: " 
                  << tcp_client_.GetServerAddress() << std::endl;
        tcp_client_.Connect();

        std::cout << "[AntiCheat] Initialization complete" << std::endl;
        std::cout << "[AntiCheat] Press " << VectorToString(config_.remote_control.disable_combo) 
                  << " to DISABLE MCF (start competition)" << std::endl;
        std::cout << "[AntiCheat] Press " << VectorToString(config_.remote_control.enable_combo) 
                  << " to ENABLE MCF (end competition)" << std::endl;

        return true;
    }

    void Run() {
        auto last_check = std::chrono::steady_clock::now();
        auto last_heartbeat = std::chrono::steady_clock::now();

        while (g_running) {
            auto now = std::chrono::steady_clock::now();

            // Check MCF status at configured interval
            auto check_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - last_check).count();
            
            if (check_elapsed >= config_.mcf_monitor.check_interval_ms) {
                CheckAndReportMCFStatus();
                last_check = now;
            }

            // Send heartbeat
            auto heartbeat_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - last_heartbeat).count();
            
            if (heartbeat_elapsed >= config_.referee.heartbeat_interval_ms) {
                SendHeartbeat();
                last_heartbeat = now;
            }

            // Sleep for a short time to avoid busy-waiting
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    void Shutdown() {
        std::cout << "[AntiCheat] Shutting down..." << std::endl;
        
        // Re-enable MCF before exit if it was disabled
        if (!mcf_enabled_ && competition_active_) {
            std::cout << "[AntiCheat] Re-enabling MCF before exit..." << std::endl;
            mcf_controller_.EnableMCF();
        }
        
        tcp_client_.Disconnect();
        std::cout << "[AntiCheat] Shutdown complete" << std::endl;
    }

private:
    void JoystickHandler(const void* message) {
        std::lock_guard<std::mutex> lock(gamepad_mutex_);
        joystick_msg_ = *(unitree_go::msg::dds_::WirelessController_*)message;
        gamepad_.Update(joystick_msg_);

        // Check for disable combo (L1+R1)
        if (disable_combo_detector_.detectCombo(gamepad_, config_.remote_control.disable_combo)) {
            std::cout << "\n[AntiCheat] ⚠️  DISABLE COMBO DETECTED: " 
                      << VectorToString(config_.remote_control.disable_combo) << std::endl;
            HandleDisableMCF();
        }

        // Check for enable combo (L2+R2)
        if (enable_combo_detector_.detectCombo(gamepad_, config_.remote_control.enable_combo)) {
            std::cout << "\n[AntiCheat] ✅ ENABLE COMBO DETECTED: " 
                      << VectorToString(config_.remote_control.enable_combo) << std::endl;
            HandleEnableMCF();
        }
    }

    void HandleDisableMCF() {
        if (!mcf_enabled_) {
            std::cout << "[AntiCheat] MCF is already disabled" << std::endl;
            return;
        }

        std::cout << "[AntiCheat] Disabling MCF..." << std::endl;
        
        if (mcf_controller_.DisableMCF()) {
            mcf_enabled_ = false;
            competition_active_ = true;
            std::cout << "[AntiCheat] ✅ MCF DISABLED - COMPETITION STARTED" << std::endl;
            
            // Send notification to referee
            SendCompetitionEvent("competition_start", "MCF disabled via remote controller");
        } else {
            std::cerr << "[AntiCheat] ❌ Failed to disable MCF" << std::endl;
            SendCompetitionEvent("mcf_disable_failed", "Failed to disable MCF service");
        }
    }

    void HandleEnableMCF() {
        if (mcf_enabled_) {
            std::cout << "[AntiCheat] MCF is already enabled" << std::endl;
            return;
        }

        std::cout << "[AntiCheat] Enabling MCF..." << std::endl;
        
        if (mcf_controller_.EnableMCF()) {
            mcf_enabled_ = true;
            competition_active_ = false;
            std::cout << "[AntiCheat] ✅ MCF ENABLED - COMPETITION ENDED" << std::endl;
            
            // Send notification to referee
            SendCompetitionEvent("competition_end", "MCF re-enabled via remote controller");
        } else {
            std::cerr << "[AntiCheat] ❌ Failed to enable MCF" << std::endl;
            SendCompetitionEvent("mcf_enable_failed", "Failed to enable MCF service");
        }
    }

    void CheckAndReportMCFStatus() {
        // Use ServiceList to query MCF status without changing it!
        // This is the proper read-only way to check service status
        
        if (competition_active_) {
            MCFStatus current_status = mcf_controller_.QueryStatus();
            
            if (current_status == MCFStatus::RUNNING) {
                // VIOLATION DETECTED: MCF is running during competition!
                std::cerr << "\n[AntiCheat] ⚠️⚠️⚠️ VIOLATION DETECTED ⚠️⚠️⚠️" << std::endl;
                std::cerr << "[AntiCheat] MCF is RUNNING during competition!" << std::endl;
                std::cerr << "[AntiCheat] Someone activated MCF via App or SDK!" << std::endl;
                
                SendViolationAlert("MCF is running during competition (detected via ServiceList)");
                
                // Immediately disable it
                if (mcf_controller_.DisableMCF()) {
                    std::cout << "[AntiCheat] MCF has been forcibly disabled" << std::endl;
                    mcf_enabled_ = false;
                } else {
                    std::cerr << "[AntiCheat] Failed to disable MCF!" << std::endl;
                }
            } else if (current_status == MCFStatus::STOPPED) {
                // Good - MCF is still disabled as expected
                if (config_.mcf_monitor.debug_mode) {
                    std::cout << "[AntiCheat] ✅ MCF status verified: STOPPED" << std::endl;
                }
            } else {
                // Unknown status
                std::cerr << "[AntiCheat] ⚠️  Unable to determine MCF status" << std::endl;
            }
        }
        // If not in competition, don't check - save resources
    }

    void SendHeartbeat() {
        if (!tcp_client_.IsConnected()) {
            // Try to reconnect
            tcp_client_.Connect();
            if (!tcp_client_.IsConnected()) {
                return;  // Still not connected, skip this heartbeat
            }
        }

        // Query actual MCF status using ServiceList (read-only)
        MCFStatus status = mcf_controller_.QueryStatus();
        
        json j;
        j["type"] = "heartbeat";
        j["timestamp"] = GetCurrentTimestamp();
        j["mcf_status"] = (status == MCFStatus::RUNNING) ? "running" : 
                          (status == MCFStatus::STOPPED) ? "stopped" : "unknown";
        j["competition_active"] = competition_active_;
        
        std::string message = j.dump() + "\n";
        tcp_client_.SendMessage(message);
    }

    void SendCompetitionEvent(const std::string& event_type, const std::string& description) {
        if (!tcp_client_.IsConnected()) {
            tcp_client_.Connect();
        }

        json j;
        j["type"] = "event";
        j["event_type"] = event_type;
        j["timestamp"] = GetCurrentTimestamp();
        j["description"] = description;
        j["mcf_status"] = mcf_enabled_ ? "enabled" : "disabled";
        j["competition_active"] = competition_active_;
        
        std::string message = j.dump() + "\n";
        tcp_client_.SendMessage(message);
    }

    void SendViolationAlert(const std::string& violation_description) {
        if (!tcp_client_.IsConnected()) {
            tcp_client_.Connect();
        }

        json j;
        j["type"] = "violation";
        j["timestamp"] = GetCurrentTimestamp();
        j["description"] = violation_description;
        j["severity"] = "critical";
        
        std::string message = j.dump() + "\n";
        tcp_client_.SendMessage(message);
    }

    std::string VectorToString(const std::vector<std::string>& vec) {
        std::string result;
        for (size_t i = 0; i < vec.size(); ++i) {
            result += vec[i];
            if (i < vec.size() - 1) {
                result += "+";
            }
        }
        return result;
    }

    Config config_;
    Gamepad gamepad_;
    MCFController mcf_controller_;
    TCPClient tcp_client_;
    ComboDetector disable_combo_detector_;
    ComboDetector enable_combo_detector_;
    
    ChannelSubscriberPtr<unitree_go::msg::dds_::WirelessController_> joystick_subscriber_;
    unitree_go::msg::dds_::WirelessController_ joystick_msg_;
    std::mutex gamepad_mutex_;
    
    bool mcf_enabled_;
    bool competition_active_;
};

int main(int argc, char** argv) {
    std::cout << "============================================" << std::endl;
    std::cout << " Unitree Go2 Anti-Cheat System" << std::endl;
    std::cout << " Competition MCF Monitor" << std::endl;
    std::cout << "============================================" << std::endl;
    std::cout << std::endl;

    // Register signal handlers
    signal(SIGINT, SignalHandler);
    signal(SIGTERM, SignalHandler);

    // Load configuration
    std::string config_file = "anticheat_config.json";
    if (argc > 1) {
        config_file = argv[1];
    }

    Config config;
    try {
        std::cout << "[Main] Loading configuration from: " << config_file << std::endl;
        config = Config::LoadFromFile(config_file);
        
        std::cout << "[Main] Configuration loaded successfully:" << std::endl;
        std::cout << "  - WiFi SSID: " << config.wifi.ssid << std::endl;
        std::cout << "  - Referee: " << config.referee.ip << ":" << config.referee.port 
                  << " (" << config.referee.mode << ")" << std::endl;
        std::cout << "  - MCF check interval: " << config.mcf_monitor.check_interval_ms << "ms" << std::endl;
        std::cout << "  - Heartbeat interval: " << config.referee.heartbeat_interval_ms << "ms" << std::endl;
        std::cout << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[Main] Failed to load configuration: " << e.what() << std::endl;
        return 1;
    }

    // Initialize Unitree SDK Channel Factory
    std::cout << "[Main] Initializing Unitree SDK..." << std::endl;
    ChannelFactory::Instance()->Init(0, "eth0");

    // Create and run anti-cheat daemon
    AntiCheatDaemon daemon(config);
    
    if (!daemon.Init()) {
        std::cerr << "[Main] Failed to initialize anti-cheat daemon" << std::endl;
        return 1;
    }

    std::cout << "[Main] Anti-cheat daemon running..." << std::endl;
    std::cout << "[Main] Press Ctrl+C to stop" << std::endl;
    std::cout << std::endl;

    daemon.Run();

    daemon.Shutdown();

    std::cout << "[Main] Program terminated" << std::endl;
    return 0;
}
