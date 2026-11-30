// Faz a adivinha MED, calcula o contexto (o «tipo de zona» da imagem) e faz a transformação de cor do PPM 
#include "predictor.hpp"

// Preditor MED: escolhe uma vizinhança coerente com as arestas locais
int32_t predictor_med(int32_t left, int32_t above, int32_t upper_left) {
    int32_t low = left < above ? left : above;
    int32_t high = left > above ? left : above;
    if (upper_left >= high) return low;
    if (upper_left <= low) return high;
    return left + above - upper_left;
}

static int quantize_gradient(int32_t gradient, uint32_t t1, uint32_t t2,
                             uint32_t t3) {
    int sign = (gradient > 0) - (gradient < 0);
    uint32_t magnitude = (uint32_t)(gradient < 0 ? -gradient : gradient);
    unsigned level = (magnitude != 0u) + (magnitude >= t1) +
                     (magnitude >= t2) + (magnitude >= t3);
    return sign * (int)level;
}


 // Agrupa gradientes semelhantes em 365 contextos
 //  Gradientes com sinal invertido partilham estado e guardam um sinal para normalizar o resíduo

int16_t predictor_context(int32_t left, int32_t above, int32_t upper_left,
                          int32_t upper_right, uint32_t threshold1,
                          uint32_t threshold2, uint32_t threshold3) {
    int q1 = quantize_gradient(upper_right - above, threshold1, threshold2, threshold3);
    int q2 = quantize_gradient(above - upper_left, threshold1, threshold2, threshold3);
    int q3 = quantize_gradient(upper_left - left, threshold1, threshold2, threshold3);
    unsigned flat = (unsigned)((q1 + 4) * 81 + (q2 + 4) * 9 + (q3 + 4));
    unsigned canonical = flat <= 364u ? flat : 728u - flat;
    int sign = flat <= 364u ? 1 : -1;
    return (int16_t)(sign * (int)(canonical + 1u));
}


// Para PPM, aplica uma transformação de cor reversível: guarda G e as diferenças R-G e B-G
// Para PGM, o sample passa sem transformação
 
void predictor_transform_pixel(const uint16_t *source, unsigned channels,
                            int32_t *transformed) {
    if (channels == 1) {
        transformed[0] = source[0];
    } else {
        // Levantamento reversível: canal verde e diferenças R-G/B-G
        transformed[0] = source[1];
        transformed[1] = (int32_t)source[0] - source[1];
        transformed[2] = (int32_t)source[2] - source[1];
    }
}


