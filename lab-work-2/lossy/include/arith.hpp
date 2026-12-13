#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Adaptive binary arithmetic coding (a range coder in the style of LZMA).
//
// Each binary decision is coded with a BitModel: an estimate of the probability
// that the bit is 0, which adapts to the bits already seen. A bit that is very
// likely costs much less than 1 bit (-log2 p), so long runs of predictable
// decisions (most coefficients are zero) become almost free, which Rice codes
// cannot do (they always spend at least 1 bit per value).

// Probability that the next bit is 0, in units of 1/65536. Two estimates that
// adapt at different speeds are averaged: the fast one follows changes along
// the image, the slow one is more precise when the statistics are stable.
struct BitModel
{
    uint16_t fast = 1 << 15;
    uint16_t slow = 1 << 15;

    // In 1/4096: the updates keep fast in 15..65521 and slow in 127..65409, so
    // this is always in 4..4091 (never 0 or 4096, which could not be coded).
    uint32_t p0() const { return (uint32_t(fast) + slow) >> 5; }

    void update(int bit)
    {
        if (bit)
        {
            fast -= fast >> FAST;
            slow -= slow >> SLOW;
        }
        else
        {
            fast += (65536 - fast) >> FAST;
            slow += (65536 - slow) >> SLOW;
        }
    }

    static const int FAST = 4;
    static const int SLOW = 7;
};

class ArithEncoder
{
public:
    std::vector<uint8_t> bytes;

    // When counting, cost() is the size of everything coded so far, in bits
    // (the ideal -log2 p of each bit; the real output is within a few bytes).
    bool counting = false;
    double cost() const { return cost_; }

    void encode(int bit, BitModel& m)
    {
        const uint32_t p = m.p0();
        const uint32_t bound = (range_ >> 12) * p;     // the part of the range for a 0
        if (counting)
            cost_ -= std::log2((bit ? 4096.0 - p : double(p)) / 4096.0);
        if (bit)
        {
            low_ += bound;
            range_ -= bound;
        }
        else
            range_ = bound;
        m.update(bit);
        normalize();
    }

    // A bit with probability 1/2 (no model), e.g. a sign.
    void encodeDirect(int bit)
    {
        range_ >>= 1;
        if (bit)
            low_ += range_;
        if (counting)
            cost_ += 1;
        normalize();
    }

    // Writes the last bytes; nothing can be encoded after this.
    void flush()
    {
        for (int i = 0; i < 5; i++)
            shiftLow();
    }

private:
    void normalize()
    {
        while (range_ < (1u << 24))
        {
            range_ <<= 8;
            shiftLow();
        }
    }

    // Outputs the top byte of low. A carry may still change bytes already
    // decided, so a run of 0xFF bytes is kept (cache, pending) until it is known.
    void shiftLow()
    {
        if (uint32_t(low_) < 0xFF000000u || (low_ >> 32) != 0)
        {
            const uint8_t carry = uint8_t(low_ >> 32);
            uint8_t byte = cache_;
            do
            {
                if (started_)
                    bytes.push_back(uint8_t(byte + carry));
                started_ = true;
                byte = 0xFF;
            } while (--pending_ != 0);
            cache_ = uint8_t(low_ >> 24);
        }
        pending_++;
        low_ = (low_ & 0x00FFFFFFu) << 8;
    }

    uint64_t low_ = 0;
    uint32_t range_ = 0xFFFFFFFFu;
    uint8_t cache_ = 0;
    uint64_t pending_ = 1;
    bool started_ = false;   // the first byte is always 0 and is not written
    double cost_ = 0;
};

class ArithDecoder
{
public:
    ArithDecoder(const uint8_t* data, size_t size) : p_(data), end_(data + size)
    {
        for (int i = 0; i < 4; i++)
            code_ = (code_ << 8) | next();
    }

    // False if the data ended before all bits were decoded (corrupted or truncated).
    bool ok() const { return overrun_ <= 4; }

    int decode(BitModel& m)
    {
        const uint32_t bound = (range_ >> 12) * m.p0();
        int bit;
        if (code_ < bound)
        {
            range_ = bound;
            bit = 0;
        }
        else
        {
            code_ -= bound;
            range_ -= bound;
            bit = 1;
        }
        m.update(bit);
        normalize();
        return bit;
    }

    int decodeDirect()
    {
        range_ >>= 1;
        int bit = 0;
        if (code_ >= range_)
        {
            code_ -= range_;
            bit = 1;
        }
        normalize();
        return bit;
    }

private:
    uint8_t next()
    {
        if (p_ < end_)
            return *p_++;
        overrun_++;
        return 0;
    }

    void normalize()
    {
        while (range_ < (1u << 24))
        {
            range_ <<= 8;
            code_ = (code_ << 8) | next();
        }
    }

    const uint8_t* p_;
    const uint8_t* end_;
    uint32_t code_ = 0;
    uint32_t range_ = 0xFFFFFFFFu;
    int overrun_ = 0;
};

// The encoder and the decoder run the same code to read or write a format: the
// functions below take a Coder that is either EncodingCoder or DecodingCoder.
// bit(b, m) codes b and returns it when encoding; when decoding it ignores b and
// returns the decoded bit. So the format is written once and the encoder and the
// decoder cannot disagree about it.
class EncodingCoder
{
public:
    explicit EncodingCoder(ArithEncoder& e) : e_(e) {}
    int bit(int b, BitModel& m) { e_.encode(b, m); return b; }
    int direct(int b) { e_.encodeDirect(b); return b; }
    double cost() const { return e_.cost(); }

private:
    ArithEncoder& e_;
};

class DecodingCoder
{
public:
    explicit DecodingCoder(ArithDecoder& d) : d_(d) {}
    int bit(int, BitModel& m) { return d_.decode(m); }
    int direct(int) { return d_.decodeDirect(); }
    double cost() const { return 0; }

private:
    ArithDecoder& d_;
};

// Non-negative integers of any size, with an adaptive Exp-Golomb code: value + 1
// is written as 1xx...x; the number of x bits is sent in unary, each decision with
// its own adaptive model (small values become cheap), then the x bits directly.
struct IntegerModel
{
    static const int PREFIX = 24;
    BitModel prefix[PREFIX];
};

template <class Coder>
uint32_t codeInteger(Coder& c, IntegerModel& m, uint32_t value)
{
    const uint64_t v = uint64_t(value) + 1;
    int length = 0;                     // encoder: number of bits after the leading 1
    while ((v >> (length + 1)) != 0)
        length++;

    int n = 0;
    while (n < 32 && c.bit(n < length, m.prefix[n < IntegerModel::PREFIX ? n : IntegerModel::PREFIX - 1]))
        n++;

    uint64_t result = 1;
    for (int k = n - 1; k >= 0; k--)
        result = (result << 1) | uint64_t(c.direct(int((v >> k) & 1)));
    result -= 1;
    return result > 0xFFFFFFFEu ? 0xFFFFFFFEu : uint32_t(result);
}

// Integers 0 .. 2^bits - 1 with a binary tree of models (2^bits - 1 of them):
// each bit is coded knowing the bits above it, so this learns the frequency of
// every value, like an adaptive multi-symbol model.
template <class Coder>
int codeTree(Coder& c, std::vector<BitModel>& tree, int bits, int value)
{
    int node = 1;
    for (int k = bits - 1; k >= 0; k--)
        node = (node << 1) | c.bit((value >> k) & 1, tree[size_t(node)]);
    return node - (1 << bits);
}