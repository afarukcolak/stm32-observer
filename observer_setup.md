# Observer Setup: Installing in Any STM32 CubeIDE Project

> [!NOTE]
> This is a general guide to set up the Observer on **any** STM32 microcontroller or board.
> - For the main overview of the Observer project, see [README.md](README.md) (or [README_tr.md](README_tr.md) for Turkish).
> - For a concrete, pre-configured reference implementation on a specific board, see the [STM32F429 Discovery Reference Installation Guide (stm32f429_disco_install.md)](stm32f429_disco_install.md). This reference implementation can serve as an example to help you port Observer to your target STM32 model.

This document explains how to manually add the `observer` layer from this repository to another STM32 project. The goal is to make the STM32 firmware send live metrics to the PC-side Observer dashboard through small, controlled, and reversible changes inside CubeIDE, without regenerating the CubeMX/.ioc configuration.

When you give this document to an AI tool, the AI is expected to apply the following steps in the target project. Ask the AI specifically: "Do not run CubeMX generate; only touch CubeIDE project files, USER CODE blocks, or manually added observer files."

## 1. What Is Observer?

Observer consists of two parts:

```text
STM32 firmware
  -> a byte stream such as UART / ST-LINK VCP / USB CDC / TCP
  -> observer/metrics_dashboard.py
  -> localhost REST + WebSocket
  -> Browser dashboard
```

Main files required for a portable setup in this repository:

```text
observer/
  metrics_dashboard.py
  requirements.txt
  firmware/
    observer_stm32.h
    observer_stm32.c
    observer_stm32_config_template.h
    observer_video_metrics.h
    observer_video_metrics.c
    app_observer_stm32f429_disco.h
    app_observer_stm32f429_disco.c
    example_observer_app.c
```

The firmware-side files are `observer_stm32.c/.h`. This module sends newline-terminated JSON or binary `TELM` frames over STM32 HAL UART. The PC-side `metrics_dashboard.py` automatically parses both formats.

`observer_stm32.c/.h` does not measure metrics by itself. The module only encodes and sends the numbers provided by the target application. Therefore, a successful UART setup alone does not mean that CPU/RAM/SDRAM/render metrics will be available.

The actual FPS, CPU load, render time, SRAM, SDRAM, and flash calculations in this reference project are in `src/app_observer.c`, `hal_stm_lvgl/tft/tft.c`, `LinkerScript.ld`, and `observer_video_metrics.*` (see details in [stm32f429_disco_install.md](stm32f429_disco_install.md)). Copying only `observer_stm32.c/.h` into another project does not carry over this project-specific collector code.

The portable equivalent of these calculations is in `observer/firmware/observer_video_metrics.h` and `observer/firmware/observer_video_metrics.c`. The new module collects the frame window, internal RAM, SDRAM, flash, framebuffer, and transport counters from the video demo into a single snapshot, then publishes that snapshot with `Observer_SendSample()` or `Observer_SendTelemetryV1()`.

See `observer/firmware/example_video_metrics_app.c` for a ready-to-use example. That file shows step by step how to connect the snapshot helper to a real STM32 application.

## 2. Preferred Setup Model in the Target Project

The simplest CubeIDE-friendly model:

```text
TargetProject/
  Core/
    Inc/
      observer_stm32.h
      observer_stm32_config.h        optional
      observer_video_metrics.h       if full video snapshot is needed
      app_observer.h                 project adapter
    Src/
      observer_stm32.c
      observer_video_metrics.c       if full video snapshot is needed
      app_observer.c                 your Observer integration file
  observer/
    metrics_dashboard.py             dashboard that runs on the PC
    requirements.txt
```

`observer_stm32.h/.c` is included in the firmware build. `metrics_dashboard.py` is not compiled for the STM32; it runs on the PC with Python.

