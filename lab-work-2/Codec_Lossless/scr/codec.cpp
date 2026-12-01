// usa MED por componente, classifica gradientes em 365 contextos 
// e escolhe entre Rice fixo, Golomb adaptativo, corridas zero e modo literal

//Cada bloco escolhe a representação codificada mais pequena ou guarda os
//pixels literalmente; o contentor final só é mantido se reduzir a imagem

#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L

#include "codec.hpp"
#include "image_format.hpp"
#include "predictor.hpp"
#include "rice.hpp"
#include "zigzag.hpp"

#include <errno.h>
#include <bit>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <new>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>
#if defined(__x86_64__) && defined(__SSE4_2__)
#include <nmmintrin.h>
#endif

using namespace std;

#define BLOCK_PIXELS 4096u
#define MAX_CHANNELS 3u
#define MAX_CHANNEL_BYTES (BLOCK_PIXELS * 2u + 64u)
#define CODED_MODE 0u

static const uint8_t file_magic[8] = {'I','C','L','C','\r','\n',0,0};

static int checked_write(const void *data, size_t size, FILE *file) {
    return size == 0 || fwrite(data, 1, size, file) == size;
}

static int checked_read(void *data, size_t size, FILE *file) {
    return size == 0 || fread(data, 1, size, file) == size;
}

// Escreve os números do contentor numa ordem de bytes fixa, em little-endian, para qualquer computador os ler igual
static int write_u16(FILE *file, uint16_t value) {
    uint8_t b[2] = {(uint8_t)value, (uint8_t)(value >> 8)};
    return checked_write(b, sizeof(b), file);
}

