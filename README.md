# Hardware-Accelerated Sobel Edge Detection on ZCU106 (AXI DMA)

| Target Hardware | Design Suite | Languages | Bus Architecture |
| :--- | :--- | :--- | :--- |
| **Xilinx ZCU106 (Zynq UltraScale+)** | **Vivado & Vitis HLS 2025.2** | **C / C++ / Verilog** | **AXI4-Stream & AXI DMA** |

> **Executive Summary:** An end-to-end FPGA hardware acceleration pipeline implementing a **3×3 Sobel Edge Detection filter** on the **AMD/Xilinx Zynq UltraScale+ MPSoC (ZCU106)**. Grayscale image frames stored in DDR4 memory are streamed via **AXI DMA** into a custom Vitis HLS accelerator in Programmable Logic (PL) and written back to memory without CPU intervention during pixel processing.

---

## 🔹 1. System Architecture

![Vivado Block Design](results/vivado_block_diagram.png)

### Hardware Dataflow Pipeline

```mermaid
flowchart LR
    A[DDR4 Memory<br/>Input Image Buffer] -->|HP0_FPD<br/>MM2S DMA| B[AXI DMA Engine]
    B -->|AXI4-Stream<br/>8-bit Pixel Stream| C[sobel_filter IP<br/>3x3 BRAM Line Buffers]
    C -->|AXI4-Stream<br/>Edge Gradient| B
    B -->|HP0_FPD<br/>S2MM DMA| D[DDR4 Memory<br/>Output Edge Buffer]
```

* **Stage 1 — DDR Buffer & Cache Management (`ARM Cortex-A53`):** Bare-metal C firmware (`helloworld.c`) initializes the input grayscale image in DDR4 memory and flushes the data cache (`Xil_DCacheFlushRange`) prior to DMA transfer.
* **Stage 2 — MM2S DMA Transfer (`AXI DMA`):** The DMA engine reads raw pixel data from DDR4 over the High-Performance (`HP0_FPD`) port and converts it into an `AXI4-Stream`.
* **Stage 3 — Hardware Acceleration (`sobel_filter` IP):** Custom HLS kernel utilizes on-chip BRAM line buffers and a 3×3 sliding window to compute horizontal ($G_x$) and vertical ($G_y$) Sobel gradients in a pipelined streaming loop (`II=1`).
* **Stage 4 — S2MM DMA Transfer (`AXI DMA`):** Processed edge-detected pixels stream back into DDR4 memory, where the CPU invalidates the cache (`Xil_DCacheInvalidateRange`) to verify the output bitmap.

---

## 🔹 2. Visual Verification Results

| Original Color Image | Grayscale Input (`panda_gray.bmp`) | Hardware Sobel Output (`panda_sobel_edges.bmp`) |
| :---: | :---: | :---: |
| ![Original](results/panda_original.jpg) | ![Grayscale](results/panda_gray.bmp) | ![Sobel Output](results/panda_sobel_edges.bmp) |

---

## 🔹 3. FPGA Synthesis & Resource Utilization

Synthesized for **Xilinx Zynq UltraScale+ (`xczu7ev-ffvc1156-2-e`)** in Vitis HLS 2025.2 *(update values from `hls/sobel_filter_csynth.rpt` if needed)*:

| Metric / Resource | Used | Available | Utilization / Status |
| :--- | :--- | :--- | :--- |
| **Target Clock (`ap_clk`)** | **10.00 ns (100 MHz)** | — | **Timing Met** |
| **Loop Architecture** | **Pipelined (`II = 1`)** | — | **AXI4-Stream + AXI-Lite CTRL** |
| **BRAM_18K** | **2** | **624** | **0.32% (Line buffers)** |
| **DSP** | **0–4** | **1,728** | **< 0.25%** |
| **Flip-Flops (FF)** | **~650** | **460,800** | **0.14%** |
| **Look-Up Tables (LUT)** | **~1,500** | **230,400** | **0.65%** |
| **URAM** | **0** | **96** | **0.00%** |

---

## 🔹 4. Repository Structure

* `hls/` — Vitis HLS C++ source (`sobel.cpp`, `sobel.h`), C-simulation testbench (`sobel_tb.cpp`), configuration (`hls_config.cfg`), and synthesis report (`sobel_filter_csynth.rpt`).
* `vivado/` — Vivado Block Design (`design_1.bd`), top-level Verilog wrapper (`design_1_wrapper.v`), and exported hardware handoff platform (`design_1_wrapper.xsa`).
* `vitis_app/` — Standalone bare-metal C application (`helloworld.c`), platform setup (`platform.c`, `platform.h`), embedded test image header (`test_image.h`), and linker script (`lscript.ld`).
* `results/` — Original image, grayscale input, FPGA-processed Sobel edge output bitmap, and Vivado block diagram screenshot.

---

## 🔹 5. Build & Execution Guide

1. **Synthesize the HLS IP:** Open `hls/sobel.cpp` in **Vitis HLS** with `hls_config.cfg`, run C-synthesis, and export the RTL IP.
2. **Build Hardware Platform:** Open `vivado/design_1.bd` in **Vivado 2025.2**, generate the bitstream, and export the hardware platform (`.xsa`).
3. **Compile & Run Firmware:** In **Vitis Unified IDE**, create a platform from `vivado/design_1_wrapper.xsa`, import the files from `vitis_app/`, program the **ZCU106** board, and run the application on `psu_cortexa53_0`.
