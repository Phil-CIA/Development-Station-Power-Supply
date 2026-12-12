#if defined(FIRMWARE_BOARD_F405RG)

#include <Arduino.h>

#include "f405_clock.h"

namespace {

static_assert(HSE_VALUE == 8000000U && HSI_VALUE == 16000000U,
              "F405 PLL settings require 8 MHz HSE and 16 MHz HSI");

bool hseStartTimedOut;

}  // namespace

extern "C" void SystemClock_Config(void) {
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  // Try the crystal before touching the PLL so a timeout leaves HSI usable.
  RCC_OscInitTypeDef hse{};
  hse.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  hse.HSEState = RCC_HSE_ON;
  hse.PLL.PLLState = RCC_PLL_NONE;
  const auto hseStatus = HAL_RCC_OscConfig(&hse);
  if (hseStatus != HAL_OK && hseStatus != HAL_TIMEOUT) {
    Error_Handler();
    return;
  }
  const bool useHse = hseStatus == HAL_OK;
  if (!useHse) {
    hse.HSEState = RCC_HSE_OFF;
    if (HAL_RCC_OscConfig(&hse) != HAL_OK) {
      Error_Handler();
      return;
    }
  }

  RCC_OscInitTypeDef osc{};
  osc.OscillatorType = useHse ? RCC_OSCILLATORTYPE_NONE : RCC_OSCILLATORTYPE_HSI;
  osc.HSIState = RCC_HSI_ON;
  osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = useHse ? RCC_PLLSOURCE_HSE : RCC_PLLSOURCE_HSI;
  osc.PLL.PLLM = 8;
  osc.PLL.PLLN = useHse ? 336 : 168;
  osc.PLL.PLLP = RCC_PLLP_DIV2;
  osc.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
    Error_Handler();
    return;
  }

  RCC_ClkInitTypeDef clk{};
  clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV4;
  clk.APB2CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) {
    Error_Handler();
    return;
  }
  hseStartTimedOut = !useHse;
}

f405_clock::Status f405_clock::readStatus() {
  if (__HAL_RCC_GET_SYSCLK_SOURCE() == RCC_SYSCLKSOURCE_STATUS_PLLCLK &&
      __HAL_RCC_GET_FLAG(RCC_FLAG_PLLRDY)) {
    const auto pllSource = __HAL_RCC_GET_PLL_OSCSOURCE();
    if (pllSource == RCC_PLLSOURCE_HSE && __HAL_RCC_GET_FLAG(RCC_FLAG_HSERDY)) {
      return {"CLOCK source=HSE", true};
    }
    if (pllSource == RCC_PLLSOURCE_HSI && __HAL_RCC_GET_FLAG(RCC_FLAG_HSIRDY)) {
      if (hseStartTimedOut) {
        return {"CLOCK source=HSI reason=HSE_TIMEOUT usb_timing=unqualified", true};
      }
      return {"CLOCK source=HSI reason=UNEXPECTED usb_timing=unqualified", false};
    }
  }
  return {"CLOCK source=UNKNOWN usb_timing=unqualified", false};
}

#endif
