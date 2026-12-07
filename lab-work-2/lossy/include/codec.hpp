#pragma once

#include "image_io.hpp"

#include <string>

struct EncoderParams
{
    int quality = 75;      // 1 (smallest file) ... 100 (best quality)
    bool verbose = false;
};

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error);

bool decodeImage(const std::string& filename, Image& img, std::string& error);