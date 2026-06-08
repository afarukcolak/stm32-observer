/**
  ******************************************************************************
  * @file    observer_video_metrics.h
  * @brief   Portable collector helpers for the full Observer video snapshot.
  ******************************************************************************
  *
  * This module extracts the measurement logic used by the repository's video
  * demo into a reusable helper. It does not render frames; it only computes the
  * metrics that the dashboard expects and packages them for `Observer_SendSample`
  * or `Observer_SendTelemetryV1`.
  */

#ifndef OBSERVER_VIDEO_METRICS_H
#define OBSERVER_VIDEO_METRICS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "observer_stm32.h"

#ifndef OBSERVER_VIDEO_METRICS_MAX
#define OBSERVER_VIDEO_METRICS_MAX 48U
#endif

typedef struct
{
  uint32_t window_start_ms;
  uint32_t frames;
  uint64_t active_cycles;
  uint64_t render_us_total;
  uint32_t render_us_min;
  uint32_t render_us_max;
  uint32_t deadline_miss_count;
  uint32_t dropped_frames_total;
  uint32_t dropped_frames_1s;
} ObserverVideoMetricsStats;

typedef struct
{
  const char *type;
  const char *family;
  const char *title;
  const char *scene;
  uint32_t seq;
  uint32_t uptime_ms;
  uint32_t ms;
  uint16_t width;
  uint16_t height;
  uint16_t target_fps;
  uint16_t touchgfx_mcu_load_x10;
  uint32_t frame_count;
  uint32_t frame_count_total;
  uint16_t actual_fps_x10;
  uint16_t cpu_load_x10;
  uint16_t render_load_x10;
  uint32_t avg_render_us;
  uint32_t max_render_us;
  uint32_t min_render_us;
  uint32_t jitter_us;
  uint32_t deadline_miss_count;
  uint16_t deadline_miss_percent_x10;
  uint32_t dropped_frames_total;
  uint32_t dropped_frames_1s;
  uint16_t dropped_frames_per_sec_x10;
  uint8_t internal_ram_percent;
  uint32_t internal_ram_used_bytes;
  uint32_t internal_ram_total_bytes;
  uint32_t internal_ram_free_bytes;
  uint8_t sdram_percent;
  uint32_t sdram_used_bytes;
  uint32_t sdram_total_bytes;
  uint32_t sdram_free_bytes;
  uint8_t flash_percent;
  uint32_t flash_used_bytes;
  uint32_t flash_total_bytes;
  uint32_t flash_free_bytes;
  uint32_t heap_free_bytes;
  uint32_t stack_min_free_bytes;
  uint32_t framebuffer_bytes;
  uint16_t framebuffer_width;
  uint16_t framebuffer_height;
  uint8_t framebuffer_bpp;
  uint8_t framebuffer_count;
  uint8_t framebuffer_location;
  uint32_t uart_tx_dropped;
} ObserverVideoMetricsSnapshot;

void ObserverVideoMetricsStats_Reset(ObserverVideoMetricsStats *stats,
                                     uint32_t now_ms);
void ObserverVideoMetricsStats_RecordFrame(ObserverVideoMetricsStats *stats,
                                           uint32_t render_cycles,
                                           uint32_t frame_period_cycles,
                                           uint32_t hclk_hz);

void ObserverVideoMetricsSnapshot_Reset(ObserverVideoMetricsSnapshot *snapshot);
void ObserverVideoMetricsSnapshot_SetIdentity(ObserverVideoMetricsSnapshot *snapshot,
                                              const char *type,
                                              const char *family,
                                              const char *title,
                                              const char *scene,
                                              uint16_t width,
                                              uint16_t height,
                                              uint16_t target_fps);
void ObserverVideoMetricsSnapshot_SetTouchGfxLoad(ObserverVideoMetricsSnapshot *snapshot,
                                                  uint16_t touchgfx_mcu_load_x10);
void ObserverVideoMetricsSnapshot_SetHeapAndStack(ObserverVideoMetricsSnapshot *snapshot,
                                                  uint32_t heap_free_bytes,
                                                  uint32_t stack_min_free_bytes);
void ObserverVideoMetricsSnapshot_SetSdram(ObserverVideoMetricsSnapshot *snapshot,
                                           uint32_t used_bytes,
                                           uint32_t total_bytes);
void ObserverVideoMetricsSnapshot_SetFlash(ObserverVideoMetricsSnapshot *snapshot,
                                           uint32_t used_bytes,
                                           uint32_t total_bytes);
void ObserverVideoMetricsSnapshot_SetFramebuffer(ObserverVideoMetricsSnapshot *snapshot,
                                                 uint32_t framebuffer_bytes,
                                                 uint16_t width,
                                                 uint16_t height,
                                                 uint8_t bpp,
                                                 uint8_t count,
                                                 uint8_t location);
void ObserverVideoMetricsSnapshot_SetTransportDrops(ObserverVideoMetricsSnapshot *snapshot,
                                                    uint32_t uart_tx_dropped);
uint32_t ObserverVideoMetricsFramebufferBytes(uint16_t width,
                                              uint16_t height,
                                              uint8_t bpp,
                                              uint8_t count);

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
                                                     uint32_t min_stack_size);
void ObserverVideoMetricsSnapshot_ComputeFlash(ObserverVideoMetricsSnapshot *snapshot,
                                               uintptr_t flash_start,
                                               uintptr_t flash_end,
                                               uintptr_t flash_used_end);
void ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer(ObserverVideoMetricsSnapshot *snapshot,
                                                              uint32_t framebuffer_reserved_bytes,
                                                              uint32_t sdram_total_bytes);

uint8_t ObserverVideoMetricsSnapshot_CommitWindow(ObserverVideoMetricsSnapshot *snapshot,
                                                  ObserverVideoMetricsStats *stats,
                                                  uint32_t seq,
                                                  uint32_t uptime_ms,
                                                  uint32_t hclk_hz,
                                                  uint32_t total_frame_count);

size_t ObserverVideoMetricsSnapshot_BuildMetrics(const ObserverVideoMetricsSnapshot *snapshot,
                                                 ObserverMetric *metrics,
                                                 size_t max_metrics);
ObserverStatus ObserverVideoMetricsSnapshot_SendSample(ObserverHandle *observer,
                                                        const ObserverVideoMetricsSnapshot *snapshot);
ObserverStatus ObserverVideoMetricsSnapshot_SendTelemetryV1(ObserverHandle *observer,
                                                            const ObserverVideoMetricsSnapshot *snapshot);

#ifdef __cplusplus
}
#endif

#endif /* OBSERVER_VIDEO_METRICS_H */
