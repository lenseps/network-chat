#include <iostream>
#include <memory>
#include <string>

#include "Console.hpp"
#include "Protocol.hpp"
#include "Socket.hpp"
#include <Windows.h>

#include "tcp/TcpClient.hpp"
#include "tcp/TcpServer.hpp"
#include "udp/Broadcaster.hpp"
#include "udp/Listener.hpp"

void configureConsoleUtf8()
{
    DWORD mode = 0;
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (input != INVALID_HANDLE_VALUE && GetConsoleMode(input, &mode) &&
        !SetConsoleCP(CP_UTF8))
    {
        Console::write(std::cerr, "Unable to set UTF-8 console input: ",
                       GetLastError(), '\n');
    }

    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output != INVALID_HANDLE_VALUE && GetConsoleMode(output, &mode) &&
        !SetConsoleOutputCP(CP_UTF8))
    {
        Console::write(std::cerr, "Unable to set UTF-8 console output: ",
                       GetLastError(), '\n');
    }
}

int main()
{
    configureConsoleUtf8();

    WSADATA ws_data{};
    const int startup_result = WSAStartup(MAKEWORD(2, 2), &ws_data);
    if (startup_result != 0)
    {
        Console::write(std::cerr, "Unable to initialize Winsock: ",
                       startup_result, '\n');
        return 1;
    }

    int exit_code = 0;
    try
    {
        std::string sender_id;
        std::string nickname;
        Console::write(std::cout, "Sender ID: ");
        std::getline(std::cin, sender_id);
        Console::write(std::cout, "Nickname: ");
        std::getline(std::cin, nickname);

        if (!Protocol::validate({TopType::Hello, sender_id, nickname, {}}))
        {
            Console::write(std::cerr,
                           "Sender ID and nickname must be non-empty and cannot contain '|'\n");
            exit_code = 1;
        }
        else
        {
            Listener listener(sender_id);
            Broadcaster broadcaster(sender_id, nickname);
            listener._start();
            broadcaster._start();

            std::unique_ptr<TcpServer> tcp_server;
            try
            {
                tcp_server.reset(new TcpServer(sender_id, nickname));
                tcp_server->_start();
            }
            catch (const std::exception &error)
            {
                Console::write(std::cerr, "TCP server unavailable: ", error.what(),
                               "; this instance can send but cannot receive TCP messages\n");
            }

            std::string command;
            while (true)
            {
                Console::write(std::cout, "> ");
                if (!std::getline(std::cin, command))
                    break;
                if (command == "/exit")
                    break;

                if (command == "/list")
                {
                    const Listener::UserTable users = listener._getUsers();
                    if (users.empty())
                    {
                        Console::write(std::cout, "No users discovered\n");
                        continue;
                    }

                    for (const auto &entry : users)
                    {
                        Console::write(std::cout, entry.first, " (",
                                       entry.second.nickname, ") ",
                                       entry.second.ip, '\n');
                    }
                    continue;
                }

                if (command == "/msg" || command.compare(0, 5, "/msg ") == 0)
                {
                    const std::size_t separator = command.find(' ', 5);
                    if (separator == std::string::npos ||
                        separator == 5 ||
                        separator + 1 == command.size())
                    {
                        Console::write(std::cerr, "Usage: /msg <SENDER_ID> <text>\n");
                        continue;
                    }

                    const std::string recipient_id = command.substr(5, separator - 5);
                    const std::string text = command.substr(separator + 1);
                    const Listener::UserTable users = listener._getUsers();
                    const auto recipient = users.find(recipient_id);
                    if (recipient == users.end())
                    {
                        Console::write(std::cerr, "User not found: ",
                                       recipient_id, '\n');
                        continue;
                    }

                    TcpClient client(recipient->second.ip, 49500, recipient_id);
                    TopMessage ack{};
                    const TopMessage message{TopType::Msg, sender_id, nickname, text};
                    if (client._sendMessage(message, ack))
                        Console::write(std::cout, "Message delivered to ",
                                       recipient->second.nickname, '\n');
                    else
                        Console::write(std::cerr, "Failed to send message to ",
                                       recipient_id, '\n');
                    continue;
                }

                Console::write(std::cerr,
                               "Commands: /list, /msg <SENDER_ID> <text>, /exit\n");
            }

            if (tcp_server)
                tcp_server->_stop();
            broadcaster._stop();
            listener._stop();
        }
    }
    catch (const std::exception &error)
    {
        Console::write(std::cerr, "Network chat failed: ", error.what(), '\n');
        exit_code = 1;
    }

    WSACleanup();
    return exit_code;
}
