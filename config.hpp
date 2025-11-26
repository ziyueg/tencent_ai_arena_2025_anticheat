#pragma once

#include <string>
#include <fstream>
#include <stdexcept>
#include "nlohmann/json.hpp"

using json = nlohmann::json;

struct WiFiConfig {
    std::string ssid;
    std::string password;
    std::string interface;
};

struct RefereeConfig {
    std::string mode;  // "wifi" or "ethernet"
    std::string ip;
    int port;
    int heartbeat_interval_ms;
};

struct MCFMonitorConfig {
    int check_interval_ms;
    bool enable_auto_disable;
    bool debug_mode;
};

struct RemoteControlConfig {
    std::vector<std::string> disable_combo;
    std::vector<std::string> enable_combo;
    int combo_hold_duration_ms;
};

class Config {
public:
    WiFiConfig wifi;
    RefereeConfig referee;
    MCFMonitorConfig mcf_monitor;
    RemoteControlConfig remote_control;

    static Config LoadFromFile(const std::string& filepath) {
        Config config;
        
        std::ifstream file(filepath);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open config file: " + filepath);
        }

        json j = json::parse(file);

        // Parse WiFi config
        if (j.contains("wifi")) {
            config.wifi.ssid = j["wifi"]["ssid"].get<std::string>();
            config.wifi.password = j["wifi"]["password"].get<std::string>();
            config.wifi.interface = j["wifi"].value("interface", "wlan0");
        }

        // Parse referee config
        if (j.contains("referee")) {
            config.referee.mode = j["referee"].value("mode", "wifi");
            config.referee.ip = j["referee"]["ip"].get<std::string>();
            config.referee.port = j["referee"]["port"].get<int>();
            config.referee.heartbeat_interval_ms = j["referee"].value("heartbeat_interval_ms", 100);
        }

        // Parse MCF monitor config
        if (j.contains("mcf_monitor")) {
            config.mcf_monitor.check_interval_ms = j["mcf_monitor"].value("check_interval_ms", 100);
            config.mcf_monitor.enable_auto_disable = j["mcf_monitor"].value("enable_auto_disable", false);
            config.mcf_monitor.debug_mode = j["mcf_monitor"].value("debug_mode", true);
        }

        // Parse remote control config
        if (j.contains("remote_control")) {
            config.remote_control.disable_combo = j["remote_control"]["disable_combo"].get<std::vector<std::string>>();
            config.remote_control.enable_combo = j["remote_control"]["enable_combo"].get<std::vector<std::string>>();
            config.remote_control.combo_hold_duration_ms = j["remote_control"].value("combo_hold_duration_ms", 500);
        }

        return config;
    }

    void SaveToFile(const std::string& filepath) const {
        json j;

        j["wifi"]["ssid"] = wifi.ssid;
        j["wifi"]["password"] = wifi.password;
        j["wifi"]["interface"] = wifi.interface;

        j["referee"]["mode"] = referee.mode;
        j["referee"]["ip"] = referee.ip;
        j["referee"]["port"] = referee.port;
        j["referee"]["heartbeat_interval_ms"] = referee.heartbeat_interval_ms;

        j["mcf_monitor"]["check_interval_ms"] = mcf_monitor.check_interval_ms;
        j["mcf_monitor"]["enable_auto_disable"] = mcf_monitor.enable_auto_disable;
        j["mcf_monitor"]["debug_mode"] = mcf_monitor.debug_mode;

        j["remote_control"]["disable_combo"] = remote_control.disable_combo;
        j["remote_control"]["enable_combo"] = remote_control.enable_combo;
        j["remote_control"]["combo_hold_duration_ms"] = remote_control.combo_hold_duration_ms;

        std::ofstream file(filepath);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to write config file: " + filepath);
        }

        file << j.dump(4) << std::endl;
    }
};
