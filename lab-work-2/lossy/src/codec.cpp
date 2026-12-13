#include "codec.hpp"
#include "arith.hpp"
#include "bitstream.hpp"
#include "bytes.hpp"
#include "color.hpp"
#include "dct.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

namespace
{

const char* MAGIC = "ICLY";

// Version 5: 8x8 DCT, orthonormal colour transform (PPM), deadzone quantization
// with centroid reconstruction, context-adaptive binary arithmetic coding,
// deblocking filter in the decoder.
const uint8_t VERSION = 5;

const int BLOCK = 8;

// Bits of the 'flags' byte of the header.
const uint8_t FLAG_COLOR_TRANSFORM = 1;
const uint8_t FLAG_DEBLOCK = 2;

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

// Adaptive models of one channel, shared by all its blocks. The models are
// chosen by a context (what is already known around the symbol), so that each
// one learns the statistics of one situation.
struct ChannelModel
{
    static const int DC_CONTEXTS = 4;
    static const int LAST_CONTEXTS = 3;

    BitModel dcZero[DC_CONTEXTS];           // DC prediction residual: zero? [activity]
    IntegerModel dcMagnitude[DC_CONTEXTS];  // |residual| - 1 [activity]
    int lastBits = 0;                       // n * n = 2^lastBits
    std::vector<BitModel> last[LAST_CONTEXTS];  // position of the last non-zero AC coefficient
    std::vector<BitModel> significant;      // is the coefficient non-zero? [position][context]
    std::vector<BitModel> greaterThanOne;   // is |coefficient| > 1? [position]
    std::vector<IntegerModel> remainder;    // |coefficient| - 2 [position]

    // DC and last of the blocks of the row above and of this row, by block column:
    // [bx - 1] is already the block on the left, [bx] is still the block above.
    std::vector<int32_t> dcRow;
    std::vector<int> lastRow;
    int32_t dcAboveLeft = 0;
    bool firstRow = true;

    ChannelModel(int coefficients, int blocksPerRow)
        : significant(size_t(coefficients) * 3), greaterThanOne(size_t(coefficients)),
          remainder(size_t(coefficients)), dcRow(size_t(blocksPerRow), 0),
          lastRow(size_t(blocksPerRow), 0)
    {
        while ((1 << lastBits) < coefficients)
            lastBits++;
        for (std::vector<BitModel>& tree : last)
            tree.resize(size_t(1) << lastBits);
    }
};

using Histogram = std::map<uint32_t, uint64_t>;

// For --stats: the bits spent on each kind of symbol of one channel, and the
// histograms of the symbols, to compare the bits with their entropy.
struct ChannelStats
{
    enum Kind { DC, LAST, AC_ZERO, AC_NONZERO, KINDS };
    double bits[KINDS] = {};
    uint64_t count[KINDS] = {};
    Histogram dc, last;
    std::vector<Histogram> ac;          // one per position of the zigzag scan

    explicit ChannelStats(int coefficients) : ac(size_t(coefficients)) {}

