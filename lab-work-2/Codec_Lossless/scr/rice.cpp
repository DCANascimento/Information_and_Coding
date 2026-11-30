// Escreve e lê números como sequências de bits muito curtas, com vários métodos 
#include "rice.hpp"

#include <string.h>

// Escritor em buffer: agrupa bytes para reduzir chamadas de escrita ao disco
typedef struct {
    FILE *file;
    uint8_t buffer[65536];
    size_t used;
    uint64_t accumulator;
    unsigned pending;
    int failed;
} RiceWriter;

// Mantém a rotina de flush local ao módulo Rice e deteta escritas incompletas
static int rice_checked_write(const void *data, size_t size, FILE *file) {
    return size == 0 || fwrite(data, 1, size, file) == size;
}

// Escreve os bytes acumulados e prepara o buffer para o próximo grupo
static int writer_flush_bytes(RiceWriter *writer) {
    if (writer->used == 0) return 1;
    if (!rice_checked_write(writer->buffer, writer->used, writer->file)) {
        writer->failed = 1;
        return 0;
    }
    writer->used = 0;
    return 1;
}

// Acrescenta um byte ao buffer e faz flush apenas quando este fica cheio
static int writer_byte(RiceWriter *writer, uint8_t value) {
    writer->buffer[writer->used++] = value;
    if (writer->used == sizeof(writer->buffer)) return writer_flush_bytes(writer);
    return 1;
}

// Acrescenta n bits mais significativos primeiro ao fluxo de bits pendente
static void writer_bits(RiceWriter *writer, uint32_t value, unsigned n) {
    if (!n || writer->failed) return;
    writer->accumulator = (writer->accumulator << n) | value;
    writer->pending += n;
    while (writer->pending >= 8) {
        unsigned extra = writer->pending - 8;
        uint8_t out = (uint8_t)(writer->accumulator >> extra);
        writer_byte(writer, out);
        writer->pending -= 8;
        writer->accumulator &= writer->pending
            ? (UINT64_C(1) << writer->pending) - 1u : 0;
    }
}

// Emite zeros em blocos inteiros, acelerando o prefixo unário de Rice
static void writer_zeroes(RiceWriter *writer, uint32_t count) {
    if (writer->failed) return;
    if (writer->pending) {
        unsigned take = 8 - writer->pending;
        if (take > count) take = count;
        writer->accumulator <<= take;
        writer->pending += take;
        count -= take;
        if (writer->pending == 8) {
            writer_byte(writer, writer->accumulator);
            writer->accumulator = 0;
            writer->pending = 0;
        }
    }
    while (count >= 8 && !writer->failed) {
        size_t free_bytes = sizeof(writer->buffer) - writer->used;
        if (free_bytes == 0) {
            writer_flush_bytes(writer);
            free_bytes = sizeof(writer->buffer);
        }
        size_t zeros = count / 8;
        if (zeros > free_bytes) zeros = free_bytes;
        memset(writer->buffer + writer->used, 0, zeros);
        writer->used += zeros;
        count -= (uint32_t)(zeros * 8);
    }
    if (count) {
        writer->accumulator <<= count;
        writer->pending = count;
    }
}

// Um código Rice é quociente unário, terminador 1 e resto binário de k bits
static void writer_rice(RiceWriter *writer, uint32_t value, unsigned k) {
    uint32_t quotient = value >> k;
    uint32_t terminator_and_remainder = (UINT32_C(1) << k) |
        (value & ((UINT32_C(1) << k) - 1u));
    if (quotient + k + 1u <= 32u) {
        writer_bits(writer, terminator_and_remainder, quotient + k + 1u);
    } else {
        writer_zeroes(writer, quotient);
        writer_bits(writer, terminator_and_remainder, k + 1u);
    }
}

static unsigned floor_log2_u32(uint32_t value) {
    unsigned result = 0;
    while (value >>= 1) ++result;
    return result;
}

// Exp-Golomb de ordem zero para representar o comprimento de uma corrida
static void writer_run_length(RiceWriter *writer, uint32_t run_length) {
    uint32_t value = run_length + 1u;
    unsigned bits = floor_log2_u32(value) + 1u;
    writer_zeroes(writer, bits - 1u);
    writer_bits(writer, value, bits);
}

// Alinha o último símbolo do bloco a um byte e descarrega o buffer final
static int writer_finish_block(RiceWriter *writer) {
    if (writer->pending) {
        uint8_t padded = (uint8_t)(writer->accumulator << (8 - writer->pending));
        if (!writer_byte(writer, padded)) return 0;
        writer->accumulator = 0;
        writer->pending = 0;
    }
    return writer_flush_bytes(writer) && !writer->failed;
}

// Lê o byte seguinte apenas quando o atual já foi consumido
static int reader_load_byte(RiceReader *reader) {
    if (reader->failed) return 0;
    int ch;
    if (reader->memory) {
        ch = reader->memory_offset < reader->memory_size
            ? reader->memory[reader->memory_offset++] : EOF;
    } else {
        ch = fgetc(reader->file);
    }
    if (ch == EOF) {
        reader->failed = 1;
        return 0;
    }
    reader->current = (uint8_t)ch;
    reader->remaining = 8;
    return 1;
}

