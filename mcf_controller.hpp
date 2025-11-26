#pragma once

#include <iostream>
#include <vector>
#include <string>
#include <unitree/robot/channel/channel_factory.hpp>
#include <unitree/robot/go2/robot_state/robot_state_client.hpp>

namespace anticheat {

enum class MCFStatus {
    RUNNING = 0,      // MCF service is running
    STOPPED = 1,      // MCF service is stopped
    UNKNOWN = -1      // Unable to determine status
};

// Service state structure from Unitree SDK
struct ServiceState {
    std::string name;
    int32_t status;      // 0 = running, 1 = stopped
    int32_t protect;     // Protection status
};

class MCFController {
public:
    MCFController() : initialized_(false) {}

    bool Init(const std::string& network_interface = "eth0") {
        if (initialized_) {
            return true;
        }

        try {
            unitree::robot::ChannelFactory::Instance()->Init(0, network_interface);
            client_.SetTimeout(5.0f);
            client_.Init();
            initialized_ = true;
            
            if (debug_) {
                std::cout << "[MCFController] Initialized with interface: " << network_interface << std::endl;
            }
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "[MCFController] Initialization failed: " << e.what() << std::endl;
            return false;
        }
    }

    // Query MCF status using ServiceList (read-only, won't toggle state!)
    MCFStatus QueryStatus() {
        if (!initialized_) {
            std::cerr << "[MCFController] Not initialized" << std::endl;
            return MCFStatus::UNKNOWN;
        }

        std::vector<unitree::robot::go2::ServiceState> serviceList;
        int32_t result = client_.ServiceList(serviceList);
        
        if (result != 0) {
            if (debug_) {
                std::cerr << "[MCFController] ServiceList failed with code: " << result << std::endl;
            }
            return MCFStatus::UNKNOWN;
        }

        // Find MCF service in the list
        for (size_t i = 0; i < serviceList.size(); ++i) {
            const unitree::robot::go2::ServiceState& service = serviceList[i];
            if (service.name == "mcf") {
                MCFStatus status = (service.status == 0) ? MCFStatus::RUNNING : MCFStatus::STOPPED;
                
                if (debug_) {
                    std::cout << "[MCFController] MCF service found: status=" << service.status 
                              << " (" << (status == MCFStatus::RUNNING ? "RUNNING" : "STOPPED") << ")"
                              << ", protected=" << service.protect << std::endl;
                }
                
                cached_status_ = status;
                return status;
            }
        }

        if (debug_) {
            std::cerr << "[MCFController] MCF service not found in service list" << std::endl;
        }
        
        return MCFStatus::UNKNOWN;
    }

    MCFStatus GetCachedStatus() const {
        return cached_status_;
    }

    bool DisableMCF() {
        if (!initialized_) {
            std::cerr << "[MCFController] Not initialized" << std::endl;
            return false;
        }

        if (debug_) {
            std::cout << "[MCFController] Attempting to disable MCF..." << std::endl;
        }

        int32_t status = -1;
        int32_t result = client_.ServiceSwitch("mcf", 0, status);  // 0 = disable
        
        if (result != 0) {
            std::cerr << "[MCFController] Failed to disable MCF, error code: " << result;
            if (result == 5201) {
                std::cerr << " (Service switch execution error)" << std::endl;
            } else if (result == 5202) {
                std::cerr << " (Service is protected)" << std::endl;
            } else {
                std::cerr << std::endl;
            }
            return false;
        }

        bool success = (status == 1);  // 1 = stopped
        
        if (success) {
            cached_status_ = MCFStatus::STOPPED;
        }
        
        if (debug_) {
            std::cout << "[MCFController] Disable MCF result: " 
                      << (success ? "SUCCESS" : "FAILED") 
                      << " (status=" << status << ")" << std::endl;
        }

        return success;
    }

    bool EnableMCF() {
        if (!initialized_) {
            std::cerr << "[MCFController] Not initialized" << std::endl;
            return false;
        }

        if (debug_) {
            std::cout << "[MCFController] Attempting to enable MCF..." << std::endl;
        }

        int32_t status = -1;
        int32_t result = client_.ServiceSwitch("mcf", 1, status);  // 1 = enable
        
        if (result != 0) {
            std::cerr << "[MCFController] Failed to enable MCF, error code: " << result << std::endl;
            return false;
        }

        bool success = (status == 0);  // 0 = running
        
        if (success) {
            cached_status_ = MCFStatus::RUNNING;
        }
        
        if (debug_) {
            std::cout << "[MCFController] Enable MCF result: " 
                      << (success ? "SUCCESS" : "FAILED") 
                      << " (status=" << status << ")" << std::endl;
        }

        return success;
    }

    void SetDebugMode(bool debug) {
        debug_ = debug;
    }

private:
    unitree::robot::go2::RobotStateClient client_;
    bool initialized_;
    bool debug_ = false;
    MCFStatus cached_status_ = MCFStatus::RUNNING;  // Assume running at start
};

} // namespace anticheat
