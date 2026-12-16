#pragma once

#include "Socket.hpp"

class TopServer
{
private:
    Socket _socket;
public:
    TopServer(AddressFamily af, SocketType st, ProtocolType pt = ProtocolType::Auto);
    ~TopServer();
};

TopServer::TopServer(AddressFamily af, SocketType st, ProtocolType pt = ProtocolType::Auto)
: _socket(Socket(af, st, pt))
{
}

TopServer::~TopServer()
{
}
