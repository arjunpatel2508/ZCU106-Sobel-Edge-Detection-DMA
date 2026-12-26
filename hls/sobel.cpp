#include "sobel.h"

// Helper function to compute Sobel gradient on a 3x3 pixel window
static ap_uint<8> sobel_operator(ap_uint<8> window[3][3]) {
    #pragma HLS INLINE

    // Sobel X kernel: [-1 0 1; -2 0 2; -1 0 1]
    int gx = - (int)window[0][0] + (int)window[0][2]
             - 2 * (int)window[1][0] + 2 * (int)window[1][2]
             - (int)window[2][0] + (int)window[2][2];

    // Sobel Y kernel: [-1 -2 -1; 0 0 0; 1 2 1]
    int gy = - (int)window[0][0] - 2 * (int)window[0][1] - (int)window[0][2]
             + (int)window[2][0] + 2 * (int)window[2][1] + (int)window[2][2];

    // Absolute values (hardware-friendly replacement for sqrt(gx^2 + gy^2))
    int abs_gx = (gx < 0) ? -gx : gx;
    int abs_gy = (gy < 0) ? -gy : gy;

    int magnitude = abs_gx + abs_gy;

    // Clamp output to 8-bit max (255)
    if (magnitude > 255) {
        magnitude = 255;
    }

    return (ap_uint<8>)magnitude;
}

void sobel_filter(hls::stream<axis_pixel_t> &in_stream,
                  hls::stream<axis_pixel_t> &out_stream) {
    // 1. Hardware Interface Pragmas
    #pragma HLS INTERFACE axis port=in_stream
    #pragma HLS INTERFACE axis port=out_stream
    #pragma HLS INTERFACE s_axilite port=return bundle=CTRL

    // 2. On-chip storage for 2 previous image rows + 3x3 register window
    ap_uint<8> line_buf[2][IMG_WIDTH];
    #pragma HLS ARRAY_PARTITION variable=line_buf complete dim=1

    ap_uint<8> window[3][3];
    #pragma HLS ARRAY_PARTITION variable=window complete dim=0

    // Initialize buffers to 0
    for (int col = 0; col < IMG_WIDTH; col++) {
        #pragma HLS PIPELINE II=1
        line_buf[0][col] = 0;
        line_buf[1][col] = 0;
    }

    // 3. Main Pixel Streaming Loop
    ROW_LOOP: for (int row = 0; row < IMG_HEIGHT; row++) {
        COL_LOOP: for (int col = 0; col < IMG_WIDTH; col++) {
            // Process 1 pixel every single clock cycle (100 Mpixels/sec @ 100 MHz)
            #pragma HLS PIPELINE II=1

            // Read 1 pixel from AXI-Stream input
            axis_pixel_t in_pix = in_stream.read();
            ap_uint<8> new_pixel = in_pix.data;

            // Shift the 3x3 window columns left
            for (int r = 0; r < 3; r++) {
                window[r][0] = window[r][1];
                window[r][1] = window[r][2];
            }

            // Load rightmost column of 3x3 window from line buffers & new pixel
            window[0][2] = line_buf[0][col];
            window[1][2] = line_buf[1][col];
            window[2][2] = new_pixel;

            // Update line buffers with the new pixel
            line_buf[0][col] = line_buf[1][col];
            line_buf[1][col] = new_pixel;

            // Compute edge value (output 0 for the 1-pixel border where 3x3 isn't full yet)
            ap_uint<8> edge_val = 0;
            if (row >= 2 && col >= 2) {
                edge_val = sobel_operator(window);
            }

            // Prepare AXI-Stream output packet
            axis_pixel_t out_pix;
            out_pix.data = edge_val;
            out_pix.keep = 1; // Byte valid
            out_pix.strb = 1;

            // Assert TLAST on the very last pixel of the 512x512 image for AXI DMA
            if (row == (IMG_HEIGHT - 1) && col == (IMG_WIDTH - 1)) {
                out_pix.last = 1;
            } else {
                out_pix.last = 0;
            }

            // Write 1 edge pixel to AXI-Stream output
            out_stream.write(out_pix);
        }
    }
}
