/**
  ******************************************************************************
  * @file    observer_stm32.c
  * @brief   Portable STM32 telemetry helper for the Observer dashboard.
  ******************************************************************************
  */

#include "observer_stm32.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(__has_include)
#if __has_include("observer_stm32_config.h")
#include "observer_stm32_config.h"
#endif
#endif

#if !defined(OBSERVER_STM32_NO_HAL)
#ifndef OBSERVER_STM32_HAL_HEADER
#define OBSERVER_STM32_HAL_HEADER "stm32f4xx_hal.h"
#endif
#include OBSERVER_STM32_HAL_HEADER
#endif

#define OBSERVER_TELM_VERSION 1U
#define OBSERVER_TELM_TYPE_METRICS 1U
#define OBSERVER_TELM_HEADER_SIZE 16U
#define OBSERVER_TELM_PAYLOAD_V1_SIZE 56U
#define OBSERVER_TELM_CRC_SIZE 2U
#define OBSERVER_TELM_FRAME_V1_SIZE \
  (OBSERVER_TELM_HEADER_SIZE + OBSERVER_TELM_PAYLOAD_V1_SIZE + OBSERVER_TELM_CRC_SIZE)

static uint32_t Observer_DefaultGetTick(void *context);
static int Observer_DefaultUartWrite(void *context,
                                     const uint8_t *data,
                                     uint16_t length,
                                     uint32_t timeout_ms);
static ObserverStatus Observer_Write(ObserverHandle *observer,
                                     const uint8_t *data,
                                     uint16_t length);
static int Observer_AppendFormat(char *buffer,
                                 size_t size,
                                 size_t *used,
                                 const char *format,
                                 ...);
static int Observer_AppendJsonString(char *buffer,
                                     size_t size,
                                     size_t *used,
                                     const char *value);
static int Observer_AppendMetricValue(char *buffer,
                                      size_t size,
                                      size_t *used,
                                      const ObserverMetric *metric);
static int Observer_AppendFixed(char *buffer,
                                size_t size,
                                size_t *used,
                                int32_t value,
                                uint32_t divisor,
                                uint8_t decimals);
static void Observer_WriteU16Le(uint8_t *out, uint16_t value);
static void Observer_WriteU32Le(uint8_t *out, uint32_t value);

void Observer_InitUart(ObserverHandle *observer, UART_HandleTypeDef *uart)
{
  if (observer == NULL)
  {
    return;
  }

  memset(observer, 0, sizeof(*observer));
  observer->uart = uart;
  observer->write = Observer_DefaultUartWrite;
  observer->write_context = uart;
  observer->get_tick = Observer_DefaultGetTick;
  observer->tx_timeout_ms = OBSERVER_UART_TIMEOUT_MS;
}

void Observer_InitCustom(ObserverHandle *observer,
                         ObserverWriteFn write,
                         void *write_context,
                         ObserverGetTickFn get_tick,
                         void *tick_context)
{
  if (observer == NULL)
  {
    return;
  }

  memset(observer, 0, sizeof(*observer));
  observer->write = write;
  observer->write_context = write_context;
  observer->get_tick = get_tick;
  observer->tick_context = tick_context;
  observer->tx_timeout_ms = OBSERVER_UART_TIMEOUT_MS;
}

void Observer_SetTimeout(ObserverHandle *observer, uint32_t timeout_ms)
{
  if (observer != NULL)
  {
    observer->tx_timeout_ms = timeout_ms;
  }
}

void Observer_ResetSequence(ObserverHandle *observer, uint32_t next_seq)
{
  if (observer != NULL)
  {
    observer->seq = next_seq;
  }
}

ObserverMetric Observer_MetricU32(const char *key, uint32_t value)
{
  ObserverMetric metric;
  metric.key = key;
  metric.format = OBSERVER_METRIC_U32;
  metric.value = value;
  return metric;
}

ObserverMetric Observer_MetricI32(const char *key, int32_t value)
{
  ObserverMetric metric;
  metric.key = key;
  metric.format = OBSERVER_METRIC_I32;
  metric.value = (uint32_t)value;
  return metric;
}

ObserverMetric Observer_MetricX10(const char *key, int32_t value_x10)
{
  ObserverMetric metric;
  metric.key = key;
  metric.format = OBSERVER_METRIC_X10;
  metric.value = (uint32_t)value_x10;
  return metric;
}

