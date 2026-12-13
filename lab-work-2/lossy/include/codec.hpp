#pragma once

#include "image_io.hpp"

#include <string>

struct EncoderParams
{
    int quality = 75;            // 1 (smallest file) ... 100 (best quality)
    bool colorTransform = true;  // PPM: code Y, C1, C2 instead of R, G, B
    double rounding = 0.3;       // AC index = floor(|X| / step + rounding); < 0.5 = deadzone
    bool centroid = true;        // decode at the centroid of each interval
    bool deblock = true;         // the decoder smooths the edges between blocks
    bool verbose = false;
    bool stats = false;          // print where the bits go and the entropy of the symbols
};

// Quantization step for a quality (1..100), in units of the image samples.
// Every 12 quality points halve the step (about +6 dB of PSNR, so 0.5 dB per point)
double qualityToStep(int quality, uint16_t maxval);

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error);

bool decodeImage(const std::string& filename, Image& img, std::string& error);