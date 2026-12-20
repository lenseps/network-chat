#pragma once

#include "../Console.hpp"
#include "../Protocol.hpp"
#include "../Socket.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

class TcpServer
{
public:
    TcpServer(std::string sender_id, std::string nickname);
    ~TcpServer();

    TcpServer(const TcpServer &) = delete;
    TcpServer &operator=(const TcpServer &) = delete;

    void _start();
    void _stop();

private:
    static constexpr int _port = 49500;
    static constexpr int _poll_timeout_milliseconds = 200;
    static constexpr int _send_timeout_milliseconds = 1000;
    enum
    {
        _client_worker_count = 4,
        _pending_client_limit = 4
    };

    std::string _sender_id;
    std::string _nickname;
    Socket _socket;
    std::atomic_bool _running{false};
    std::mutex _lifecycle_mutex;
    std::thread _worker;
    std::vector<std::thread> _client_workers;
    std::mutex _clients_mutex;
    std::condition_variable _clients_condition;
    std::deque<Socket> _pending_clients;

    void _listen();
    void _clientWorker();
    void _handleClient(Socket &client);
};

inline TcpServer::TcpServer(std::string sender_id, std::string nickname)
    : _sender_id(std::move(sender_id)),
      _nickname(std::move(nickname)),
      _socket(AddressFamily::InterNetwork, SocketType::Stream, ProtocolType::Tcp)
{
    if (_sender_id.empty() || _nickname.empty())
        throw std::invalid_argument("Sender ID and nickname must not be empty");
    if (!_socket._isValid())
        throw std::runtime_error("Unable to create TCP server socket");
    if (!_socket._bind({"0.0.0.0", _port}))
        throw std::runtime_error("Unable to bind TCP server to port 49500");
    if (!_socket._listen(10))
        throw std::runtime_error("Unable to listen on TCP port 49500");
}

inline TcpServer::~TcpServer()
{
    _stop();
}

inline void TcpServer::_start()
{
    std::lock_guard<std::mutex> lifecycle_lock(_lifecycle_mutex);
    if (!_socket._isValid())
        throw std::runtime_error("TCP server socket is closed");

    bool expected = false;
    if (!_running.compare_exchange_strong(expected, true))
        return;

    try
    {
        _client_workers.reserve(_client_worker_count);
        for (int i = 0; i < _client_worker_count; ++i)
            _client_workers.emplace_back(&TcpServer::_clientWorker, this);
        _worker = std::thread(&TcpServer::_listen, this);
    }
    catch (...)
    {
        _running = false;
        _clients_condition.notify_all();
        for (std::thread &worker : _client_workers)
        {
            if (worker.joinable())
                worker.join();
        }
        _client_workers.clear();
        throw;
    }
}

inline void TcpServer::_stop()
{
    std::lock_guard<std::mutex> lifecycle_lock(_lifecycle_mutex);
    _running = false;
    _clients_condition.notify_all();
    if (_worker.joinable())
        _worker.join();
    for (std::thread &worker : _client_workers)
    {
        if (worker.joinable())
            worker.join();
    }
    _client_workers.clear();
    {
        std::lock_guard<std::mutex> lock(_clients_mutex);
        _pending_clients.clear();
    }
    _socket._close();
}

