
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
    Socket server = Socket(AddressFamily::InterNetwork, SocketType::Stream);
    std::cout << "bind\n";
    server._bind(point_server);
    std::cout << "listen\n";
    server._listen(10);
    std::cout << "While\n";
    while (true)
    {
        Socket client = server._accept();
        std::cout << client._receive(1024) << '\n';
        client._send("OK");
    }
}

void client()
{
    Socket client = Socket(AddressFamily::InterNetwork, SocketType::Stream);
    client._connect(point_server);
    client._send("test: hello!");
    std::cout << client._receive(1024) << '\n';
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
