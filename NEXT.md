# NEXT — read this first

**Project Status:** Cleanly paused (hibernating as of **2026-12-06**) while preparing for C-DAC and PSU exams. Everything is verified, zero-heap, warning-free, and ready to resume immediately.

---

## Verified State Before Hibernation

- **Architecture:** Pure C11, static allocation only (`_Min_Heap_Size = 0x000`, zero `malloc`/`_sbrk`)
- **Host Unit Tests:** **7/7 PASSED** (`gcc -std=c11 -Wall -Wextra -Werror`, zero warnings), covering frame layout, bit-packing, error FSM, 8 MHz & 16 MHz MCP2515 timing validation, and C VTable interface.
- **STM32F407VET6 Firmware (`examples/m3_smoke_test/main.c`):** Cleanly cross-compiled with `arm-none-eabi-gcc 13.3.1` against `STM32Cube_FW_F4_V1.28.3` (`512 KB` Flash / `128 KB` RAM):
  - `build_stm32/m3_smoke_test.bin` — **6,064 bytes** (`FLASH: 6064 B / 512 KB = 1.16%`, `RAM: 2136 B / 128 KB = 1.63%`)
  - `build_stm32/m3_smoke_test.elf` — 1,086,220 bytes (with DWARF debug symbols)
  - `build_stm32/m3_smoke_test.hex` — 17,132 bytes
  - `build_stm32/m3_smoke_test.map` — 128,039 bytes
  - System clock configured at **168 MHz** (`PWR_REGULATOR_VOLTAGE_SCALE1`, 8 MHz HSE, PLL M=8/N=336/P=2/Q=7, 5 WS Flash latency).

---

## Rebuild Commands (This Machine)

### 1. Host Unit Tests
```powershell
gcc -std=c11 -Wall -Wextra -Werror -Iinclude -Icore/can_stack -I. tests/unit/test_can_frame.c core/can_stack/can_frame.c core/can_stack/can_error.c core/can_stack/can_timing.c -o test_runner.exe; .\test_runner.exe; Remove-Item test_runner.exe -Force
```

### 2. STM32F407VET6 Cross-Compile
```powershell
C:\msys64\ucrt64\bin\cmake.exe -B build_stm32 -G "Ninja" "-DTARGET_PLATFORM=stm32f4" "-DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake" "-DTOOLCHAIN_PATH=C:/ST/STM32CubeIDE_1.19.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.win32_1.0.0.202411081344/tools/bin" "-DSTM32CUBEF4_PATH=C:/Users/lambe/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.3" "-DCMAKE_MAKE_PROGRAM=C:/msys64/ucrt64/bin/ninja.exe"
C:\msys64\ucrt64\bin\cmake.exe --build build_stm32
```

---

## Hardware on Hand

- STM32F407VET6 board (512 KB Flash, 8 MHz HSE crystal)
- 2x MCP2515 CAN modules (**8 MHz crystal** — always use `CAN_TIMING_MCP2515_8MHz_500K` / `250K`, not 16 MHz)
- ST-Link V2 programmer
- EZ-USB FX2LP logic analyzer
- Breadboards and jumper wires

---

## Exact Next Step When Resuming (Milestone 3 Hardware Bring-Up)

1. **Connect ST-Link V2** to STM32F407VET6 (`SWDIO`, `SWCLK`, `GND`, `3.3V`).
2. **Connect USB-UART adapter (115200 8N1):**
   - `PA9` (USART1 TX) -> `RX` on USB-UART
   - `PA10` (USART1 RX) -> `TX` on USB-UART
   - `GND` -> `GND`
3. **Flash firmware** (`build_stm32/m3_smoke_test.hex` or `.bin` at `0x08000000`) via STM32CubeProgrammer or OpenOCD.
4. **Verify UART boot banner:**
   ```
   ====================================================
     FlexCAN Milestone 3 (M3) Smoke Test
     Target: STM32F407VET6 (ARM Cortex-M4F @ 168 MHz)
     UART:   USART1 115200 8N1 (PA9=TX, PA10=RX)
   ====================================================
   [OK] MCP2515 8MHz 500K timing validated (BRP=2, SP=75%)
   [OK] Boot OK! Ready for MCP2515 wiring & CAN bring-up.
   [Heartbeat #1] FlexCAN running
   ```
5. **Wire MCP2515 via SPI2** (`PB13=SCK`, `PB14=MISO`, `PB15=MOSI`, `PB12=CS`), read `CANSTAT` register, and transmit/receive the first physical CAN frame.
