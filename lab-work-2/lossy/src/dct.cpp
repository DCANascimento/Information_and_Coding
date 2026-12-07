#include "dct.hpp"

#include <cmath>

Dct2D::Dct2D(int n) : n_(n), c_(size_t(n) * n), tmp_(size_t(n) * n)
{
    const double pi = std::acos(-1.0);
    for (int k = 0; k < n; k++)
    {
        const double s = std::sqrt((k == 0 ? 1.0 : 2.0) / n);
        for (int i = 0; i < n; i++)
            c_[k * n + i] = s * std::cos(pi * (2 * i + 1) * k / (2.0 * n));
    }
}

void Dct2D::forward(const double* in, double* out)
{
    const int n = n_;

    // tmp = C * X  (1D DCT of every column)
    for (int k = 0; k < n; k++)
        for (int j = 0; j < n; j++)
        {
            double sum = 0;
            for (int i = 0; i < n; i++)
                sum += c_[k * n + i] * in[i * n + j];
            tmp_[k * n + j] = sum;
        }

    // out = tmp * C^T  (1D DCT of every row)
    for (int k = 0; k < n; k++)
        for (int l = 0; l < n; l++)
        {
            double sum = 0;
            for (int j = 0; j < n; j++)
                sum += tmp_[k * n + j] * c_[l * n + j];
            out[k * n + l] = sum;
        }
}

void Dct2D::inverse(const double* in, double* out)
{
    const int n = n_;

    // tmp = C^T * Y
    for (int i = 0; i < n; i++)
        for (int l = 0; l < n; l++)
        {
            double sum = 0;
            for (int k = 0; k < n; k++)
                sum += c_[k * n + i] * in[k * n + l];
            tmp_[i * n + l] = sum;
        }

    // out = tmp * C
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
        {
            double sum = 0;
            for (int l = 0; l < n; l++)
                sum += tmp_[i * n + l] * c_[l * n + j];
            out[i * n + j] = sum;
        }
}

std::vector<int> zigzagScan(int n)
{
    std::vector<int> scan;
    scan.reserve(size_t(n) * n);

    // Diagonal d holds the positions with row + column == d. Odd diagonals are
    // walked downwards (row increasing), even ones upwards.
    for (int d = 0; d <= 2 * (n - 1); d++)
    {
        const int first = d < n ? 0 : d - n + 1;   // smallest valid row
        const int last = d < n ? d : n - 1;        // largest valid row
        if (d % 2 == 1)
            for (int row = first; row <= last; row++)
                scan.push_back(row * n + (d - row));
        else
            for (int row = last; row >= first; row--)
                scan.push_back(row * n + (d - row));
    }
    return scan;
}