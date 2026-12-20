#pragma once

#include "Console.hpp"

#include <WinSock2.h>

#include <iostream>
#include <stdexcept>
#include <string>

class WinsockRuntime
{
public:
    WinsockRuntime()
    {
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0)
        {
            throw std::runtime_error(
                "Unable to initialize Winsock: " + std::to_string(result));
        }
    }

    ~WinsockRuntime()
    {
        if (WSACleanup() == SOCKET_ERROR)
        {
            Console::write(std::cerr, "Unable to clean up Winsock: ",
                           WSAGetLastError(), '\n');
        }
    }

    WinsockRuntime(const WinsockRuntime &) = delete;
    WinsockRuntime &operator=(const WinsockRuntime &) = delete;
    WinsockRuntime(WinsockRuntime &&) = delete;
    WinsockRuntime &operator=(WinsockRuntime &&) = delete;
};
