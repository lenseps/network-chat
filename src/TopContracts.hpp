#pragma once

#include <sstream>
#include <string>
#include <stdexcept>
#include <vector>

enum class TopType
{
    HELLO,
    BYE,
    MSG,
    ACK
};

struct TopMessage
{
    static constexpr const char *prefix = "ITTOP";
    static constexpr int version = 1;
    TopType type;
    std::string sender_id;
    std::string nickname;
    std::string payload;

    std::string serialize() const
    {
        return serialize(type, sender_id, nickname, payload);
    }

    static bool isValid(const TopMessage &message)
    {
        if (message.nickname == "")
            return false;
        if (message.nickname.find('|') != std::string::npos)
            return false;
        if (message.sender_id == "")
            return false;        
        if (message.type == TopType::MSG ? message.payload == "" : message.payload != "")
            return false;
        return true;
    }
    static std::string serialize(TopType type,
                                 const std::string &sender_id,
                                 const std::string &nickname,
                                 const std::string &payload)
    {
        std::ostringstream oss;
        oss << prefix << '|'
            << version << '|'
            << toString(type) << '|'
            << sender_id << '|'
            << nickname << '|'
            << payload;
        return oss.str();
    }

    static TopMessage deserialize(const std::string &raw)
    {
        std::vector<std::string> parts(6);
        size_t pos = 0;
        for (int i = 0; i < 5; ++i)
        {
            size_t next = raw.find('|', pos);
            if (next == std::string::npos)
                throw std::runtime_error("Malformed TopMessage");
            parts[i] = raw.substr(pos, next - pos);
            pos = next + 1;
        }
        parts[5] = raw.substr(pos);

        if (parts[0] != prefix)
            throw std::runtime_error("Invalid prefix");
        if (parts[1] != std::to_string(version))
            throw std::runtime_error("Unsupported version");

        TopMessage msg;
        msg.type = toTopType(parts[2]);
        msg.sender_id = parts[3];
        msg.nickname = parts[4];
        msg.payload = parts[5];
        return msg;
    }

private:
    static std::string toString(const TopType top_type)
    {
        switch (top_type)
        {
        case TopType::ACK:
            return "ACK";
        case TopType::BYE:
            return "BYE";
        case TopType::HELLO:
            return "HELLO";
        case TopType::MSG:
            return "MSG";
        default:
            throw std::runtime_error("Unsupported packet type");
        }
    }
    static TopType toTopType(const std::string &raw_top_type)
    {
        if (raw_top_type == "ACK")
            return TopType::ACK;
        if (raw_top_type == "BYE")
            return TopType::BYE;
        if (raw_top_type == "HELLO")
            return TopType::HELLO;
        if (raw_top_type == "MSG")
            return TopType::MSG;
        throw std::runtime_error("Unsupported packet type");
    }
};