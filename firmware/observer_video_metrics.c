/**
  ******************************************************************************
  * @file    observer_video_metrics.c
  * @brief   Portable collector helpers for the full Observer video snapshot.
  ******************************************************************************
  */

#include "observer_video_metrics.h"

#include <string.h>

static uint32_t ObserverVideoMetrics_MinU32(uint32_t a, uint32_t b)
{
  return (a < b) ? a : b;
}

static uint32_t ObserverVideoMetrics_SafeElapsedMs(uint32_t now_ms, uint32_t start_ms)
{
  uint32_t elapsed_ms = now_ms - start_ms;

  if (elapsed_ms == 0U)
  {
    elapsed_ms = 1U;
  }

  return elapsed_ms;
}

static uint32_t ObserverVideoMetrics_UsToMsX10(uint32_t us)
{
  return (us + 50U) / 100U;
}

void ObserverVideoMetricsStats_Reset(ObserverVideoMetricsStats *stats,
                                     uint32_t now_ms)
{
  if (stats == NULL)
  {
    return;
  }

  stats->window_start_ms = now_ms;
  stats->frames = 0U;
  stats->active_cycles = 0ULL;
  stats->render_us_total = 0ULL;
  stats->render_us_min = UINT32_MAX;
  stats->render_us_max = 0U;
  stats->deadline_miss_count = 0U;
  stats->dropped_frames_total = 0U;
  stats->dropped_frames_1s = 0U;
}

void ObserverVideoMetricsStats_RecordFrame(ObserverVideoMetricsStats *stats,
                                           uint32_t render_cycles,
                                           uint32_t frame_period_cycles,
                                           uint32_t hclk_hz)
{
  uint32_t render_us;

  if ((stats == NULL) || (hclk_hz == 0U))
  {
    return;
  }

  render_us = (uint32_t)((((uint64_t)render_cycles * 1000000ULL) +
                          ((uint64_t)hclk_hz / 2ULL)) /
                         (uint64_t)hclk_hz);

  stats->active_cycles += render_cycles;
  stats->render_us_total += render_us;
  stats->frames++;

  if (render_us < stats->render_us_min)
  {
    stats->render_us_min = render_us;
  }
  if (render_us > stats->render_us_max)
  {
    stats->render_us_max = render_us;
  }

  if ((frame_period_cycles != 0U) && (render_cycles > frame_period_cycles))
  {
    uint32_t dropped = ((render_cycles + frame_period_cycles - 1U) /
                        frame_period_cycles) - 1U;

    if (dropped == 0U)
    {
      dropped = 1U;
    }

    stats->deadline_miss_count++;
    stats->dropped_frames_total += dropped;
    stats->dropped_frames_1s += dropped;
  }
}

void ObserverVideoMetricsSnapshot_Reset(ObserverVideoMetricsSnapshot *snapshot)
{
  if (snapshot != NULL)
  {
    memset(snapshot, 0, sizeof(*snapshot));
  }
}

void ObserverVideoMetricsSnapshot_SetIdentity(ObserverVideoMetricsSnapshot *snapshot,
                                              const char *type,
                                              const char *family,
                                              const char *title,
                                              const char *scene,
                                              uint16_t width,
                                              uint16_t height,
                                              uint16_t target_fps)
{
  if (snapshot == NULL)
  {
    return;
  }

  snapshot->type = type;
  snapshot->family = family;
  snapshot->title = title;
  snapshot->scene = scene;
  snapshot->width = width;
  snapshot->height = height;
  snapshot->target_fps = target_fps;
}

void ObserverVideoMetricsSnapshot_SetTouchGfxLoad(ObserverVideoMetricsSnapshot *snapshot,
                                                  uint16_t touchgfx_mcu_load_x10)
{
  if (snapshot != NULL)
  {
    snapshot->touchgfx_mcu_load_x10 = touchgfx_mcu_load_x10;
  }
}

void ObserverVideoMetricsSnapshot_SetHeapAndStack(ObserverVideoMetricsSnapshot *snapshot,
                                                  uint32_t heap_free_bytes,
                                                  uint32_t stack_min_free_bytes)
{
  if (snapshot != NULL)
  {
    snapshot->heap_free_bytes = heap_free_bytes;
    snapshot->stack_min_free_bytes = stack_min_free_bytes;
  }
}

