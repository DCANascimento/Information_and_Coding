#include "image_io.hpp"
#include "bytes.hpp"

#include <cctype>

namespace
{

// Raster bytes -> samples. 'p' must hold sampleCount() * bits / 8 bytes.
void unpackSamples(const uint8_t* p, Image& img)
{
    const size_t n = img.sampleCount();
    img.samples.resize(n);

    if (img.bits == 8)
        for (size_t i = 0; i < n; i++)
            img.samples[i] = p[i];
    else if (img.bigEndian)
        for (size_t i = 0; i < n; i++)
            img.samples[i] = uint16_t(p[2 * i] << 8 | p[2 * i + 1]);
    else
        for (size_t i = 0; i < n; i++)
            img.samples[i] = uint16_t(p[2 * i] | p[2 * i + 1] << 8);
}

// Samples -> raster bytes, appended to 'out'.
void packSamples(const Image& img, std::vector<uint8_t>& out)
{
    out.reserve(out.size() + img.samples.size() * (img.bits / 8));

    for (uint16_t s : img.samples)
    {
        if (img.bits == 8)
            out.push_back(uint8_t(s));
        else if (img.bigEndian)
        {
            out.push_back(uint8_t(s >> 8));
            out.push_back(uint8_t(s));
        }
        else
        {
            out.push_back(uint8_t(s));
            out.push_back(uint8_t(s >> 8));
        }
    }
}

// Reads one decimal number of a PNM header, skipping whitespace and '#' comments.
bool readHeaderNumber(const std::vector<uint8_t>& b, size_t& pos, uint32_t& value)
{
    while (pos < b.size())
    {
        if (b[pos] == '#')
            while (pos < b.size() && b[pos] != '\n')
                pos++;
        else if (std::isspace(b[pos]))
            pos++;
        else
            break;
    }

    if (pos >= b.size() || !std::isdigit(b[pos]))
        return false;

    uint64_t v = 0;
    while (pos < b.size() && std::isdigit(b[pos]))
    {
        v = v * 10 + (b[pos++] - '0');
        if (v > 0xFFFFFFFFu)
            return false;
    }
    value = uint32_t(v);
    return true;
}

} // namespace

bool readPnm(const std::string& filename, Image& img, std::string& error)
{
    std::vector<uint8_t> b;
    if (!readFile(filename, b))
    {
        error = "cannot read " + filename;
        return false;
    }

    if (b.size() < 2 || b[0] != 'P' || (b[1] != '5' && b[1] != '6'))
    {
        error = filename + " is not a binary PGM (P5) or PPM (P6) file";
        return false;
    }
    img.format = b[1] == '5' ? ImageFormat::Pgm : ImageFormat::Ppm;
    img.channels = b[1] == '5' ? 1 : 3;

    size_t pos = 2;
    uint32_t width, height, maxval;
    if (!readHeaderNumber(b, pos, width) || !readHeaderNumber(b, pos, height) ||
        !readHeaderNumber(b, pos, maxval) || width == 0 || height == 0 ||
        maxval == 0 || maxval > 65535)
    {
        error = "invalid PNM header in " + filename;
        return false;
    }

    // Exactly one whitespace character separates the header from the raster.
    if (pos >= b.size() || !std::isspace(b[pos]))
    {
        error = "invalid PNM header in " + filename;
        return false;
    }
    pos++;

    img.width = width;
    img.height = height;
    img.maxval = uint16_t(maxval);
    img.bits = maxval < 256 ? 8 : 16;
    img.bigEndian = true;

    const size_t needed = img.sampleCount() * (img.bits / 8);
    if (b.size() - pos < needed)
    {
        error = filename + " is truncated";
        return false;
    }

    unpackSamples(b.data() + pos, img);
    return true;
}

bool readRaw(const std::string& filename, const RawParams& raw, Image& img, std::string& error)
{
    if (raw.rows == 0 || raw.cols == 0)
    {
        error = "RAW images need both -rows and -cols";
        return false;
    }
    if (raw.bits != 8 && raw.bits != 16)
    {
        error = "RAW images must have 8 or 16 bits per pixel";
        return false;
    }

    std::vector<uint8_t> b;
    if (!readFile(filename, b))
    {
        error = "cannot read " + filename;
        return false;
    }

    img.format = ImageFormat::Raw;
    img.width = raw.cols;
    img.height = raw.rows;
    img.channels = 1;
    img.bits = uint8_t(raw.bits);
    img.maxval = uint16_t((1u << raw.bits) - 1);
    img.bigEndian = raw.bigEndian;

    // No header, so the size must match the dimensions exactly.
    if (b.size() != img.sampleCount() * (img.bits / 8))
    {
        error = filename + ": file size does not match -rows, -cols and -bpp";
        return false;
    }

    unpackSamples(b.data(), img);
    return true;
}

bool readImage(const std::string& filename, const RawParams& raw, Image& img, std::string& error)
{
    if (raw.rows != 0 || raw.cols != 0)
        return readRaw(filename, raw, img, error);
    return readPnm(filename, img, error);
}

bool writeImage(const std::string& filename, const Image& img, std::string& error)
{
    std::vector<uint8_t> out;

    if (img.format != ImageFormat::Raw)
    {
        const std::string header = std::string(img.format == ImageFormat::Pgm ? "P5" : "P6") +
                                   "\n" + std::to_string(img.width) + " " +
                                   std::to_string(img.height) + "\n" +
                                   std::to_string(img.maxval) + "\n";
        out.assign(header.begin(), header.end());
    }

    packSamples(img, out);

    if (!writeFile(filename, out))
    {
        error = "cannot write " + filename;
        return false;
    }
    return true;
}