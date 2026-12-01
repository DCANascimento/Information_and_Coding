// Lê o cabeçalho de PGM/PPM (largura, altura, maxval), valida tudo, 
// calcula o tamanho esperado e converte bytes em números (e vice-versa), respeitando a ordem dos bytes 

#define _POSIX_C_SOURCE 200809L

#include "image_format.hpp"

#include <errno.h>
#include <charconv>
#include <string.h>
#include <sys/types.h>
#include <new>

// Vector gere automaticamente o crescimento e a libertação do prefixo
static int vec_append(ByteVec *vec, uint8_t value) {
    try {
        vec->push_back(value);
        return 1;
    } catch (const std::bad_alloc &) {
        return 0;
    }
}

// Reconhece os separadores definidos pelo formato Netpbm
static int is_space_byte(int ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' ||
           ch == '\v' || ch == '\f';
}

// Lê um campo PNM e guarda no prefixo todos os bytes consumidos
// Ao consumir apenas o separador final, deixa o primeiro byte do raster disponível
static int pnm_token(FILE *input, ByteVec *prefix, char *token, size_t cap) {
    int ch;
    for (;;) {
        ch = fgetc(input);
        if (ch == EOF) return 0;
        if (!vec_append(prefix, (uint8_t)ch)) return 0;
        if (is_space_byte(ch)) continue;
        if (ch == '#') {
            do {
                ch = fgetc(input);
                if (ch == EOF) return 0;
                if (!vec_append(prefix, (uint8_t)ch)) return 0;
            } while (ch != '\n');
            continue;
        }
        break;
    }

    size_t length = 0;
    for (;;) {
        if (ch == EOF || is_space_byte(ch)) break;
        if (ch == '#') return 0;
        if (length + 1 >= cap) return 0;
        token[length++] = (char)ch;
        ch = fgetc(input);
        if (ch != EOF && !vec_append(prefix, (uint8_t)ch)) return 0;
    }
    if (ch == EOF || !is_space_byte(ch)) return 0;
    if (ch == '\r') {
        int next = fgetc(input);
        if (next == '\n') {
            if (!vec_append(prefix, (uint8_t)next)) return 0;
        } else if (next != EOF) {
            ungetc(next, input);
        }
    }
    token[length] = '\0';
    return length != 0;
}

// Converte dimensões textuais para inteiros positivos com verificação de limite
static int parse_u32(const char *text, uint32_t *value) {
    uint64_t parsed = 0;
    const char *end = text + strlen(text);
    auto [position, error] = std::from_chars(text, end, parsed);
    if (error != std::errc{} || position != end || parsed == 0 || parsed > UINT32_MAX)
        return 0;
    *value = (uint32_t)parsed;
    return 1;
}

// Converte o maxval PNM para 16 bits e rejeita zero ou valores fora do formato
static int parse_u16_nonzero(const char *text, uint16_t *value) {
    uint64_t parsed = 0;
    const char *end = text + strlen(text);
    auto [position, error] = std::from_chars(text, end, parsed);
    if (error != std::errc{} || position != end || parsed == 0 || parsed > UINT16_MAX)
        return 0;
    *value = (uint16_t)parsed;
    return 1;
}

// Mede o tamanho do ficheiro, saltando ao fim e voltando à posição original,
// sem interferir com a leitura ou escrita em curso (posição atual do stream)
int image_format_get_file_size(FILE *file, uint64_t *size) {
    off_t here = ftello(file);
    if (here < 0 || fseeko(file, 0, SEEK_END) != 0) return 0;
    off_t end = ftello(file);
    if (end < 0 || fseeko(file, here, SEEK_SET) != 0) return 0;
    *size = (uint64_t)end;
    return 1;
}


// Lê P5 (PGM) ou P6 (PPM), valida largura, altura e maxval e preserva o
// cabeçalho binário original para que a reconstrução fique byte a byte igual
int image_format_parse_pnm(FILE *input, ImageInfo *info) {
    char token[64];
    if (!pnm_token(input, &info->prefix, token, sizeof(token))) return 0;
    if (strcmp(token, "P5") == 0) {
        info->format = FMT_PGM;
        info->channels = 1;
    } else if (strcmp(token, "P6") == 0) {
        info->format = FMT_PPM;
        info->channels = 3;
    } else {
        return 0;
    }
    if (!pnm_token(input, &info->prefix, token, sizeof(token)) ||
        !parse_u32(token, &info->width)) return 0;
    if (!pnm_token(input, &info->prefix, token, sizeof(token)) ||
        !parse_u32(token, &info->height)) return 0;
    if (!pnm_token(input, &info->prefix, token, sizeof(token)) ||
        !parse_u16_nonzero(token, &info->maxval)) return 0;

    info->bits = info->maxval > 255 ? 16 : 8;
    info->endian = 0; // A especificação PGM/PPM usa big-endian para 16 bpp
    return 1;
}

// Calcula pixels, samples e bytes totais depois de validar limites e canais
int image_format_finalize(ImageInfo *info) {
    if (!info->width || !info->height || !info->channels ||
        (info->channels != 1 && info->channels != 3) ||
        (info->bits != 8 && info->bits != 16)) return 0;
    if (info->width > UINT32_MAX / info->channels) return 0;
    info->pixels = (uint64_t)info->width * info->height;
    if (info->pixels > UINT64_MAX / info->channels) return 0;
    info->samples = info->pixels * info->channels;
    uint64_t bytes_per_sample = info->bits / 8;
    if (info->samples > UINT64_MAX / bytes_per_sample) return 0;
    info->pixel_bytes = info->samples * bytes_per_sample;
    if (info->pixel_bytes > INT64_MAX) return 0;
    return 1;
}

// Lê um sample de 8 bits ou converte dois bytes conforme a endianess indicada
uint16_t image_format_load_sample(const uint8_t *bytes, unsigned sample_bytes,
                           unsigned endian) {
    if (sample_bytes == 1) return bytes[0];
    return endian == 0 ? (uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1])
                       : (uint16_t)(((uint16_t)bytes[1] << 8) | bytes[0]);
}

// Formata um sample para 8 ou 16 bits, preservando a endianess do formato
void image_format_store_sample(uint8_t *bytes, uint16_t sample, unsigned sample_bytes,
                         unsigned endian) {
    if (sample_bytes == 1) {
        bytes[0] = (uint8_t)sample;
    } else if (endian == 0) {
        bytes[0] = (uint8_t)(sample >> 8);
        bytes[1] = (uint8_t)sample;
    } else {
        bytes[0] = (uint8_t)sample;
        bytes[1] = (uint8_t)(sample >> 8);
    }
}

