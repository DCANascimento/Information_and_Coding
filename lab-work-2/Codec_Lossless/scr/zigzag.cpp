// Converte erros com sinal (−3, +5) em números sempre positivos 
#include "zigzag.hpp"

// Mapeia resíduos positivos e negativos para inteiros sem sinal pequenos
uint32_t zigzag_encode(int32_t value) {
    return value >= 0 ? (uint32_t)value * 2u
                      : (uint32_t)(-(int64_t)value * 2 - 1);
}

// Inverte exatamente o mapeamento usado antes da codificação Rice
int32_t zigzag_decode(uint32_t value) {
    return (value & 1u) ? -(int32_t)((value + 1u) >> 1)
                        : (int32_t)(value >> 1);
}