Clean-code rule: Observer state, UART init, transport setup, DWT/cycle counter, snapshot preparation, and metric calculations should not be written inside `main.c`. They should be kept in a project-specific adapter file such as `app_observer.c`. `main.c` should only contain `#include "app_observer.h"`, an `AppObserver_Init()` call during startup, and `AppObserver_LvTaskHandler()` or `AppObserver_Tick()` calls in the main loop.

This separation is especially important when asking an AI to perform the setup: tell the AI, "Do not scatter Observer code into main.c; create app_observer.h/.c and leave only minimal hooks in main.c."

Alternatively, you can keep the `observer/firmware` folder unchanged inside the project and configure CubeIDE include/source paths. However, for the first setup, copying `observer_stm32.h` under `Core/Inc` and `observer_stm32.c` under `Core/Src` is easier and reduces the chance of mistakes.

## 3. Prerequisites

On the STM32 side:

- The CubeIDE project must build successfully.
- There must be at least one UART/USART HAL handle, for example `UART_HandleTypeDef huart1;`.
- The related UART must be initialized with `MX_USARTx_UART_Init()` or a manually written init function.
- The selected pins must be connected to ST-LINK VCP, USB CDC, an external USB-UART adapter, or another transport.

On the PC side:

- Python 3.
- `pyserial` if a serial source will be used.

Installation:

```bash
python3 -m pip install -r observer/requirements.txt
```

Windows:

```bat
py -3 -m pip install -r observer\requirements.txt
```

## 4. UART Transport Selection

The recommended first path for Observer is the ST-LINK Virtual COM Port.

VCP may be connected to different UARTs on different boards:

```text
STM32F429I-DISC1: usually USART1 PA9/PA10
Nucleo boards: usually USART2 PA2/PA3
Other Discovery/Eval boards: check the board user manual or schematic
External USB-UART: connect the UART TX/RX pins you selected to the adapter
```

Rule: a COM port must appear on the PC, and the STM32 UART TX connected to the same line must be active.

## 5. Copying Files to the Target STM32 Project

Minimum firmware files to copy from this repository into the target project:

```text
observer/firmware/observer_stm32.h -> TargetProject/Core/Inc/observer_stm32.h
observer/firmware/observer_stm32.c -> TargetProject/Core/Src/observer_stm32.c
```

If you want a full video snapshot such as CPU/FPS/RAM/SDRAM/flash, also add:

```text
observer/firmware/observer_video_metrics.h -> TargetProject/Core/Inc/observer_video_metrics.h
observer/firmware/observer_video_metrics.c -> TargetProject/Core/Src/observer_video_metrics.c
```

Create a project-specific adapter to keep Observer code outside `main.c`:

```text
TargetProject/Core/Inc/app_observer.h
TargetProject/Core/Src/app_observer.c
```

For STM32F429I-DISCO, the ready-made templates in this repository can be used:

```text
observer/firmware/app_observer_stm32f429_disco.h -> TargetProject/Core/Inc/app_observer.h
observer/firmware/app_observer_stm32f429_disco.c -> TargetProject/Core/Src/app_observer.c
```

If the target project is not STM32F4 or if buffer/timeout settings need to change:

```text
observer/firmware/observer_stm32_config_template.h
  -> TargetProject/Core/Inc/observer_stm32_config.h
```

Then set the HAL family inside `observer_stm32_config.h`:

```c
#define OBSERVER_STM32_HAL_HEADER "stm32h7xx_hal.h"
```

Example family headers:

```text
STM32F0 -> "stm32f0xx_hal.h"
STM32F1 -> "stm32f1xx_hal.h"
STM32F4 -> "stm32f4xx_hal.h"
STM32G4 -> "stm32g4xx_hal.h"
STM32H7 -> "stm32h7xx_hal.h"
STM32L4 -> "stm32l4xx_hal.h"
STM32U5 -> "stm32u5xx_hal.h"
```

After copying inside CubeIDE:

