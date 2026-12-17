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
    std::string nickname;
    std::string ip;
    std::chrono::system_clock::time_point last_seen;
};

class Listener
{
public:
    using UserTable = std::unordered_map<std::string, ActiveUser>;

    explicit Listener(std::string sender_id)
        : _sender_id(std::move(sender_id)),
          _socket(AddressFamily::InterNetwork, SocketType::Dgram, ProtocolType::Udp)
    {
        if (_sender_id.empty())
            throw std::invalid_argument("Sender ID must not be empty");

        const BOOL reuse_address = TRUE;
        if (setsockopt(_socket._handle(), SOL_SOCKET, SO_REUSEADDR,
                       reinterpret_cast<const char *>(&reuse_address),
                       sizeof(reuse_address)) == SOCKET_ERROR)
        {
            throw std::runtime_error("Unable to configure UDP listener: " +
                                     std::to_string(WSAGetLastError()));
        }

        _socket._bind({"0.0.0.0", _port});

        sockaddr_in bound_address{};
        int address_length = sizeof(bound_address);
        if (getsockname(_socket._handle(), reinterpret_cast<sockaddr *>(&bound_address),
                        &address_length) == SOCKET_ERROR ||
            ntohs(bound_address.sin_port) != _port)
        {
            throw std::runtime_error("Unable to bind UDP listener: " +
                                     std::to_string(WSAGetLastError()));
        }
    }

    ~Listener()
    {
        _stop();
    }

    Listener(const Listener &) = delete;
    Listener &operator=(const Listener &) = delete;

    void _start()
    {
        bool expected = false;
        if (!_running.compare_exchange_strong(expected, true))
            return;

        try
        {
            _worker = std::thread(&Listener::_listen, this);
        }
        catch (...)
        {
            _running = false;
            throw;
        }
    }

    void _stop()
    {
        _running = false;
        if (_worker.joinable())
            _worker.join();
    }

    UserTable _getUsers() const
    {
        std::lock_guard<std::mutex> lock(_users_mutex);
        return _users;
    }

private:
    static constexpr int _port = 49500;
    static constexpr int _select_timeout_microseconds = 200000;

    std::string _sender_id;
    Socket _socket;
    std::atomic_bool _running{false};
    std::thread _worker;
    mutable std::mutex _users_mutex;
    UserTable _users;

    void _listen()
    {
        char buffer[2048];

        while (_running)
        {
            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(_socket._handle(), &readable);
            timeval timeout{};
            timeout.tv_usec = _select_timeout_microseconds;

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

            const std::size_t id_start = sizeof(Prefix) - 1;
            const std::size_t separator = message.find('|', id_start);
            if (separator == std::string::npos || separator == id_start)
                continue;

            const std::string sender_id = message.substr(id_start, separator - id_start);
            const std::string nickname = message.substr(separator + 1);
            if (sender_id == _sender_id || nickname.empty())
                continue;

            ActiveUser user{nickname, sender.ip, std::chrono::system_clock::now()};
            std::lock_guard<std::mutex> lock(_users_mutex);
            _users[sender_id] = std::move(user);
        }

        _running = false;
    }
};