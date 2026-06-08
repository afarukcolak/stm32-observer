/**
  ******************************************************************************
  * @file    observer_stm32.h
  * @brief   Portable STM32 telemetry helper for the Observer dashboard.
  ******************************************************************************
  */

#ifndef OBSERVER_STM32_H
#define OBSERVER_STM32_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#if defined(__has_include)
#if __has_include("observer_stm32_config.h")
#include "observer_stm32_config.h"
#endif
#endif

#if defined(OBSERVER_STM32_NO_HAL)
typedef void UART_HandleTypeDef;
#else
#ifndef OBSERVER_STM32_HAL_HEADER
#define OBSERVER_STM32_HAL_HEADER "stm32f4xx_hal.h"
#endif
#include OBSERVER_STM32_HAL_HEADER
#endif

#ifndef OBSERVER_ARRAY_LEN
#define OBSERVER_ARRAY_LEN(array_) (sizeof(array_) / sizeof((array_)[0]))
#endif

#ifndef OBSERVER_TX_BUFFER_SIZE
#define OBSERVER_TX_BUFFER_SIZE 512U
#endif

#ifndef OBSERVER_UART_TIMEOUT_MS
#define OBSERVER_UART_TIMEOUT_MS 20U
#endif

typedef enum
{
  OBSERVER_OK = 0,
  OBSERVER_ERROR = -1,
  OBSERVER_TRUNCATED = -2
} ObserverStatus;

typedef enum
{
  OBSERVER_METRIC_U32 = 0,
  OBSERVER_METRIC_I32,
  OBSERVER_METRIC_X10,
  OBSERVER_METRIC_X100
} ObserverMetricFormat;

typedef struct
{
  const char *key;
  ObserverMetricFormat format;
  uint32_t value;
} ObserverMetric;

typedef uint32_t (*ObserverGetTickFn)(void *context);
typedef int (*ObserverWriteFn)(void *context,
                               const uint8_t *data,
                               uint16_t length,
                               uint32_t timeout_ms);

typedef struct
{
  UART_HandleTypeDef *uart;
  ObserverWriteFn write;
  void *write_context;
  ObserverGetTickFn get_tick;
  void *tick_context;
  uint32_t seq;
  uint32_t tx_timeout_ms;
  uint32_t dropped_writes;
} ObserverHandle;

typedef struct
{
  const char *type;
  const char *family;
  const char *title;
  const ObserverMetric *metrics;
  uint16_t metric_count;
} ObserverSample;

typedef struct
{
  uint16_t cpu_load_x10;
  uint16_t touchgfx_mcu_load_x10;
  uint16_t fps_x10;
  uint16_t render_time_avg_us;
  uint32_t sram_total;
  uint32_t sram_used;
  uint32_t sram_free;
  uint32_t heap_free;
  uint32_t stack_min_free;
  uint32_t sdram_total;
  uint32_t sdram_used;
  uint32_t sdram_free;
  uint32_t framebuffer_bytes;
  uint16_t framebuffer_width;
  uint16_t framebuffer_height;
  uint8_t framebuffer_bpp;
  uint8_t framebuffer_count;
  uint8_t framebuffer_location;
  uint8_t reserved0;
  uint32_t uart_tx_dropped;
} ObserverTelemetryV1;

void Observer_InitUart(ObserverHandle *observer, UART_HandleTypeDef *uart);
void Observer_InitCustom(ObserverHandle *observer,
                         ObserverWriteFn write,
                         void *write_context,
                         ObserverGetTickFn get_tick,
                         void *tick_context);
void Observer_SetTimeout(ObserverHandle *observer, uint32_t timeout_ms);
void Observer_ResetSequence(ObserverHandle *observer, uint32_t next_seq);

ObserverMetric Observer_MetricU32(const char *key, uint32_t value);
ObserverMetric Observer_MetricI32(const char *key, int32_t value);
ObserverMetric Observer_MetricX10(const char *key, int32_t value_x10);
ObserverMetric Observer_MetricX100(const char *key, int32_t value_x100);

ObserverStatus Observer_SendSample(ObserverHandle *observer,
                                   const ObserverSample *sample);
ObserverStatus Observer_SendTelemetryV1(ObserverHandle *observer,
                                        const ObserverTelemetryV1 *sample);
ObserverStatus Observer_SendRawJson(ObserverHandle *observer,
                                    const char *json_line);

uint32_t Observer_GetDroppedWrites(const ObserverHandle *observer);
uint16_t Observer_Crc16Ccitt(const uint8_t *data, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif /* OBSERVER_STM32_H */
