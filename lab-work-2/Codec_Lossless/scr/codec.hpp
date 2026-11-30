#ifndef IMG_CODEC_H
#define IMG_CODEC_H

#include "image_format.hpp"

// Estados possíveis da tentativa de compressão, usados pela interface CLI
#define CODEC_ENCODE_ERROR 0
#define CODEC_ENCODE_OK 1
#define CODEC_ENCODE_NOT_SMALLER 2

void codec_fail(const char *message);
// Codifica uma imagem já aberta e devolve erro, sucesso ou ausência de redução
int codec_encode_image(FILE *input, FILE *output, ImageInfo *info,
                       uint64_t original_size);
// Reconstrói a imagem original e valida o checksum do contentor
int codec_decode_image(FILE *input, FILE *output);

#endif
