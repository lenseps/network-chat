#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

enum class TopType
{
    Hello,
    Bye,
    Msg,
    Ack
};

struct TopMessage
{
    TopType type;
    std::string sender_id;
    std::string nickname;
    std::string payload;
};

namespace Protocol
{
    constexpr char Prefix[] = "ITTOP";
    constexpr char Version[] = "1";
    constexpr char Delimiter = '|';
    constexpr std::size_t MaxWireMessageSize = 64 * 1024;

    inline const char *typeName(TopType type)
    {
        switch (type)
        {
        case TopType::Hello:
            return "HELLO";
        case TopType::Bye:
            return "BYE";
        case TopType::Msg:
            return "MSG";
        case TopType::Ack:
            return "ACK";
        }
        return nullptr;
    }

    inline bool parseType(const std::string &name, TopType &type)
    {
        if (name == "HELLO")
            type = TopType::Hello;
        else if (name == "BYE")
            type = TopType::Bye;
        else if (name == "MSG")
            type = TopType::Msg;
        else if (name == "ACK")
            type = TopType::Ack;
        else
            return false;
        return true;
    }

    inline bool validate(const TopMessage &message)
    {
        if (typeName(message.type) == nullptr ||
            message.sender_id.empty() ||
            message.nickname.empty() ||
            message.sender_id.find(Delimiter) != std::string::npos ||
            message.nickname.find(Delimiter) != std::string::npos)
            return false;

        switch (message.type)
        {
        case TopType::Hello:
        case TopType::Bye:
        case TopType::Ack:
            return message.payload.empty();
        case TopType::Msg:
            return !message.payload.empty();
        }
        return false;
    }

    inline std::string serialize(const TopMessage &message)
    {
        if (!validate(message))
            throw std::invalid_argument("Invalid protocol message");

        return std::string(Prefix) + Delimiter + Version + Delimiter +
               typeName(message.type) + Delimiter + message.sender_id + Delimiter +
               message.nickname + Delimiter + message.payload;
    }

    inline bool deserialize(const std::string &wire_message, TopMessage &message)
    {
        TopMessage parsed{};
        const std::string header = std::string(Prefix) + Delimiter;

        if (wire_message.compare(0, header.size(), header) != 0)
            return false;

        std::string fields[5];
        std::size_t field_start = header.size();
        for (std::size_t i = 0; i < 4; ++i)
        {
            const std::size_t separator = wire_message.find(Delimiter, field_start);
            if (separator == std::string::npos)
                return false;
            fields[i] = wire_message.substr(field_start, separator - field_start);
            field_start = separator + 1;
        }
        fields[4] = wire_message.substr(field_start);

        if (fields[0] != Version || !parseType(fields[1], parsed.type))
            return false;

        parsed.sender_id = fields[2];
        parsed.nickname = fields[3];
        parsed.payload = fields[4];
        if (!validate(parsed))
            return false;
        message = std::move(parsed);
        return true;
    }
}