// Extrai n bits do fluxo mantendo o estado entre leituras consecutivas
static int reader_bits(RiceReader *reader, unsigned n, uint32_t *value) {
    uint32_t result = 0;
    while (n) {
        if (!reader->remaining && !reader_load_byte(reader)) return 0;
        unsigned take = n < reader->remaining ? n : reader->remaining;
        unsigned shift = reader->remaining - take;
        uint32_t mask = (UINT32_C(1) << take) - 1u;
        result = (result << take) | ((reader->current >> shift) & mask);
        reader->remaining -= take;
        n -= take;
    }
    *value = result;
    return 1;
}

// Decodifica prefixo unário e resto; os limites protegem contra fluxos inválidos
static int reader_rice(RiceReader *reader, unsigned k, uint32_t *value) {
    uint32_t quotient = 0;
    for (;;) {
        if (!reader->remaining && !reader_load_byte(reader)) return 0;
        // Os bits ainda não lidos ocupam os remaining bits menos significativos
        uint8_t available = (uint8_t)(reader->current << (8 - reader->remaining));
        if (!available) {
            quotient += reader->remaining;
            reader->remaining = 0;
            if (quotient > 1000000u) return 0;
            continue;
        }
        unsigned zeroes = (unsigned)__builtin_clz((unsigned)available) - 24u;
        quotient += zeroes;
        reader->remaining -= zeroes + 1u; // Consome os zeros e o terminador 1
        break;
    }
    uint32_t remainder = 0;
    if (k && !reader_bits(reader, k, &remainder)) return 0;
    if (quotient > (UINT32_MAX >> k)) return 0;
    *value = (quotient << k) | remainder;
    return *value <= 1000000u;
}

static int reader_run_length(RiceReader *reader, uint32_t *run_length) {
    unsigned leading_zeroes = 0;
    uint32_t bit;
    do {
        if (!reader_bits(reader, 1, &bit)) return 0;
        if (bit == 0 && ++leading_zeroes > 31) return 0;
    } while (bit == 0);
    uint32_t remainder = 0;
    if (leading_zeroes && !reader_bits(reader, leading_zeroes, &remainder)) return 0;
    uint32_t value = (UINT32_C(1) << leading_zeroes) | remainder;
    *run_length = value - 1u;
    return 1;
}

static unsigned adaptive_parameter(uint32_t a, uint32_t n) {
    unsigned k = 0;
    while (k < 31 && ((uint64_t)n << k) < a) ++k;
    return k;
}

static unsigned adaptive_context_index(int16_t context) {
    return (unsigned)(context < 0 ? -context : context) - 1u;
}

static int adaptive_stream_byte(RiceAdaptiveStream *stream, uint8_t value) {
    if (stream->failed || stream->size == stream->capacity) {
        stream->failed = 1;
        return 0;
    }
    stream->bytes[stream->size++] = value;
    return 1;
}

static int adaptive_stream_bits(RiceAdaptiveStream *stream, uint32_t value,
                                unsigned count) {
    if (!count || stream->failed) return !stream->failed;
    stream->accumulator = (stream->accumulator << count) | value;
    stream->pending += count;
    while (stream->pending >= 8) {
        unsigned extra = stream->pending - 8;
        uint8_t byte = (uint8_t)(stream->accumulator >> extra);
        if (!adaptive_stream_byte(stream, byte)) return 0;
        stream->pending -= 8;
        stream->accumulator = stream->pending
            ? stream->accumulator & ((UINT64_C(1) << stream->pending) - 1u) : 0;
    }
    return 1;
}

static int adaptive_stream_zeroes(RiceAdaptiveStream *stream, uint32_t count) {
    if (stream->failed) return 0;
    if (stream->pending) {
        unsigned take = 8u - stream->pending;
        if (take > count) take = count;
        stream->accumulator <<= take;
        stream->pending += take;
        count -= take;
        if (stream->pending == 8) {
            if (!adaptive_stream_byte(stream, (uint8_t)stream->accumulator)) return 0;
            stream->accumulator = 0;
            stream->pending = 0;
        }
    }
    while (count >= 8) {
        size_t bytes = count / 8u;
        size_t available = stream->capacity - stream->size;
        if (bytes > available) bytes = available;
        if (bytes) {
            memset(stream->bytes + stream->size, 0, bytes);
            stream->size += bytes;
            count -= (uint32_t)(bytes * 8u);
        }
        if (bytes == 0 || count >= 8) {
            stream->failed = 1;
            return 0;
        }
    }
    if (count) {
        stream->accumulator <<= count;
        stream->pending = count;
    }
    return 1;
}

static void adaptive_update(RiceContextState *state, uint32_t symbol) {
    unsigned k = state->k;
    uint32_t magnitude = symbol / 2u + (symbol & 1u);
    state->a += magnitude;
    if (state->n == 64) {
        state->a = (state->a + 1u) >> 1;
        state->n = 32;
    } else {
        ++state->n;
    }
    while (k < 31 && ((uint64_t)state->n << k) < state->a) ++k;
    while (k > 0 && ((uint64_t)state->n << (k - 1u)) >= state->a) --k;
    state->k = (uint8_t)k;
}


