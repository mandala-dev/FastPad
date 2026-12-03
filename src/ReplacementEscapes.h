#pragma once

#include <charconv>
#include <string>
#include <string_view>

inline std::string expandReplacementEscapes(std::string_view value)
{
    std::string result;
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] != '\\' || i + 1 == value.size())
        {
            result += value[i];
            continue;
        }
        char code = value[++i];
        switch (code)
        {
        case 'n': result += '\n'; break;
        case 'r': result += '\r'; break;
        case 't': result += '\t'; break;
        case '0': result += '\0'; break;
        case '\\': result += '\\'; break;
        default:
            int base = code == 'b' ? 2 : code == 'o' ? 8 : code == 'd' ? 10 : 16;
            size_t digits = code == 'b' ? 8 : code == 'o' || code == 'd' ? 3 : code == 'x' ? 2 : code == 'u' ? 4 : 0;
            if (digits && value.size() - i - 1 >= digits)
            {
                auto* first = value.data() + i + 1;
                unsigned byte = 0;
                auto parsed = std::from_chars(first, first + digits, byte, base);
                if (parsed.ec == std::errc{} && parsed.ptr == first + digits)
                {
                    result += static_cast<char>(byte);
                    i += digits;
                    break;
                }
            }
            result += '\\';
            result += code;
        }
    }
    return result;
}