1. Right-click the project in Project Explorer.
2. Select `Refresh`.
3. Verify that `Core/Src/observer_stm32.c` and, if present, `Core/Src/app_observer.c` appear in the project tree.
4. Right-click the files -> `Resource Configurations` -> `Exclude from Build`, and make sure they are not excluded from the build.

## 6. CubeIDE Include Path Setting

If you copied the files under `Core/Inc` and `Core/Src`, most CubeIDE projects do not need an additional include path.

If you used a different folder:

1. Right-click the project -> `Properties`.
2. Go to `C/C++ Build` -> `Settings`.
3. Go to `MCU GCC Compiler` -> `Include paths`.
4. Add `observer/firmware` or your header folder.
5. Make sure the same setting applies to both `Debug` and `Release` configurations.

## 7. Check Whether UART Init Exists

The target project must have a usable UART handle. It may already exist in the current CubeMX code in `main.c`, `usart.c`, or a similar file:

```c
UART_HandleTypeDef huart1;
```

And the init function must be called:

```c
MX_USART1_UART_Init();
```

The startup order should usually be:

```c
HAL_Init();
SystemClock_Config();
MX_GPIO_Init();
MX_USART1_UART_Init();
```

Observer init must run after this UART init call. In the clean adapter model, this order is managed inside `app_observer.c`; `main.c` only calls `AppObserver_Init()`.

## 8. If UART Must Be Added Without CubeMX

If the project has no suitable UART, use an existing UART if possible. If you must add a new UART without running CubeMX generate, you can add it manually. The example below is for STM32F4 + USART1 PA9/PA10; change it according to the board datasheet for another family/pin combination.

Global handle inside `app_observer.c` or the existing UART module of the project:

```c
UART_HandleTypeDef huart1;
```

Init prototype inside `app_observer.c`:

```c
static void MX_USART1_UART_Init(void);
```

Call inside `AppObserver_Init()` in `app_observer.c`:

```c
MX_USART1_UART_Init();
```

Init function:

```c
static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}
```

MSP init inside `stm32xxxx_hal_msp.c`:

```c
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
```

This example is for manual addition instead of CubeMX. If VCP is on another UART/pin on your target board, the `USART1`, `GPIOA`, `GPIO_PIN_9`, `GPIO_PIN_10`, and `GPIO_AF7_USART1` fields must change.

## 9. Firmware Integration: Clean Bare-Metal Adapter

In the recommended bare-metal model, `main.c` does not know Observer transport, state, or snapshot details. The main file only keeps the adapter header and two lifecycle calls:

```c
#include "app_observer.h"
```

After LVGL/UI setup:

```c
lv_demo_widgets();
AppObserver_Init();

while (1)
{
  HAL_Delay(3);
  AppObserver_LvTaskHandler();
}
```

`app_observer.h` should be minimal:

```c
#ifndef APP_OBSERVER_H
#define APP_OBSERVER_H

void AppObserver_Init(void);
void AppObserver_LvTaskHandler(void);

#endif
```

`app_observer.c` owns all Observer details:

```c
#include "app_observer.h"
#include "observer_stm32.h"
#include "observer_video_metrics.h"

static UART_HandleTypeDef observer_uart;
static ObserverHandle observer;
static uint32_t observer_last_ms;

void AppObserver_Init(void)
{
  MX_USART1_UART_Init();
  Observer_InitUart(&observer, &observer_uart);
  observer_last_ms = HAL_GetTick();
}

void AppObserver_LvTaskHandler(void)
{
  lv_task_handler();

  if ((HAL_GetTick() - observer_last_ms) >= 1000U)
  {
    /* Read real metrics, create a snapshot, and call Observer_SendSample. */
  }
}
```

Directive: `ObserverHandle`, the UART handle, `Observer_SendSample()`, DWT measurement, memory/flash calculations, and periodic snapshot code must not be written inside `main.c`. These pieces should remain in `app_observer.c`, existing `usart.c`/`gpio.c`, or project-specific collector files.

