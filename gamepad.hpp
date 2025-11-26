#pragma once

#include <stdint.h>
#include <cmath>
#include <chrono>
#include "unitree/idl/go2/WirelessController_.hpp"

namespace anticheat {

// Union for remote controller keys
typedef union {
    struct {
        uint8_t R1 : 1;
        uint8_t L1 : 1;
        uint8_t start : 1;
        uint8_t select : 1;
        uint8_t R2 : 1;
        uint8_t L2 : 1;
        uint8_t F1 : 1;
        uint8_t F2 : 1;
        uint8_t A : 1;
        uint8_t B : 1;
        uint8_t X : 1;
        uint8_t Y : 1;
        uint8_t up : 1;
        uint8_t right : 1;
        uint8_t down : 1;
        uint8_t left : 1;
    } components;
    uint16_t value;
} KeySwitchUnion;

// Button class with press/release detection
class Button {
public:
    Button() : pressed(false), on_press(false), on_release(false) {}

    void update(bool state) {
        on_press = state && !pressed;
        on_release = !state && pressed;
        pressed = state;
    }

    bool pressed;
    bool on_press;
    bool on_release;
};

// Gamepad class for remote controller
class Gamepad {
public:
    Gamepad() {}

    void Update(unitree_go::msg::dds_::WirelessController_& key_msg) {
        // Update stick values with smooth and deadzone
        lx = lx * (1 - smooth) + (std::fabs(key_msg.lx()) < dead_zone ? 0.0 : key_msg.lx()) * smooth;
        rx = rx * (1 - smooth) + (std::fabs(key_msg.rx()) < dead_zone ? 0.0 : key_msg.rx()) * smooth;
        ry = ry * (1 - smooth) + (std::fabs(key_msg.ry()) < dead_zone ? 0.0 : key_msg.ry()) * smooth;
        ly = ly * (1 - smooth) + (std::fabs(key_msg.ly()) < dead_zone ? 0.0 : key_msg.ly()) * smooth;

        // Update button states
        key.value = key_msg.keys();

        R1.update(key.components.R1);
        L1.update(key.components.L1);
        start.update(key.components.start);
        select.update(key.components.select);
        R2.update(key.components.R2);
        L2.update(key.components.L2);
        F1.update(key.components.F1);
        F2.update(key.components.F2);
        A.update(key.components.A);
        B.update(key.components.B);
        X.update(key.components.X);
        Y.update(key.components.Y);
        up.update(key.components.up);
        right.update(key.components.right);
        down.update(key.components.down);
        left.update(key.components.left);
    }

    // Check if a specific combo is being held
    bool isComboHeld(const std::vector<std::string>& combo_keys) {
        for (const auto& key_name : combo_keys) {
            if (!isKeyPressed(key_name)) {
                return false;
            }
        }
        return true;
    }

    // Check if combo was just pressed (all keys transitioned to pressed state)
    bool isComboPressed(const std::vector<std::string>& combo_keys) {
        bool any_on_press = false;
        for (const auto& key_name : combo_keys) {
            if (!isKeyPressed(key_name)) {
                return false;
            }
            if (isKeyOnPress(key_name)) {
                any_on_press = true;
            }
        }
        return any_on_press;
    }

    float smooth = 0.03;
    float dead_zone = 0.01;

    float lx = 0.;
    float rx = 0.;
    float ry = 0.;
    float ly = 0.;

    Button R1;
    Button L1;
    Button start;
    Button select;
    Button R2;
    Button L2;
    Button F1;
    Button F2;
    Button A;
    Button B;
    Button X;
    Button Y;
    Button up;
    Button right;
    Button down;
    Button left;

private:
    KeySwitchUnion key;

    bool isKeyPressed(const std::string& key_name) {
        if (key_name == "R1") return R1.pressed;
        if (key_name == "L1") return L1.pressed;
        if (key_name == "R2") return R2.pressed;
        if (key_name == "L2") return L2.pressed;
        if (key_name == "A") return A.pressed;
        if (key_name == "B") return B.pressed;
        if (key_name == "X") return X.pressed;
        if (key_name == "Y") return Y.pressed;
        if (key_name == "start") return start.pressed;
        if (key_name == "select") return select.pressed;
        if (key_name == "up") return up.pressed;
        if (key_name == "down") return down.pressed;
        if (key_name == "left") return left.pressed;
        if (key_name == "right") return right.pressed;
        if (key_name == "F1") return F1.pressed;
        if (key_name == "F2") return F2.pressed;
        return false;
    }

    bool isKeyOnPress(const std::string& key_name) {
        if (key_name == "R1") return R1.on_press;
        if (key_name == "L1") return L1.on_press;
        if (key_name == "R2") return R2.on_press;
        if (key_name == "L2") return L2.on_press;
        if (key_name == "A") return A.on_press;
        if (key_name == "B") return B.on_press;
        if (key_name == "X") return X.on_press;
        if (key_name == "Y") return Y.on_press;
        if (key_name == "start") return start.on_press;
        if (key_name == "select") return select.on_press;
        if (key_name == "up") return up.on_press;
        if (key_name == "down") return down.on_press;
        if (key_name == "left") return left.on_press;
        if (key_name == "right") return right.on_press;
        if (key_name == "F1") return F1.on_press;
        if (key_name == "F2") return F2.on_press;
        return false;
    }
};

// Combo detector for timed button combinations
class ComboDetector {
public:
    ComboDetector(int hold_duration_ms) 
        : hold_duration_ms_(hold_duration_ms), combo_active_(false) {}

    bool detectCombo(Gamepad& gamepad, const std::vector<std::string>& combo_keys) {
        bool combo_held = gamepad.isComboHeld(combo_keys);
        
        if (combo_held && !combo_active_) {
            // Combo just started
            combo_start_time_ = std::chrono::steady_clock::now();
            combo_active_ = true;
        } else if (!combo_held && combo_active_) {
            // Combo released
            combo_active_ = false;
            return false;
        }

        if (combo_active_) {
            auto now = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - combo_start_time_).count();
            
            if (duration >= hold_duration_ms_) {
                combo_active_ = false;  // Reset after trigger
                return true;
            }
        }

        return false;
    }

private:
    int hold_duration_ms_;
    bool combo_active_;
    std::chrono::steady_clock::time_point combo_start_time_;
};

} // namespace anticheat
