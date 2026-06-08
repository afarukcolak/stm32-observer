/**
  ******************************************************************************
  * @file    app_observer_stm32f429_disco.c
  * @brief   STM32F429I-DISCO Observer adapter.
  ******************************************************************************
  */

#include "app_observer.h"

#include <stdint.h>

#include "stm32f4xx.h"
#include "hal_stm_lvgl/tft/tft.h"
#include "lvgl/lvgl.h"
#include "observer_stm32.h"
#include "observer_video_metrics.h"

#define APP_OBSERVER_TARGET_FPS 60U
#define APP_OBSERVER_MAIN_RAM_START 0x20000000U
#define APP_OBSERVER_MAIN_RAM_BYTES (192U * 1024U)
#define APP_OBSERVER_CCM_RAM_BYTES (64U * 1024U)
#define APP_OBSERVER_SDRAM_BYTES (8U * 1024U * 1024U)
#define APP_OBSERVER_FRAMEBUFFER_BYTES (TFT_HOR_RES * TFT_VER_RES * 2U)

static UART_HandleTypeDef observer_uart;
static ObserverHandle observer;
static uint32_t observer_last_ms;
static uint32_t observer_sample_seq;
static uint32_t observer_frame_count_total;
static uint32_t observer_dropped_frames_total;
static uint64_t observer_active_cycles;

static void AppObserver_EnableCycleCounter(void);
static void AppObserver_ResetWindow(uint32_t now_ms);
static void AppObserver_SendSnapshot(uint32_t now_ms);
static void AppObserver_SetMemoryMetrics(ObserverVideoMetricsSnapshot *snapshot);
static uint32_t AppObserver_GetCurrentMsp(void);
static void MX_USART1_UART_Init(void);

extern uint8_t _end;
extern uint8_t _sccmram;
extern uint8_t _eccmram;
extern uint8_t _estack;
extern uint32_t _Min_Heap_Size;
extern uint32_t _Min_Stack_Size;
extern const uint8_t __flash_start__;
extern const uint8_t __flash_end__;
extern const uint8_t __flash_used_end__;
extern char *_sbrk(int incr);

void AppObserver_Init(void)
{
  AppObserver_EnableCycleCounter();
  MX_USART1_UART_Init();
  Observer_InitUart(&observer, &observer_uart);
  tft_monitor_reset();
  AppObserver_ResetWindow(HAL_GetTick());
}

void AppObserver_LvTaskHandler(void)
{
  uint32_t render_start_cycles;
  uint32_t render_cycles;
  uint32_t now_ms;

  render_start_cycles = DWT->CYCCNT;
  lv_task_handler();
  render_cycles = DWT->CYCCNT - render_start_cycles;
  observer_active_cycles += render_cycles;

  now_ms = HAL_GetTick();
  if ((now_ms - observer_last_ms) >= 1000U)
  {
    AppObserver_SendSnapshot(now_ms);
  }
}

