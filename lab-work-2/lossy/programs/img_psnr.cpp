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
                "usage: img_psnr [--blocks N] [-rows R -cols C [-bpp 8|16] [-be|-le]] original decoded\n"
                "  --blocks N  also print the MSE on the borders of the N x N blocks and inside them\n");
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
    long block = 0;

    for (int i = 1; i < argc; i++)
    {
        if (std::string(argv[i]) == "--blocks")
        {
            if (i + 1 >= argc || !parseInt(argv[i + 1], 2, 1024, block))
                return usage();
            i++;
            continue;
        }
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
    
    if (block > 0)
    {
        // A sample is on a border if it is in the first or last row or column of its
        // block. Blocking artefacts make the error larger there than inside the blocks.
        double sum[2] = {0, 0};     // [0] inside, [1] border
        size_t count[2] = {0, 0};
        for (size_t y = 0; y < a.height; y++)
            for (size_t x = 0; x < a.width; x++)
            {
                const bool border = x % block == 0 || x % block == size_t(block) - 1 ||
                                    y % block == 0 || y % block == size_t(block) - 1;
                for (size_t c = 0; c < a.channels; c++)
                {
                    const size_t i = (y * a.width + x) * a.channels + c;
                    const double d = double(a.samples[i]) - double(b.samples[i]);
                    sum[border] += d * d;
                    count[border]++;
                }
            }
        const double inside = count[0] ? sum[0] / count[0] : 0;
        const double borders = count[1] ? sum[1] / count[1] : 0;
        std::printf("blocks %ld  border_mse %.6f  inside_mse %.6f  ratio %.3f\n", block, borders,
                    inside, inside > 0 ? borders / inside : 0.0);
    }

    return 0;
}