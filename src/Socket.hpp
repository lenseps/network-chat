#pragma once

#include "Console.hpp"

#include <iostream>
#include <string>
#include <vector>
#include <WinSock2.h>
#include <WS2tcpip.h>

#pragma comment(lib, "Ws2_32.lib")

enum class AddressFamily
{
    InterNetwork = AF_INET,
    InterNetworkV6 = AF_INET6
};

enum class SocketType
{
    Stream = SOCK_STREAM,
    Dgram = SOCK_DGRAM
};

enum class ProtocolType
{
    Auto = 0,
    Tcp = IPPROTO_TCP,
    Udp = IPPROTO_UDP
};

struct EndPoint
{
    std::string ip;
    int port;
};

class Socket
{
private:
    SOCKET _socket;

    static sockaddr_in make_addr(const EndPoint &ep);

public:
    Socket(AddressFamily af, SocketType st, ProtocolType pt = ProtocolType::Auto);
    Socket(SOCKET s);
    ~Socket();

    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
    Socket(Socket &&other) noexcept;

    bool _connect(const std::string &host, int port);
    bool _connect(const EndPoint &ep);
    bool _bind(const EndPoint &ep);
    bool _listen(int backlog);
    Socket _accept();

    int _send(const char *buf, int len, int flags = 0);
    int _send(const std::string &str);
    bool _sendAll(const std::string &str);
    int _receive(char *buf, int len, int flags = 0);
    std::string _receive(int max_len);
    int _waitReadable(int timeout_milliseconds) const;
    bool _isValid() const { return _socket != INVALID_SOCKET; }
    void _close();

    int _sendTo(const char *buf, int len, const EndPoint &ep, int flags = 0);
    int _sendTo(const std::string &str, const EndPoint &ep);
    int _receiveFrom(char *buf, int len, EndPoint &ep, int flags = 0);
    std::string _receiveFrom(int max_len, EndPoint &ep);

    SOCKET _handle() const { return _socket; }
};

Socket::Socket(AddressFamily af, SocketType st, ProtocolType pt)
{
    _socket = socket(static_cast<int>(af),
                     static_cast<int>(st),
                     static_cast<int>(pt));
    if (_socket == INVALID_SOCKET)
    {
        Console::write(std::cerr, "error on socket: ", WSAGetLastError(), '\n');
    }
}

Socket::Socket(SOCKET s) : _socket(s) {}

inline Socket::Socket(Socket &&other) noexcept : _socket(other._socket)
{
    other._socket = INVALID_SOCKET;
}

inline Socket::~Socket()
{
    _close();
}

inline void Socket::_close()
{
    if (_socket != INVALID_SOCKET)
    {
        if (closesocket(_socket) == SOCKET_ERROR)
        {
            const int error = WSAGetLastError();
            Console::write(std::cerr, "error on closesocket: ", error, '\n');
        }
        _socket = INVALID_SOCKET;
    }
}

inline sockaddr_in Socket::make_addr(const EndPoint &ep)
{
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(ep.port);
    inet_pton(AF_INET, ep.ip.c_str(), &addr.sin_addr);
    return addr;
}

inline bool Socket::_connect(const std::string &host, int port)
{
    return _connect(EndPoint{host, port});
}

inline bool Socket::_connect(const EndPoint &ep)
{
    sockaddr_in addr = make_addr(ep);
    if (connect(_socket, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        Console::write(std::cerr, "error on connecting: ", WSAGetLastError(), '\n');
        return false;
    }
    return true;
}

inline bool Socket::_bind(const EndPoint &ep)
{
    sockaddr_in addr = make_addr(ep);
    if (bind(_socket, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        Console::write(std::cerr, "error on bind: ", WSAGetLastError(), '\n');
        return false;
    }
    return true;
}

inline bool Socket::_listen(int backlog)
{
    if (listen(_socket, backlog) == SOCKET_ERROR)
    {
        Console::write(std::cerr, "error on listen: ", WSAGetLastError(), '\n');
        return false;
    }
    return true;
}

inline Socket Socket::_accept()
{
    SOCKET client = accept(_socket, nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        Console::write(std::cout, "error on accept: ", WSAGetLastError(), '\n');
    }
    return Socket(client);
}

inline int Socket::_send(const char *buf, int len, int flags)
{
    return send(_socket, buf, len, flags);
}

inline int Socket::_send(const std::string &str)
{
    return send(_socket, str.data(), static_cast<int>(str.size()), 0);
}

inline bool Socket::_sendAll(const std::string &str)
{
    std::size_t sent = 0;
    while (sent < str.size())
    {
        const int result = send(_socket, str.data() + sent,
                                static_cast<int>(str.size() - sent), 0);
        if (result == SOCKET_ERROR)
        {
            Console::write(std::cerr, "error on send: ", WSAGetLastError(), '\n');
            return false;
        }
        if (result == 0)
        {
            Console::write(std::cerr, "connection closed while sending\n");
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

inline int Socket::_receive(char *buf, int len, int flags)
{
    return recv(_socket, buf, len, flags);
}

inline int Socket::_waitReadable(int timeout_milliseconds) const
{
    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(_socket, &readable);
    timeval timeout{};
    timeout.tv_sec = timeout_milliseconds / 1000;
    timeout.tv_usec = (timeout_milliseconds % 1000) * 1000;
    return select(0, &readable, nullptr, nullptr, &timeout);
}

inline std::string Socket::_receive(int max_len)
{
    std::vector<char> buf(max_len);
    int n = recv(_socket, buf.data(), max_len, 0);
    if (n <= 0)
        return {};
    return std::string(buf.data(), n);
}

inline int Socket::_sendTo(const char *buf, int len, const EndPoint &ep, int flags)
{
    sockaddr_in addr = make_addr(ep);
    int n = sendto(_socket, buf, len, flags, (sockaddr *)&addr, sizeof(addr));
    if (n == SOCKET_ERROR)
    {
        Console::write(std::cout, "error on sendto: ", WSAGetLastError(), '\n');
    }
    return n;
}

inline int Socket::_sendTo(const std::string &str, const EndPoint &ep)
{
    return _sendTo(str.data(), static_cast<int>(str.size()), ep);
}

inline int Socket::_receiveFrom(char *buf, int len, EndPoint &ep, int flags)
{
    sockaddr_in addr{};
    int addr_len = sizeof(addr);
    int n = recvfrom(_socket, buf, len, flags, (sockaddr *)&addr, &addr_len);
    if (n == SOCKET_ERROR)
    {
        const int error = WSAGetLastError();
        if (error != WSAEMSGSIZE)
            Console::write(std::cerr, "error on recvfrom: ", error, '\n');
    }
    else if (n > 0)
    {
        char ip_str[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &addr.sin_addr, ip_str, sizeof(ip_str));
        ep.ip = ip_str;
        ep.port = ntohs(addr.sin_port);
    }
    return n;
}

inline std::string Socket::_receiveFrom(int max_len, EndPoint &ep)
{
    std::vector<char> buf(max_len);
    int n = _receiveFrom(buf.data(), max_len, ep);
    if (n <= 0)
        return {};
    return std::string(buf.data(), n);
}
