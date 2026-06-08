/**
  ******************************************************************************
  * @file    observer_stm32_config_template.h
  * @brief   Optional local config template for observer_stm32.c.
  ******************************************************************************
  *
  * Copy this file next to observer_stm32.c as observer_stm32_config.h when the
  * project is not STM32F4 or when you want to tune the default buffer/timeout.
  */

#ifndef OBSERVER_STM32_CONFIG_H
#define OBSERVER_STM32_CONFIG_H

/* Examples:
 *   STM32F0: "stm32f0xx_hal.h"
 *   STM32F1: "stm32f1xx_hal.h"
 *   STM32F4: "stm32f4xx_hal.h"
 *   STM32H7: "stm32h7xx_hal.h"
 *   STM32U5: "stm32u5xx_hal.h"
 */
#define OBSERVER_STM32_HAL_HEADER "stm32f4xx_hal.h"

/* Full video snapshots contain many metrics with long names. */
#define OBSERVER_TX_BUFFER_SIZE 4096U

/* 115200 baud needs a longer timeout for full JSON snapshots. */
#define OBSERVER_UART_TIMEOUT_MS 300U

#endif /* OBSERVER_STM32_CONFIG_H */
