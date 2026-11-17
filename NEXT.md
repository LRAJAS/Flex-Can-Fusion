# NEXT — read this first

**Current status:** M3 Smoke Test firmware successfully cross-compiled!
- Target: STM32F407VET6 (ARM Cortex-M4F @ 168 MHz)
- Output binary: `build_stm32/m3_smoke_test.bin` (8,536 bytes, 1.7% Flash, 1.7% RAM)
- Output ELF: `build_stm32/m3_smoke_test`
- Output HEX: `build_stm32/m3_smoke_test.hex`
- Host unit tests: 7/7 passing (including 8 MHz and 16 MHz MCP2515 timing configs)

**Hardware on hand:** STM32F407VET6 (512 KB flash), 2x MCP2515 (8 MHz crystal), ST-Link V2,
EZ-USB FX2LP logic analyzer, breadboards, jumper wires.

**Next step — Flash & Verify:**
1. Connect ST-Link V2 to STM32F407 (SWDIO, SWCLK, GND, 3.3V).
2. Connect USB-UART adapter (115200 8N1):
   - PA9  (USART1 TX) -> RX on USB-UART
   - PA10 (USART1 RX) -> TX on USB-UART
   - GND -> GND
3. Flash firmware with STM32CubeProgrammer or OpenOCD / ST-Link CLI.
4. Verify UART output:
   ```
   ====================================================
     FlexCAN Milestone 3 (M3) Smoke Test
     Target: STM32F407VET6 (ARM Cortex-M4F @ 168 MHz)
     UART:   USART1 115200 8N1 (PA9=TX, PA10=RX)
   ====================================================
   [OK] MCP2515 8MHz 500K timing validated (BRP=2, SP=75%)
   [OK] Boot OK! Ready for MCP2515 wiring & CAN bring-up.
   ```
5. Proceed to wire MCP2515 via SPI2 (PB13=SCK, PB14=MISO, PB15=MOSI, PB12=CS) and read CANSTAT register.