static int write_u32(FILE *file, uint32_t value) {
    uint8_t b[4] = {(uint8_t)value, (uint8_t)(value >> 8),
                    (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    return checked_write(b, sizeof(b), file);
}

static int write_u64(FILE *file, uint64_t value) {
    uint8_t b[8];
    for (unsigned i = 0; i < 8; ++i) b[i] = (uint8_t)(value >> (8 * i));
    return checked_write(b, sizeof(b), file);
}

static int read_u16(FILE *file, uint16_t *value) {
    uint8_t b[2];
    if (!checked_read(b, sizeof(b), file)) return 0;
    *value = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
    return 1;
}

static int read_u32(FILE *file, uint32_t *value) {
    uint8_t b[4];
    if (!checked_read(b, sizeof(b), file)) return 0;
    *value = (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
             ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return 1;
}

static int read_u64(FILE *file, uint64_t *value) {
    uint8_t b[8];
    if (!checked_read(b, sizeof(b), file)) return 0;
    *value = 0;
    for (unsigned i = 0; i < 8; ++i) *value |= (uint64_t)b[i] << (8 * i);
    return 1;
}

// CRC32C: número calculado a partir dos bytes do ficheiro
// O descodificador recalcula-o e compara, detetando alterações ou dados em falta
static uint32_t crc32c_update(uint32_t checksum, const uint8_t *data, size_t size) {
    uint32_t crc = ~checksum;
#if defined(__x86_64__) && defined(__SSE4_2__)
    while (size >= sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, data, sizeof(word));
        crc = (uint32_t)_mm_crc32_u64(crc, word);
        data += sizeof(word);
        size -= sizeof(word);
    }
    while (size--) crc = _mm_crc32_u8(crc, *data++);
#else
    while (size--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit) {
            uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (UINT32_C(0x82f63b78) & mask);
        }
    }
#endif
    return ~crc;
}

static uint32_t crc32c_bytes(const uint8_t *data, size_t size) {
    return crc32c_update(0, data, size);
}

static void copy_adaptive_model(AdaptiveRiceModel *destination,
                                const AdaptiveRiceModel *source,
                                unsigned channels) {
    destination->channels = source->channels;
    memcpy(destination->contexts, source->contexts,
           (size_t)channels * RICE_CONTEXT_COUNT * sizeof(RiceContextState));
}

struct BlockCodingCosts {
    uint64_t fixed_rice[32];
    uint64_t zero_runs[32];
};

struct BlockCostAccumulator {
    uint64_t bit_counts[32]{};
    uint64_t nonzero_count = 0;
    uint64_t run_header_bits = 0;
    uint64_t zero_run = 0;
};

static unsigned floor_log2_u32(uint32_t value) {
    unsigned result = 0;
    while (value >>= 1) ++result;
    return result;
}

// Mede os 32 parâmetros Rice numa passagem
//  As somas dos quocientes são reconstruídas a partir das frequências dos bits, evitando 32 scans/bloco

static void accumulate_fixed_symbol(BlockCostAccumulator *accumulator,
                                    uint32_t value) {
    if (value == 0) return;
    ++accumulator->nonzero_count;
    for (uint32_t bits = value; bits; bits &= bits - 1u) {
        unsigned bit = std::countr_zero(bits);
        ++accumulator->bit_counts[bit];
    }
}

static void accumulate_run_symbol(BlockCostAccumulator *accumulator,
                                  uint32_t value) {
    if (value == 0) {
        ++accumulator->zero_run;
        return;
    }
    accumulator->run_header_bits +=
        2u * floor_log2_u32((uint32_t)accumulator->zero_run + 1u) + 1u;
    accumulator->zero_run = 0;
}

static void finish_block_costs(const BlockCostAccumulator *accumulator,
                               size_t count, BlockCodingCosts *costs) {
    uint64_t run_header_bits = accumulator->run_header_bits;
    if (accumulator->zero_run) {
        run_header_bits +=
            2u * floor_log2_u32((uint32_t)accumulator->zero_run + 1u) + 1u;
    }
    uint64_t quotient_sum = 0;
    for (int k = 31; k >= 0; --k) {
        quotient_sum = accumulator->bit_counts[k] + 2u * quotient_sum;
        costs->fixed_rice[k] = quotient_sum + (uint64_t)count * (k + 1u);
        costs->zero_runs[k] = run_header_bits + quotient_sum +
                              accumulator->nonzero_count * (k + 1u);
    }
}

static unsigned best_cost_parameter(const uint64_t *costs, uint64_t *best_cost) {
    unsigned best_k = 0;
    *best_cost = UINT64_MAX;
    for (unsigned k = 0; k <= 31; ++k) {
        if (costs[k] < *best_cost) {
            *best_cost = costs[k];
            best_k = k;
        }
    }
    return best_k;
}

// Cabeçalho fixo: 40 bytes; o campo CRC32C ocupa 64 bits, sobrando 32 bytes
static int write_header(FILE *output, unsigned mode, const ImageInfo *info,
                        uint32_t prefix_len, uint64_t checksum,
                        off_t *checksum_offset) {
    if (!checked_write(file_magic, sizeof(file_magic), output)) return 0;
    uint8_t fields[6] = {(uint8_t)mode, info->format, info->channels,
                         info->bits, info->endian, 0};
    if (!checked_write(fields, sizeof(fields), output) ||
        !write_u16(output, info->maxval) || !write_u32(output, info->width) ||
        !write_u32(output, info->height) || !write_u32(output, BLOCK_PIXELS) ||
        !write_u32(output, prefix_len)) return 0;
    if (checksum_offset) *checksum_offset = ftello(output);
    return *checksum_offset >= 0 && write_u64(output, checksum);
}

static int write_original_sample(uint8_t *output, size_t *offset, uint16_t sample,
                                 const ImageInfo *info) {
    image_format_store_sample(output + *offset, sample, info->bits / 8, info->endian);
    *offset += info->bits / 8;
    return 1;
}

// Uma linha anterior e a linha atual bastam para a predição
static int allocate_rows(const ImageInfo *info, vector<int32_t> &previous,
                         vector<int32_t> &current) {
    size_t row_samples = (size_t)info->width * info->channels;
    if (row_samples > SIZE_MAX / sizeof(int32_t)) return 0;
    try {
        previous.assign(row_samples, 0);
        current.assign(row_samples, 0);
    } catch (const std::bad_alloc &) {
        return 0;
    }
    return 1;
}

struct ComponentRows {
    vector<int32_t> storage[2];
    int32_t *previous = nullptr;
    int32_t *current = nullptr;
};

static int allocate_component_rows(uint32_t width, ComponentRows *rows) {
    try {
        rows->storage[0].assign(width, 0);
        rows->storage[1].assign(width, 0);
    } catch (const bad_alloc &) {
        return 0;
    }
    rows->previous = rows->storage[0].data();
    rows->current = rows->storage[1].data();
    return 1;
}

// Cada componente PPM transformado possui um estado de predição causal independente 
static int encode_component_block(const ImageInfo *info, const uint8_t *raw_bytes,
                                  size_t sample_bytes, uint32_t count,
                                  uint32_t start_x, uint32_t start_y,
                                  unsigned component, ComponentRows *rows,
                                  uint32_t threshold1, uint32_t threshold2,
                                  uint32_t threshold3, uint32_t *symbols,
                                  RiceAdaptiveStream *adaptive_stream,
                                  AdaptiveRiceModel *adaptive_model,
                                  BlockCostAccumulator *costs) {
    uint32_t x = start_x, y = start_y;
    for (uint32_t local = 0; local < count; ++local) {
        if (x == 0 && y > 0) {
            int32_t *old_previous = rows->previous;
            rows->previous = rows->current;
            rows->current = old_previous;
        }

        size_t pixel_sample = (size_t)local * info->channels;
        int32_t value;
        if (info->channels == 1) {
            uint16_t sample = image_format_load_sample(
                raw_bytes + pixel_sample * sample_bytes, sample_bytes, info->endian);
            if (sample > info->maxval) return 0;
            value = sample;
        } else {
            uint16_t green = image_format_load_sample(
                raw_bytes + (pixel_sample + 1u) * sample_bytes,
                sample_bytes, info->endian);
            if (green > info->maxval) return 0;
            if (component == 0) {
                value = green;
            } else {
                size_t source_index = pixel_sample + (component == 1 ? 0u : 2u);
                uint16_t source = image_format_load_sample(
                    raw_bytes + source_index * sample_bytes, sample_bytes, info->endian);
                if (source > info->maxval) return 0;
                value = (int32_t)source - green;
            }
        }

        int32_t left = x ? rows->current[x - 1u] : 0;
        int32_t above = y ? rows->previous[x] : 0;
        int32_t upper_left = x && y ? rows->previous[x - 1u] : 0;
        int32_t upper_right = y && x + 1u < info->width
            ? rows->previous[x + 1u] : above;
        int32_t prediction = predictor_med(left, above, upper_left);
        int16_t context = predictor_context(left, above, upper_left, upper_right,
                                            threshold1, threshold2, threshold3);
        int32_t residual = value - prediction;
        size_t index = (size_t)local * info->channels + component;
        symbols[index] = zigzag_encode(residual);
        accumulate_fixed_symbol(costs, symbols[index]);
        if (!adaptive_stream->failed)
            rice_adaptive_stream_symbol(adaptive_stream, adaptive_model, component,
                                       context,
                                       zigzag_encode((context < 0 ? -1 : 1) * residual));
        rows->current[x] = value;

        if (++x == info->width) {
            x = 0;
            ++y;
        }
    }
    return 1;
}

struct ComponentEncodeJob {
    const ImageInfo *info;
    const uint8_t *raw_bytes;
    size_t sample_bytes;
    uint32_t count;
    uint32_t start_x;
    uint32_t start_y;
    ComponentRows *rows;
    uint32_t threshold1, threshold2, threshold3;
    uint32_t *symbols;
    RiceAdaptiveStream *adaptive_streams;
    AdaptiveRiceModel *adaptive_model;
    BlockCostAccumulator *costs;
    int *component_ok;
};

// Reutiliza dois workers para cada bloco, em vez de criar threads por bloco
class PpmEncoderWorkers {
public:
    bool start() {
        try {
            red_ = std::thread(&PpmEncoderWorkers::worker_loop, this, 1u);
            blue_ = std::thread(&PpmEncoderWorkers::worker_loop, this, 2u);
        } catch (const std::system_error &) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stopping_ = true;
            }
            work_ready_.notify_all();
            if (red_.joinable()) red_.join();
            if (blue_.joinable()) blue_.join();
            return false;
        }
        return true;
    }

    ~PpmEncoderWorkers() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }
        work_ready_.notify_all();
        if (red_.joinable()) red_.join();
        if (blue_.joinable()) blue_.join();
    }

    bool run(const ComponentEncodeJob &job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            job_ = job;
            remaining_ = 2;
            ++generation_;
        }
        work_ready_.notify_all();
        job.component_ok[0] = encode_component_block(
            job.info, job.raw_bytes, job.sample_bytes, job.count, job.start_x,
            job.start_y, 0, &job.rows[0], job.threshold1, job.threshold2,
        job.threshold3, job.symbols, &job.adaptive_streams[0],
        job.adaptive_model, &job.costs[0]);
        std::unique_lock<std::mutex> lock(mutex_);
        work_done_.wait(lock, [&] { return remaining_ == 0; });
        return job.component_ok[0] && job.component_ok[1] && job.component_ok[2];
    }