### 9.1 Connecting Real Metrics

The example deliberately does not contain a fixed CPU or FPS value. Copying demo constants such as `234` or `598` does not perform a measurement; the dashboard would continuously show fake `23.4%` and `59.8 FPS` values.

The following sources must be found in the target project and connected to the real snapshot:

| Metric | Real source |
| --- | --- |
| `fps` | LTDC/TouchGFX frame-present callback or the actual completed frame counter |
| `cpu_load_percent` | FreeRTOS idle/runtime stats or bare-metal idle/active cycle measurement |
| `avg_render_us` | Difference between render start/end measured with the DWT cycle counter or a timer |
| `sram_*` | Linker symbols, heap end and stack usage; MCU total SRAM constant |
| `heap_free_bytes` | `xPortGetFreeHeapSize()` for FreeRTOS or the allocator API in use |
| `stack_min_free_bytes` | FreeRTOS high-water mark or bare-metal stack watermark |
| `sdram_*` | Framebuffer sizes and, if available, SDRAM allocator/accounting |
| `flash_*` | Values derived from linker symbols or the build map output |

A full snapshot can be built as shown below. `AppMetrics_Read()` is not part of Observer; you must implement it in the target project using the real sources above:

```c
AppMetricsSnapshot current;

if (AppMetrics_Read(&current))
{
  ObserverMetric metrics[] =
  {
    Observer_MetricX10("fps", current.fps_x10),
    Observer_MetricX10("cpu_load_percent", current.cpu_load_x10),
    Observer_MetricU32("avg_render_us", current.avg_render_us),
    Observer_MetricU32("sram_used_bytes", current.sram_used_bytes),
    Observer_MetricU32("sram_total_bytes", current.sram_total_bytes),
    Observer_MetricU32("sdram_used_bytes", current.sdram_used_bytes),
    Observer_MetricU32("sdram_total_bytes", current.sdram_total_bytes),
    Observer_MetricU32("heap_free_bytes", current.heap_free_bytes),
    Observer_MetricU32("stack_min_free_bytes", current.stack_min_free_bytes)
  };
  ObserverSample sample =
  {
    .type = "system_metrics",
    .family = "system",
    .title = "runtime",
    .metrics = metrics,
    .metric_count = (uint16_t)OBSERVER_ARRAY_LEN(metrics)
  };

  (void)Observer_SendSample(&observer, &sample);
}
```

If multiple metric families are sent in separate packets, the current dashboard merges the last known values for the same serial source. Even so, for time consistency, CPU/FPS/memory values should preferably be sent in a single complete snapshot.

### 9.2 The Real Snapshot in This Repository

The `AppMetricsSnapshot` example above is for a portable setup. In this repository, the code that actually feeds the dashboard is in `src/app_observer.c`, `hal_stm_lvgl/tft/tft.c`, `observer_video_metrics.*`, and `LinkerScript.ld`. In other words, the important part in this project is not only the `Observer_Send*()` call, but also the collector chain before that call.

Dashboard fields and their sources:

