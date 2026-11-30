//Lê o que o utilizador escreveu na linha de comandos,
//  abre os ficheiros, escolhe um nome de saída que não apague nada (ex: nome (1).ext),
//  chama o codec e mostra tempo, taxa de compressão e velocidade
#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L

#include "codec.hpp"
#include "image_format.hpp"

#include <errno.h>
#include <charconv>
#include <chrono>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <string>
#include <unistd.h>

using std::string;

// Interpreta os argumentos, abre os ficheiros, chama o codec e apresenta métricas. 

void codec_fail(const char *message) {
    fprintf(stderr, "img_lossless: %s\n", message);
}

static double monotonic_seconds(void) {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

static int parse_positive_arg(const char *text, uint32_t *value) {
    uint64_t parsed = 0;
    const char *end = text + strlen(text);
    auto [position, error] = std::from_chars(text, end, parsed);
    if (error != std::errc{} || position != end || parsed == 0 || parsed > UINT32_MAX)
        return 0;
    *value = (uint32_t)parsed;
    return 1;
}

static int encoder_usage_error() {
    fprintf(stderr,
        "Uso: img_lossless_enc [ -rows n -cols n [-bpp 16] [-be|-le] ] input output\n");
    return 2;
}


 //Se o nome pedido existir, tenta nome (1).ext, nome (2).ext e assim sucessivamente,
 //  para não sobrescrever resultados anteriores

static string unique_output_path(const string &requested_path) {
    if (access(requested_path.c_str(), F_OK) != 0) return requested_path;

    const size_t filename_start = requested_path.find_last_of('/') == string::npos
        ? 0 : requested_path.find_last_of('/') + 1;
    size_t dot = requested_path.find_last_of('.');
    if (dot == string::npos || dot < filename_start || dot == filename_start)
        dot = requested_path.size(); // Ficheiro oculto sem extensão
    const string prefix = requested_path.substr(0, dot);
    const string extension = requested_path.substr(dot);

    for (unsigned long long number = 1; number < ULLONG_MAX; ++number) {
        string candidate = prefix + " (" + std::to_string(number) + ")" + extension;
        if (access(candidate.c_str(), F_OK) != 0) return candidate;
    }
    return {};
}

// Aceita as opções RAW da especificação antes dos dois nomes de ficheiro
static int encoder_cli(int argc, char **argv) {
    // O relógio monotónico mede a chamada completa, incluindo leitura e escrita
    double started = monotonic_seconds();
    uint32_t rows = 0, cols = 0;
    unsigned raw_bits = 8, raw_endian = 0;
    int saw_raw_option = 0;
    int index = 1;
    while (index < argc && argv[index][0] == '-') {
        if (!strcmp(argv[index], "-rows") && index + 1 < argc) {
            if (!parse_positive_arg(argv[index + 1], &rows)) return encoder_usage_error();
            saw_raw_option = 1;
            index += 2;
        } else if (!strcmp(argv[index], "-cols") && index + 1 < argc) {
            if (!parse_positive_arg(argv[index + 1], &cols)) return encoder_usage_error();
            saw_raw_option = 1;
            index += 2;
        } else if (!strcmp(argv[index], "-bpp") && index + 1 < argc) {
            uint32_t bpp;
            if (!parse_positive_arg(argv[index + 1], &bpp) || (bpp != 8 && bpp != 16))
                return encoder_usage_error();
            raw_bits = bpp;
            saw_raw_option = 1;
            index += 2;
        } else if (!strcmp(argv[index], "-be")) {
            raw_endian = 0;
            saw_raw_option = 1;
            ++index;
        } else if (!strcmp(argv[index], "-le")) {
            raw_endian = 1;
            saw_raw_option = 1;
            ++index;
        } else {
            return encoder_usage_error();
        }
    }
    if (argc - index != 2) return encoder_usage_error();
    const char *input_path = argv[index];
    const char *output_path = argv[index + 1];
    FILE *input = fopen(input_path, "rb");
    if (!input) {
        perror(input_path);
        return 1;
    }
    uint64_t original_size;
    if (!image_format_get_file_size(input, &original_size) || fseeko(input, 0, SEEK_SET) != 0) {
        codec_fail("não foi possível determinar o tamanho do ficheiro de entrada");
        fclose(input);
        return 1;
    }
    // As opções -rows/-cols identificam RAW; sem elas, analisa-se P5/P6
    ImageInfo info{};
    if (saw_raw_option) {
        if (!rows || !cols) {
            codec_fail("RAW requer -rows e -cols");
            fclose(input);
            return 1;
        }
        info.format = FMT_RAW;
        info.width = cols;
        info.height = rows;
        info.channels = 1;
        info.bits = (uint8_t)raw_bits;
        info.endian = raw_bits == 16 ? (uint8_t)raw_endian : 0;
        info.maxval = raw_bits == 16 ? UINT16_MAX : UINT8_MAX;
        // BE é o padrão quando -bpp 16 não indica byte order
    } else {
        uint8_t signature[2];
        if (fread(signature, 1, sizeof(signature), input) != sizeof(signature) ||
            fseeko(input, 0, SEEK_SET) != 0 ||
            (signature[0] != 'P' || (signature[1] != '5' && signature[1] != '6'))) {
            codec_fail("para RAW indique -rows n -cols n; PGM/PPM deve começar por P5/P6");
            fclose(input);
            return 1;
        }
        if (!image_format_parse_pnm(input, &info)) {
            codec_fail("cabeçalho PGM/PPM inválido ou não suportado");
            fclose(input);
            return 1;
        }
    }
    // Escolhe um nome livre para preservar uma saída anterior com o mesmo nome
    string actual_output_path = unique_output_path(output_path);
    if (actual_output_path.empty()) {
        codec_fail("não foi possível escolher um nome de saída disponível");
        fclose(input);
        return 1;
    }
    FILE *output = fopen(actual_output_path.c_str(), "w+b");
    if (!output) {
        perror(actual_output_path.c_str());
        fclose(input);
        return 1;
    }
    // O codec devolve sucesso, erro, ou o caso em que comprimir aumentaria o ficheiro
    int encode_status = codec_encode_image(input, output, &info, original_size);
    uint64_t compressed_size = 0;
    if (encode_status != CODEC_ENCODE_ERROR &&
        !image_format_get_file_size(output, &compressed_size)) {
        codec_fail("não foi possível medir o ficheiro comprimido");
        encode_status = CODEC_ENCODE_ERROR;
    }
    int output_close_error = fclose(output);
    int input_close_error = fclose(input);
    if (output_close_error != 0 || input_close_error != 0) {
        codec_fail("erro ao fechar um dos ficheiros da compressão");
        encode_status = CODEC_ENCODE_ERROR;
    }
    // Descarta sempre saídas incompletas e contentores que não reduzam o original
    if (encode_status != CODEC_ENCODE_OK) remove(actual_output_path.c_str());
    double elapsed = monotonic_seconds() - started;
    if (encode_status != CODEC_ENCODE_ERROR) {
        double ratio = compressed_size ? (double)original_size / compressed_size : 0.0;
        double reduction = original_size
            ? (1.0 - (double)compressed_size / original_size) * 100.0 : 0.0;
        double throughput = elapsed > 0.0
            ? (double)original_size / (1024.0 * 1024.0 * elapsed) : 0.0;
        if (encode_status == CODEC_ENCODE_OK)
            printf("Ficheiro comprimido: %s\n", actual_output_path.c_str());
        else
            printf("Sem redução: ficheiro comprimido não guardado para evitar aumento.\n");
        printf("Tamanho original: %" PRIu64 " bytes\n", original_size);
        printf("Tamanho do resultado: %" PRIu64 " bytes\n", compressed_size);
        printf("Taxa de compressão: %.6f:1 (original/comprimido)\n", ratio);
        printf("Redução: %.4f%%\n", reduction);
        printf("Velocidade de compressão: %.6f s (%.2f MiB/s)\n",
               elapsed, throughput);
    }
    if (encode_status == CODEC_ENCODE_NOT_SMALLER) return 2;
    return encode_status == CODEC_ENCODE_OK ? 0 : 1;

}

static int decoder_cli(int argc, char **argv) {
    // A descodificação usa o mesmo esquema de nomes únicos e cronometra a operação
    double started = monotonic_seconds();
    if (argc != 3) {
        fprintf(stderr, "Uso: img_lossless_dec ficheiro_comprimido imagem_saida\n");
        return 2;
    }
    FILE *input = fopen(argv[1], "rb");
    if (!input) {
        perror(argv[1]);
        return 1;
    }
    string actual_output_path = unique_output_path(argv[2]);
    if (actual_output_path.empty()) {
        codec_fail("não foi possível escolher um nome de saída disponível");
        fclose(input);
        return 1;
    }
    FILE *output = fopen(actual_output_path.c_str(), "wb");
    if (!output) {
        perror(actual_output_path.c_str());
        fclose(input);
        return 1;
    }
    // O codec reconstrói o ficheiro e valida os dados antes de os manter
    int ok = codec_decode_image(input, output);
    uint64_t output_size = 0;
    if (ok && !image_format_get_file_size(output, &output_size)) {
        codec_fail("não foi possível medir a imagem reconstruída");
        ok = 0;
    }
    int output_close_error = fclose(output);
    int input_close_error = fclose(input);
    if (output_close_error != 0 || input_close_error != 0) {
        codec_fail("erro ao fechar um dos ficheiros da descodificação");
        ok = 0;
    }
    if (!ok) remove(actual_output_path.c_str());
    double elapsed = monotonic_seconds() - started;
    if (ok) {
        double throughput = elapsed > 0.0
            ? (double)output_size / (1024.0 * 1024.0 * elapsed) : 0.0;
        printf("Ficheiro reconstruído: %s\n", actual_output_path.c_str());
        printf("Velocidade de descompressão: %.6f s (%.2f MiB/s)\n",
               elapsed, throughput);
    }
    return ok ? 0 : 1;
}

int main(int argc, char **argv) {
    // Os aliases antigos escolhem a operação pelo nome; `img` aceita subcomandos
    const char *program = strrchr(argv[0], '/');
    program = program ? program + 1 : argv[0];
    if (!strcmp(program, "img_lossless_enc")) return encoder_cli(argc, argv);
    if (!strcmp(program, "img_lossless_dec")) return decoder_cli(argc, argv);
    if (!strcmp(program, "img")) {
        if (argc == 4 && !strcmp(argv[1], "lossless") && !strcmp(argv[2], "enc"))
            return encoder_cli(argc - 2, argv + 2);
        if (argc >= 3 && !strcmp(argv[1], "lossless") && !strcmp(argv[2], "enc"))
            return encoder_cli(argc - 2, argv + 2);
        if (argc == 5 && !strcmp(argv[1], "lossless") && !strcmp(argv[2], "dec"))
            return decoder_cli(argc - 2, argv + 2);
    }
    fprintf(stderr, "Uso: img lossless enc [opções] input output\n"
                    "     img lossless dec input_comprimido output\n");
    return 2;
}