private:
    void worker_loop(unsigned component) {
        uint64_t seen_generation = 0;
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            work_ready_.wait(lock, [&] {
                return stopping_ || generation_ != seen_generation;
            });
            if (stopping_) return;
            seen_generation = generation_;
            ComponentEncodeJob job = job_;
            lock.unlock();
            job.component_ok[component] = encode_component_block(
                job.info, job.raw_bytes, job.sample_bytes, job.count,
                job.start_x, job.start_y, component, &job.rows[component],
                job.threshold1, job.threshold2, job.threshold3, job.symbols,
                &job.adaptive_streams[component], job.adaptive_model,
                &job.costs[component]);
            lock.lock();
            if (--remaining_ == 0) work_done_.notify_one();
        }
    }

    std::mutex mutex_;
    std::condition_variable work_ready_;
    std::condition_variable work_done_;
    std::thread red_;
    std::thread blue_;
    ComponentEncodeJob job_{};
    uint64_t generation_ = 0;
    unsigned remaining_ = 0;
    bool stopping_ = false;
};

static int decode_adaptive_component_block(
    const ImageInfo *info, RiceReader *reader, AdaptiveRiceModel *model,
    unsigned component, uint32_t count, uint32_t start_x, uint32_t start_y,
    int32_t *previous, int32_t *current, int32_t **final_previous,
    int32_t **final_current, uint32_t threshold1, uint32_t threshold2,
    uint32_t threshold3, int32_t *transformed) {
    uint32_t x = start_x, y = start_y;
    for (uint32_t local = 0; local < count; ++local) {
        if (x == 0 && y > 0) {
            int32_t *old_previous = previous;
            previous = current;
            current = old_previous;
        }
        size_t here = (size_t)x * info->channels + component;
        int32_t left = x ? current[here - info->channels] : 0;
        int32_t above = y ? previous[here] : 0;
        int32_t upper_left = x && y ? previous[here - info->channels] : 0;
        int32_t upper_right = y && x + 1u < info->width
            ? previous[here + info->channels] : above;
        int16_t context = predictor_context(left, above, upper_left, upper_right,
                                            threshold1, threshold2, threshold3);
        uint32_t mapped;
        if (!rice_adaptive_read_symbol(reader, model, component, context, &mapped)) {
            return 0;
        }
        int32_t prediction = predictor_med(left, above, upper_left);
        int32_t sign = context < 0 ? -1 : 1;
        int32_t value = prediction + sign * zigzag_decode(mapped);
        int32_t minimum = component == 0 ? 0 : -(int32_t)info->maxval;
        if (value < minimum || value > (int32_t)info->maxval) {
            return 0;
        }
        transformed[(size_t)local * info->channels + component] = value;
        current[here] = value;

        if (++x == info->width) {
            x = 0;
            ++y;
        }
    }
    rice_reader_align(reader);
    if (reader->memory_offset != reader->memory_size) {
        return 0;
    }
    *final_previous = previous;
    *final_current = current;
    return 1;
}

