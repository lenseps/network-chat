#pragma once

#include "../Socket.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

struct ActiveUser
{
    std::string Nickname;
    std::string IP;
    std::chrono::system_clock::time_point LastSeen;
};

class UdpListener
{
public:
    using UserTable = std::unordered_map<std::string, ActiveUser>;

    explicit UdpListener(std::string senderId)
        : _senderId(std::move(senderId)),
          _socket(AddressFamily::InterNetwork, SocketType::Dgram, ProtocolType::Udp)
    {
        if (_senderId.empty())
            throw std::invalid_argument("Sender ID must not be empty");

        const BOOL reuseAddress = TRUE;
        if (setsockopt(_socket._handle(), SOL_SOCKET, SO_REUSEADDR,
                       reinterpret_cast<const char *>(&reuseAddress),
                       sizeof(reuseAddress)) == SOCKET_ERROR)
        {
            throw std::runtime_error("Unable to configure UDP listener: " +
                                     std::to_string(WSAGetLastError()));
        }

        _socket._bind({"0.0.0.0", Port});

        sockaddr_in boundAddress{};
        int addressLength = sizeof(boundAddress);
        if (getsockname(_socket._handle(), reinterpret_cast<sockaddr *>(&boundAddress),
                        &addressLength) == SOCKET_ERROR ||
            ntohs(boundAddress.sin_port) != Port)
        {
            throw std::runtime_error("Unable to bind UDP listener: " +
                                     std::to_string(WSAGetLastError()));
        }
    }

    ~UdpListener()
    {
        Stop();
    }

    UdpListener(const UdpListener &) = delete;
    UdpListener &operator=(const UdpListener &) = delete;

    void Start()
    {
        bool expected = false;
        if (!_running.compare_exchange_strong(expected, true))
            return;

        try
        {
            _worker = std::thread(&UdpListener::Listen, this);
        }
        catch (...)
        {
            _running = false;
            throw;
        }
    }

    void Stop()
    {
        _running = false;
        if (_worker.joinable())
            _worker.join();
    }

    UserTable GetUsers() const
    {
        std::lock_guard<std::mutex> lock(_usersMutex);
        return _users;
    }

private:
    static constexpr int Port = 49500;
    static constexpr int SelectTimeoutMicroseconds = 200000;

    std::string _senderId;
    Socket _socket;
    std::atomic_bool _running{false};
    std::thread _worker;
    mutable std::mutex _usersMutex;
    UserTable _users;

    void Listen()
    {
        char buffer[2048];

        while (_running)
        {
            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(_socket._handle(), &readable);
            timeval timeout{};
            timeout.tv_usec = SelectTimeoutMicroseconds;

            const int ready = select(0, &readable, nullptr, nullptr, &timeout);
            if (ready == 0)
                continue;
            if (ready == SOCKET_ERROR)
            {
                std::cerr << "UDP listener select failed: " << WSAGetLastError() << '\n';
                break;
            }

            EndPoint sender{};
            const int received = _socket._receiveFrom(buffer, sizeof(buffer), sender);
            if (received <= 0)
                continue;

            const std::string message(buffer, received);
            constexpr char Prefix[] = "HELLO|";
            if (message.compare(0, sizeof(Prefix) - 1, Prefix) != 0)
                continue;

            const std::size_t idStart = sizeof(Prefix) - 1;
            const std::size_t separator = message.find('|', idStart);
            if (separator == std::string::npos || separator == idStart)
                continue;

            const std::string senderId = message.substr(idStart, separator - idStart);
            const std::string nickname = message.substr(separator + 1);
            if (senderId == _senderId || nickname.empty())
                continue;

            ActiveUser user{nickname, sender.ip, std::chrono::system_clock::now()};
            std::lock_guard<std::mutex> lock(_usersMutex);
            _users[senderId] = std::move(user);
        }

        _running = false;
    }
};