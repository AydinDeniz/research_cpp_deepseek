#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"

#include <vector>
#include <algorithm>
#include <cmath>

struct Image {
    int width;
    int height;
    int channels;
    std::vector<unsigned char> data;

    Image(const char* filename) {
        int w, h, c;
        unsigned char* img = stbi_load(filename, &w, &h, &c, 3);
        if (!img) {
            throw std::runtime_error("Failed to load image");
        }
        width = w;
        height = h;
        channels = 3;
        data = std::vector<unsigned char>(img, img + w * h * 3);
        stbi_image_free(img);
    }

    void save(const char* filename) {
        stbi_write_jpg(filename, width, height, channels, data.data(), 90);
    }
};

// Grayscale filter
void grayscale(Image& img) {
    for (size_t i = 0; i < img.data.size(); i += img.channels) {
        unsigned char r = img.data[i];
        unsigned char g = img.data[i+1];
        unsigned char b = img.data[i+2];
        unsigned char y = 0.299f * r + 0.587f * g + 0.114f * b;
        img.data[i] = img.data[i+1] = img.data[i+2] = y;
    }
}

// Box blur filter
void blur(Image& img) {
    std::vector<unsigned char> copy = img.data;
    int kernel[3][3] = {{1, 1, 1},
                        {1, 1, 1},
                        {1, 1, 1}};
    float kernelSum = 9.0f;

    for (int y = 0; y < img.height; y++) {
        for (int x = 0; x < img.width; x++) {
            for (int c = 0; c < img.channels; c++) {
                float sum = 0;
                for (int ky = -1; ky <= 1; ky++) {
                    for (int kx = -1; kx <= 1; kx++) {
                        int px = std::clamp(x + kx, 0, img.width - 1);
                        int py = std::clamp(y + ky, 0, img.height - 1);
                        int idx = (py * img.width + px) * img.channels + c;
                        sum += copy[idx] * kernel[ky+1][kx+1];
                    }
                }
                int idx = (y * img.width + x) * img.channels + c;
                img.data[idx] = static_cast<unsigned char>(sum / kernelSum);
            }
        }
    }
}

// Sharpening filter
void sharpen(Image& img) {
    std::vector<unsigned char> copy = img.data;
    int kernel[3][3] = {{-1, -1, -1},
                        {-1,  9, -1},
                        {-1, -1, -1}};

    for (int y = 0; y < img.height; y++) {
        for (int x = 0; x < img.width; x++) {
            for (int c = 0; c < img.channels; c++) {
                float sum = 0;
                for (int ky = -1; ky <= 1; ky++) {
                    for (int kx = -1; kx <= 1; kx++) {
                        int px = std::clamp(x + kx, 0, img.width - 1);
                        int py = std::clamp(y + ky, 0, img.height - 1);
                        int idx = (py * img.width + px) * img.channels + c;
                        sum += copy[idx] * kernel[ky+1][kx+1];
                    }
                }
                int idx = (y * img.width + x) * img.channels + c;
                img.data[idx] = static_cast<unsigned char>(std::clamp(sum, 0.0f, 255.0f));
            }
        }
    }
}

int main() {
    try {
        Image img("input.jpg");
        
        // Apply filters
        grayscale(img);
        blur(img);
        sharpen(img);
        
        img.save("output.jpg");
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}