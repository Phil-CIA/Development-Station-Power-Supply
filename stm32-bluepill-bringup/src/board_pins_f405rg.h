#pragma once

#include <Arduino.h>

// Rev-D assignments from docs/HAT_REVD_PIN_AND_SUPPORT_CONTRACT.md.
static constexpr uint8_t PIN_DEBUG_RX = PB7;
static constexpr uint8_t PIN_DEBUG_TX = PB6;
static constexpr uint8_t PIN_UDI_RX = PB11;
static constexpr uint8_t PIN_UDI_TX = PB10;
static constexpr uint8_t PIN_C3_UART_RX = PC11;
static constexpr uint8_t PIN_C3_UART_TX = PC10;
static constexpr uint8_t PIN_C3_EN_N = PC0;
static constexpr uint8_t PIN_C3_BOOT_N = PC1;
static constexpr uint8_t PIN_USB_VBUS_SENSE = PA9;
static constexpr uint8_t PIN_USB_DM = PA11;
static constexpr uint8_t PIN_USB_DP = PA12;

// Pins below are checked against the committed Rev-D My_Edits schematic
// (hardware/kicad/dsp-regulator-hat-rev-d-full/DSP-Regulator-HAT-Rev_D_My_Edits.kicad_sch).
// PA0/PA1/PA4/PC4 are no-connects there; CH1/CH2 enables are AW9523 P0.0/P0.5.
static constexpr int8_t PIN_ISET_5V = -1;
static constexpr int8_t PIN_ISET_3V3 = -1;
// Rev-D has no CH3 MCU control; PA2 is a free spare.
static constexpr int8_t PIN_ISET_CH3 = -1;
static constexpr int8_t PIN_FAULT_CRITICAL_SUM = -1;
// Net AW9523_INT -> J18 pin 4 (regulator-board I2C connector).
static constexpr uint8_t PIN_AW9523_INT = PB14;
// Net Status_LED -> D12 WS2812B DIN; not a plain GPIO LED, so no heartbeat toggling.
static constexpr uint8_t PIN_STATUS_LED = PB12;
static constexpr uint8_t PIN_FLASH_CS = PA8;
static constexpr int8_t PIN_SR_LATCH = -1;
static constexpr uint8_t I2C_SCL_PIN = PB8;
static constexpr uint8_t I2C_SDA_PIN = PB9;
static constexpr bool HAS_HEARTBEAT_LED = false;
static constexpr bool HEARTBEAT_LED_ACTIVE_LOW = false;
