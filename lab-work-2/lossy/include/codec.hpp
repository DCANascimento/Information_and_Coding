#pragma once

#include "image_io.hpp"

#include <string>

struct EncoderParams
{
    int quality = 75;      // 1 (smallest file) ... 100 (best quality)
    bool verbose = false;
};

// Quantization step for a quality (1..100), in units of the image samples.
// Every 10 quality points halve the step (about +6 dB of PSNR).
double qualityToStep(int quality, uint16_t maxval);

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error);

bool decodeImage(const std::string& filename, Image& img, std::string& error);