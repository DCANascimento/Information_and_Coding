#include "codec.hpp"

#include "bitstream.hpp"
#include "bytes.hpp"
#include "dct.hpp"
#include "entropy.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{

const char* MAGIC = "ICLY";

// Version 1: 8x8 DCT, uniform quantization, adaptive Rice coding.
const uint8_t VERSION = 1;

const int BLOCK = 8;

// Header (24 bytes, little-endian):
//   "ICLY" version format channels bits bigEndian quality maxval(16)
//   width(32) height(32) step(float)
void writeHeader(ByteWriter& w, const Image& img, const EncoderParams& params, double step)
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
    w.putFloat(float(step));
}

// Adaptive models of one channel, shared by all its blocks.
struct ChannelModel
{
    AdaptiveRice dc;                    // DC difference to the previous block
    AdaptiveRice last;                  // position of the last non-zero AC coefficient
    std::vector<AdaptiveRice> ac;       // one model per position of the zigzag scan
    int32_t previousDc = 0;

    explicit ChannelModel(int coefficients) : ac(size_t(coefficients)) {}
};

// q: the quantized coefficients of one block, in zigzag order.
void encodeBlock(BitWriter& bits, ChannelModel& m, const std::vector<int32_t>& q)
{
    // DC: neighbouring blocks have similar means, so code the difference.
    m.dc.encode(bits, zigzagEncode(q[0] - m.previousDc));
    m.previousDc = q[0];

    // Everything after the last non-zero coefficient is zero and is not coded.
    int last = 0;
    for (int i = int(q.size()) - 1; i > 0; i--)
        if (q[i] != 0)
        {
            last = i;
            break;
        }
    m.last.encode(bits, uint32_t(last));

    for (int i = 1; i <= last; i++)
        m.ac[i].encode(bits, zigzagEncode(q[i]));
}

bool decodeBlock(BitReader& bits, ChannelModel& m, std::vector<int32_t>& q)
{
    q[0] = m.previousDc + zigzagDecode(m.dc.decode(bits));
    m.previousDc = q[0];

    const uint32_t last = m.last.decode(bits);
    if (last >= q.size())
        return false;

    for (uint32_t i = 1; i < q.size(); i++)
        q[i] = i <= last ? zigzagDecode(m.ac[i].decode(bits)) : 0;
    return bits.ok();
}

} // namespace

double qualityToStep(int quality, uint16_t maxval)
{
    // q = 100 -> 0.5, q = 50 -> 16, q = 1 -> ~478 (for 8-bit images);
    // scaled with the sample range so that 16-bit images get the same PSNR.
    return 0.5 * std::pow(2.0, (100 - quality) / 10.0) * (maxval + 1.0) / 256.0;
}

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error)
{
    const double step = qualityToStep(params.quality, img.maxval);
    const double offset = (img.maxval + 1) / 2.0;   // centre the samples around 0
    const int w = int(img.width), h = int(img.height), channels = img.channels;
    const int n = BLOCK;

    Dct2D dct(n);
    const std::vector<int> scan = zigzagScan(n);
    std::vector<double> block(size_t(n) * n), coef(size_t(n) * n);
    std::vector<int32_t> q(size_t(n) * n);
    BitWriter bits;

    for (int c = 0; c < channels; c++)
    {
        ChannelModel model(n * n);

        for (int by = 0; by < h; by += n)
            for (int bx = 0; bx < w; bx += n)
            {
                // Blocks that cross the right/bottom border repeat the last column/row.
                for (int y = 0; y < n; y++)
                {
                    const size_t row = size_t(std::min(by + y, h - 1)) * w;
                    for (int x = 0; x < n; x++)
                    {
                        const size_t pixel = row + size_t(std::min(bx + x, w - 1));
                        block[y * n + x] = img.samples[pixel * channels + c] - offset;
                    }
                }

                dct.forward(block.data(), coef.data());

                for (int i = 0; i < n * n; i++)
                    q[i] = int32_t(std::lround(coef[scan[i]] / step));

                encodeBlock(bits, model, q);
            }
    }
    bits.flush();

    ByteWriter out;
    writeHeader(out, img, params, step);
    out.bytes.insert(out.bytes.end(), bits.bytes.begin(), bits.bytes.end());

    if (!writeFile(filename, out.bytes))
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
    const double step = r.getFloat();

    if (!r.ok() || version != VERSION || format > uint8_t(ImageFormat::Ppm) ||
        (img.channels != 1 && img.channels != 3) || (img.bits != 8 && img.bits != 16) ||
        img.width == 0 || img.height == 0 || !(step > 0))
    {
        error = filename + ": invalid or unsupported header";
        return false;
    }
    img.format = ImageFormat(format);

    const double offset = (img.maxval + 1) / 2.0;
    const int w = int(img.width), h = int(img.height), channels = img.channels;
    const int n = BLOCK;

    Dct2D dct(n);
    const std::vector<int> scan = zigzagScan(n);
    std::vector<double> block(size_t(n) * n), coef(size_t(n) * n);
    std::vector<int32_t> q(size_t(n) * n);
    BitReader bits(r.position(), r.remaining());
    img.samples.assign(img.sampleCount(), 0);

    for (int c = 0; c < channels; c++)
    {
        ChannelModel model(n * n);

        for (int by = 0; by < h; by += n)
            for (int bx = 0; bx < w; bx += n)
            {
                if (!decodeBlock(bits, model, q))
                {
                    error = filename + " is truncated or corrupted";
                    return false;
                }

                for (int i = 0; i < n * n; i++)
                    coef[scan[i]] = q[i] * step;

                dct.inverse(coef.data(), block.data());

                // Only the part of the block inside the image is kept.
                for (int y = 0; y < n && by + y < h; y++)
                    for (int x = 0; x < n && bx + x < w; x++)
                    {
                        const double v = std::round(block[y * n + x] + offset);
                        const size_t pixel = size_t(by + y) * w + size_t(bx + x);
                        img.samples[pixel * channels + c] =
                            uint16_t(std::clamp(v, 0.0, double(img.maxval)));
                    }
            }
    }
    return true;
}