inline void TcpServer::_listen()
{
    while (_running)
    {
        const int ready = _socket._waitReadable(_poll_timeout_milliseconds);
        if (ready == 0)
            continue;
        if (ready == SOCKET_ERROR)
        {
            Console::write(std::cerr, "TCP server select failed: ",
                            WSAGetLastError(), '\n');
            break;
        }

        Socket client = _socket._accept();
        if (!client._isValid())
        {
            if (_running)
                Console::write(std::cerr, "TCP server accept failed\n");
            break;
        }

        const DWORD send_timeout = _send_timeout_milliseconds;
        if (setsockopt(client._handle(), SOL_SOCKET, SO_SNDTIMEO,
                       reinterpret_cast<const char *>(&send_timeout),
                       sizeof(send_timeout)) == SOCKET_ERROR)
        {
            Console::write(std::cerr, "Unable to configure TCP client send timeout: ",
                           WSAGetLastError(), '\n');
            continue;
        }

        bool rejected = false;
        bool queue_failure = false;
        {
            std::lock_guard<std::mutex> lock(_clients_mutex);
            if (!_running || _pending_clients.size() >= _pending_client_limit)
            {
                rejected = true;
            }
            else
            {
                try
                {
                    _pending_clients.emplace_back(std::move(client));
                }
                catch (const std::exception &)
                {
                    rejected = true;
                    queue_failure = true;
                }
            }
        }

        if (!_running)
            break;
        if (rejected)
        {
            if (queue_failure)
            {
                Console::write(std::cerr,
                               "Unable to queue TCP client; rejecting connection\n");
            }
            else
            {
                Console::write(std::cerr,
                               "TCP client limit reached; rejecting connection\n");
            }
            continue;
        }
        _clients_condition.notify_one();
    }

    _running = false;
    _clients_condition.notify_all();
}

inline void TcpServer::_clientWorker()
{
    while (true)
    {
        std::unique_lock<std::mutex> lock(_clients_mutex);
        _clients_condition.wait(lock, [this] {
            return !_running || !_pending_clients.empty();
        });

        if (!_running)
            return;

        Socket client(std::move(_pending_clients.front()));
        _pending_clients.pop_front();
        lock.unlock();

        try
        {
            _handleClient(client);
        }
        catch (const std::exception &error)
        {
            Console::write(std::cerr, "TCP client handling failed: ",
                           error.what(), '\n');
        }
    }
}

inline void TcpServer::_handleClient(Socket &client)
{
    std::string pending;
    char buffer[2048];

    while (_running)
    {
        const int ready = client._waitReadable(_poll_timeout_milliseconds);
        if (ready == 0)
            continue;
        if (ready == SOCKET_ERROR)
        {
            Console::write(std::cerr, "TCP client select failed: ",
                            WSAGetLastError(), '\n');
            return;
        }

        const int received = client._receive(buffer, sizeof(buffer));
        if (received == SOCKET_ERROR)
        {
            Console::write(std::cerr, "TCP client receive failed: ",
                            WSAGetLastError(), '\n');
            return;
        }
        if (received == 0)
        {
            if (!pending.empty())
                Console::write(std::cerr,
                               "TCP client closed before completing a message\n");
            return;
        }

        const std::size_t received_size = static_cast<std::size_t>(received);
        std::size_t segment_start = 0;
        while (segment_start < received_size)
        {
            const char *segment_end_ptr = std::find(
                buffer + segment_start, buffer + received_size, '\n');
            const bool complete = segment_end_ptr != buffer + received_size;
            const std::size_t segment_end =
                static_cast<std::size_t>(segment_end_ptr - buffer);
            const std::size_t segment_size = segment_end - segment_start;

            if (segment_size > Protocol::MaxWireMessageSize - pending.size())
            {
                Console::write(std::cerr,
                               "TCP message exceeds maximum size (",
                               Protocol::MaxWireMessageSize, " bytes)\n");
                return;
            }

            pending.append(buffer + segment_start, segment_size);
            if (!complete)
                break;

            TopMessage message{};
            if (!Protocol::deserialize(pending, message) ||
                message.type != TopType::Msg)
            {
                Console::write(std::cerr, "Received an invalid TCP message\n");
                return;
            }

            Console::write(std::cout, message.sender_id, " (", message.nickname,
                           "): ", message.payload, '\n');

            const TopMessage ack{TopType::Ack, _sender_id, _nickname, {}};
            const std::string response = Protocol::serialize(ack) + '\n';
            if (!client._sendAll(response))
                return;

            pending.clear();
            segment_start = segment_end + 1;
        }
    }
}