    void record(Kind kind, double size, Histogram& histogram, uint32_t symbol)
    {
        bits[kind] += size;
        count[kind]++;
        histogram[symbol]++;
    }
};

// Empirical (order-0) entropy of the symbols of a histogram, in bits for all of
// them: the sum of -count * log2(count / total). An ideal coder that knew these
// frequencies would need this many bits.
double entropyBits(const Histogram& histogram)
{
    uint64_t total = 0;
    for (const auto& entry : histogram)
        total += entry.second;

    double bits = 0;
    for (const auto& entry : histogram)
        bits -= double(entry.second) * std::log2(double(entry.second) / double(total));
    return bits;
}

// MED predictor (as in JPEG-LS): the DC of a block from the DC of the blocks on
// the left (a), above (b) and above-left (c). It picks min(a, b) or max(a, b) when
// c suggests an edge, and a + b - c (a plane) otherwise.
int32_t predictDc(int32_t a, int32_t b, int32_t c)
{
    if (c >= std::max(a, b))
        return std::min(a, b);
    if (c <= std::min(a, b))
        return std::max(a, b);
    return a + b - c;
}

// Codes (encoder) or decodes (decoder) one block; see EncodingCoder in arith.hpp.
// q: the quantized coefficients in zigzag order (decoder: the result).
// bx: the column of the block. stats: if not null (encoder), records the size of
// every symbol.
template <class Coder>
void codeBlock(Coder& c, ChannelModel& m, std::vector<int32_t>& q, int bx, ChannelStats* stats)
{
    const int n2 = int(q.size());

    // DC: predicted from the neighbouring blocks; the residual is coded. Its
    // context is the activity around the block: in flat areas (neighbours with
    // equal DC) the residual is usually 0, near edges it is larger.
    const int32_t above = m.dcRow[size_t(bx)];
    int32_t prediction = 0;
    int context = 0;
    if (m.firstRow)
        prediction = bx > 0 ? m.dcRow[size_t(bx) - 1] : 0;
    else if (bx == 0)
        prediction = above;
    else
    {
        const int32_t left = m.dcRow[size_t(bx) - 1];
        prediction = predictDc(left, above, m.dcAboveLeft);
        const int32_t activity = std::abs(left - m.dcAboveLeft) + std::abs(above - m.dcAboveLeft);
        context = activity == 0 ? 0 : activity <= 2 ? 1 : activity <= 6 ? 2 : 3;
    }

    double start = c.cost();
    const int32_t residual = q[0] - prediction;
    int32_t r = 0;
    if (c.bit(residual != 0, m.dcZero[context]))
    {
        const int negative = c.direct(residual < 0);
        r = int32_t(std::min<uint32_t>(codeInteger(c, m.dcMagnitude[context],
                                                   uint32_t(std::abs(residual)) - 1),
                                       1u << 30)) + 1;
        if (negative)
            r = -r;
    }
    q[0] = prediction + r;
    if (stats)
        stats->record(ChannelStats::DC, c.cost() - start, stats->dc, zigzagEncode(r));

    m.dcAboveLeft = above;
    m.dcRow[size_t(bx)] = q[0];
    if (bx + 1 == int(m.dcRow.size()))
        m.firstRow = false;

    // Position of the last non-zero coefficient; everything after it is zero.
    // Context: how many of the blocks on the left and above have AC coefficients
    // (blocks with only the DC tend to come together, in flat areas).
    int last = 0;
    for (int i = n2 - 1; i > 0; i--)
        if (q[size_t(i)] != 0)
        {
            last = i;
            break;
        }
    const int neighbours = (bx > 0 && m.lastRow[size_t(bx) - 1] > 0) + (m.lastRow[size_t(bx)] > 0);
    start = c.cost();
    last = codeTree(c, m.last[neighbours], m.lastBits, last);
    m.lastRow[size_t(bx)] = last;
    if (stats)
        stats->record(ChannelStats::LAST, c.cost() - start, stats->last, uint32_t(last));

    for (int i = 1; i < n2; i++)
    {
        if (i > last)
        {
            q[size_t(i)] = 0;
            continue;
        }
        start = c.cost();
        // Context: how many of the two previous coefficients are non-zero.
        context = (q[size_t(i) - 1] != 0) + (i >= 2 && q[size_t(i) - 2] != 0);
        int32_t value = 0;
        // The last coefficient is non-zero by definition, so its flag is not coded.
        if (i == last || c.bit(q[size_t(i)] != 0, m.significant[size_t(i) * 3 + size_t(context)]))
        {
            const int negative = c.direct(q[size_t(i)] < 0);
            const uint32_t magnitude = uint32_t(std::abs(q[size_t(i)]));
            value = 1;
            if (c.bit(magnitude > 1, m.greaterThanOne[size_t(i)]))
                value = int32_t(std::min<uint32_t>(codeInteger(c, m.remainder[size_t(i)], magnitude - 2),
                                                   1u << 30)) + 2;
            if (negative)
                value = -value;
        }
        q[size_t(i)] = value;
        if (stats)
            stats->record(value == 0 ? ChannelStats::AC_ZERO : ChannelStats::AC_NONZERO,
                          c.cost() - start, stats->ac[size_t(i)], zigzagEncode(value));
    }
}

// Prints the --stats report: bits of each kind of symbol over all channels, the
// entropy of the same symbols, and how many bits an ideal coder of each symbol
// type would save (negative: the context models do better than order 0).
void printStats(const std::vector<ChannelStats>& channels)
{
    double bits[ChannelStats::KINDS] = {};
    uint64_t count[ChannelStats::KINDS] = {};
    uint64_t empty = 0;                 // blocks with only the DC coefficient
    double dc = 0, last = 0, ac = 0;
    for (const ChannelStats& s : channels)
    {
        const auto zero = s.last.find(0);
        if (zero != s.last.end())
            empty += zero->second;

        for (int k = 0; k < ChannelStats::KINDS; k++)
        {
            bits[k] += s.bits[k];
            count[k] += s.count[k];
        }
        dc += entropyBits(s.dc);
        last += entropyBits(s.last);
        for (const Histogram& h : s.ac)
            ac += entropyBits(h);
    }

    const double total = bits[0] + bits[1] + bits[2] + bits[3];
    const double entropy = dc + last + ac;

    std::printf("bits: dc %.0f last %.0f ac_zero %.0f ac_nonzero %.0f total %.0f\n",
                bits[ChannelStats::DC], bits[ChannelStats::LAST], bits[ChannelStats::AC_ZERO],
                bits[ChannelStats::AC_NONZERO], total);
    std::printf("entropy: dc %.0f last %.0f ac %.0f total %.0f (an ideal order-0 coder saves %.1f%%)\n",
                dc, last, ac, entropy, total > 0 ? 100.0 * (1 - entropy / total) : 0.0);
    std::printf("symbols: blocks %llu empty %llu ac_zero %llu ac_nonzero %llu\n",
                (unsigned long long)count[ChannelStats::LAST], (unsigned long long)empty,
                (unsigned long long)count[ChannelStats::AC_ZERO],
                (unsigned long long)count[ChannelStats::AC_NONZERO]);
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
// Deblocking filter, applied to the decoded image across every block edge.
// Thresholds and the largest correction are fractions of the quantization step:
// a jump at the edge below ALPHA * step, with both sides smooth (below
// BETA * step), is taken as a quantization artifact and smoothed; larger jumps
// are kept as real edges of the image.
const double DEBLOCK_ALPHA = 0.75;
const double DEBLOCK_BETA = 0.2;
const double DEBLOCK_TC = 0.2;

// Filters one edge: p points at the first sample after the edge (q0) and
// s is the distance between samples across the edge.
void filterEdge(uint16_t* p, ptrdiff_t s, double alpha, double beta, double tc, double maxval)
{
    const double p2 = p[-3 * s], p1 = p[-2 * s], p0 = p[-s];
    const double q0 = p[0], q1 = p[s], q2 = p[2 * s];
    if (std::abs(q0 - p0) >= alpha || std::abs(p1 - p0) >= beta || std::abs(q1 - q0) >= beta)
        return;

    const double delta = std::clamp(((q0 - p0) * 4 + (p1 - q1)) / 8, -tc, tc);
    double newP1 = p1, newQ1 = q1;
    if (std::abs(p2 - p0) < beta)
        newP1 += std::clamp((p2 + (p0 + q0) / 2 - 2 * p1) / 2, -tc, tc);
    if (std::abs(q2 - q0) < beta)
        newQ1 += std::clamp((q2 + (p0 + q0) / 2 - 2 * q1) / 2, -tc, tc);

    // The value is limited to 0..maxval first, so + 0.5 rounds it (faster than std::round)
    auto store = [maxval](uint16_t& sample, double v) {
        sample = uint16_t(std::clamp(v, 0.0, maxval) + 0.5);
    };
    store(p[-2 * s], newP1);
    store(p[-s], p0 + delta);
    store(p[0], q0 - delta);
    store(p[s], newQ1);
}

void deblock(Image& img, int n, double step)
{
    const double alpha = DEBLOCK_ALPHA * step, beta = DEBLOCK_BETA * step;
    const double tc = DEBLOCK_TC * step, maxval = img.maxval;
    const int width = int(img.width), height = int(img.height), channels = img.channels;
    const ptrdiff_t row = ptrdiff_t(width) * channels;
    uint16_t* samples = img.samples.data();

    // Vertical edges (between blocks side by side), then horizontal edges;
    // the filter reads 3 samples on each side of the edge.
    for (int y = 0; y < height; y++)
        for (int x = n; x + 2 < width; x += n)
            for (int c = 0; c < channels; c++)
                filterEdge(samples + y * row + x * channels + c, channels, alpha, beta, tc, maxval);
    for (int y = n; y + 2 < height; y += n)
        for (int x = 0; x < width; x++)
            for (int c = 0; c < channels; c++)
                filterEdge(samples + y * row + x * channels + c, row, alpha, beta, tc, maxval);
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
    std::vector<ChannelModel> models(L.channels, ChannelModel(n * n, (L.width + n - 1) / n));
    CentroidStats stats;
    std::vector<ChannelStats> symbolStats(params.stats ? L.channels : 0, ChannelStats(n * n));
    ArithEncoder encoder;
    encoder.counting = params.stats;
    EncodingCoder coder(encoder);

    // Block by block; inside each block, channel by channel.
    for (int by = 0; by < L.height; by += n)
        for (int bx = 0; bx < L.width; bx += n)
        {
            loadBlocks(img, L, bx, by, blocks);

            for (int c = 0; c < L.channels; c++)
            {
                dct.forward(blocks[c].data(), coef.data());
                quantizeBlock(coef, scan, step, params.rounding, q, stats);
                codeBlock(coder, models[c], q, bx / n, params.stats ? &symbolStats[c] : nullptr);
            }
        }
    encoder.flush();

    // Reconstruction offsets, or 0 (decode at i * step) if disabled.
    float offsets[2] = {0, 0};
    if (params.centroid)
        for (int c = 0; c < 2; c++)
            offsets[c] = stats.offset(c);
    if (params.stats)
        printStats(symbolStats);
    if (params.verbose)
        std::printf("quantizer: step %.3f, rounding %.2f, offsets %.3f (|i| = 1) %.3f (|i| >= 2)\n",
                    step, params.rounding, offsets[0], offsets[1]);

    ByteWriter out;
    const uint8_t flags = (color ? FLAG_COLOR_TRANSFORM : 0) | (params.deblock ? FLAG_DEBLOCK : 0);
    writeHeader(out, img, params, step, flags, offsets);
    out.bytes.insert(out.bytes.end(), encoder.bytes.begin(), encoder.bytes.end());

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
    std::vector<ChannelModel> models(L.channels, ChannelModel(n * n, (L.width + n - 1) / n));
    ArithDecoder decoder(r.position(), r.remaining());
    DecodingCoder coder(decoder);
    img.samples.assign(img.sampleCount(), 0);

    for (int by = 0; by < L.height; by += n)
        for (int bx = 0; bx < L.width; bx += n)
        {
            for (int c = 0; c < L.channels; c++)
            {
                codeBlock(coder, models[c], q, bx / n, nullptr);
                if (!decoder.ok())
                {
                    error = filename + " is truncated or corrupted";
                    return false;
                }

                dequantizeBlock(q, scan, step, offsets, coef);
                dct.inverse(coef.data(), blocks[c].data());
            }

            storeBlocks(img, L, bx, by, blocks);
        }

    if (flags & FLAG_DEBLOCK)
        deblock(img, n, step);
    
    return true;
}