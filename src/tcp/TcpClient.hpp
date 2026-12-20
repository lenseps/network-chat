#pragma once

#include "../Console.hpp"
#include "../Protocol.hpp"
#include "../Socket.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

class TcpClient
{
public:
    TcpClient(std::string ip, int port, std::string expected_sender_id);

    bool _sendMessage(const TopMessage &message, TopMessage &ack) const;

private:
    static constexpr int _ack_timeout_milliseconds = 5000;

    std::string _ip;
    int _port;
    std::string _expected_sender_id;
};

inline TcpClient::TcpClient(std::string ip, int port,
                            std::string expected_sender_id)
    : _ip(std::move(ip)),
      _port(port),
      _expected_sender_id(std::move(expected_sender_id))
{
    if (_ip.empty() || _port < 1 || _port > 65535 ||
        _expected_sender_id.empty())
    {
        throw std::invalid_argument(
            "A valid destination IP, port, and expected sender ID are required");
    }
}

inline bool TcpClient::_sendMessage(const TopMessage &message, TopMessage &ack) const
{
    if (message.type != TopType::Msg || !Protocol::validate(message))
    {
        Console::write(std::cerr, "Cannot send an invalid MSG\n");
        return false;
    }

    std::string request = Protocol::serialize(message);
    if (request.find('\n') != std::string::npos)
    {
        Console::write(std::cerr, "TCP messages cannot contain newline characters\n");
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
            Console::write(std::cerr, "Timed out waiting for TCP ACK\n");
            return false;
        }
        if (ready == SOCKET_ERROR)
        {
            Console::write(std::cerr, "TCP ACK select failed: ",
                            WSAGetLastError(), '\n');
            return false;
        }

        const int received = connection._receive(buffer, sizeof(buffer));
        if (received == SOCKET_ERROR)
        {
            Console::write(std::cerr, "TCP ACK receive failed: ",
                            WSAGetLastError(), '\n');
            return false;
        }
        if (received == 0)
        {
            Console::write(std::cerr, "TCP connection closed before ACK\n");
            return false;
        }

        pending.append(buffer, static_cast<std::size_t>(received));
        const std::size_t newline = pending.find('\n');
        if (newline == std::string::npos)
        {
            if (pending.size() > Protocol::MaxWireMessageSize)
            {
                Console::write(std::cerr, "TCP ACK exceeds maximum message size\n");
                return false;
            }
            continue;
        }

        if (newline > Protocol::MaxWireMessageSize)
        {
            Console::write(std::cerr, "TCP ACK exceeds maximum message size\n");
            return false;
        }

        TopMessage parsed_ack{};
        if (!Protocol::deserialize(pending.substr(0, newline), parsed_ack) ||
            parsed_ack.type != TopType::Ack ||
            parsed_ack.sender_id != _expected_sender_id ||
            !parsed_ack.payload.empty())
        {
            Console::write(std::cerr, "Received an invalid or unexpected TCP ACK\n");
            return false;
        }

        ack = std::move(parsed_ack);
        return true;
    }
}
