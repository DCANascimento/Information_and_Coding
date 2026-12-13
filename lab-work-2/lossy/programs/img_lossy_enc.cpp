#include "cli.hpp"
#include "codec.hpp"
#include "image_io.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace
{

int usage()
{
    std::fprintf(stderr,
                 "usage: img_lossy_enc [-q quality] [-v] input.pgm|input.ppm compressed\n"
                 "       img_lossy_enc [-q quality] [-v] -rows R -cols C [-bpp 8|16] [-be|-le]\n"
                 "                     input.raw compressed\n"
                 "  -q  quality, 1 (smallest file) ... 100 (best quality); default 75\n"
                 "  -v  print size, bits per pixel and time\n"
                 "  --no-color  PPM: code R, G, B instead of the colour transformed channels\n"
                 "  -z r  quantizer rounding, 0..0.5 (0.5 = round to nearest, no deadzone)\n"
                 "  --no-centroid  decode at the middle of each interval\n"
                 "  --no-deblock  the decoder does not smooth the edges between blocks\n"
                 "  --stats  print the bits spent on each kind of symbol and their entropy\n");
    return 1;             
}

int badOption(const char* option)
{
    std::fprintf(stderr, "img_lossy_enc: invalid option or missing value: %s\n", option);
    return usage();
}

} // namespace

int main(int argc, char** argv)
{
    EncoderParams params;
    RawParams raw;
    std::vector<std::string> files;

    for (int i = 1; i < argc; i++)
    {
        const int rawOption = parseRawOption(argc, argv, i, raw);
        if (rawOption > 0)
            continue;
        if (rawOption < 0)
            return badOption(argv[i]);

        const std::string arg = argv[i];
        long v = 0;
        if (arg == "-q")
        {
            if (i + 1 >= argc || !parseInt(argv[i + 1], 1, 100, v))
                return badOption(argv[i]);
            params.quality = int(v);
            i++;
        }
        else if (arg == "-v")
            params.verbose = true;
        else if (arg == "--no-color")
            params.colorTransform = false;
        else if (arg == "-z")
        {
            if (i + 1 >= argc || !parseDouble(argv[i + 1], 0.0, 0.5, params.rounding))
                return badOption(argv[i]);
            i++;
        }
        else if (arg == "--no-centroid")
            params.centroid = false;
        else if (arg == "--no-deblock")
            params.deblock = false;
        else if (arg == "--stats")
            params.stats = true;
        else if (arg.size() > 1 && arg[0] == '-')
            return badOption(argv[i]);
        else
            files.push_back(arg);
    }

    if (files.size() != 2)
        return usage();

    const auto start = std::chrono::steady_clock::now();

    Image img;
    std::string error;
    if (!readImage(files[0], raw, img, error) || !encodeImage(img, params, files[1], error))
    {
        std::fprintf(stderr, "img_lossy_enc: %s\n", error.c_str());
        return 1;
    }

    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    if (params.verbose)
    {
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(files[1], ec);
        const double pixels = double(img.width) * img.height;
        std::printf("%ux%u, %u channel(s), %u bits, q=%d (step %.3f): "
                    "%llu bytes, %.4f bpp, %.3f s\n",
                    img.width, img.height, unsigned(img.channels), unsigned(img.bits),
                    params.quality, qualityToStep(params.quality, img.maxval),
                    (unsigned long long)bytes, 8.0 * double(bytes) / pixels, seconds);
    }
    return 0;
}