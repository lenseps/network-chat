#pragma once

#include "../Socket.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

class UdpBroadcaster
{
public:
    UdpBroadcaster(std::string senderId, std::string nickname)
        : _senderId(std::move(senderId)),
          _nickname(std::move(nickname)),
          _socket(AddressFamily::InterNetwork, SocketType::Dgram, ProtocolType::Udp)
    {
        if (_senderId.empty())
            throw std::invalid_argument("Sender ID must not be empty");
        if (_nickname.empty())
            throw std::invalid_argument("Nickname must not be empty");

        const BOOL enableBroadcast = TRUE;
        if (setsockopt(_socket._handle(), SOL_SOCKET, SO_BROADCAST,
                       reinterpret_cast<const char *>(&enableBroadcast),
                       sizeof(enableBroadcast)) == SOCKET_ERROR)
        {
            throw std::runtime_error("Unable to enable UDP broadcast: " +
                                     std::to_string(WSAGetLastError()));
        }
    }

    ~UdpBroadcaster()
    {
        Stop();
    }

    UdpBroadcaster(const UdpBroadcaster &) = delete;
    UdpBroadcaster &operator=(const UdpBroadcaster &) = delete;

    void Start()
    {
        bool expected = false;
        if (!_running.compare_exchange_strong(expected, true))
            return;

        try
        {
            _worker = std::thread(&UdpBroadcaster::Broadcast, this);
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
        _condition.notify_all();
        if (_worker.joinable())
            _worker.join();
    }

private:
    static constexpr int Port = 49500;

    std::string _senderId;
    std::string _nickname;
    Socket _socket;
    std::atomic_bool _running{false};
    std::thread _worker;
    std::mutex _waitMutex;
    std::condition_variable _condition;

    void Broadcast()
    {
        const std::string message = "HELLO|" + _senderId + "|" + _nickname;
        const EndPoint destination{"255.255.255.255", Port};
        std::unique_lock<std::mutex> lock(_waitMutex);

        while (_running)
        {
            _socket._sendTo(message, destination);
            _condition.wait_for(lock, std::chrono::seconds(3),
                                [this] { return !_running.load(); });
        }
    }
};