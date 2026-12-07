#include "codec.hpp"
#include "image_io.hpp"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "usage: img_lossy_dec compressed output_image\n");
        return 1;
    }

    Image img;
    std::string error;
    if (!decodeImage(argv[1], img, error) || !writeImage(argv[2], img, error))
    {
        std::fprintf(stderr, "img_lossy_dec: %s\n", error.c_str());
        return 1;
    }
    return 0;
}