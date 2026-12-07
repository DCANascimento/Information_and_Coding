#pragma once

#include <vector>

// Orthonormal 2D DCT-II of n x n blocks and its inverse, computed as two 1D
// DCTs (first along the columns, then along the rows).
//
//   C[k][i] = s(k) * cos(pi * (2i + 1) * k / (2n)),  s(0) = sqrt(1/n), s(k > 0) = sqrt(2/n)
//   forward:  Y = C * X * C^T        inverse:  X = C^T * Y * C
//
// Blocks are stored row by row (index = row * n + column). Being orthonormal,
// the energy is preserved, so a quantization error of e in the coefficients
// gives the same squared error in the pixels.
class Dct2D
{
public:
    explicit Dct2D(int n);

    int size() const { return n_; }

    void forward(const double* in, double* out);
    void inverse(const double* in, double* out);

private:
    int n_;
    std::vector<double> c_;     // c_[k * n + i] = C[k][i]
    std::vector<double> tmp_;   // n x n intermediate result
};

// Zigzag scan of an n x n block (as in JPEG): from the lowest to the highest
// frequencies. scan[i] is the block index of the i-th coefficient.
std::vector<int> zigzagScan(int n);