struct PpmDecodeJob {
    const ImageInfo *info;
    RiceReader *readers;
    AdaptiveRiceModel *model;
    uint32_t count, start_x, start_y;
    int32_t **previous;
    int32_t **current;
    int32_t **final_previous;
    int32_t **final_current;
    uint32_t threshold1, threshold2, threshold3;
    int32_t *transformed;
    int *component_ok;
};

// Mantém os workers do PPM vivos ao longo dos blocos adaptativos
class PpmDecoderWorkers {
public:
    bool start() {
        if (started_) return true;
        try {
            red_ = std::thread(&PpmDecoderWorkers::worker_loop, this, 1u);
            blue_ = std::thread(&PpmDecoderWorkers::worker_loop, this, 2u);
        } catch (const std::system_error &) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stopping_ = true;
            }
            work_ready_.notify_all();
            if (red_.joinable()) red_.join();
            if (blue_.joinable()) blue_.join();
            return false;
        }
        started_ = true;
        return true;
    }

    ~PpmDecoderWorkers() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }
        work_ready_.notify_all();
        if (red_.joinable()) red_.join();
        if (blue_.joinable()) blue_.join();
    }

    bool run(const PpmDecodeJob &job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            job_ = job;
            remaining_ = 2;
            ++generation_;
        }
        work_ready_.notify_all();
        job.component_ok[0] = decode_component(job, 0);
        std::unique_lock<std::mutex> lock(mutex_);
        work_done_.wait(lock, [&] { return remaining_ == 0; });
        return job.component_ok[0] && job.component_ok[1] && job.component_ok[2];
    }

private:
    static int decode_component(const PpmDecodeJob &job, unsigned component) {
        return decode_adaptive_component_block(
            job.info, &job.readers[component], job.model, component, job.count,
            job.start_x, job.start_y, job.previous[component],
            job.current[component], &job.final_previous[component],
            &job.final_current[component], job.threshold1, job.threshold2,
            job.threshold3, job.transformed);
    }

    void worker_loop(unsigned component) {
        uint64_t seen_generation = 0;
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            work_ready_.wait(lock, [&] {
                return stopping_ || generation_ != seen_generation;
            });
            if (stopping_) return;
            seen_generation = generation_;
            PpmDecodeJob job = job_;
            lock.unlock();
            job.component_ok[component] = decode_component(job, component);
            lock.lock();
            if (--remaining_ == 0) work_done_.notify_one();
        }
    }

    std::mutex mutex_;
    std::condition_variable work_ready_;
    std::condition_variable work_done_;
    std::thread red_;
    std::thread blue_;
    PpmDecodeJob job_{};
    uint64_t generation_ = 0;
    unsigned remaining_ = 0;
    bool started_ = false;
    bool stopping_ = false;
};

static int32_t predicted_value(const ImageInfo *info, int32_t *previous,
                               int32_t *current, uint32_t x, uint32_t y,
                               unsigned component) {
    size_t here = (size_t)x * info->channels + component;
    int32_t left = x ? current[here - info->channels] : 0;
    int32_t above = y ? previous[here] : 0;
    int32_t upper_left = (x && y) ? previous[here - info->channels] : 0;
    return predictor_med(left, above, upper_left);
}

static void context_thresholds(const ImageInfo *info, uint32_t *threshold1,
                               uint32_t *threshold2, uint32_t *threshold3) {
    uint32_t scale = ((uint32_t)info->maxval + 256u) / 256u;
    if (scale == 0) scale = 1;
    *threshold1 = 3u * scale;
    *threshold2 = 7u * scale;
    *threshold3 = 21u * scale;
}

static void rotate_rows_at_line_start(int32_t **previous, int32_t **current) {
    int32_t *old_previous = *previous;
    *previous = *current;
    *current = old_previous;
}

static int read_exact_or_error(FILE *input, uint8_t *buffer, size_t size) {
    if (checked_read(buffer, size, input)) return 1;
    codec_fail("ficheiro de imagem truncado durante a leitura dos pixels");
    return 0;
}

