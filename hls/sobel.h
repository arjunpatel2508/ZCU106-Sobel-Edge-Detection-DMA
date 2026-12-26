#ifndef SOBEL_H
#define SOBEL_H

#include <ap_int.h>
#include <ap_axi_sdata.h>
#include <hls_stream.h>

// Image dimensions (512 x 512 grayscale)
#define IMG_WIDTH  512
#define IMG_HEIGHT 512

// AXI4-Stream data type: 8-bit data, 0 user/id/dest bits (includes TLAST, TKEEP, TSTRB)
typedef ap_axiu<8, 0, 0, 0> axis_pixel_t;

// Top-level hardware function declaration
void sobel_filter(hls::stream<axis_pixel_t> &in_stream,
                  hls::stream<axis_pixel_t> &out_stream);

#endif
