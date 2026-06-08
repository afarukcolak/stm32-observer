#include "observer_stm32.h"

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint8_t capture[1024];
static uint16_t capture_len;

static uint32_t fake_tick(void *context)
{
  (void)context;
  return 12345U;
}

static int capture_write(void *context,
                         const uint8_t *data,
                         uint16_t length,
                         uint32_t timeout_ms)
{
  (void)context;
  (void)timeout_ms;

  assert((size_t)capture_len + length <= sizeof(capture));
  memcpy(&capture[capture_len], data, length);
  capture_len = (uint16_t)(capture_len + length);
  return 0;
}

static void reset_capture(void)
{
  memset(capture, 0, sizeof(capture));
  capture_len = 0U;
}

static uint16_t read_u16_le(const uint8_t *data)
{
  return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

int main(void)
{
  ObserverHandle observer;
  ObserverMetric metrics[4];
  ObserverSample sample;
  ObserverTelemetryV1 telm;
  uint16_t crc_expected;
  uint16_t crc_actual;

  Observer_InitCustom(&observer, capture_write, NULL, fake_tick, NULL);

  metrics[0] = Observer_MetricU32("frames", 42U);
  metrics[1] = Observer_MetricI32("temperature_c", -3);
  metrics[2] = Observer_MetricX10("cpu_load_percent", 234);
  metrics[3] = Observer_MetricX100("vdda_v", 329);

  sample.type = "app_metrics";
  sample.family = "app";
  sample.title = "host_test";
  sample.metrics = metrics;
  sample.metric_count = (uint16_t)OBSERVER_ARRAY_LEN(metrics);

  assert(Observer_SendSample(&observer, &sample) == OBSERVER_OK);
  assert(strstr((const char *)capture, "\"type\":\"app_metrics\"") != NULL);
  assert(strstr((const char *)capture, "\"seq\":0") != NULL);
  assert(strstr((const char *)capture, "\"uptime_ms\":12345") != NULL);
  assert(strstr((const char *)capture, "\"cpu_load_percent\":23.4") != NULL);
  assert(strstr((const char *)capture, "\"vdda_v\":3.29") != NULL);

  reset_capture();
  memset(&telm, 0, sizeof(telm));
  telm.cpu_load_x10 = 234U;
  telm.touchgfx_mcu_load_x10 = 120U;
  telm.fps_x10 = 598U;
  telm.render_time_avg_us = 8100U;
  telm.sram_total = 262144U;
  telm.sram_used = 37000U;
  telm.sram_free = 225144U;
  telm.sdram_total = 8388608U;
  telm.sdram_used = 307200U;
  telm.sdram_free = 8081408U;
  telm.framebuffer_bytes = 307200U;
  telm.framebuffer_width = 240U;
  telm.framebuffer_height = 320U;
  telm.framebuffer_bpp = 2U;
  telm.framebuffer_count = 2U;
  telm.framebuffer_location = 2U;

  assert(Observer_SendTelemetryV1(&observer, &telm) == OBSERVER_OK);
  assert(capture_len == 74U);
  assert(memcmp(capture, "TELM", 4) == 0);
  assert(capture[4] == 1U);
  assert(capture[5] == 1U);
  assert(read_u16_le(&capture[6]) == 56U);
  crc_expected = read_u16_le(&capture[72]);
  crc_actual = Observer_Crc16Ccitt(capture, 72U);
  assert(crc_expected == crc_actual);

  puts("observer_stm32 firmware test OK");
  return 0;
}
