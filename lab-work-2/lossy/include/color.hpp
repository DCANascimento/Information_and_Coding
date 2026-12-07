#pragma once

#include <cmath>

// Orthonormal colour transform: the rows of the matrix are orthogonal unit
// vectors, so the inverse is the transpose and the squared error is the same in
// both spaces. The quantization error measured in RGB (where the PSNR is
// computed) is therefore exactly the error introduced in Y, C1 and C2.
//
//   Y  = (R + G + B)  / sqrt(3)    brightness (most of the energy)
//   C1 = (R - B)      / sqrt(2)    red-blue difference
//   C2 = (R - 2G + B) / sqrt(6)    green-magenta difference
//
// The three RGB channels of natural images are strongly correlated; after the
// transform almost all the energy is in Y and C1, C2 are small and cheap to code.
struct ColorTransform
{
    static constexpr double A = 0.57735026918962576;   // 1 / sqrt(3)
    static constexpr double B = 0.70710678118654752;   // 1 / sqrt(2)
    static constexpr double C = 0.40824829046386302;   // 1 / sqrt(6)

    static void forward(double r, double g, double b, double& y, double& c1, double& c2)
    {
        y = A * (r + g + b);
        c1 = B * (r - b);
        c2 = C * (r - 2 * g + b);
    }

    static void inverse(double y, double c1, double c2, double& r, double& g, double& b)
    {
        r = A * y + B * c1 + C * c2;
        g = A * y - 2 * C * c2;
        b = A * y - B * c1 + C * c2;
    }
};