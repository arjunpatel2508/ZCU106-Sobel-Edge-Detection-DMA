#ifndef TEST_IMAGE_H
#define TEST_IMAGE_H

#include <stdint.h>

#define IMG_WIDTH  512
#define IMG_HEIGHT 512
#define IMG_SIZE   (IMG_WIDTH * IMG_HEIGHT) // 262,144 bytes

// Helper function to populate the DDR4 input buffer with a crisp 512x512 test pattern
static inline void generate_test_image(uint8_t *buffer) {
    for (int r = 0; r < IMG_HEIGHT; r++) {
        for (int c = 0; c < IMG_WIDTH; c++) {
            // Outer white box (100..400) and inner black box (200..300)
            if ((r >= 100 && r <= 400 && c >= 100 && c <= 400) &&
               !(r >= 200 && r <= 300 && c >= 200 && c <= 300)) {
                buffer[r * IMG_WIDTH + c] = 255;
            } else {
                buffer[r * IMG_WIDTH + c] = 0;
            }
        }
    }
}

#endif