ObserverMetric Observer_MetricX100(const char *key, int32_t value_x100)
{
  ObserverMetric metric;
  metric.key = key;
  metric.format = OBSERVER_METRIC_X100;
  metric.value = (uint32_t)value_x100;
  return metric;
}

ObserverStatus Observer_SendSample(ObserverHandle *observer,
                                   const ObserverSample *sample)
{
  char line[OBSERVER_TX_BUFFER_SIZE];
  size_t used = 0U;
  uint32_t uptime_ms = 0U;
  uint16_t index;
  uint16_t emitted_metrics = 0U;
  uint16_t metric_count = 0U;
  int truncated = 0;
  const char *type;

  if ((observer == NULL) || (sample == NULL) || (observer->write == NULL))
  {
    return OBSERVER_ERROR;
  }

  type = (sample->type != NULL) ? sample->type : "observer_metrics";
  if (sample->metrics != NULL)
  {
    metric_count = sample->metric_count;
  }
  if (observer->get_tick != NULL)
  {
    uptime_ms = observer->get_tick(observer->tick_context);
  }

  truncated |= Observer_AppendFormat(line, sizeof(line), &used, "{\"type\":");
  truncated |= Observer_AppendJsonString(line, sizeof(line), &used, type);

  if (sample->family != NULL)
  {
    truncated |= Observer_AppendFormat(line, sizeof(line), &used, ",\"family\":");
    truncated |= Observer_AppendJsonString(line, sizeof(line), &used, sample->family);
  }

  truncated |= Observer_AppendFormat(line,
                                     sizeof(line),
                                     &used,
                                     ",\"seq\":%lu,\"uptime_ms\":%lu",
                                     (unsigned long)observer->seq++,
                                     (unsigned long)uptime_ms);

  if (sample->title != NULL)
  {
    truncated |= Observer_AppendFormat(line, sizeof(line), &used, ",\"title\":");
    truncated |= Observer_AppendJsonString(line, sizeof(line), &used, sample->title);
  }

  truncated |= Observer_AppendFormat(line, sizeof(line), &used, ",\"metrics\":{");
  for (index = 0U; index < metric_count; index++)
  {
    const ObserverMetric *metric = &sample->metrics[index];
    if (metric->key == NULL)
    {
      continue;
    }

    if (emitted_metrics > 0U)
    {
      truncated |= Observer_AppendFormat(line, sizeof(line), &used, ",");
    }
    truncated |= Observer_AppendJsonString(line, sizeof(line), &used, metric->key);
    truncated |= Observer_AppendFormat(line, sizeof(line), &used, ":");
    truncated |= Observer_AppendMetricValue(line, sizeof(line), &used, metric);
    emitted_metrics++;
  }
  truncated |= Observer_AppendFormat(line, sizeof(line), &used, "}}\r\n");

  if (truncated != 0)
  {
    observer->dropped_writes++;
    return OBSERVER_TRUNCATED;
  }

  return Observer_Write(observer, (const uint8_t *)line, (uint16_t)used);
}

