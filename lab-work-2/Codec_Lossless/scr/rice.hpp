#ifndef IMG_RICE_H
#define IMG_RICE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Estado do leitor bit a bit, preservado entre símbolos do mesmo bloco
typedef struct {
    FILE *file;
    const uint8_t *memory;
    size_t memory_size;
    size_t memory_offset;
    uint8_t current;
    unsigned remaining;
    int failed;
} RiceReader;

#define RICE_CONTEXT_COUNT 365u
#define RICE_MAX_CHANNELS 3u

// Estado Golomb adaptativo por contexto espacial e componente
typedef struct {
    // n redimensiona a cada 64 símbolos; os limites do leitor mantêm a abaixo de 2^32
    uint32_t a;
    uint8_t n;
    uint8_t k;
} RiceContextState;

typedef struct {
    RiceContextState contexts[RICE_MAX_CHANNELS][RICE_CONTEXT_COUNT];
    uint32_t channels;
} AdaptiveRiceModel;

// Escritor bit a bit para testar e guardar o candidato adaptativo em memória
typedef struct {
    uint8_t *bytes;
    size_t capacity;
    size_t size;
    uint64_t accumulator;
    unsigned pending;
    int failed;
} RiceAdaptiveStream;

// Escreve símbolos com um parâmetro k comum e alinha o fim do bloco a bytes
int rice_write_block(FILE *file, const uint32_t *symbols, size_t count,
                     unsigned parameter);
// Codifica sequências de resíduos zero no formato atual do contentor
int rice_write_run_block(FILE *file, const uint32_t *symbols, size_t count,
                         unsigned parameter);
// Para os modos Rice fixo e corridas, o leitor obtém os bits à medida que precisa deles (leitura incremental),
// poupando memória temporária
void rice_reader_init(RiceReader *reader, FILE *file);
void rice_reader_init_memory(RiceReader *reader, const uint8_t *data, size_t size);
int rice_read_symbol(RiceReader *reader, unsigned parameter, uint32_t *value);
int rice_read_run_length(RiceReader *reader, uint32_t *run_length);
void rice_reader_align(RiceReader *reader);

// Inicializa o modelo adaptativo partilhado pelos blocos do contentor
void rice_adaptive_init(AdaptiveRiceModel *model, unsigned channels,
                        uint32_t initial_a);
void rice_adaptive_stream_init(RiceAdaptiveStream *stream, uint8_t *bytes,
                               size_t capacity);
// Codifica um símbolo e atualiza o modelo candidato em simultâneo
int rice_adaptive_stream_symbol(RiceAdaptiveStream *stream,
                                AdaptiveRiceModel *model, unsigned channel,
                                int16_t context, uint32_t symbol);
// Alinha o último byte; devolve zero se o candidato exceder a capacidade
int rice_adaptive_stream_finish(RiceAdaptiveStream *stream);
int rice_adaptive_read_symbol(RiceReader *reader, AdaptiveRiceModel *model,
                              unsigned channel, int16_t context,
                              uint32_t *value);

#endif
