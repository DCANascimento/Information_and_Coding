#pragma once

#include "bitstream.hpp"

#include <cstdint>

// Rice coding with a parameter that adapts to the data, as in LOCO-I / JPEG-LS.
// The model keeps the sum A of the recent values and how many there were (N),
// and uses the smallest k with N * 2^k >= A, i.e. 2^k close to their mean.
// The encoder and the decoder update the model with the same values, so k
// never has to be stored in the file.
class AdaptiveRice
{
public:
    int k() const
    {
        int k = 0;
        while ((uint64_t(n_) << k) < a_ && k < MAX_RICE_PARAMETER)
            k++;
        return k;
    }

    void encode(BitWriter& bits, uint32_t value)
    {
        bits.writeRice(value, k());
        update(value);
    }

    uint32_t decode(BitReader& bits)
    {
        const uint32_t value = bits.readRice(k());
        update(value);
        return value;
    }

private:
    // Halving A and N every RESET values makes the model forget old data, so
    // it follows changes along the image.
    static const uint32_t RESET = 64;

    void update(uint32_t value)
    {
        a_ += value;
        if (++n_ == RESET)
        {
            a_ /= 2;
            n_ /= 2;
        }
    }

    uint64_t a_ = 4;
    uint32_t n_ = 1;
};