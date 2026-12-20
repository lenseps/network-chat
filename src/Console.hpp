#pragma once

#include <mutex>
#include <ostream>
#include <sstream>
#include <utility>

namespace Console
{
    inline std::mutex &outputMutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    template <typename T>
    inline void append(std::ostringstream &output, T &&value)
    {
        output << std::forward<T>(value);
    }

    template <typename T, typename... Args>
    inline void append(std::ostringstream &output, T &&value, Args &&...args)
    {
        output << std::forward<T>(value);
        append(output, std::forward<Args>(args)...);
    }

    template <typename... Args>
    inline void write(std::ostream &stream, Args &&...args)
    {
        std::ostringstream output;
        append(output, std::forward<Args>(args)...);
        std::lock_guard<std::mutex> lock(outputMutex());
        stream << output.str();
        stream.flush();
    }
}
