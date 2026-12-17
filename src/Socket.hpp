#pragma once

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

    void _connect(const std::string &host, int port);
    void _connect(const EndPoint &ep);
    void _bind(const EndPoint &ep);
    void _listen(int backlog);
    Socket _accept();

    int _send(const char *buf, int len, int flags = 0);
    int _send(const std::string &str);
    int _receive(char *buf, int len, int flags = 0);
    std::string _receive(int max_len);

    SOCKET _handle() const { return _socket; }
};

Socket::Socket(AddressFamily af, SocketType st, ProtocolType pt)
{
    _socket = socket(static_cast<int>(af),
                     static_cast<int>(st),
                     static_cast<int>(pt));
    if (_socket == SOCKET_ERROR)
    {
        std::cout << "error on socket\n";
    }
}

Socket::Socket(SOCKET s) : _socket(s) { }

inline Socket::~Socket()
{
    closesocket(_socket);
}

inline sockaddr_in Socket::make_addr(const EndPoint &ep)
{
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(ep.port);
    inet_pton(AF_INET, ep.ip.c_str(), &addr.sin_addr);
    return addr;
}

inline void Socket::_connect(const std::string &host, int port)
{
    _connect(EndPoint{host, port});
}

inline void Socket::_connect(const EndPoint &ep)
{
    sockaddr_in addr = make_addr(ep);
    if (connect(_socket, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        std::cout << "error on connecting: " << WSAGetLastError() << '\n';
    }
}

inline void Socket::_bind(const EndPoint &ep)
{
    sockaddr_in addr = make_addr(ep);
    if (bind(_socket, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        std::cout << "error on bind: " << WSAGetLastError() << '\n';
    }
}

inline void Socket::_listen(int backlog)
{
    if (listen(_socket, backlog) == SOCKET_ERROR)
    {
        std::cout << "error on listen: " << WSAGetLastError() << '\n';
    }
}

inline Socket Socket::_accept()
{
    SOCKET client = accept(_socket, nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        std::cout << "error on accept: " << WSAGetLastError() << '\n';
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

inline int Socket::_receive(char *buf, int len, int flags)
{
    return recv(_socket, buf, len, flags);
}

inline std::string Socket::_receive(int max_len)
{
    std::vector<char> buf(max_len);
    int n = recv(_socket, buf.data(), max_len, 0);
    if (n <= 0)
        return {};
    return std::string(buf.data(), n);
}