// Codifica todos os símbolos do bloco e completa o byte de alinhamento final
int rice_write_block(FILE *file, const uint32_t *symbols, size_t count,
                     unsigned parameter) {
    RiceWriter writer{};
    writer.file = file;
    for (size_t i = 0; i < count; ++i) writer_rice(&writer, symbols[i], parameter);
    return writer_finish_block(&writer);
}

int rice_write_run_block(FILE *file, const uint32_t *symbols, size_t count,
                         unsigned parameter) {
    if (!file || !symbols || parameter > 31) return 0;
    RiceWriter writer{};
    writer.file = file;
    size_t index = 0;
    while (index < count) {
        size_t run = 0;
        while (index + run < count && symbols[index + run] == 0) ++run;
        writer_run_length(&writer, (uint32_t)run);
        index += run;
        if (index < count) writer_rice(&writer, symbols[index++], parameter);
    }
    return writer_finish_block(&writer);
}

// Inicializa o estado bit a bit usado para descodificar um bloco Rice
void rice_reader_init(RiceReader *reader, FILE *file) {
    reader->file = file;
    reader->memory = nullptr;
    reader->memory_size = 0;
    reader->memory_offset = 0;
    reader->current = 0;
    reader->remaining = 0;
    reader->failed = 0;
}

void rice_reader_init_memory(RiceReader *reader, const uint8_t *data, size_t size) {
    reader->file = nullptr;
    reader->memory = data;
    reader->memory_size = size;
    reader->memory_offset = 0;
    reader->current = 0;
    reader->remaining = 0;
    reader->failed = 0;
}

// Descobre o próximo símbolo Rice com o parâmetro k guardado no bloco
int rice_read_symbol(RiceReader *reader, unsigned parameter, uint32_t *value) {
    return reader_rice(reader, parameter, value);
}

int rice_read_run_length(RiceReader *reader, uint32_t *run_length) {
    if (!reader || !run_length) return 0;
    return reader_run_length(reader, run_length);
}

// Ignora os bits de padding que completaram o último byte do bloco
void rice_reader_align(RiceReader *reader) {
    reader->remaining = 0;
}

void rice_adaptive_init(AdaptiveRiceModel *model, unsigned channels,
                        uint32_t initial_a) {
    if (!model) return;
    if (channels > RICE_MAX_CHANNELS) channels = RICE_MAX_CHANNELS;
    model->channels = channels;
    if (initial_a < 2) initial_a = 2;
    for (unsigned c = 0; c < channels; ++c) {
        for (unsigned i = 0; i < RICE_CONTEXT_COUNT; ++i) {
            model->contexts[c][i].a = initial_a;
            model->contexts[c][i].n = 1;
            model->contexts[c][i].k = (uint8_t)adaptive_parameter(initial_a, 1);
        }
    }
}

void rice_adaptive_stream_init(RiceAdaptiveStream *stream, uint8_t *bytes,
                               size_t capacity) {
    stream->bytes = bytes;
    stream->capacity = capacity;
    stream->size = 0;
    stream->accumulator = 0;
    stream->pending = 0;
    stream->failed = 0;
}

int rice_adaptive_stream_symbol(RiceAdaptiveStream *stream,
                                AdaptiveRiceModel *model, unsigned channel,
                                int16_t context, uint32_t symbol) {
    if (stream->failed) return 0;
    unsigned slot = adaptive_context_index(context);
    RiceContextState *state = &model->contexts[channel][slot];
    unsigned k = state->k;
    uint32_t quotient = symbol >> k;
    uint32_t terminator_and_remainder = (UINT32_C(1) << k) |
        (symbol & ((UINT32_C(1) << k) - 1u));
    if (quotient + k + 1u <= 32u) {
        if (!adaptive_stream_bits(stream, terminator_and_remainder,
                                  quotient + k + 1u)) return 0;
    } else {
        if (!adaptive_stream_zeroes(stream, quotient) ||
            !adaptive_stream_bits(stream, terminator_and_remainder, k + 1u)) return 0;
    }
    adaptive_update(state, symbol);
    return 1;
}

int rice_adaptive_stream_finish(RiceAdaptiveStream *stream) {
    if (stream->failed) return 0;
    if (stream->pending) {
        uint8_t padded = (uint8_t)(stream->accumulator << (8u - stream->pending));
        if (!adaptive_stream_byte(stream, padded)) return 0;
        stream->accumulator = 0;
        stream->pending = 0;
    }
    return !stream->failed;
}

int rice_adaptive_read_symbol(RiceReader *reader, AdaptiveRiceModel *model,
                              unsigned channel, int16_t context,
                              uint32_t *value) {
    if (!reader || !value) return 0;
    unsigned slot = adaptive_context_index(context);
    RiceContextState *state = &model->contexts[channel][slot];
    unsigned k = state->k;
    if (!reader_rice(reader, k, value)) return 0;
    adaptive_update(state, *value);
    return 1;
}
