#include "cli.hpp"
#include "image_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

int usage()
{
    std::fprintf(stderr,
                 "usage: img_psnr [-rows R -cols C [-bpp 8|16] [-be|-le]] original decoded\n");
    return 1;
}

double psnr(double mse, double peak)
{
    return mse == 0 ? INFINITY : 10 * std::log10(peak * peak / mse);
}

} // namespace

int main(int argc, char** argv)
{
    RawParams raw;
    std::vector<std::string> files;

    for (int i = 1; i < argc; i++)
    {
        const int rawOption = parseRawOption(argc, argv, i, raw);
        if (rawOption < 0 || (rawOption == 0 && argv[i][0] == '-' && argv[i][1] != '\0'))
            return usage();
        if (rawOption == 0)
            files.push_back(argv[i]);
    }
    if (files.size() != 2)
        return usage();

    Image a, b;
    std::string error;
    if (!readImage(files[0], raw, a, error) || !readImage(files[1], raw, b, error))
    {
        std::fprintf(stderr, "img_psnr: %s\n", error.c_str());
        return 1;
    }
    if (a.width != b.width || a.height != b.height || a.channels != b.channels)
    {
        std::fprintf(stderr, "img_psnr: the images have different dimensions\n");
        return 1;
    }

    double sse[3] = {0, 0, 0};
    int maxError = 0;
    for (size_t i = 0; i < a.samples.size(); i++)
    {
        const int d = int(a.samples[i]) - int(b.samples[i]);
        sse[i % a.channels] += double(d) * d;
        maxError = std::max(maxError, std::abs(d));
    }

    const double perChannel = double(a.width) * a.height;
    const double mse = (sse[0] + sse[1] + sse[2]) / (perChannel * a.channels);
    const double peak = a.maxval;

    std::printf("max_error %d  mse %.6f  psnr %.4f dB", maxError, mse, psnr(mse, peak));
    if (a.channels == 3)
        std::printf("  (R %.4f  G %.4f  B %.4f)", psnr(sse[0] / perChannel, peak),
                    psnr(sse[1] / perChannel, peak), psnr(sse[2] / perChannel, peak));
    std::printf("\n");
    return 0;
}