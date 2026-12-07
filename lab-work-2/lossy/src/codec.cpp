#include "codec.hpp"

#include "bitstream.hpp"
#include "bytes.hpp"
#include "color.hpp"
#include "dct.hpp"
#include "entropy.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{

const char* MAGIC = "ICLY";

// Version 3: 8x8 DCT, orthonormal colour transform (PPM), deadzone quantization
// with centroid reconstruction, adaptive Rice coding.
const uint8_t VERSION = 3;

const int BLOCK = 8;

// Bits of the 'flags' byte of the header.
const uint8_t FLAG_COLOR_TRANSFORM = 1;

// Header (33 bytes, little-endian):
//   "ICLY" version format channels bits bigEndian quality maxval(16)
//   width(32) height(32) step(float) flags offset1(float) offset2(float)
void writeHeader(ByteWriter& w, const Image& img, const EncoderParams& params, double step,
                 uint8_t flags, const float offsets[2])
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
    w.put8(flags);
    w.putFloat(offsets[0]);
    w.putFloat(offsets[1]);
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

// Deadzone quantization of the AC coefficients:  |i| = floor(|X| / step + rounding).
// With rounding < 0.5, values just above a multiple of the step go to the lower
// index: more zeros and smaller indices (fewer bits) for a small increase of the
// error. The AC coefficients are concentrated near zero (Laplacian-like), so in
// each interval most values sit on the side closer to zero; decoding at their
// mean (the centroid), |X| = (|i| - offset) * step, instead of at |i| * step
// reduces the error. The encoder measures the offsets (the mean of |i| - |X| / step)
// for |i| = 1 and |i| >= 2 and stores them in the header.
// The DC coefficient is not Laplacian (it is the block mean), so it is simply
// rounded to the nearest index and decoded at i * step.
struct CentroidStats
{
    double sum[2] = {0, 0};
    uint64_t count[2] = {0, 0};

    void add(int32_t index, double x)
    {
        const int c = index == 1 ? 0 : 1;
        sum[c] += index - x;
        count[c]++;
    }

    float offset(int c) const { return count[c] > 0 ? float(sum[c] / count[c]) : 0.0f; }
};

// coef: one block of DCT coefficients; q: the indices, in zigzag order.
void quantizeBlock(const std::vector<double>& coef, const std::vector<int>& scan,
                   double step, double rounding, std::vector<int32_t>& q,
                   CentroidStats& stats)
{
    q[0] = int32_t(std::lround(coef[scan[0]] / step));

    for (size_t i = 1; i < q.size(); i++)
    {
        const double value = coef[scan[i]];
        const double x = std::abs(value) / step;
        const int32_t m = int32_t(x + rounding);   // floor, since x + rounding >= 0
        q[i] = value < 0 ? -m : m;
        if (m != 0)
            stats.add(m, x);
    }
}

void dequantizeBlock(const std::vector<int32_t>& q, const std::vector<int>& scan,
                     double step, const float offsets[2], std::vector<double>& coef)
{
    coef[scan[0]] = q[0] * step;

    for (size_t i = 1; i < q.size(); i++)
    {
        const int32_t m = std::abs(q[i]);
        const double magnitude = m == 0 ? 0.0 : (m - offsets[m == 1 ? 0 : 1]) * step;
        coef[scan[i]] = q[i] < 0 ? -magnitude : magnitude;
    }
}

// What the encoder and the decoder need to walk the image block by block.
struct Layout
{
    int width, height, channels, n;
    double offset;          // subtracted from the samples to centre them around 0
    double maxval;
    bool color;             // the 3 channels go through the colour transform
};

// Copies the n x n block at (bx, by) of every channel into blocks[c], centred
// around 0 and colour transformed. Blocks that cross the right/bottom border
// repeat the last column/row.
void loadBlocks(const Image& img, const Layout& L, int bx, int by,
                std::vector<std::vector<double>>& blocks)
{
    const int n = L.n, channels = L.channels;

    for (int y = 0; y < n; y++)
    {
        const size_t row = size_t(std::min(by + y, L.height - 1)) * L.width;
        for (int x = 0; x < n; x++)
        {
            const size_t first = (row + size_t(std::min(bx + x, L.width - 1))) * channels;
            const int i = y * n + x;

            for (int c = 0; c < channels; c++)
                blocks[c][i] = img.samples[first + c] - L.offset;

            if (L.color)
                ColorTransform::forward(blocks[0][i], blocks[1][i], blocks[2][i],
                                        blocks[0][i], blocks[1][i], blocks[2][i]);
        }
    }
}