int codec_encode_image(FILE *input, FILE *output, ImageInfo *info,
                        uint64_t original_size) {
    // Valida as dimensões e confere se há bytes suficientes para todos os valores dos pixels das imagens (raster)
    if (!image_format_finalize(info)) {
        codec_fail("dimensões ou formato de imagem inválidos");
        return 0;
    }
    if (info->format == FMT_RAW) {
        if (info->pixel_bytes != original_size) {
            codec_fail("o tamanho do RAW não corresponde às dimensões e à profundidade indicadas");
            return 0;
        }
    } else if (original_size < info->prefix.size() + info->pixel_bytes) {
        codec_fail("o raster PGM/PPM está incompleto");
        return 0;
    }
    // Netpbm: família de formatos de imagem simples
    if (info->prefix.size() > UINT32_MAX) {
        codec_fail("cabeçalho Netpbm demasiado grande");
        return 0;
    }
    if (info->channels == 3 && info->bits == 16) {
        // PPM de 16 bits é suportado; cada canal segue a ordem BE definida no formato
        info->endian = 0;
    }

    // Cabeçalho do contentor e prefixo PGM/PPM são copiados sem qualquer alteração
    off_t checksum_offset = -1;
    if (!write_header(output, CODED_MODE, info, (uint32_t)info->prefix.size(),
                      0, &checksum_offset) ||
        !checked_write(info->prefix.data(), info->prefix.size(), output)) {
        codec_fail("não foi possível escrever o cabeçalho comprimido");
        return 0;
    }

    ComponentRows component_rows[MAX_CHANNELS];
    for (unsigned c = 0; c < info->channels; ++c) {
        if (!allocate_component_rows(info->width, &component_rows[c])) {
            codec_fail("memória insuficiente para as linhas de predição");
            return 0;
        }
    }
    uint32_t symbols[BLOCK_PIXELS * MAX_CHANNELS];
    uint8_t raw_bytes[BLOCK_PIXELS * MAX_CHANNELS * 2];
    uint8_t adaptive_payloads[MAX_CHANNELS][MAX_CHANNEL_BYTES];
    uint32_t checksum = crc32c_bytes(info->prefix.data(), info->prefix.size());
    uint64_t processed = 0;
    uint64_t suffix_len = 0;
    uint64_t compressed_size = 0;
    off_t suffix_length_offset = -1;
    off_t end = -1;
    uint32_t threshold1, threshold2, threshold3;
    context_thresholds(info, &threshold1, &threshold2, &threshold3);
    AdaptiveRiceModel adaptive_model;
    rice_adaptive_init(&adaptive_model, info->channels,
                       ((uint32_t)info->maxval + 32u) / 64u);
    PpmEncoderWorkers ppm_workers;
    if (info->channels == 3 && !ppm_workers.start()) {
        codec_fail("não foi possível iniciar as tarefas dos canais PPM");
        return 0;
    }

    // Cada bloco é transformado, estimado e escrito antes de ler o próximo
    while (processed < info->pixels) {
        uint32_t count = (uint32_t)((info->pixels - processed) > BLOCK_PIXELS
                                  ? BLOCK_PIXELS : info->pixels - processed);
        uint32_t x = (uint32_t)(processed % info->width);
        uint32_t y = (uint32_t)(processed / info->width);
        size_t nsamples = (size_t)count * info->channels;
        size_t nbytes = nsamples * (info->bits / 8);
        if (!read_exact_or_error(input, raw_bytes, nbytes)) goto encode_error;
        checksum = crc32c_update(checksum, raw_bytes, nbytes);

        size_t sample_bytes = info->bits / 8;
        AdaptiveRiceModel adaptive_trial;
        copy_adaptive_model(&adaptive_trial, &adaptive_model, info->channels);
        RiceAdaptiveStream adaptive_streams[MAX_CHANNELS];
        size_t channel_capacity = (size_t)count * sample_bytes + 64u;
        for (unsigned c = 0; c < info->channels; ++c) {
            rice_adaptive_stream_init(&adaptive_streams[c], adaptive_payloads[c],
                                     channel_capacity);
        }
        BlockCostAccumulator component_costs[MAX_CHANNELS];
        int component_ok[MAX_CHANNELS] = {0, 0, 0};
        if (info->channels == 3) {
            ComponentEncodeJob job{info, raw_bytes, sample_bytes, count, x, y,
                component_rows, threshold1, threshold2, threshold3, symbols,
                adaptive_streams, &adaptive_trial, component_costs, component_ok};
            if (!ppm_workers.run(job)) {
                codec_fail("pixel acima do maxval indicado no cabeçalho");
                goto encode_error;
            }
        } else {
            component_ok[0] = encode_component_block(
                info, raw_bytes, sample_bytes, count, x, y, 0,
                &component_rows[0], threshold1, threshold2, threshold3,
                symbols, &adaptive_streams[0], &adaptive_trial,
                &component_costs[0]);
        }
        for (unsigned c = 0; c < info->channels; ++c) {
            if (!component_ok[c]) {
                codec_fail("pixel acima do maxval indicado no cabeçalho");
                goto encode_error;
            }
        }

        BlockCostAccumulator cost_accumulator;
        for (unsigned c = 0; c < info->channels; ++c) {
            cost_accumulator.nonzero_count += component_costs[c].nonzero_count;
            for (unsigned bit = 0; bit < 32; ++bit)
                cost_accumulator.bit_counts[bit] += component_costs[c].bit_counts[bit];
        }
        for (size_t i = 0; i < nsamples; ++i) {
            accumulate_run_symbol(&cost_accumulator, symbols[i]);
        }
        // Rice fixo e corridas contam os bits a 1 em cada posição dos resíduos ZigZag 
        // para calcular de uma só vez o custo exato de cada parâmetro Rice k
        BlockCodingCosts costs;
        finish_block_costs(&cost_accumulator, nsamples, &costs);
        uint64_t rice_bits = 0, run_bits = 0;
        unsigned k = best_cost_parameter(costs.fixed_rice, &rice_bits);
        unsigned run_k = best_cost_parameter(costs.zero_runs, &run_bits);
        uint64_t rice_bytes = (rice_bits + 7) / 8 + 2;
        uint64_t run_bytes = (run_bits + 7) / 8 + 2;
        uint64_t adaptive_payload_size = 0;
        int adaptive_valid = 1;
        for (unsigned c = 0; c < info->channels; ++c) {
            if (!rice_adaptive_stream_finish(&adaptive_streams[c])) {
                adaptive_valid = 0;
                break;
            }
            adaptive_payload_size += adaptive_streams[c].size;
        }
        uint64_t adaptive_bytes = adaptive_valid
            ? adaptive_payload_size + 2u + 2u * info->channels : UINT64_MAX;
        if (run_bytes < nbytes && run_bytes < rice_bytes &&
            run_bytes <= adaptive_bytes) {
            if (fputc(3, output) == EOF || fputc((int)run_k, output) == EOF ||
                !rice_write_run_block(output, symbols, nsamples, run_k))
                goto encode_error;
        } else if (adaptive_bytes < nbytes && adaptive_bytes < rice_bytes &&
                   adaptive_bytes < run_bytes) {
            if (fputc(2, output) == EOF || fputc(0, output) == EOF) goto encode_error;
            for (unsigned c = 0; c < info->channels; ++c) {
                if (adaptive_streams[c].size > UINT16_MAX ||
                    !write_u16(output, (uint16_t)adaptive_streams[c].size))
                    goto encode_error;
            }
            for (unsigned c = 0; c < info->channels; ++c) {
                if (!checked_write(adaptive_payloads[c], adaptive_streams[c].size,
                                   output)) goto encode_error;
            }
            copy_adaptive_model(&adaptive_model, &adaptive_trial, info->channels);
        } else if (rice_bytes < nbytes) {
            if (fputc(0, output) == EOF || fputc((int)k, output) == EOF) goto encode_error;
            if (!rice_write_block(output, symbols, nsamples, k)) goto encode_error;
        } else {
            // O bloco literal mantém os bytes originais
            if (fputc(1, output) == EOF || fputc(0, output) == EOF ||
                !checked_write(raw_bytes, nbytes, output)) goto encode_error;
        }
        processed += count;
    }

    // Em RAW, bytes a mais são inválidos; 
    // Em PGM/PPM, os bytes após o raster são guardados como sufixo e devolvidos na descodificação
    suffix_length_offset = ftello(output);
    if (suffix_length_offset < 0 || !write_u64(output, 0)) goto encode_error;
    uint8_t tail[65536];
    for (;;) {
        size_t got = fread(tail, 1, sizeof(tail), input);
        if (got) {
            if (info->format == FMT_RAW || !checked_write(tail, got, output)) {
                codec_fail("dados extra no RAW ou erro ao escrever o sufixo Netpbm");
                goto encode_error;
            }
            checksum = crc32c_update(checksum, tail, got);
            suffix_len += got;
        }
        if (got < sizeof(tail)) {
            if (ferror(input)) goto encode_error;
            break;
        }
    }
    end = ftello(output);
    if (end < 0 || fseeko(output, suffix_length_offset, SEEK_SET) != 0 ||
        !write_u64(output, suffix_len) || fseeko(output, end, SEEK_SET) != 0 ||
        fseeko(output, checksum_offset, SEEK_SET) != 0 || !write_u64(output, checksum) ||
        fseeko(output, end, SEEK_SET) != 0 || fflush(output) != 0) goto encode_error;

    // Um contentor sem redução é recusado para nunca deixar uma saída maior
    if (!image_format_get_file_size(output, &compressed_size)) return CODEC_ENCODE_ERROR;
    if (compressed_size >= original_size) return CODEC_ENCODE_NOT_SMALLER;
    return CODEC_ENCODE_OK;

encode_error:
    if (!ferror(output)) codec_fail("falha ao codificar o ficheiro");
    return 0;
}