void ObserverVideoMetricsSnapshot_SetSdram(ObserverVideoMetricsSnapshot *snapshot,
                                           uint32_t used_bytes,
                                           uint32_t total_bytes)
{
  if (snapshot == NULL)
  {
    return;
  }

  snapshot->sdram_used_bytes = used_bytes;
  snapshot->sdram_total_bytes = total_bytes;
  snapshot->sdram_free_bytes = (used_bytes <= total_bytes) ? (total_bytes - used_bytes) : 0U;
  snapshot->sdram_percent = (total_bytes != 0U) ?
    (uint8_t)(((uint64_t)used_bytes * 100ULL) / (uint64_t)total_bytes) : 0U;
}

void ObserverVideoMetricsSnapshot_SetFlash(ObserverVideoMetricsSnapshot *snapshot,
                                           uint32_t used_bytes,
                                           uint32_t total_bytes)
{
  if (snapshot == NULL)
  {
    return;
  }

  snapshot->flash_used_bytes = used_bytes;
  snapshot->flash_total_bytes = total_bytes;
  snapshot->flash_free_bytes = (used_bytes <= total_bytes) ? (total_bytes - used_bytes) : 0U;
  snapshot->flash_percent = (total_bytes != 0U) ?
    (uint8_t)(((uint64_t)used_bytes * 100ULL) / (uint64_t)total_bytes) : 0U;
}

void ObserverVideoMetricsSnapshot_SetFramebuffer(ObserverVideoMetricsSnapshot *snapshot,
                                                 uint32_t framebuffer_bytes,
                                                 uint16_t width,
                                                 uint16_t height,
                                                 uint8_t bpp,
                                                 uint8_t count,
                                                 uint8_t location)
{
  if (snapshot == NULL)
  {
    return;
  }

  snapshot->framebuffer_bytes = framebuffer_bytes;
  snapshot->framebuffer_width = width;
  snapshot->framebuffer_height = height;
  snapshot->framebuffer_bpp = bpp;
  snapshot->framebuffer_count = count;
  snapshot->framebuffer_location = location;
}

void ObserverVideoMetricsSnapshot_SetTransportDrops(ObserverVideoMetricsSnapshot *snapshot,
                                                    uint32_t uart_tx_dropped)
{
  if (snapshot != NULL)
  {
    snapshot->uart_tx_dropped = uart_tx_dropped;
  }
}

uint32_t ObserverVideoMetricsFramebufferBytes(uint16_t width,
                                              uint16_t height,
                                              uint8_t bpp,
                                              uint8_t count)
{
  uint64_t single;
  uint64_t total;

  if ((width == 0U) || (height == 0U) || (bpp == 0U) || (count == 0U))
  {
    return 0U;
  }

  single = (uint64_t)width * (uint64_t)height * (uint64_t)bpp;
  single /= 8ULL;
  total = single * (uint64_t)count;
  if (total > 0xFFFFFFFFULL)
  {
    total = 0xFFFFFFFFULL;
  }

  return (uint32_t)total;
}

