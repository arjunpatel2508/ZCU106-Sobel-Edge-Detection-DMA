#include <iostream>
#include "sobel.h"

int main() {
    hls::stream<axis_pixel_t> in_stream("in_stream");
    hls::stream<axis_pixel_t> out_stream("out_stream");

    // 1. Generate a 512x512 test image: black background (0) with a bright white square (255) in the center
    for (int r = 0; r < IMG_HEIGHT; r++) {
        for (int c = 0; c < IMG_WIDTH; c++) {
            axis_pixel_t pix;
            if (r >= 150 && r <= 350 && c >= 150 && c <= 350) {
                pix.data = 255;
            } else {
                pix.data = 0;
            }
            pix.keep = 1;
            pix.strb = 1;
            pix.last = (r == IMG_HEIGHT - 1 && c == IMG_WIDTH - 1) ? 1 : 0;
            in_stream.write(pix);
        }
    }

    // 2. Run the Sobel IP function
    sobel_filter(in_stream, out_stream);

    // 3. Read back output stream and verify TLAST & edge detection
    int tlast_count = 0;
    int edge_pixels_detected = 0;

    for (int i = 0; i < IMG_HEIGHT * IMG_WIDTH; i++) {
        axis_pixel_t out_pix = out_stream.read();
        if (out_pix.last == 1) {
            tlast_count++;
        }
        if (out_pix.data > 0) {
            edge_pixels_detected++;
        }
    }

    std::cout << "Total edge pixels detected: " << edge_pixels_detected << std::endl;
    std::cout << "TLAST pulses received: " << tlast_count << std::endl;

    if (tlast_count == 1 && edge_pixels_detected > 0) {
        std::cout << "TEST PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "TEST FAILED!" << std::endl;
        return 1;
    }
}