ObserverStatus Observer_SendTelemetryV1(ObserverHandle *observer,
                                        const ObserverTelemetryV1 *sample)
{
  uint8_t frame[OBSERVER_TELM_FRAME_V1_SIZE];
  uint16_t crc;
  uint16_t offset = OBSERVER_TELM_HEADER_SIZE;
  uint32_t uptime_ms = 0U;

  if ((observer == NULL) || (sample == NULL) || (observer->write == NULL))
  {
    return OBSERVER_ERROR;
  }

  if (observer->get_tick != NULL)
  {
    uptime_ms = observer->get_tick(observer->tick_context);
  }

  frame[0] = (uint8_t)'T';
  frame[1] = (uint8_t)'E';
  frame[2] = (uint8_t)'L';
  frame[3] = (uint8_t)'M';
  frame[4] = OBSERVER_TELM_VERSION;
  frame[5] = OBSERVER_TELM_TYPE_METRICS;
  Observer_WriteU16Le(&frame[6], OBSERVER_TELM_PAYLOAD_V1_SIZE);
  Observer_WriteU32Le(&frame[8], observer->seq++);
  Observer_WriteU32Le(&frame[12], uptime_ms);

  Observer_WriteU16Le(&frame[offset], sample->cpu_load_x10);
  offset += 2U;
  Observer_WriteU16Le(&frame[offset], sample->touchgfx_mcu_load_x10);
  offset += 2U;
  Observer_WriteU16Le(&frame[offset], sample->fps_x10);
  offset += 2U;
  Observer_WriteU16Le(&frame[offset], sample->render_time_avg_us);
  offset += 2U;
  Observer_WriteU32Le(&frame[offset], sample->sram_total);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->sram_used);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->sram_free);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->heap_free);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->stack_min_free);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->sdram_total);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->sdram_used);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->sdram_free);
  offset += 4U;
  Observer_WriteU32Le(&frame[offset], sample->framebuffer_bytes);
  offset += 4U;
  Observer_WriteU16Le(&frame[offset], sample->framebuffer_width);
  offset += 2U;
  Observer_WriteU16Le(&frame[offset], sample->framebuffer_height);
  offset += 2U;
  frame[offset++] = sample->framebuffer_bpp;
  frame[offset++] = sample->framebuffer_count;
  frame[offset++] = sample->framebuffer_location;
  frame[offset++] = sample->reserved0;
  Observer_WriteU32Le(&frame[offset], sample->uart_tx_dropped);
  offset += 4U;

  crc = Observer_Crc16Ccitt(frame,
                            (uint16_t)(OBSERVER_TELM_HEADER_SIZE + OBSERVER_TELM_PAYLOAD_V1_SIZE));
  Observer_WriteU16Le(&frame[offset], crc);

  return Observer_Write(observer, frame, (uint16_t)sizeof(frame));
}

ObserverStatus Observer_SendRawJson(ObserverHandle *observer,
                                    const char *json_line)
{
  char line[OBSERVER_TX_BUFFER_SIZE];
  size_t length;

  if ((observer == NULL) || (json_line == NULL) || (observer->write == NULL))
  {
    return OBSERVER_ERROR;
  }

  length = strlen(json_line);
  if ((length + 2U) >= sizeof(line))
  {
    observer->dropped_writes++;
    return OBSERVER_TRUNCATED;
  }

  memcpy(line, json_line, length);
  line[length++] = '\r';
  line[length++] = '\n';
  return Observer_Write(observer, (const uint8_t *)line, (uint16_t)length);
}

uint32_t Observer_GetDroppedWrites(const ObserverHandle *observer)
{
  if (observer == NULL)
  {
    return 0U;
  }

  return observer->dropped_writes;
}

uint16_t Observer_Crc16Ccitt(const uint8_t *data, uint16_t length)
{
  uint16_t crc = 0xFFFFU;
  uint16_t index;

  for (index = 0U; index < length; index++)
  {
    uint8_t bit;
    crc ^= (uint16_t)data[index] << 8;
    for (bit = 0U; bit < 8U; bit++)
    {
      if ((crc & 0x8000U) != 0U)
      {
        crc = (uint16_t)((crc << 1) ^ 0x1021U);
      }
      else
      {
        crc = (uint16_t)(crc << 1);
      }
    }
  }

  return crc;
}

static uint32_t Observer_DefaultGetTick(void *context)
{
  (void)context;
#if defined(OBSERVER_STM32_NO_HAL)
  return 0U;
#else
  return HAL_GetTick();
#endif
}

static int Observer_DefaultUartWrite(void *context,
                                     const uint8_t *data,
                                     uint16_t length,
                                     uint32_t timeout_ms)
{
#if defined(OBSERVER_STM32_NO_HAL)
  (void)context;
  (void)data;
  (void)length;
  (void)timeout_ms;
  return -1;
#else
  UART_HandleTypeDef *uart = (UART_HandleTypeDef *)context;
  if (uart == NULL)
  {
    return -1;
  }
  return (HAL_UART_Transmit(uart, (uint8_t *)data, length, timeout_ms) == HAL_OK) ? 0 : -1;
#endif
}

static ObserverStatus Observer_Write(ObserverHandle *observer,
                                     const uint8_t *data,
                                     uint16_t length)
{
  if ((observer == NULL) || (observer->write == NULL) ||
      (data == NULL) || (length == 0U))
  {
    return OBSERVER_ERROR;
  }

  if (observer->write(observer->write_context, data, length, observer->tx_timeout_ms) != 0)
  {
    observer->dropped_writes++;
    return OBSERVER_ERROR;
  }

  return OBSERVER_OK;
}

