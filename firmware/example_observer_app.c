/**
  ******************************************************************************
  * @file    example_observer_app.c
  * @brief   Copy/paste example for adding Observer to an STM32 application.
  ******************************************************************************
  *
 * This file is documentation-by-example. Do not add it to the build unless you
 * want to adapt the function names to your application.
 *
 * For the full video snapshot collector, see example_video_metrics_app.c and
 * observer_video_metrics.h/.c.
  */

#include "observer_stm32.h"

#include "main.h"

extern UART_HandleTypeDef huart1;

/*
 * Repo-specific collector map:
 *   VideoLoadCpuFpsss_Tick()
 *     -> Video_UpdateStatsIfNeeded()
 *     -> Video_UpdateMemoryMetrics()
 *     -> Video_UpdateFlashMetrics()
 *     -> Video_EmitMetrics()
 *
 * The JSON snapshot emitted by this project carries:
 *   seq, uptime_ms, ms, scene, width, height, target_fps, frame_count,
 *   frame_count_total, actual_fps, cpu_load_percent, avg_render_ms,
 *   max_render_ms, min_render_ms, jitter_ms, render_load_percent,
 *   deadline_miss_count, deadline_miss_percent, dropped_frames_total,
 *   dropped_frames_1s, dropped_frames_per_sec, internal_ram_percent,
 *   internal_ram_used_bytes, internal_ram_total_bytes, sdram_percent,
 *   sdram_used_bytes, sdram_total_bytes, flash_percent, flash_used_bytes,
 *   flash_total_bytes.
 *
 * TELM v1 is the compact path for framebuffer_bytes/framebuffer_width/
 * framebuffer_height/framebuffer_bpp/framebuffer_count/framebuffer_location
 * plus bus.uart_tx_dropped.
 */

static ObserverHandle observer;
static uint32_t observer_last_emit_ms;
static uint32_t observer_loop_count;

void AppObserver_Init(void)
{
  Observer_InitUart(&observer, &huart1);
  Observer_SetTimeout(&observer, 20U);
  observer_last_emit_ms = HAL_GetTick();
}

void AppObserver_Tick(void)
{
  uint32_t now_ms = HAL_GetTick();

  observer_loop_count++;
  if ((now_ms - observer_last_emit_ms) < 1000U)
  {
    return;
  }
  observer_last_emit_ms = now_ms;

  {
    ObserverMetric metrics[] =
    {
      Observer_MetricU32("loop_count", observer_loop_count),
      Observer_MetricU32("uart_dropped_writes", Observer_GetDroppedWrites(&observer))
    };
    ObserverSample sample =
    {
      .type = "app_metrics",
      .family = "app",
      .title = "main_loop",
      .metrics = metrics,
      .metric_count = (uint16_t)OBSERVER_ARRAY_LEN(metrics)
    };

    (void)Observer_SendSample(&observer, &sample);
  }
}
