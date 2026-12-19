#pragma once

#include "../Protocol.hpp"
#include "../Socket.hpp"

#include <atomic>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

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

    std::string _sender_id;
    std::string _nickname;
    Socket _socket;
    std::atomic_bool _running{false};
    std::thread _worker;

    void _listen();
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
    if (!_socket._isValid())
        throw std::runtime_error("TCP server socket is closed");

    bool expected = false;
    if (!_running.compare_exchange_strong(expected, true))
        return;

    try
    {
        _worker = std::thread(&TcpServer::_listen, this);
    }
    catch (...)
    {
        _running = false;
        throw;
    }
}

inline void TcpServer::_stop()
{
    _running = false;
    if (_worker.joinable())
        _worker.join();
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
            std::cerr << "TCP server select failed: " << WSAGetLastError() << '\n';
            break;
        }

        Socket client = _socket._accept();
        if (!client._isValid())
        {
            if (_running)
                std::cerr << "TCP server accept failed\n";
            break;
        }
        _handleClient(client);
    }

    _running = false;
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
            std::cerr << "TCP client select failed: " << WSAGetLastError() << '\n';
            return;
        }

        const int received = client._receive(buffer, sizeof(buffer));
        if (received == SOCKET_ERROR)
        {
            std::cerr << "TCP client receive failed: " << WSAGetLastError() << '\n';
            return;
        }
        if (received == 0)
            return;

        pending.append(buffer, static_cast<std::size_t>(received));
        std::size_t newline = pending.find('\n');
        while (newline != std::string::npos)
        {
            const std::string wire_message = pending.substr(0, newline);
            pending.erase(0, newline + 1);

            TopMessage message{};
            if (!Protocol::deserialize(wire_message, message) ||
                message.type != TopType::Msg)
            {
                std::cerr << "Received an invalid TCP message\n";
                return;
            }

            std::cout << message.sender_id << " (" << message.nickname
                      << "): " << message.payload << '\n';

            const TopMessage ack{TopType::Ack, _sender_id, _nickname, "OK"};
            const std::string response = Protocol::serialize(ack) + '\n';
            if (!client._sendAll(response))
                return;

            newline = pending.find('\n');
        }
    }
}