// The inverse of loadBlocks: only the part of the block inside the image is kept;
// samples are rounded and limited to 0..maxval.
void storeBlocks(Image& img, const Layout& L, int bx, int by,
                 std::vector<std::vector<double>>& blocks)
{
    const int n = L.n, channels = L.channels;

    for (int y = 0; y < n && by + y < L.height; y++)
        for (int x = 0; x < n && bx + x < L.width; x++)
        {
            const size_t first = (size_t(by + y) * L.width + size_t(bx + x)) * channels;
            const int i = y * n + x;

            if (L.color)
                ColorTransform::inverse(blocks[0][i], blocks[1][i], blocks[2][i],
                                        blocks[0][i], blocks[1][i], blocks[2][i]);

            for (int c = 0; c < channels; c++)
            {
                const double v = std::round(blocks[c][i] + L.offset);
                img.samples[first + c] = uint16_t(std::clamp(v, 0.0, L.maxval));
            }
        }
}

} // namespace

double qualityToStep(int quality, uint16_t maxval)
{
    // q = 100 -> 1 (about 56 dB), q = 50 -> 18 (about 37 dB), q = 1 -> 304
    // (about 21 dB), for 8-bit images; scaled with the sample range so that
    // 16-bit images get the same PSNR.
    return std::pow(2.0, (100 - quality) / 12.0) * (maxval + 1.0) / 256.0;
}

bool encodeImage(const Image& img, const EncoderParams& params,
                 const std::string& filename, std::string& error)
{
    const double step = qualityToStep(params.quality, img.maxval);
    const bool color = params.colorTransform && img.channels == 3;
    const Layout L{int(img.width), int(img.height), img.channels, BLOCK,
                   (img.maxval + 1) / 2.0, double(img.maxval), color};
    const int n = L.n;

    Dct2D dct(n);
    const std::vector<int> scan = zigzagScan(n);
    std::vector<std::vector<double>> blocks(L.channels, std::vector<double>(size_t(n) * n));
    std::vector<double> coef(size_t(n) * n);
    std::vector<int32_t> q(size_t(n) * n);
    std::vector<ChannelModel> models(L.channels, ChannelModel(n * n));
    CentroidStats stats;
    BitWriter bits;

    // Block by block; inside each block, channel by channel.
    for (int by = 0; by < L.height; by += n)
        for (int bx = 0; bx < L.width; bx += n)
        {
            loadBlocks(img, L, bx, by, blocks);

            for (int c = 0; c < L.channels; c++)
            {
                dct.forward(blocks[c].data(), coef.data());
                quantizeBlock(coef, scan, step, params.rounding, q, stats);
                encodeBlock(bits, models[c], q);
            }
        }
    bits.flush();

    // Reconstruction offsets, or 0 (decode at i * step) if disabled.
    float offsets[2] = {0, 0};
    if (params.centroid)
        for (int c = 0; c < 2; c++)
            offsets[c] = stats.offset(c);

    if (params.verbose)
        std::printf("quantizer: step %.3f, rounding %.2f, offsets %.3f (|i| = 1) %.3f (|i| >= 2)\n",
                    step, params.rounding, offsets[0], offsets[1]);

    ByteWriter out;
    writeHeader(out, img, params, step, color ? FLAG_COLOR_TRANSFORM : 0, offsets);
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
    const uint8_t flags = r.get8();
    const float offsets[2] = {r.getFloat(), r.getFloat()};

    if (!r.ok() || version != VERSION || format > uint8_t(ImageFormat::Ppm) ||
        (img.channels != 1 && img.channels != 3) || (img.bits != 8 && img.bits != 16) ||
        img.width == 0 || img.height == 0 || !(step > 0) ||
        ((flags & FLAG_COLOR_TRANSFORM) && img.channels != 3) ||
        !(std::abs(offsets[0]) < 1) || !(std::abs(offsets[1]) < 1))
    {
        error = filename + ": invalid or unsupported header";
        return false;
    }
    img.format = ImageFormat(format);

    const Layout L{int(img.width), int(img.height), img.channels, BLOCK,
                   (img.maxval + 1) / 2.0, double(img.maxval),
                   (flags & FLAG_COLOR_TRANSFORM) != 0};
    const int n = L.n;

    Dct2D dct(n);
    const std::vector<int> scan = zigzagScan(n);
    std::vector<std::vector<double>> blocks(L.channels, std::vector<double>(size_t(n) * n));
    std::vector<double> coef(size_t(n) * n);
    std::vector<int32_t> q(size_t(n) * n);
    std::vector<ChannelModel> models(L.channels, ChannelModel(n * n));
    BitReader bits(r.position(), r.remaining());
    img.samples.assign(img.sampleCount(), 0);

    for (int by = 0; by < L.height; by += n)
        for (int bx = 0; bx < L.width; bx += n)
        {
            for (int c = 0; c < L.channels; c++)
            {
                if (!decodeBlock(bits, models[c], q))
                {
                    error = filename + " is truncated or corrupted";
                    return false;
                }

                dequantizeBlock(q, scan, step, offsets, coef);
                dct.inverse(coef.data(), blocks[c].data());
            }

            storeBlocks(img, L, bx, by, blocks);
        }
    return true;
}