static void AppObserver_EnableCycleCounter(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void AppObserver_ResetWindow(uint32_t now_ms)
{
  observer_last_ms = now_ms;
  observer_active_cycles = 0ULL;
}

static void AppObserver_SendSnapshot(uint32_t now_ms)
{
  ObserverVideoMetricsSnapshot snapshot;
  TftMonitorMetrics tft_metrics;
  uint32_t elapsed_ms = now_ms - observer_last_ms;
  uint32_t hclk_hz = HAL_RCC_GetHCLKFreq();
  uint32_t avg_render_us = 0U;
  uint32_t min_render_us = 0U;
  uint32_t max_render_us = 0U;
  uint32_t render_load_x10 = 0U;
  uint32_t actual_fps_x10 = 0U;
  uint64_t cpu_load_x10 = 0ULL;

  if (elapsed_ms == 0U)
  {
    elapsed_ms = 1U;
  }

  tft_monitor_get_and_reset(&tft_metrics);
  observer_frame_count_total += tft_metrics.frame_count;
  observer_dropped_frames_total += tft_metrics.dropped_frames;

  if (tft_metrics.frame_count > 0U)
  {
    actual_fps_x10 = (tft_metrics.frame_count * 10000U) / elapsed_ms;
    avg_render_us = (tft_metrics.render_time_total_ms * 1000U) / tft_metrics.frame_count;
    min_render_us = tft_metrics.render_time_min_ms * 1000U;
    max_render_us = tft_metrics.render_time_max_ms * 1000U;
    render_load_x10 = (tft_metrics.render_time_total_ms * 1000U) / elapsed_ms;
    if (render_load_x10 > 1000U)
    {
      render_load_x10 = 1000U;
    }
  }

  if ((hclk_hz != 0U) && (elapsed_ms != 0U))
  {
    cpu_load_x10 = (observer_active_cycles * 1000000ULL) /
                   ((uint64_t)hclk_hz * (uint64_t)elapsed_ms);
    if (cpu_load_x10 > 1000ULL)
    {
      cpu_load_x10 = 1000ULL;
    }
  }

  ObserverVideoMetricsSnapshot_Reset(&snapshot);
  ObserverVideoMetricsSnapshot_SetIdentity(&snapshot,
                                           "video_metrics",
                                           "video",
                                           "lv_demo_widgets",
                                           "lv_demo_widgets",
                                           TFT_HOR_RES,
                                           TFT_VER_RES,
                                           APP_OBSERVER_TARGET_FPS);
  snapshot.seq = observer_sample_seq++;
  snapshot.uptime_ms = now_ms;
  snapshot.ms = now_ms;
  snapshot.frame_count = tft_metrics.frame_count;
  snapshot.frame_count_total = observer_frame_count_total;
  snapshot.actual_fps_x10 = (uint16_t)actual_fps_x10;
  snapshot.cpu_load_x10 = (uint16_t)cpu_load_x10;
  snapshot.render_load_x10 = (uint16_t)render_load_x10;
  snapshot.avg_render_us = avg_render_us;
  snapshot.min_render_us = min_render_us;
  snapshot.max_render_us = max_render_us;
  snapshot.jitter_us = (max_render_us >= min_render_us) ? (max_render_us - min_render_us) : 0U;
  snapshot.deadline_miss_count = tft_metrics.deadline_miss_count;
  snapshot.deadline_miss_percent_x10 =
    (tft_metrics.frame_count > 0U) ?
    (uint16_t)((tft_metrics.deadline_miss_count * 1000U) / tft_metrics.frame_count) : 0U;
  snapshot.dropped_frames_total = observer_dropped_frames_total;
  snapshot.dropped_frames_1s = tft_metrics.dropped_frames;
  snapshot.dropped_frames_per_sec_x10 = (uint16_t)((tft_metrics.dropped_frames * 10000U) / elapsed_ms);

  AppObserver_SetMemoryMetrics(&snapshot);
  ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer(&snapshot,
                                                           APP_OBSERVER_FRAMEBUFFER_BYTES,
                                                           APP_OBSERVER_SDRAM_BYTES);
  ObserverVideoMetricsSnapshot_ComputeFlash(&snapshot,
                                            (uintptr_t)&__flash_start__,
                                            (uintptr_t)&__flash_end__,
                                            (uintptr_t)&__flash_used_end__);
  ObserverVideoMetricsSnapshot_SetFramebuffer(&snapshot,
                                              APP_OBSERVER_FRAMEBUFFER_BYTES,
                                              TFT_HOR_RES,
                                              TFT_VER_RES,
                                              2U,
                                              1U,
                                              2U);
  ObserverVideoMetricsSnapshot_SetTransportDrops(&snapshot, Observer_GetDroppedWrites(&observer));

  (void)ObserverVideoMetricsSnapshot_SendSample(&observer, &snapshot);
  AppObserver_ResetWindow(now_ms);
}

static void AppObserver_SetMemoryMetrics(ObserverVideoMetricsSnapshot *snapshot)
{
  uintptr_t static_end = (uintptr_t)&_end;
  uintptr_t heap_end = (uintptr_t)_sbrk(0);
  uintptr_t msp = (uintptr_t)AppObserver_GetCurrentMsp();
  uintptr_t estack = (uintptr_t)&_estack;
  uint32_t min_heap_size = (uint32_t)&_Min_Heap_Size;
  uint32_t min_stack_size = (uint32_t)&_Min_Stack_Size;
  uint32_t static_used = 0U;
  uint32_t heap_used = 0U;
  uint32_t heap_reserved;
  uint32_t stack_used = 0U;
  uint32_t stack_headroom = 0U;
  uint32_t ccm_used = 0U;
  uint32_t ram_used;
  uint32_t ram_total = APP_OBSERVER_MAIN_RAM_BYTES + APP_OBSERVER_CCM_RAM_BYTES;

  if (static_end > APP_OBSERVER_MAIN_RAM_START)
  {
    static_used = (uint32_t)(static_end - APP_OBSERVER_MAIN_RAM_START);
  }
  if ((heap_end != UINTPTR_MAX) && (heap_end > static_end))
  {
    heap_used = (uint32_t)(heap_end - static_end);
  }

  heap_reserved = (heap_used > min_heap_size) ? heap_used : min_heap_size;

  if ((msp < estack) && (msp > APP_OBSERVER_MAIN_RAM_START))
  {
    stack_used = (uint32_t)(estack - msp);
  }
  if (stack_used < min_stack_size)
  {
    stack_used = min_stack_size;
  }
  if ((msp > heap_end) && (heap_end != UINTPTR_MAX))
  {
    stack_headroom = (uint32_t)(msp - heap_end);
  }
  if ((uintptr_t)&_eccmram > (uintptr_t)&_sccmram)
  {
    ccm_used = (uint32_t)((uintptr_t)&_eccmram - (uintptr_t)&_sccmram);
  }

  ram_used = static_used + heap_reserved + stack_used + ccm_used;
  if (ram_used > ram_total)
  {
    ram_used = ram_total;
  }

  snapshot->internal_ram_total_bytes = ram_total;
  snapshot->internal_ram_used_bytes = ram_used;
  snapshot->internal_ram_free_bytes = ram_total - ram_used;
  snapshot->internal_ram_percent = (uint8_t)(((uint64_t)ram_used * 100ULL) / ram_total);
  ObserverVideoMetricsSnapshot_SetHeapAndStack(snapshot,
                                               (stack_headroom > min_stack_size) ?
                                               (stack_headroom - min_stack_size) : 0U,
                                               stack_headroom);
}

static uint32_t AppObserver_GetCurrentMsp(void)
{
  return __get_MSP();
}

static void MX_USART1_UART_Init(void)
{
  observer_uart.Instance = USART1;
  observer_uart.Init.BaudRate = 115200;
  observer_uart.Init.WordLength = UART_WORDLENGTH_8B;
  observer_uart.Init.StopBits = UART_STOPBITS_1;
  observer_uart.Init.Parity = UART_PARITY_NONE;
  observer_uart.Init.Mode = UART_MODE_TX_RX;
  observer_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  observer_uart.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&observer_uart) != HAL_OK)
  {
    while (1) {}
  }
}

void HAL_UART_MspInit(UART_HandleTypeDef* huart)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (huart->Instance == USART1)
  {
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  }
}