void ObserverVideoMetricsSnapshot_ComputeInternalRam(ObserverVideoMetricsSnapshot *snapshot,
                                                     uintptr_t main_ram_start,
                                                     uint32_t main_ram_bytes,
                                                     uintptr_t ccmram_start,
                                                     uintptr_t ccmram_end,
                                                     uintptr_t static_data_end,
                                                     uintptr_t heap_end,
                                                     uintptr_t stack_pointer,
                                                     uintptr_t estack,
                                                     uint32_t min_heap_size,
                                                     uint32_t min_stack_size)
{
  uint32_t main_ram_static = 0U;
  uint32_t ccm_ram_static = 0U;
  uint32_t ram_heap = 0U;
  uint32_t ram_stack = 0U;
  uint32_t ram_used;
  uint32_t ccm_bytes = 0U;

  if (snapshot == NULL)
  {
    return;
  }

  if (ccmram_end > ccmram_start)
  {
    ccm_bytes = (uint32_t)(ccmram_end - ccmram_start);
  }

  if ((static_data_end > main_ram_start) && (static_data_end <= (main_ram_start + main_ram_bytes)))
  {
    main_ram_static = (uint32_t)(static_data_end - main_ram_start);
  }

  if ((heap_end != UINTPTR_MAX) &&
      (heap_end > static_data_end) &&
      (heap_end < estack))
  {
    ram_heap = (uint32_t)(heap_end - static_data_end);
  }
  if (ram_heap < min_heap_size)
  {
    ram_heap = min_heap_size;
  }

  if ((stack_pointer > (uintptr_t)main_ram_start) && (stack_pointer < estack))
  {
    ram_stack = (uint32_t)(estack - stack_pointer);
  }
  if (ram_stack < min_stack_size)
  {
    ram_stack = min_stack_size;
  }

  ccm_ram_static = ccm_bytes;
  ram_used = main_ram_static + ccm_ram_static + ram_heap + ram_stack;
  if (ram_used > (main_ram_bytes + ccm_bytes))
  {
    ram_used = main_ram_bytes + ccm_bytes;
  }

  snapshot->internal_ram_used_bytes = ram_used;
  snapshot->internal_ram_total_bytes = main_ram_bytes + ccm_bytes;
  snapshot->internal_ram_free_bytes =
    (snapshot->internal_ram_total_bytes > snapshot->internal_ram_used_bytes) ?
    (snapshot->internal_ram_total_bytes - snapshot->internal_ram_used_bytes) : 0U;
  snapshot->internal_ram_percent = (snapshot->internal_ram_total_bytes != 0U) ?
    (uint8_t)(((uint64_t)snapshot->internal_ram_used_bytes * 100ULL) /
              (uint64_t)snapshot->internal_ram_total_bytes) : 0U;
}

void ObserverVideoMetricsSnapshot_ComputeFlash(ObserverVideoMetricsSnapshot *snapshot,
                                               uintptr_t flash_start,
                                               uintptr_t flash_end,
                                               uintptr_t flash_used_end)
{
  uint32_t flash_total;
  uint32_t flash_used;

  if (snapshot == NULL)
  {
    return;
  }

  snapshot->flash_used_bytes = 0U;
  snapshot->flash_total_bytes = 0U;
  snapshot->flash_free_bytes = 0U;
  snapshot->flash_percent = 0U;

  if (flash_end <= flash_start)
  {
    return;
  }

  flash_total = (uint32_t)(flash_end - flash_start);
  if (flash_used_end < flash_start)
  {
    flash_used_end = flash_start;
  }
  else if (flash_used_end > flash_end)
  {
    flash_used_end = flash_end;
  }

  flash_used = (uint32_t)(flash_used_end - flash_start);
  ObserverVideoMetricsSnapshot_SetFlash(snapshot, flash_used, flash_total);
}

void ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer(ObserverVideoMetricsSnapshot *snapshot,
                                                              uint32_t framebuffer_reserved_bytes,
                                                              uint32_t sdram_total_bytes)
{
  if (snapshot == NULL)
  {
    return;
  }

  ObserverVideoMetricsSnapshot_SetSdram(snapshot,
                                        framebuffer_reserved_bytes,
                                        sdram_total_bytes);
}

