#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class ImageFormat : uint8_t { Raw = 0, Pgm = 1, Ppm = 2 };

struct Image
{
    ImageFormat format = ImageFormat::Raw;
    uint32_t width = 0;
    uint32_t height = 0;
    uint8_t channels = 1;      // 1 (RAW, PGM) or 3 (PPM)
    uint8_t bits = 8;          // bits per sample: 8 or 16
    uint16_t maxval = 255;     // largest possible sample value
    bool bigEndian = true;     // byte order of 16-bit samples (PGM/PPM are always big-endian)

    // width * height * channels samples, row by row; in PPM the channels are
    // interleaved (R, G, B, R, G, B, ...), as in the file.
    std::vector<uint16_t> samples;

    size_t sampleCount() const { return size_t(width) * height * channels; }
};

// What the command line says about a RAW file (it has no header).
// rows == 0 && cols == 0 means "not RAW".
struct RawParams
{
    uint32_t rows = 0;
    uint32_t cols = 0;
    int bits = 8;
    bool bigEndian = true;
};

// All functions return false on error and describe it in 'error'.
bool readPnm(const std::string& filename, Image& img, std::string& error);
bool readRaw(const std::string& filename, const RawParams& raw, Image& img, std::string& error);

// RAW if raw.rows or raw.cols were given, PGM/PPM otherwise.
bool readImage(const std::string& filename, const RawParams& raw, Image& img, std::string& error);

// Writes in the format given by img.format.
bool writeImage(const std::string& filename, const Image& img, std::string& error);