| Dashboard field | Source |
| --- | --- |
| `actual_fps`, `fps`, `cpu_load_percent`, `render_time_avg_us`, `avg_render_ms`, `max_render_ms`, `min_render_ms`, `jitter_ms`, `render_load_percent`, `deadline_miss_count`, `deadline_miss_percent`, `dropped_frames_total`, `dropped_frames_1s`, `dropped_frames_per_sec` | `src/app_observer.c` -> `AppObserver_LvTaskHandler()`, `AppObserver_SendSnapshot()` + `hal_stm_lvgl/tft/tft.c` monitor callback |
| `internal_ram_percent`, `internal_ram_used_bytes`, `internal_ram_total_bytes`, `internal_ram_free_bytes` | `src/app_observer.c` -> `AppObserver_SetMemoryMetrics()` |
| `sdram_percent`, `sdram_used_bytes`, `sdram_total_bytes`, `sdram_free_bytes` | `ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer()` |
| `flash_percent`, `flash_used_bytes`, `flash_total_bytes`, `flash_free_bytes` | `ObserverVideoMetricsSnapshot_ComputeFlash()` + linker symbols |
| `framebuffer_bytes`, `framebuffer_width`, `framebuffer_height`, `framebuffer_bpp`, `framebuffer_count`, `framebuffer_location_code`, `uart_tx_dropped` | `ObserverVideoMetricsSnapshot_SetFramebuffer()` + `ObserverVideoMetricsSnapshot_SetTransportDrops()` |
| `seq`, `uptime_ms`, `ms`, `scene`, `width`, `height`, `target_fps`, `frame_count`, `frame_count_total` | `ObserverVideoMetricsSnapshot_SetIdentity()` + `ObserverVideoMetricsSnapshot_SendSample()` |

The `main.c` flow in this project should remain as small as this:

```c
lv_demo_widgets();
AppObserver_Init();

while (1)
{
  HAL_Delay(3);
  AppObserver_LvTaskHandler();
}
```

`AppObserver_LvTaskHandler()` wraps the `lv_task_handler()` call, accumulates active cycle time, and calls `ObserverVideoMetricsSnapshot_SendSample()` when the one-second window completes. Therefore, when integrating into another project, you must also carry over collector/adapter code similar to `app_observer.c`. Copying only `observer_stm32.c/.h` usually leaves most fields empty on the dashboard except FPS.

Required linker symbols for this repository:

```ld
PROVIDE(__flash_start__ = ORIGIN(FLASH));
PROVIDE(__flash_end__ = ORIGIN(FLASH) + LENGTH(FLASH));
PROVIDE(__flash_used_end__ = MAX(LOADADDR(.data) + SIZEOF(.data),
                                 LOADADDR(.ccmram) + SIZEOF(.ccmram)));
```

`ObserverVideoMetricsSnapshot_SendSample()` also carries the `type`, `family`, `title`, `seq`, and `uptime_ms` fields along with numeric metrics. If a more compact and CRC-protected transport is desired, the same snapshot can also be sent as binary TELM v1 with `ObserverVideoMetricsSnapshot_SendTelemetryV1()`.

A basic flow for using the portable collector helper looks like this:

```c
ObserverVideoMetricsStats stats;
ObserverVideoMetricsSnapshot snapshot;

ObserverVideoMetricsSnapshot_Reset(&snapshot);
ObserverVideoMetricsSnapshot_SetIdentity(&snapshot,
                                        "video_metrics",
                                        "video",
                                        "WAVES",
                                        "WAVES",
                                        240,
                                        320,
                                        60);
ObserverVideoMetricsStats_Reset(&stats, HAL_GetTick());

/* After each frame */
ObserverVideoMetricsStats_RecordFrame(&stats, render_cycles, frame_period_cycles, hclk_hz);

/* When the one-second window completes */
if (ObserverVideoMetricsSnapshot_CommitWindow(&snapshot,
                                              &stats,
                                              seq,
                                              HAL_GetTick(),
                                              hclk_hz,
                                              total_frame_count) != 0U)
{
  ObserverVideoMetricsSnapshot_ComputeInternalRam(&snapshot,
                                                  0x20000000U,
                                                  192U * 1024U,
                                                  0x10000000U,
                                                  0x10000000U + (64U * 1024U),
                                                  (uintptr_t)&_end,
                                                  (uintptr_t)_sbrk(0),
                                                  (uintptr_t)__get_MSP(),
                                                  (uint32_t)&_Min_Heap_Size,
                                                  (uint32_t)&_Min_Stack_Size);
  ObserverVideoMetricsSnapshot_SetTouchGfxLoad(&snapshot, touchgfx_mcu_load_x10); /* optional */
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
                                              framebuffer_location_code);
  ObserverVideoMetricsSnapshot_SetTransportDrops(&snapshot, uart_tx_dropped);

  (void)ObserverVideoMetricsSnapshot_SendSample(&observer, &snapshot);
  (void)ObserverVideoMetricsSnapshot_SendTelemetryV1(&observer, &snapshot);
}
```

