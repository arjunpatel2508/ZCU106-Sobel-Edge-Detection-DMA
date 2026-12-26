# Hardware-Accelerated Sobel Edge Detection on ZCU106 (AXI DMA)

An end-to-end FPGA hardware acceleration pipeline implementing a **3x3 Sobel Edge Detection filter** on the **AMD/Xilinx Zynq UltraScale+ MPSoC (ZCU106)**. The system streams grayscale image data from DDR memory to Programmable Logic (PL) via **AXI DMA** and **AXI4-Stream** without CPU intervention during pixel processing.

## Vivado Block Design
![Vivado Block Design](results/vivado_block_diagram.png)

## Visual Results

| Original Color Image | Grayscale Input (`panda_gray.bmp`) | Hardware Sobel Output (`panda_sobel_edges.bmp`) |
| :---: | :---: | :---: |
| ![Original](results/panda_original.jpg) | ![Grayscale](results/panda_gray.bmp) | ![Sobel Output](results/panda_sobel_edges.bmp) |

## System Architecture
* **HLS IP Core (`hls/`):** Custom C++ Sobel filter synthesized in Vitis HLS using line buffers and a 3x3 sliding window with `ap_axiu` AXI4-Stream interfaces.
* **Hardware Platform (`vivado/`):** Vivado block design integrating the Zynq UltraScale+ Processing System (PS), AXI DMA (MM2S & S2MM), AXI SmartConnect, and the custom Sobel IP.
* **Bare-Metal Application (`vitis_app/`):** Standalone C application running on the ARM Cortex-A53 core to manage DDR memory buffers, cache flushing/invalidation, and DMA transfers.

## Repository Structure
* `hls/` — Vitis HLS C++ source code, header, configuration, and C-simulation testbench (`sobel.cpp`, `sobel_tb.cpp`).
* `vivado/` — Vivado Block Design (`design_1.bd`), Verilog wrapper, and exported hardware platform (`design_1_wrapper.xsa`).
* `vitis_app/` — Vitis bare-metal C source code (`helloworld.c`) and linker script for AXI DMA control.
* `results/` — Original image, grayscale input, FPGA-processed output bitmap, and Vivado block diagram screenshot.

## Tools & Hardware Used
* **Board:** Xilinx Zynq UltraScale+ ZCU106 Evaluation Kit
* **Tools:** Vivado Design Suite, Vitis HLS, Vitis Unified IDE (2025.2)
