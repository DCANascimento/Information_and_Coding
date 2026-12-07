#pragma once

#include "image_io.hpp"

#include <cstdlib>
#include <string>

// Parses a whole decimal integer in [minimum, maximum].
inline bool parseInt(const char* text, long minimum, long maximum, long& value)
{
    char* end = nullptr;
    value = std::strtol(text, &end, 10);
    return end != text && *end == '\0' && value >= minimum && value <= maximum;
}

// Parses a whole decimal number in [minimum, maximum].
inline bool parseDouble(const char* text, double minimum, double maximum, double& value)
{
    char* end = nullptr;
    value = std::strtod(text, &end);
    return end != text && *end == '\0' && value >= minimum && value <= maximum;
}

// RAW options, shared by every program that reads images:
//   -rows R  -cols C  -bpp 8|16  -be|-le
// Returns  1 if argv[i] is one of them (i is moved past its value),
//          0 if it is not,
//         -1 if it is one but its value is missing or invalid.
inline int parseRawOption(int argc, char** argv, int& i, RawParams& raw)
{
    const std::string arg = argv[i];
    const char* value = i + 1 < argc ? argv[i + 1] : "";
    long v = 0;

    if (arg == "-rows" || arg == "-cols")
    {
        if (!parseInt(value, 1, 1000000, v))
            return -1;
        if (arg == "-rows")
            raw.rows = uint32_t(v);
        else
            raw.cols = uint32_t(v);
        i++;
        return 1;
    }
    if (arg == "-bpp")
    {
        if (!parseInt(value, 8, 16, v) || (v != 8 && v != 16))
            return -1;
        raw.bits = int(v);
        i++;
        return 1;
    }
    if (arg == "-be" || arg == "-le")
    {
        raw.bigEndian = arg == "-be";
        return 1;
    }
    return 0;
}