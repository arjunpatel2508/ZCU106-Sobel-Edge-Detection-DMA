#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxidma.h"
#include "xil_cache.h"
#include "xil_io.h"
#include "xiltimer.h"
#include "test_image.h"

#define TX_BUFFER_BASE   0x10000000U  // Original Grayscale Image Buffer in DDR4
#define RX_BUFFER_BASE   0x11000000U  // Processed Edge Image Buffer in DDR4
#define BMP_ORIG_BASE    0x12000000U  // Ready-to-view Original Grayscale BMP in DDR4
#define BMP_EDGE_BASE    0x13000000U  // Ready-to-view Edge BMP in DDR4
#define PHOTO_BMP_BASE   0x14000000U  // Raw 24-bit BMP uploaded from PC via XSDB

#define BMP_HEADER_SIZE  1078U
#define BMP_TOTAL_SIZE   (BMP_HEADER_SIZE + IMG_SIZE) // 263,222 bytes

#define DMA_BASE_ADDR    XPAR_XAXIDMA_0_BASEADDR
#define SOBEL_BASE_ADDR  XPAR_SOBEL_FILTER_0_BASEADDR

XAxiDma AxiDma;

// Converts a 512x512 24-bit Windows Paint BMP (bottom-up BGR) into 8-bit grayscale
void load_bmp_to_grayscale(uint8_t *gray_out, const uint8_t *bmp_in) {
    const uint8_t *bgr_data = bmp_in + 54; // Skip 54-byte BMP header
    for (int r = 0; r < IMG_HEIGHT; r++) {
        // Windows Paint stores rows bottom-to-top, so flip vertically
        int src_row = (IMG_HEIGHT - 1) - r;
        for (int c = 0; c < IMG_WIDTH; c++) {
            int idx = (src_row * IMG_WIDTH + c) * 3;
            uint16_t b   = bgr_data[idx + 0];
            uint16_t g   = bgr_data[idx + 1];
            uint16_t red = bgr_data[idx + 2];
            gray_out[r * IMG_WIDTH + c] = (uint8_t)((red + g + b) / 3);
        }
    }
}

// Writes a valid 512x512 8-bit grayscale BMP file into DDR4 memory
void pack_grayscale_bmp(uint8_t *dst_bmp, const uint8_t *pixels) {
    memset(dst_bmp, 0, BMP_HEADER_SIZE);

    // 1. BITMAPFILEHEADER (14 bytes)
    dst_bmp[0] = 'B';
    dst_bmp[1] = 'M';
    uint32_t file_size   = BMP_TOTAL_SIZE;
    uint32_t data_offset = BMP_HEADER_SIZE;
    memcpy(&dst_bmp[2],  &file_size,   4);
    memcpy(&dst_bmp[10], &data_offset, 4);

    // 2. BITMAPINFOHEADER (40 bytes)
    uint32_t info_size = 40;
    int32_t  width     = IMG_WIDTH;
    int32_t  height    = -IMG_HEIGHT; // Negative = top-down row order
    uint16_t planes    = 1;
    uint16_t bpp       = 8;
    uint32_t img_bytes = IMG_SIZE;
    memcpy(&dst_bmp[14], &info_size, 4);
    memcpy(&dst_bmp[18], &width,     4);
    memcpy(&dst_bmp[22], &height,    4);
    memcpy(&dst_bmp[26], &planes,    2);
    memcpy(&dst_bmp[28], &bpp,       2);
    memcpy(&dst_bmp[34], &img_bytes, 4);

    // 3. 256-entry Grayscale Palette (1024 bytes at offset 54)
    for (int i = 0; i < 256; i++) {
        int idx = 54 + (i * 4);
        dst_bmp[idx + 0] = (uint8_t)i; // Blue
        dst_bmp[idx + 1] = (uint8_t)i; // Green
        dst_bmp[idx + 2] = (uint8_t)i; // Red
        dst_bmp[idx + 3] = 0;          // Reserved
    }

    // 4. Copy the 512x512 pixel payload right after the header
    memcpy(&dst_bmp[BMP_HEADER_SIZE], pixels, IMG_SIZE);
}

int init_dma(void) {
    XAxiDma_Config *CfgPtr = XAxiDma_LookupConfig(DMA_BASE_ADDR);
    if (!CfgPtr) return XST_FAILURE;
    if (XAxiDma_CfgInitialize(&AxiDma, CfgPtr) != XST_SUCCESS) return XST_FAILURE;
    if (XAxiDma_HasSg(&AxiDma)) return XST_FAILURE;

    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);
    return XST_SUCCESS;
}

int main() {
    init_platform();

    if (init_dma() != XST_SUCCESS) return -1;

    uint8_t *tx_buf = (uint8_t *)TX_BUFFER_BASE;
    uint8_t *rx_buf = (uint8_t *)RX_BUFFER_BASE;

    // 1. Invalidate cache so ARM reads the photo uploaded by XSDB at 0x14000000
    Xil_DCacheInvalidateRange(PHOTO_BMP_BASE, 54 + (IMG_SIZE * 3));
    load_bmp_to_grayscale(tx_buf, (uint8_t *)PHOTO_BMP_BASE);
    memset(rx_buf, 0, IMG_SIZE);

    // 2. Flush grayscale input buffer to DDR4
    Xil_DCacheFlushRange((UINTPTR)tx_buf, IMG_SIZE);
    Xil_DCacheFlushRange((UINTPTR)rx_buf, IMG_SIZE);

    XTime tStart, tEnd;
    XTime_GetTime(&tStart);

    // 3. Start Sobel Filter IP & AXI DMA
    Xil_Out32(SOBEL_BASE_ADDR + 0x00, 0x01);
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)rx_buf, IMG_SIZE, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)tx_buf, IMG_SIZE, XAXIDMA_DMA_TO_DEVICE);

    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE) ||
           XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
    }

    XTime_GetTime(&tEnd);
    double elapsed_us = 1.0 * (tEnd - tStart) / (COUNTS_PER_SECOND / 1000000);

    // 4. Invalidate cache and pack both Original Grayscale & Edge Output as .bmp
    Xil_DCacheInvalidateRange((UINTPTR)rx_buf, IMG_SIZE);
    pack_grayscale_bmp((uint8_t *)BMP_ORIG_BASE, tx_buf);
    pack_grayscale_bmp((uint8_t *)BMP_EDGE_BASE, rx_buf);
    Xil_DCacheFlushRange(BMP_ORIG_BASE, BMP_TOTAL_SIZE);
    Xil_DCacheFlushRange(BMP_EDGE_BASE, BMP_TOTAL_SIZE);

    cleanup_platform(); // <-- Put breakpoint here (F9)!
    return 0;
}
