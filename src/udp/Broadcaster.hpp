#pragma once

#include "../Socket.hpp"
#include "../Protocol.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

class Broadcaster
{
public:
    Broadcaster(std::string sender_id, std::string nickname);
    ~Broadcaster();

    Broadcaster(const Broadcaster &) = delete;
    Broadcaster &operator=(const Broadcaster &) = delete;

    void _start();
    void _stop();

private:
    static constexpr int _port = 49500;

    std::string _sender_id;
    std::string _nickname;
    Socket _socket;
    std::atomic_bool _running{false};
    std::thread _worker;
    std::mutex _wait_mutex;
    std::mutex _send_mutex;
    std::condition_variable _condition;

    void _broadcast();
};

inline Broadcaster::Broadcaster(std::string sender_id, std::string nickname)
    : _sender_id(std::move(sender_id)),
      _nickname(std::move(nickname)),
      _socket(AddressFamily::InterNetwork, SocketType::Dgram, ProtocolType::Udp)
{
    if (_sender_id.empty())
        throw std::invalid_argument("Sender ID must not be empty");
    if (_nickname.empty())
        throw std::invalid_argument("Nickname must not be empty");

    const BOOL enable_broadcast = TRUE;
    if (setsockopt(_socket._handle(), SOL_SOCKET, SO_BROADCAST,
                   reinterpret_cast<const char *>(&enable_broadcast),
                   sizeof(enable_broadcast)) == SOCKET_ERROR)
    {
        throw std::runtime_error("Unable to enable UDP broadcast: " +
                                 std::to_string(WSAGetLastError()));
    }
}

inline Broadcaster::~Broadcaster()
{
    _stop();
}

inline void Broadcaster::_start()
{
    bool expected = false;
    if (!_running.compare_exchange_strong(expected, true))
        return;

    try
    {
        _worker = std::thread(&Broadcaster::_broadcast, this);
    }
    catch (...)
    {
        _running = false;
        throw;
    }
}

inline void Broadcaster::_stop()
{
    {
        std::lock_guard<std::mutex> lock(_send_mutex);
        if (_running)
        {
            const TopMessage departure{TopType::Bye, _sender_id, _nickname, {}};
            const std::string message = Protocol::serialize(departure);
            const EndPoint destination{"255.255.255.255", _port};
            _socket._sendTo(message, destination);
            _running = false;
        }
    }
    _condition.notify_all();
    if (_worker.joinable())
        _worker.join();
}

inline void Broadcaster::_broadcast()
{
    const TopMessage discovery{TopType::Hello, _sender_id, _nickname, {}};
    const std::string message = Protocol::serialize(discovery);
    const EndPoint destination{"255.255.255.255", _port};
    std::unique_lock<std::mutex> lock(_wait_mutex);

    while (_running)
    {
        {
            std::lock_guard<std::mutex> send_lock(_send_mutex);
            if (!_running)
                break;
            _socket._sendTo(message, destination);
        }
        _condition.wait_for(lock, std::chrono::seconds(3),
                            [this] { return !_running.load(); });
    }
}