static int Observer_AppendFormat(char *buffer,
                                 size_t size,
                                 size_t *used,
                                 const char *format,
                                 ...)
{
  va_list args;
  int written;

  if ((buffer == NULL) || (used == NULL) || (format == NULL) || (*used >= size))
  {
    return 1;
  }

  va_start(args, format);
  written = vsnprintf(&buffer[*used], size - *used, format, args);
  va_end(args);

  if (written < 0)
  {
    return 1;
  }
  if ((size_t)written >= (size - *used))
  {
    *used = size;
    return 1;
  }

  *used += (size_t)written;
  return 0;
}

static int Observer_AppendJsonString(char *buffer,
                                     size_t size,
                                     size_t *used,
                                     const char *value)
{
  const char *cursor;
  int truncated = 0;

  truncated |= Observer_AppendFormat(buffer, size, used, "\"");
  cursor = (value != NULL) ? value : "";
  while (*cursor != '\0')
  {
    unsigned char ch = (unsigned char)*cursor;
    if ((ch == (unsigned char)'\"') || (ch == (unsigned char)'\\'))
    {
      truncated |= Observer_AppendFormat(buffer, size, used, "\\%c", ch);
    }
    else if (ch < 32U)
    {
      truncated |= Observer_AppendFormat(buffer, size, used, "?");
    }
    else
    {
      truncated |= Observer_AppendFormat(buffer, size, used, "%c", ch);
    }
    cursor++;
  }
  truncated |= Observer_AppendFormat(buffer, size, used, "\"");

  return truncated;
}

static int Observer_AppendMetricValue(char *buffer,
                                      size_t size,
                                      size_t *used,
                                      const ObserverMetric *metric)
{
  if (metric == NULL)
  {
    return 1;
  }

  switch (metric->format)
  {
    case OBSERVER_METRIC_U32:
      return Observer_AppendFormat(buffer,
                                   size,
                                   used,
                                   "%lu",
                                   (unsigned long)metric->value);
    case OBSERVER_METRIC_I32:
      return Observer_AppendFormat(buffer,
                                   size,
                                   used,
                                   "%ld",
                                   (long)(int32_t)metric->value);
    case OBSERVER_METRIC_X10:
      return Observer_AppendFixed(buffer, size, used, (int32_t)metric->value, 10U, 1U);
    case OBSERVER_METRIC_X100:
      return Observer_AppendFixed(buffer, size, used, (int32_t)metric->value, 100U, 2U);
    default:
      return 1;
  }
}

static int Observer_AppendFixed(char *buffer,
                                size_t size,
                                size_t *used,
                                int32_t value,
                                uint32_t divisor,
                                uint8_t decimals)
{
  uint32_t magnitude;
  uint32_t integer_part;
  uint32_t fraction_part;
  int truncated = 0;

  if (divisor == 0U)
  {
    return 1;
  }

  if (value < 0)
  {
    magnitude = (uint32_t)(-(value + 1)) + 1U;
    truncated |= Observer_AppendFormat(buffer, size, used, "-");
  }
  else
  {
    magnitude = (uint32_t)value;
  }

  integer_part = magnitude / divisor;
  fraction_part = magnitude % divisor;

  if (decimals == 1U)
  {
    truncated |= Observer_AppendFormat(buffer,
                                       size,
                                       used,
                                       "%lu.%01lu",
                                       (unsigned long)integer_part,
                                       (unsigned long)fraction_part);
  }
  else
  {
    truncated |= Observer_AppendFormat(buffer,
                                       size,
                                       used,
                                       "%lu.%02lu",
                                       (unsigned long)integer_part,
                                       (unsigned long)fraction_part);
  }

  return truncated;
}

static void Observer_WriteU16Le(uint8_t *out, uint16_t value)
{
  out[0] = (uint8_t)(value & 0xFFU);
  out[1] = (uint8_t)((value >> 8) & 0xFFU);
}

static void Observer_WriteU32Le(uint8_t *out, uint32_t value)
{
  out[0] = (uint8_t)(value & 0xFFU);
  out[1] = (uint8_t)((value >> 8) & 0xFFU);
  out[2] = (uint8_t)((value >> 16) & 0xFFU);
  out[3] = (uint8_t)((value >> 24) & 0xFFU);
}
