#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <vector>

using std::vector;

#define FMT_RAW 0u
#define FMT_PGM 1u
#define FMT_PPM 2u

// Metadados comuns para PGM, PPM e RAW
using ByteVec = vector<uint8_t>;

struct ImageInfo {
    uint32_t width;
    uint32_t height;
    uint8_t channels;
    uint8_t bits;
    uint8_t endian;      // 0 = big-endian; 1 = little-endian
    uint8_t format;
    uint16_t maxval;
    ByteVec prefix;      // Cabeçalho PGM/PPM original, preservado byte a byte
    uint64_t pixels;
    uint64_t samples;
    uint64_t pixel_bytes;
};

// Gestão do cabeçalho preservado, leitura de metadados e serialização de pixels
int image_format_get_file_size(FILE *file, uint64_t *size);
int image_format_parse_pnm(FILE *input, ImageInfo *info);
int image_format_finalize(ImageInfo *info);
uint16_t image_format_load_sample(const uint8_t *bytes, unsigned sample_bytes,
                                  unsigned endian);
void image_format_store_sample(uint8_t *bytes, uint16_t sample,
                               unsigned sample_bytes, unsigned endian);