uint8_t ObserverVideoMetricsSnapshot_CommitWindow(ObserverVideoMetricsSnapshot *snapshot,
                                                  ObserverVideoMetricsStats *stats,
                                                  uint32_t seq,
                                                  uint32_t uptime_ms,
                                                  uint32_t hclk_hz,
                                                  uint32_t total_frame_count)
{
  uint32_t elapsed_ms;
  uint32_t frames;
  uint32_t avg_render_us;
  uint64_t cpu_load_x10;
  uint32_t render_load_x10;

  if ((snapshot == NULL) || (stats == NULL))
  {
    return 0U;
  }

  elapsed_ms = ObserverVideoMetrics_SafeElapsedMs(uptime_ms, stats->window_start_ms);
  if (elapsed_ms < 1000U)
  {
    return 0U;
  }

  frames = stats->frames;
  avg_render_us = 0U;
  if (frames > 0U)
  {
    avg_render_us = (uint32_t)(stats->render_us_total / frames);
  }

  snapshot->seq = seq;
  snapshot->uptime_ms = uptime_ms;
  snapshot->ms = uptime_ms;
  snapshot->frame_count = frames;
  snapshot->frame_count_total = total_frame_count;
  snapshot->actual_fps_x10 = (uint16_t)((frames * 10000U) / elapsed_ms);

  if ((hclk_hz != 0U) && (elapsed_ms != 0U))
  {
    cpu_load_x10 = (stats->active_cycles * 1000000ULL) /
                   ((uint64_t)hclk_hz * (uint64_t)elapsed_ms);
    if (cpu_load_x10 > 1000ULL)
    {
      cpu_load_x10 = 1000ULL;
    }
  }
  else
  {
    cpu_load_x10 = 0ULL;
  }
  snapshot->cpu_load_x10 = (uint16_t)cpu_load_x10;

  render_load_x10 = (uint32_t)(stats->render_us_total / elapsed_ms);
  render_load_x10 = ObserverVideoMetrics_MinU32(render_load_x10, 1000U);
  snapshot->render_load_x10 = (uint16_t)render_load_x10;
  snapshot->avg_render_us = avg_render_us;
  snapshot->max_render_us = stats->render_us_max;
  snapshot->min_render_us = (stats->render_us_min == UINT32_MAX) ? 0U : stats->render_us_min;
  snapshot->jitter_us = snapshot->max_render_us - snapshot->min_render_us;
  snapshot->deadline_miss_count = stats->deadline_miss_count;
  snapshot->deadline_miss_percent_x10 =
    (frames > 0U) ? (uint16_t)((stats->deadline_miss_count * 1000U) / frames) : 0U;
  snapshot->dropped_frames_total = stats->dropped_frames_total;
  snapshot->dropped_frames_1s = stats->dropped_frames_1s;
  snapshot->dropped_frames_per_sec_x10 =
    (uint16_t)((stats->dropped_frames_1s * 10000U) / elapsed_ms);

  stats->window_start_ms = uptime_ms;
  stats->frames = 0U;
  stats->active_cycles = 0ULL;
  stats->render_us_total = 0ULL;
  stats->render_us_min = UINT32_MAX;
  stats->render_us_max = 0U;
  stats->deadline_miss_count = 0U;
  stats->dropped_frames_1s = 0U;

  return 1U;
}