## 10. Firmware Integration: FreeRTOS Task

If you use FreeRTOS, it is cleaner to send observer data periodically from a task. UART init must still be performed before the scheduler starts, and the observer handle can be initialized before the task starts or at the beginning of the task.

Example:

```c
#include "observer_stm32.h"

extern UART_HandleTypeDef huart1;
static ObserverHandle observer;

void StartObserverTask(void const * argument)
{
  (void)argument;
  Observer_InitUart(&observer, &huart1);

  for (;;)
  {
    ObserverMetric metrics[] =
    {
      Observer_MetricU32("tick_ms", HAL_GetTick()),
      Observer_MetricU32("uart_dropped_writes", Observer_GetDroppedWrites(&observer))
    };
    ObserverSample sample =
    {
      .type = "rtos_metrics",
      .family = "rtos",
      .title = "observer_task",
      .metrics = metrics,
      .metric_count = (uint16_t)OBSERVER_ARRAY_LEN(metrics)
    };

    (void)Observer_SendSample(&observer, &sample);
    osDelay(1000);
  }
}
```

If the task stack is small, a stack overflow may occur because the JSON buffer inside `Observer_SendSample()` uses stack memory. The default buffer is `512` bytes. For very small FreeRTOS stacks, increase the task stack or reduce `OBSERVER_TX_BUFFER_SIZE`.

## 11. Metric Types

The Observer firmware API produces integer and fixed-point values:

```c
Observer_MetricU32("frame_count", 1200);          /* 1200 */
Observer_MetricI32("temperature_c", -3);          /* -3 */
Observer_MetricX10("cpu_load_percent", 234);      /* 23.4 */
Observer_MetricX100("vdda_v", 329);               /* 3.29 */
```

The dashboard estimates units/categories based on metric names:

```text
*_percent, *_pct        -> %
*_bytes                 -> byte
*_ms                    -> millisecond
*_us                    -> microsecond
*_fps, fps              -> fps
*_per_sec               -> /s
count, total, dropped   -> counter
```

Recommended naming:

```text
actual_fps
cpu_load_percent
avg_render_ms
heap_free_bytes
sram_used_bytes
uart_dropped_writes
temperature_c
vdda_mv
```

Metric keys should be short and ASCII. Use `_` instead of spaces.

## 12. Using Binary TELM

JSON is ideal for quick debugging. If you want fewer bytes and CRC protection, binary `TELM` can be sent:

```c
ObserverTelemetryV1 telm = {0};
telm.cpu_load_x10 = 234;
telm.fps_x10 = 598;
telm.render_time_avg_us = 8100;
telm.sram_total = 262144;
telm.sram_used = 37000;
telm.sram_free = 225144;
telm.sdram_total = 8388608;
telm.sdram_used = 307200;
telm.sdram_free = 8081408;
telm.framebuffer_width = 240;
telm.framebuffer_height = 320;
telm.framebuffer_bpp = 2;
telm.framebuffer_count = 2;
telm.framebuffer_location = 2; /* 0 unknown, 1 SRAM, 2 SDRAM */
telm.uart_tx_dropped = Observer_GetDroppedWrites(&observer);

(void)Observer_SendTelemetryV1(&observer, &telm);
```

The PC dashboard can read JSON and TELM together from the same serial stream. Use JSON during the initial setup; switch to TELM after everything works.

## 13. Running the PC Dashboard

From the repository root:

```bash
python3 -m pip install -r observer/requirements.txt
python3 observer/metrics_dashboard.py --list-serial-ports
python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200
python3 observer/metrics_dashboard.py --source serial --serial-port auto --baud 115200 --port 8765
```

