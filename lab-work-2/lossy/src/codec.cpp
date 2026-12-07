#include "codec.hpp"

#include "bytes.hpp"

namespace
{

const char* MAGIC = "ICLY";

// Version 0: the samples are stored without compression. It only exists to
// test the image I/O and the file header; the lossy coding comes next.
const uint8_t VERSION = 0;

// Header (20 bytes, little-endian):
//   "ICLY" version format channels bits bigEndian quality maxval(16) width(32) height(32)
void writeHeader(ByteWriter& w, const Image& img, const EncoderParams& params)
{
    w.putTag(MAGIC);
    w.put8(VERSION);
    w.put8(uint8_t(img.format));
    w.put8(img.channels);
    w.put8(img.bits);
    w.put8(img.bigEndian ? 1 : 0);
    w.put8(uint8_t(params.quality));
    w.put16(img.maxval);
    w.put32(img.width);
    w.put32(img.height);
}

} // namespace

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error)
{
    ByteWriter w;
    writeHeader(w, img, params);

    for (uint16_t s : img.samples)
        w.put16(s);

    if (!writeFile(filename, w.bytes))
    {
        error = "cannot write " + filename;
        return false;
    }
    return true;
}

bool decodeImage(const std::string& filename, Image& img, std::string& error)
{
    std::vector<uint8_t> bytes;
    if (!readFile(filename, bytes))
    {
        error = "cannot read " + filename;
        return false;
    }

    ByteReader r(bytes.data(), bytes.size());
    if (!r.tagIs(MAGIC))
    {
        error = filename + " was not produced by img_lossy_enc";
        return false;
    }

    const uint8_t version = r.get8();
    const uint8_t format = r.get8();
    img.channels = r.get8();
    img.bits = r.get8();
    img.bigEndian = r.get8() != 0;
    r.get8();   // quality: the decoder does not need it
    img.maxval = r.get16();
    img.width = r.get32();
    img.height = r.get32();

    if (!r.ok() || version != VERSION || format > uint8_t(ImageFormat::Ppm) ||
        (img.channels != 1 && img.channels != 3) || (img.bits != 8 && img.bits != 16) ||
        img.width == 0 || img.height == 0)
    {
        error = filename + ": invalid or unsupported header";
        return false;
    }
    img.format = ImageFormat(format);

    const size_t n = img.sampleCount();
    if (r.remaining() / 2 < n)
    {
        error = filename + " is truncated";
        return false;
    }

    img.samples.resize(n);
    for (uint16_t& s : img.samples)
        s = r.get16();
    return true;
}