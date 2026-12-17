#include <iostream>
#include <vector>
#include <cstdint>
#include <math.h>

int compare_uint8(std::vector<uint8_t> original_pixels, std::vector<uint8_t> quantized_pixels) {

    if (original_pixels.size() != quantized_pixels.size()) {
        std::cerr << "Image files have different dimensions\n";
        return 1;
    }

    size_t total_pixels = original_pixels.size();

    uint32_t max_error = 0;
    uint64_t squared_error_sum = 0;

    for (size_t i = 0; i < total_pixels; i++) {
        int32_t error = std::abs(static_cast<int32_t>(original_pixels[i]) - static_cast<int32_t>(quantized_pixels[i]));
        if (static_cast<uint32_t>(error) > max_error) {
            max_error = static_cast<uint32_t>(error);
        }
        squared_error_sum += static_cast<uint64_t>(error) * error;
    }

    double mse = static_cast<double>(squared_error_sum) / total_pixels;
    double psnr = 10.0 * log10(255.0 * 255.0 / mse);

    std::cout << "Maximum Absolute Error: " << max_error << "\n";
    std::cout << "Peak-Signal-To-Noise Ratio: " << psnr << "\n";

    return 0;
}

int compare_uint16(std::vector<uint16_t> original_pixels, std::vector<uint16_t> quantized_pixels) {

    if (original_pixels.size() != quantized_pixels.size()) {
        std::cerr << "Image files have different dimensions\n";
        return 1;
    }

    size_t total_pixels = original_pixels.size();

    uint32_t max_error = 0;
    uint64_t squared_error_sum = 0;

    for (size_t i = 0; i < total_pixels; i++) {
        int32_t error = std::abs(static_cast<int32_t>(original_pixels[i]) - static_cast<int32_t>(quantized_pixels[i]));
        if (static_cast<uint32_t>(error) > max_error) {
            max_error = static_cast<uint32_t>(error);
        }
        squared_error_sum += static_cast<uint64_t>(error) * error;
    }

    double mse = static_cast<double>(squared_error_sum) / total_pixels;
    double psnr = 10.0 * log10(65535.0 * 65535.0 / mse);

    std::cout << "Maximum Absolute Error: " << max_error << "\n";
    std::cout << "Peak-Signal-To-Noise Ratio: " << psnr << "\n";

    return 0;
}