// Descobre e escreve a saída original
int codec_decode_image(FILE *input, FILE *output) {
    // Valida a assinatura e lê a descrição do formato de saída
    uint8_t magic[8], fields[6];
    uint16_t maxval;
    uint32_t width, height, block_pixels, prefix_len;
    uint64_t expected_crc_field;
    if (!checked_read(magic, sizeof(magic), input) ||
        memcmp(magic, file_magic, sizeof(magic)) != 0 ||
        !checked_read(fields, sizeof(fields), input) ||
        !read_u16(input, &maxval) || !read_u32(input, &width) ||
        !read_u32(input, &height) || !read_u32(input, &block_pixels) ||
        !read_u32(input, &prefix_len) || !read_u64(input, &expected_crc_field)) {
        codec_fail("contentor inválido ou truncado");
        return 0;
    }
    unsigned mode = fields[0];
    if (mode != CODED_MODE || !width || !height || !block_pixels ||
        (fields[2] != 1 && fields[2] != 3) ||
        (fields[3] != 8 && fields[3] != 16) || fields[1] > FMT_PPM ||
        block_pixels > BLOCK_PIXELS ||
        fields[4] > 1 || (fields[1] == FMT_RAW && prefix_len != 0) ||
        (expected_crc_field >> 32) != 0) {
        codec_fail("metadados do contentor inválidos");
        return 0;
    }

    ImageInfo info{};
    info.width = width;
    info.height = height;
    info.channels = fields[2];
    info.bits = fields[3];
    info.endian = fields[4];
    info.format = fields[1];
    info.maxval = maxval;
    if ((info.format == FMT_PGM && info.channels != 1) ||
        (info.format == FMT_PPM && info.channels != 3) || !image_format_finalize(&info)) {
        codec_fail("dimensões ou canais incompatíveis no contentor");
        return 0;
    }
    size_t sample_bytes = info.bits / 8;
    // O cabeçalho PNM original é escrito tal como estava, sem o reconstruir
    ByteVec prefix;
    if (prefix_len) {
        try {
            prefix.resize(prefix_len);
        } catch (const std::bad_alloc &) {
            codec_fail("cabeçalho Netpbm comprimido truncado");
            return 0;
        }
        if (!checked_read(prefix.data(), prefix.size(), input)) {
            codec_fail("cabeçalho Netpbm comprimido truncado");
            return 0;
        }
    }
    if (!checked_write(prefix.data(), prefix.size(), output)) {
        codec_fail("erro ao escrever o cabeçalho de saída");
        return 0;
    }
    uint32_t checksum = crc32c_bytes(prefix.data(), prefix.size());

    vector<int32_t> previous, current;
    if (!allocate_rows(&info, previous, current)) {
        codec_fail("memória insuficiente para descodificar as linhas");
        return 0;
    }
    int32_t *rows[2] = {previous.data(), current.data()};
    uint64_t processed = 0;
    uint8_t raw_bytes[BLOCK_PIXELS * MAX_CHANNELS * 2];
    uint8_t out_bytes[BLOCK_PIXELS * MAX_CHANNELS * 2];
    uint8_t adaptive_payloads[MAX_CHANNELS][MAX_CHANNEL_BYTES];
    size_t adaptive_lengths[MAX_CHANNELS];
    int32_t transformed_block[BLOCK_PIXELS * MAX_CHANNELS];
    uint16_t source[MAX_CHANNELS];
    uint32_t threshold1, threshold2, threshold3;
    context_thresholds(&info, &threshold1, &threshold2, &threshold3);
    AdaptiveRiceModel adaptive_model;
    rice_adaptive_init(&adaptive_model, info.channels,
                       ((uint32_t)info.maxval + 32u) / 64u);
    PpmDecoderWorkers ppm_decoder_workers;

    while (processed < info.pixels) {
        // Cada bloco começa com o modo
        uint32_t count = (uint32_t)((info.pixels - processed) > block_pixels
                                  ? block_pixels : info.pixels - processed);
        uint32_t x = (uint32_t)(processed % info.width);
        uint32_t y = (uint32_t)(processed / info.width);
        size_t sample_count = (size_t)count * info.channels;
        size_t raw_size = sample_count * sample_bytes;
        int block_mode = fgetc(input);
        int k = fgetc(input);
        if (block_mode == EOF || k == EOF) goto decode_error;
        if (block_mode == 2 && k == 0) {
            size_t channel_capacity = (size_t)count * sample_bytes + 64u;
            for (unsigned c = 0; c < info.channels; ++c) {
                uint16_t length;
                if (!read_u16(input, &length) || length > channel_capacity)
                    goto decode_error;
                adaptive_lengths[c] = length;
            }
            for (unsigned c = 0; c < info.channels; ++c) {
                if (!checked_read(adaptive_payloads[c], adaptive_lengths[c], input))
                    goto decode_error;
            }
            RiceReader readers[MAX_CHANNELS];
            int32_t *component_previous[MAX_CHANNELS] = {rows[0], rows[0], rows[0]};
            int32_t *component_current[MAX_CHANNELS] = {rows[1], rows[1], rows[1]};
            int32_t *final_previous[MAX_CHANNELS] = {nullptr, nullptr, nullptr};
            int32_t *final_current[MAX_CHANNELS] = {nullptr, nullptr, nullptr};
            int component_ok[MAX_CHANNELS] = {0, 0, 0};
            for (unsigned c = 0; c < info.channels; ++c) {
                rice_reader_init_memory(&readers[c], adaptive_payloads[c],
                                        adaptive_lengths[c]);
            }
            if (info.channels == 3) {
                PpmDecodeJob job{&info, readers, &adaptive_model, count, x, y,
                    component_previous, component_current, final_previous,
                    final_current, threshold1, threshold2, threshold3,
                    transformed_block, component_ok};
                if (!ppm_decoder_workers.start()) {
                    codec_fail("não foi possível iniciar os workers de descodificação PPM");
                    return 0;
                }
                if (!ppm_decoder_workers.run(job)) goto decode_error;
            } else {
                component_ok[0] = decode_adaptive_component_block(
                    &info, &readers[0], &adaptive_model, 0, count, x, y,
                    component_previous[0], component_current[0],
                    &final_previous[0], &final_current[0], threshold1,
                    threshold2, threshold3, transformed_block);
            }
            for (unsigned c = 0; c < info.channels; ++c) {
                if (!component_ok[c]) goto decode_error;
            }
            rows[0] = final_previous[0];
            rows[1] = final_current[0];

            size_t output_offset = 0;
            for (uint32_t local = 0; local < count; ++local) {
                const int32_t *transformed =
                    transformed_block + (size_t)local * info.channels;
                if (info.channels == 1) {
                    write_original_sample(out_bytes, &output_offset,
                                          (uint16_t)transformed[0], &info);
                } else {
                    int32_t red = transformed[1] + transformed[0];
                    int32_t green = transformed[0];
                    int32_t blue = transformed[2] + transformed[0];
                    if (red < 0 || red > info.maxval || blue < 0 || blue > info.maxval)
                        goto decode_error;
                    write_original_sample(out_bytes, &output_offset, (uint16_t)red, &info);
                    write_original_sample(out_bytes, &output_offset, (uint16_t)green, &info);
                    write_original_sample(out_bytes, &output_offset, (uint16_t)blue, &info);
                }
            }
            if (!checked_write(out_bytes, output_offset, output)) goto decode_error;
            checksum = crc32c_update(checksum, out_bytes, output_offset);
        } else if (block_mode == 1) {
            if (!checked_read(raw_bytes, raw_size, input) ||
                !checked_write(raw_bytes, raw_size, output)) goto decode_error;
            checksum = crc32c_update(checksum, raw_bytes, raw_size);
            for (uint32_t local = 0; local < count; ++local) {
                if (x == 0 && y > 0)
                    rotate_rows_at_line_start(&rows[0], &rows[1]);
                for (unsigned c = 0; c < info.channels; ++c) {
                    size_t index = (size_t)local * info.channels + c;
                    source[c] = image_format_load_sample(raw_bytes + index * sample_bytes,
                                            sample_bytes, info.endian);
                }
                int32_t transformed[MAX_CHANNELS];
                predictor_transform_pixel(source, info.channels, transformed);
                for (unsigned c = 0; c < info.channels; ++c) {
                    size_t row_index = (size_t)x * info.channels + c;
                    rows[1][row_index] = transformed[c];
                }
                if (++x == info.width) {
                    x = 0;
                    ++y;
                }
            }
        } else if ((block_mode == 0 && k <= 31) ||
                   (block_mode == 3 && k <= 31)) {
            int run_block = block_mode == 3;
            RiceReader reader;
            rice_reader_init(&reader, input);
            size_t output_offset = 0;
            size_t samples_decoded = 0;
            uint32_t run_remaining = 0;
            int read_run_length = 1;
            for (uint32_t local = 0; local < count; ++local) {
                if (x == 0 && y > 0)
                    rotate_rows_at_line_start(&rows[0], &rows[1]);
                int32_t transformed[MAX_CHANNELS];
                for (unsigned c = 0; c < info.channels; ++c) {
                    uint32_t mapped;
                    if (run_block) {
                        if (read_run_length) {
                            if (!rice_read_run_length(&reader, &run_remaining) ||
                                run_remaining > sample_count - samples_decoded)
                                goto decode_error;
                            read_run_length = 0;
                        }
                        if (run_remaining) {
                            mapped = 0;
                            --run_remaining;
                        } else {
                            if (!rice_read_symbol(&reader, (unsigned)k, &mapped) ||
                                mapped == 0) goto decode_error;
                            read_run_length = 1;
                        }
                    } else if (!rice_read_symbol(&reader, (unsigned)k, &mapped)) {
                        goto decode_error;
                    }
                    ++samples_decoded;
                    int32_t prediction = predicted_value(&info, rows[0], rows[1], x, y, c);
                    int32_t value = prediction + zigzag_decode(mapped);
                    int32_t minimum = c == 0 ? 0 : -(int32_t)info.maxval;
                    int32_t maximum = (int32_t)info.maxval;
                    if (value < minimum || value > maximum) goto decode_error;
                    transformed[c] = value;
                    size_t row_index = (size_t)x * info.channels + c;
                    rows[1][row_index] = value;
                }
                if (info.channels == 1) {
                    // PGM e RAW guardam o valor previsto diretamente
                    write_original_sample(out_bytes, &output_offset,
                                          (uint16_t)transformed[0], &info);
                } else {
                    // Inverte G, R-G e B-G para recuperar os canais RGB originais
                    int32_t red = transformed[1] + transformed[0];
                    int32_t green = transformed[0];
                    int32_t blue = transformed[2] + transformed[0];
                    if (red < 0 || red > info.maxval || blue < 0 || blue > info.maxval)
                        goto decode_error;
                    write_original_sample(out_bytes, &output_offset, (uint16_t)red, &info);
                    write_original_sample(out_bytes, &output_offset, (uint16_t)green, &info);
                    write_original_sample(out_bytes, &output_offset, (uint16_t)blue, &info);
                }
                if (++x == info.width) {
                    x = 0;
                    ++y;
                }
            }
            // Os bits de padding são descartados antes de ler o próximo bloco
            rice_reader_align(&reader);
            if (!checked_write(out_bytes, output_offset, output)) goto decode_error;
            checksum = crc32c_update(checksum, out_bytes, output_offset);
        } else {
            goto decode_error;
        }
        processed += count;
    }

    // Restaura bytes finais de PNM e confirma que o contentor não foi corrompido
    uint64_t suffix_len;
    if (!read_u64(input, &suffix_len)) goto decode_error;
    uint8_t suffix[65536];
    while (suffix_len) {
        size_t chunk = suffix_len > sizeof(suffix) ? sizeof(suffix) : (size_t)suffix_len;
        if (!checked_read(suffix, chunk, input) || !checked_write(suffix, chunk, output))
            goto decode_error;
        checksum = crc32c_update(checksum, suffix, chunk);
        suffix_len -= chunk;
    }
    if (fgetc(input) != EOF || checksum != (uint32_t)expected_crc_field ||
        fflush(output) != 0) {
        codec_fail("checksum inválido ou bytes extra no contentor");
        return 0;
    }
    return 1;

decode_error:
    codec_fail("bloco Rice inválido, truncado ou incompatível com as dimensões");
    return 0;
}
