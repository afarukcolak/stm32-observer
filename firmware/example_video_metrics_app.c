/**
  ******************************************************************************
  * @file    example_video_metrics_app.c
  * @brief   Copy/paste example for the full Observer video snapshot collector.
  ******************************************************************************
  *
  * This file is documentation-by-example. Do not add it to the build unless you
  * want to adapt the symbol names and the memory inputs to your application.
  */

#include "observer_video_metrics.h"

#include <stddef.h>

#include "main.h"

extern UART_HandleTypeDef huart1;

extern const uint8_t __flash_start__;
extern const uint8_t __flash_end__;
extern const uint8_t __flash_used_end__;
extern uint8_t _end;
extern uint8_t _sccmram;
extern uint8_t _eccmram;
extern uint32_t _Min_Heap_Size;
extern uint32_t _Min_Stack_Size;
extern void *_sbrk(ptrdiff_t incr);

static ObserverHandle observer;
static ObserverVideoMetricsStats stats;
static ObserverVideoMetricsSnapshot snapshot;
static uint32_t frame_count_total;
static uint32_t sample_seq;

void AppVideoMetrics_Init(void)
{
  Observer_InitUart(&observer, &huart1);
  ObserverVideoMetricsSnapshot_Reset(&snapshot);
  ObserverVideoMetricsSnapshot_SetIdentity(&snapshot,
                                          "video_metrics",
                                          "video",
                                          "WAVES",
                                          "WAVES",
                                          240U,
                                          320U,
                                          60U);
  ObserverVideoMetricsStats_Reset(&stats, HAL_GetTick());
}

void AppVideoMetrics_RecordFrame(uint32_t render_cycles,
                                 uint32_t frame_period_cycles,
                                 uint32_t hclk_hz)
{
  frame_count_total++;
  ObserverVideoMetricsStats_RecordFrame(&stats, render_cycles, frame_period_cycles, hclk_hz);
}

void AppVideoMetrics_Tick(uint32_t hclk_hz,
                           uint16_t touchgfx_mcu_load_x10,
                           uint32_t heap_free_bytes,
                           uint32_t stack_min_free_bytes,
                           uint32_t framebuffer_reserved_bytes,
                           uint8_t framebuffer_count,
                           uint8_t framebuffer_location,
                           uint32_t uart_tx_dropped)
{
  uint32_t now_ms = HAL_GetTick();

  if (ObserverVideoMetricsSnapshot_CommitWindow(&snapshot,
                                               &stats,
                                               sample_seq,
                                               now_ms,
                                               hclk_hz,
                                               frame_count_total) == 0U)
  {
    return;
  }
  sample_seq++;

  ObserverVideoMetricsSnapshot_ComputeInternalRam(&snapshot,
                                                  0x20000000U,
                                                  192U * 1024U,
                                                  (uintptr_t)&_sccmram,
                                                  (uintptr_t)&_eccmram,
                                                  (uintptr_t)&_end,
                                                  (uintptr_t)_sbrk(0),
                                                  (uintptr_t)__get_MSP(),
                                                  (uint32_t)&_Min_Heap_Size,
                                                  (uint32_t)&_Min_Stack_Size);
  ObserverVideoMetricsSnapshot_SetTouchGfxLoad(&snapshot, touchgfx_mcu_load_x10);
  ObserverVideoMetricsSnapshot_SetHeapAndStack(&snapshot,
                                               heap_free_bytes,
                                               stack_min_free_bytes);
  ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer(&snapshot,
                                                           framebuffer_reserved_bytes,
                                                           8U * 1024U * 1024U);
  ObserverVideoMetricsSnapshot_ComputeFlash(&snapshot,
                                            (uintptr_t)&__flash_start__,
                                            (uintptr_t)&__flash_end__,
                                            (uintptr_t)&__flash_used_end__);
  ObserverVideoMetricsSnapshot_SetFramebuffer(&snapshot,
                                              framebuffer_reserved_bytes,
                                              240U,
                                              320U,
                                              2U,
                                              framebuffer_count,
                                              framebuffer_location);
  ObserverVideoMetricsSnapshot_SetTransportDrops(&snapshot, uart_tx_dropped);

  /* In a real application, choose one transport path. Both are shown here. */
  (void)ObserverVideoMetricsSnapshot_SendSample(&observer, &snapshot);
  (void)ObserverVideoMetricsSnapshot_SendTelemetryV1(&observer, &snapshot);
}
