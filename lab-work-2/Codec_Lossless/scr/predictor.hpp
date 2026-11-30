#ifndef IMG_PREDICTOR_H
#define IMG_PREDICTOR_H

#include <stdint.h>

// MED usa os vizinhos esquerda, acima e diagonal superior esquerda
int32_t predictor_med(int32_t left, int32_t above, int32_t upper_left);
// Contexto de gradientes: sinal e índice 1..365 para o modelo adaptativo
int16_t predictor_context(int32_t left, int32_t above, int32_t upper_left,
                          int32_t upper_right, uint32_t threshold1,
                          uint32_t threshold2, uint32_t threshold3);
// Transforma cada pixel; a inversa da transformação é aplicada no decoder
void predictor_transform_pixel(const uint16_t *source, unsigned channels,
                               int32_t *transformed);

#endif
