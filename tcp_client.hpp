#pragma once

#include <string>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <mutex>

namespace anticheat {

class TCPClient {
public:
    TCPClient(const std::string& server_ip, int server_port) 
        : server_ip_(server_ip), server_port_(server_port), socket_fd_(-1), connected_(false) {}

    ~TCPClient() {
        Disconnect();
    }

    bool Connect() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (connected_) {
            return true;
        }

        socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_fd_ < 0) {
            std::cerr << "[TCPClient] Failed to create socket" << std::endl;
            return false;
        }

        // Set socket to non-blocking for timeout control
        struct timeval tv;
        tv.tv_sec = 5;
        tv.tv_usec = 0;
        setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(socket_fd_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        struct sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(server_port_);

        if (inet_pton(AF_INET, server_ip_.c_str(), &server_addr.sin_addr) <= 0) {
            std::cerr << "[TCPClient] Invalid server IP: " << server_ip_ << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            return false;
        }

        if (connect(socket_fd_, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            std::cerr << "[TCPClient] Failed to connect to " << server_ip_ << ":" << server_port_ << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            return false;
        }

        connected_ = true;
        std::cout << "[TCPClient] Connected to " << server_ip_ << ":" << server_port_ << std::endl;
        return true;
    }

    void Disconnect() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (socket_fd_ >= 0) {
            close(socket_fd_);
            socket_fd_ = -1;
        }
        connected_ = false;
    }

    bool SendMessage(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (!connected_ || socket_fd_ < 0) {
            return false;
        }

        ssize_t sent = send(socket_fd_, message.c_str(), message.length(), 0);
        if (sent < 0) {
            std::cerr << "[TCPClient] Send failed, disconnecting" << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            connected_ = false;
            return false;
        }

        return true;
    }

    bool IsConnected() const {
        return connected_;
    }

    std::string GetServerAddress() const {
        return server_ip_ + ":" + std::to_string(server_port_);
    }

private:
    std::string server_ip_;
    int server_port_;
    int socket_fd_;
    bool connected_;
    std::mutex mutex_;
};

} // namespace anticheat