Browser:

```text
http://127.0.0.1:8765
```

Windows example:

```bat
py -3 -m pip install -r observer\requirements.txt
py -3 observer\metrics_dashboard.py --list-serial-ports
py -3 observer\metrics_dashboard.py --probe-serial 5 --serial-port COM5 --baud 115200
py -3 observer\metrics_dashboard.py --source serial --serial-port COM5 --baud 115200 --port 8765
```

UI test without hardware:

```bash
python3 observer/metrics_dashboard.py --source demo --port 8765
```

Testing a command's stdout:

```bash
python3 observer/metrics_dashboard.py --source cmd --cmd "printf '{\"type\":\"app_metrics\",\"seq\":1,\"uptime_ms\":1000,\"metrics\":{\"fps\":59.8}}\n'"
```

## 14. Verification Checklist

Firmware build:

- `observer_stm32.c` is compiled.
- `observer_stm32.h` is found.
- There is no wrong HAL header error.
- `HAL_UART_Transmit` is not undefined.
- `app_observer.c` or the Observer task is included in the build.
- `main.c` only contains `app_observer.h`, `AppObserver_Init()`, and the tick/handler call.
- UART init runs before `Observer_InitUart()`.

PC port:

- `--list-serial-ports` shows the expected ST-LINK/USB port.
- `bytes_rx` increases in the `--probe-serial` output.
- `messages_rx` is greater than 0 in the `--probe-serial` output.
- `json_errors=0`.

Dashboard:

- The `status` value in `/api/health` is `live`.
- `type`, `seq`, and `metrics` are populated in `/api/latest`.
- `ids=` in `/api/latest.raw` or `--probe-serial` output contains the expected CPU/FPS/memory fields.
- Summary cards and the metric list update in the browser.

Quick API check:

```bash
curl http://127.0.0.1:8765/api/health
curl http://127.0.0.1:8765/api/latest
```

## 15. Common Errors and Solutions

### 15.1 Port Is Not Visible

Symptoms:

```text
No ST-LINK VCP serial port found
```

Check:

- Does the USB cable support data?
- Is the board powered?
- Is the ST-LINK driver installed?
- Does a COM port appear in Windows Device Manager?
- Do `/dev/cu.usbmodem*` or `/dev/ttyACM*` appear on macOS/Linux?
- Is another program keeping the port open? Close CubeIDE serial terminal, screen, minicom, and PuTTY.

### 15.2 bytes_rx = 0

The port opens, but no bytes arrive.

Check:

- Was the firmware really flashed?
- Does the code reach the observer init and send points?
- Was the correct UART handle provided? The board VCP may be `huart2` instead of `huart1`.
- Is the UART TX pin connected to ST-LINK VCP or the USB-UART adapter?
- Is the baud rate the same? Firmware and dashboard should both be 115200.
- `Observer_SendSample()` may be called too rarely; increase the probe duration: `--probe-serial 15`.

### 15.3 bytes_rx Increases but messages_rx = 0

Bytes arrive, but the dashboard cannot parse them.

Check:

- Baud may be wrong; if raw preview is full of unreadable characters, there is a baud/pin problem.
- Does the firmware terminate the JSON line with `\n`? `Observer_SendSample()` does this automatically.
- If the output is not JSON, the dashboard only parses lines containing `{...}`.
- If you use TELM, CRC may be broken; `crc_errors` increases.

### 15.4 Build Says "stm32f4xx_hal.h not found"

If the target project is not STM32F4, add the config file:

```text
Core/Inc/observer_stm32_config.h
```

Content:

```c
#define OBSERVER_STM32_HAL_HEADER "stm32h7xx_hal.h"
```

Use your own family header.

### 15.5 HAL_UART_Transmit undefined

Check:

- Is the HAL UART module enabled?
- Is `HAL_UART_MODULE_ENABLED` enabled in `stm32xxxx_hal_conf.h`?
- Is `stm32xxxx_hal_uart.c` included in the build?
- If the project already uses UART, this is usually enabled.