size_t ObserverVideoMetricsSnapshot_BuildMetrics(const ObserverVideoMetricsSnapshot *snapshot,
                                                 ObserverMetric *metrics,
                                                 size_t max_metrics)
{
  size_t count = 0U;

  if ((snapshot == NULL) || (metrics == NULL) || (max_metrics == 0U))
  {
    return 0U;
  }

#define OBSERVER_VIDEO_APPEND(metric_) \
  do { \
    if (count < max_metrics) \
    { \
      metrics[count++] = (metric_); \
    } \
  } while (0)

  OBSERVER_VIDEO_APPEND(Observer_MetricU32("ms", snapshot->ms));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("width", snapshot->width));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("height", snapshot->height));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("target_fps", snapshot->target_fps));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("actual_fps", snapshot->actual_fps_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("fps", snapshot->actual_fps_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("cpu_load_percent", snapshot->cpu_load_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("touchgfx_mcu_load_pct", snapshot->touchgfx_mcu_load_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("render_time_avg_us", snapshot->avg_render_us));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("max_render_us", snapshot->max_render_us));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("min_render_us", snapshot->min_render_us));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("jitter_us", snapshot->jitter_us));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("avg_render_ms", (int32_t)ObserverVideoMetrics_UsToMsX10(snapshot->avg_render_us)));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("max_render_ms", (int32_t)ObserverVideoMetrics_UsToMsX10(snapshot->max_render_us)));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("min_render_ms", (int32_t)ObserverVideoMetrics_UsToMsX10(snapshot->min_render_us)));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("jitter_ms", (int32_t)ObserverVideoMetrics_UsToMsX10(snapshot->jitter_us)));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("render_load_percent", snapshot->render_load_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("frame_count", snapshot->frame_count));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("frame_count_total", snapshot->frame_count_total));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("deadline_miss_count", snapshot->deadline_miss_count));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("deadline_miss_percent", snapshot->deadline_miss_percent_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("dropped_frames_total", snapshot->dropped_frames_total));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("dropped_frames_1s", snapshot->dropped_frames_1s));
  OBSERVER_VIDEO_APPEND(Observer_MetricX10("dropped_frames_per_sec", snapshot->dropped_frames_per_sec_x10));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("internal_ram_percent", snapshot->internal_ram_percent));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("internal_ram_used_bytes", snapshot->internal_ram_used_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("internal_ram_total_bytes", snapshot->internal_ram_total_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("internal_ram_free_bytes", snapshot->internal_ram_free_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("sdram_percent", snapshot->sdram_percent));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("sdram_used_bytes", snapshot->sdram_used_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("sdram_total_bytes", snapshot->sdram_total_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("sdram_free_bytes", snapshot->sdram_free_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("flash_percent", snapshot->flash_percent));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("flash_used_bytes", snapshot->flash_used_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("flash_total_bytes", snapshot->flash_total_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("flash_free_bytes", snapshot->flash_free_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("heap_free_bytes", snapshot->heap_free_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("stack_min_free_bytes", snapshot->stack_min_free_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_bytes", snapshot->framebuffer_bytes));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_width", snapshot->framebuffer_width));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_height", snapshot->framebuffer_height));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_bpp", snapshot->framebuffer_bpp));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_count", snapshot->framebuffer_count));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("framebuffer_location_code", snapshot->framebuffer_location));
  OBSERVER_VIDEO_APPEND(Observer_MetricU32("uart_tx_dropped", snapshot->uart_tx_dropped));

#undef OBSERVER_VIDEO_APPEND

  return count;
}

ObserverStatus ObserverVideoMetricsSnapshot_SendSample(ObserverHandle *observer,
                                                        const ObserverVideoMetricsSnapshot *snapshot)
{
  ObserverMetric metrics[OBSERVER_VIDEO_METRICS_MAX];
  ObserverSample sample;
  size_t metric_count;

  if ((observer == NULL) || (snapshot == NULL))
  {
    return OBSERVER_ERROR;
  }

  metric_count = ObserverVideoMetricsSnapshot_BuildMetrics(snapshot, metrics, OBSERVER_VIDEO_METRICS_MAX);
  sample.type = (snapshot->type != NULL) ? snapshot->type : "video_metrics";
  sample.family = (snapshot->family != NULL) ? snapshot->family : "video";
  sample.title = (snapshot->title != NULL) ? snapshot->title : snapshot->scene;
  sample.metrics = metrics;
  sample.metric_count = (uint16_t)metric_count;

  return Observer_SendSample(observer, &sample);
}

ObserverStatus ObserverVideoMetricsSnapshot_SendTelemetryV1(ObserverHandle *observer,
                                                            const ObserverVideoMetricsSnapshot *snapshot)
{
  ObserverTelemetryV1 telm;

  if ((observer == NULL) || (snapshot == NULL))
  {
    return OBSERVER_ERROR;
  }

  memset(&telm, 0, sizeof(telm));
  telm.cpu_load_x10 = snapshot->cpu_load_x10;
  telm.touchgfx_mcu_load_x10 = snapshot->touchgfx_mcu_load_x10;
  telm.fps_x10 = snapshot->actual_fps_x10;
  telm.render_time_avg_us = (snapshot->avg_render_us > UINT16_MAX) ? UINT16_MAX : (uint16_t)snapshot->avg_render_us;
  telm.sram_total = snapshot->internal_ram_total_bytes;
  telm.sram_used = snapshot->internal_ram_used_bytes;
  telm.sram_free = snapshot->internal_ram_free_bytes;
  telm.heap_free = snapshot->heap_free_bytes;
  telm.stack_min_free = snapshot->stack_min_free_bytes;
  telm.sdram_total = snapshot->sdram_total_bytes;
  telm.sdram_used = snapshot->sdram_used_bytes;
  telm.sdram_free = snapshot->sdram_free_bytes;
  telm.framebuffer_bytes = snapshot->framebuffer_bytes;
  telm.framebuffer_width = snapshot->framebuffer_width;
  telm.framebuffer_height = snapshot->framebuffer_height;
  telm.framebuffer_bpp = snapshot->framebuffer_bpp;
  telm.framebuffer_count = snapshot->framebuffer_count;
  telm.framebuffer_location = snapshot->framebuffer_location;
  telm.uart_tx_dropped = snapshot->uart_tx_dropped;

  return Observer_SendTelemetryV1(observer, &telm);
}
