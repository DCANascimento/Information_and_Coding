#ifndef IMG_ZIGZAG_H
#define IMG_ZIGZAG_H

#include <stdint.h>

// Converte erro assinado numa representação sem sinal favorável a Rice
uint32_t zigzag_encode(int32_t value);
// Recupera o erro assinado produzido pelo preditor
int32_t zigzag_decode(uint32_t value);

#endif