### 15.6 FreeRTOS Stack Overflow

`Observer_SendSample()` uses a buffer of size `OBSERVER_TX_BUFFER_SIZE` on the stack by default. Solutions:

- Increase the Observer task stack.
- Reduce the number of metrics.
- Set `OBSERVER_TX_BUFFER_SIZE` to, for example, `384U` inside `observer_stm32_config.h`.
- Later, switch to a DMA/ring-buffer-based transport.

### 15.7 UART Slows the Application Down

The default mode uses blocking `HAL_UART_Transmit`. This is intentionally simple for the initial setup.

Solutions:

- Keep the sample period at 1000 ms or 500 ms.
- Set the baud rate to 460800 or 921600.
- Use `Observer_SendTelemetryV1()` instead of JSON.
- Write a DMA TX + ring buffer port for production.

## 16. Setup Task Template for AI

A short task to give to another AI:

```text
Add Observer to this STM32 CubeIDE project. Do not run CubeMX/.ioc generate.

Source observer files:
- observer/firmware/observer_stm32.h
- observer/firmware/observer_stm32.c
- observer/firmware/observer_stm32_config_template.h
- observer/firmware/observer_video_metrics.h
- observer/firmware/observer_video_metrics.c
- observer/firmware/app_observer_stm32f429_disco.h as an example adapter
- observer/firmware/app_observer_stm32f429_disco.c as an example adapter
- observer/metrics_dashboard.py
- observer/requirements.txt

Expected result:
1. Add observer_stm32.h under Core/Inc and observer_stm32.c under Core/Src.
2. If a full video snapshot is needed, also add observer_video_metrics.h/.c under Core/Inc and Core/Src.
3. Create app_observer.h/.c; keep Observer state, UART init, DWT measurement, snapshot preparation, and Observer_SendSample calls in this adapter file.
4. Do not write Observer detail code into main.c. main.c should only include app_observer.h, call AppObserver_Init() during startup, and call AppObserver_Tick() or AppObserver_LvTaskHandler() in the loop.
5. If the STM32 family is not F4, create observer_stm32_config.h and write the correct HAL header.
6. Find the existing UART/ST-LINK VCP handle. If none exists, add manual UART init to app_observer.c or the appropriate usart/msp file without using CubeMX.
7. Find the real FPS, CPU, render, SRAM/SDRAM, heap, and stack measurement sources in the target project; do not use fixed demo values.
8. Call Observer_SendSample once per second in app_observer.c or a FreeRTOS Observer task using these real values.
9. Verify on the PC with `python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200`.
10. Success criteria: messages_rx > 0, json_errors = 0, and the ids field contains all expected metrics.
11. Keep all changes inside USER CODE blocks or manually added observer files.
```

## 17. Note for STM32F429I-DISC1 in This Repository

For this repository specifically, the Observer integration is not scattered into `main.c`:

```text
src/main.c          -> AppObserver_Init() and AppObserver_LvTaskHandler() hooks
inc/app_observer.h  -> two-function adapter API
src/app_observer.c  -> USART1, Observer handle, DWT, LVGL timing, RAM/SDRAM/flash snapshot
```

For more details about the pre-configured reference setup on this board, please refer to the [STM32F429I-DISCO Project Install Guide (stm32f429_disco_install.md)](stm32f429_disco_install.md) and the main [README.md](README.md).

UART in this repository:

```text
USART1
PA9  -> USART1_TX
PA10 -> USART1_RX
Baud -> 115200
```

Live verification:

```bash
python3 observer/metrics_dashboard.py --list-serial-ports
python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200
python3 observer/metrics_dashboard.py --source serial --serial-port auto --baud 115200 --port 8765
```

If the probe shows `messages_rx > 0`, the STM32 firmware, ST-LINK VCP, and PC parser path are working.
