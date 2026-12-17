
#include <string>
#include <vector>
#include <iostream>

#include "Socket.hpp"

std::string user_input;
EndPoint point_server{
    "127.0.0.1",
    49500};

void server()
{
    Lsocket server = Lsocket(AddressFamily::InterNetwork, SocketType::Stream);
    std::cout << "bind\n";
    server.lbind(point_server);
    std::cout << "listen\n";
    server.llisten(10);
    std::cout << "While\n";
    while (true)
    {
        Lsocket client = server.laccept();
        std::cout << client.lreceive(1024) << '\n';
        client.lsend("OK");
    }
}

void client()
{
    Lsocket client = Lsocket(AddressFamily::InterNetwork, SocketType::Stream);
    client.lconnect(point_server);
    client.lsend("test: hello!");
    std::cout << client.lreceive(1024) << '\n';
}

int main()
{
    WSADATA ws_data;
    WSAStartup(MAKEWORD(2, 2), &ws_data);
    std::cout << "1.Server\n2.Client\n>_: ";
    std::getline(std::cin, user_input);
    switch (std::stoi(user_input))
    {
    case 1:
        server();
        break;

    case 2:
        client();
        break;

    default:
        break;
    }
}
