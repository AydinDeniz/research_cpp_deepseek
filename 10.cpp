#include <iostream>
#include <stdexcept>

// stb_image single-header library for image loading
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

unsigned char* loadGrayscaleImage(const char* filename, int* width, int* height) {
    int channels;
    unsigned char* image_data = stbi_load(filename, width, height, &channels, 0);
    
    if (!image_data) {
        throw std::runtime_error("Failed to load image file");
    }

    // Allocate memory for grayscale pixels
    const size_t pixel_count = *width * *height;
    unsigned char* grayscale = new unsigned char[pixel_count];

    // Convert to grayscale using luminance formula
    for (size_t i = 0; i < pixel_count; ++i) {
        unsigned char* pixel = &image_data[i * channels];
        
        // Handle different channel formats
        if (channels >= 3) {  // RGB or RGBA
            grayscale[i] = static_cast<unsigned char>(
                0.299f * pixel[0] +  // R
                0.587f * pixel[1] +  // G
                0.114f * pixel[2]    // B
            );
        } else {  // Already grayscale
            grayscale[i] = pixel[0];
        }
    }

    stbi_image_free(image_data);
    return grayscale;
}

// Example usage:
int main() {
    try {
        int width, height;
        unsigned char* pixels = loadGrayscaleImage("input.jpg", &width, &height);
        
        std::cout << "Image dimensions: " << width << "x" << height << "\n";
        std::cout << "First 10 pixel values:\n";
        for (int i = 0; i < 10; ++i) {
            std::cout << static_cast<int>(pixels[i]) << " ";
        }
        
        delete[] pixels;  // Cleanup allocated memory
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
    return 0;
}