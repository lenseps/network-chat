#pragma once

#include "../Protocol.hpp"
#include "../Socket.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

class TcpClient
{
public:
    TcpClient(std::string ip, int port);

    bool _sendMessage(const TopMessage &message, TopMessage &ack) const;

private:
    static constexpr int _ack_timeout_milliseconds = 5000;

    std::string _ip;
    int _port;
};

inline TcpClient::TcpClient(std::string ip, int port)
    : _ip(std::move(ip)), _port(port)
{
    if (_ip.empty() || _port < 1 || _port > 65535)
        throw std::invalid_argument("A valid destination IP and port are required");
}

inline bool TcpClient::_sendMessage(const TopMessage &message, TopMessage &ack) const
{
    if (message.type != TopType::Msg || !Protocol::validate(message))
    {
        std::cerr << "Cannot send an invalid MSG\n";
        return false;
    }

    std::string request = Protocol::serialize(message);
    if (request.find('\n') != std::string::npos)
    {
        std::cerr << "TCP messages cannot contain newline characters\n";
        return false;
    }
    request += '\n';
    Socket connection(AddressFamily::InterNetwork, SocketType::Stream, ProtocolType::Tcp);
    if (!connection._isValid())
        return false;
    if (!connection._connect({_ip, _port}))
        return false;
    if (!connection._sendAll(request))
        return false;

    std::string pending;
    char buffer[2048];
    while (true)
    {
        const int ready = connection._waitReadable(_ack_timeout_milliseconds);
        if (ready == 0)
        {
            std::cerr << "Timed out waiting for TCP ACK\n";
            return false;
        }
        if (ready == SOCKET_ERROR)
        {
            std::cerr << "TCP ACK select failed: " << WSAGetLastError() << '\n';
            return false;
        }

        const int received = connection._receive(buffer, sizeof(buffer));
        if (received == SOCKET_ERROR)
        {
            std::cerr << "TCP ACK receive failed: " << WSAGetLastError() << '\n';
            return false;
        }
        if (received == 0)
        {
            std::cerr << "TCP connection closed before ACK\n";
            return false;
        }

        pending.append(buffer, static_cast<std::size_t>(received));
        const std::size_t newline = pending.find('\n');
        if (newline == std::string::npos)
            continue;

        TopMessage parsed_ack{};
        if (!Protocol::deserialize(pending.substr(0, newline), parsed_ack) ||
            parsed_ack.type != TopType::Ack)
        {
            std::cerr << "Received an invalid TCP ACK\n";
            return false;
        }

        ack = std::move(parsed_ack);
        return true;
    }
}
