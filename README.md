🌍 **Read this in other languages:** [Türkçe](README_tr.md)

# STM32 Observer Dashboard

This folder contains the external dashboard layer that receives runtime metrics from the STM32F429I-DISC1 board on the PC side and displays them live in a browser.

This project was prepared for Biosys.

Basic flow:

```text
STM32 firmware
  -> USART1 / ST-LINK Virtual COM Port or SWO/ITM
  -> observer/metrics_dashboard.py
  -> REST + WebSocket
  -> Browser dashboard
```

The dashboard is not tied to a single metric type. It reads today's `video_metrics` JSON output format; if new numeric fields such as `thermal_metrics`, `power_metrics`, or `dma2d_metrics` arrive tomorrow, it automatically adds them to the metric list and chart selection.

Important distinction: `observer_stm32.c/.h` is **not a measurement collector**. These files encode the values provided by the application as JSON/TELM and write them to UART. CPU, FPS, render time, SRAM, SDRAM, heap, and stack values must be read from the target project's own code and added to the `ObserverMetric` list.

The actual video/CPU/memory measurements in this STM32F429I-DISCO setup are in the `src/app_observer.c`, `hal_stm_lvgl/tft/tft.c`, `LinkerScript.ld`, and `observer/firmware/observer_video_metrics.*` chain; copying only `observer_stm32.c/.h` to another project does not carry this collector code. If the target firmware sends only `fps`, seeing only FPS in the dashboard is the expected behavior.

The complete source map that feeds the dashboard in this repository is as follows:

| Dashboard data | Actual source | Note |
| --- | --- | --- |
| `actual_fps`, `cpu_load_percent`, `render_time_avg_us`, `avg_render_ms`, `max_render_ms`, `min_render_ms`, `jitter_ms`, `render_load_percent`, `deadline_miss_count`, `deadline_miss_percent`, `dropped_frames_total`, `dropped_frames_1s`, `dropped_frames_per_sec` | `src/app_observer.c` -> `AppObserver_LvTaskHandler()`, `AppObserver_SendSnapshot()` + `hal_stm_lvgl/tft/tft.c` monitor callback | Comes from the frame counter, DWT/cycle counter, and frame-deadline calculation. |
| `internal_ram_percent`, `internal_ram_used_bytes`, `internal_ram_total_bytes` | `src/app_observer.c` -> `AppObserver_SetMemoryMetrics()` | Reads `_end`, `_estack`, `_sccmram`, `_eccmram`, `_sbrk(0)`, and MSP. |
| `sdram_percent`, `sdram_used_bytes`, `sdram_total_bytes` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer()` | The framebuffer size determines SDRAM usage. |
| `flash_percent`, `flash_used_bytes`, `flash_total_bytes` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_ComputeFlash()` + `LinkerScript.ld` | Requires the `__flash_*` symbols in the linker script. |
| `seq`, `uptime_ms`, `ms`, `scene`, `width`, `height`, `target_fps`, `frame_count`, `frame_count_total` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_SetIdentity()` and `ObserverVideoMetricsSnapshot_SendSample()` | Sample information for the dashboard and application-specific metadata fields. |

The clean hook for this flow on the `main.c` side is this small:

```c
AppObserver_Init();

while (1)
{
  HAL_Delay(3);
  AppObserver_LvTaskHandler();
}
```

Observer state, UART initialization, DWT measurement, memory/flash calculations, and snapshot sending are kept in `src/app_observer.c` instead of `main.c`.

Fields such as `framebuffer_*` and `uart_tx_dropped` are also sent inside the JSON `video_metrics` snapshot in this setup. If a more compact transfer with CRC is desired, the same snapshot helper can also be connected to the `Observer_SendTelemetryV1()` path.

The portable version of these calculations is in `observer/firmware/observer_video_metrics.h` and `observer/firmware/observer_video_metrics.c`. Together, these files are designed to send the timing/memory/framebuffer/flash/transport fields above through a single snapshot using `Observer_SendSample()` or `Observer_SendTelemetryV1()`.

## Package Structure

```text
observer/
  metrics_dashboard.py              PC bridge + web dashboard
  requirements.txt                  Optional Python dependency for the PC side
  firmware/
    observer_stm32.h                Public API to add to the STM32 project
    observer_stm32.c                STM32 HAL UART/TELM/JSON sending layer
    observer_stm32_config_template.h
    observer_video_metrics.h        Full video/snapshot collector helpers
    observer_video_metrics.c
    app_observer_stm32f429_disco.h  Project adapter template for clean main.c hooks
    app_observer_stm32f429_disco.c
    example_video_metrics_app.c     Full snapshot collector usage example
    example_observer_app.c          CubeIDE integration example
```

## Installation & Setup Guides

To integrate and run the Observer in your STM32 projects, we provide two main guides:

1. **Generic STM32 Integration Guide**: [observer_setup.md](observer_setup.md)
   * This is a step-by-step manual for installing the Observer layer in **any** STM32 project using CubeIDE.
   * It serves as a guide for porting the Observer to other STM32 models and custom boards.
2. **STM32F429 Discovery Reference Installation**: [stm32f429_disco_install.md](stm32f429_disco_install.md)
   * Detailed installation notes specifically for the **STM32F429I-DISC1** board.
   * This project is pre-configured for this model and can be used as a reference implementation or starting example when porting to other STM32 models.

For repository-specific synchronization, you can also use the install script: [install_stm32f429_disco.sh](install_stm32f429_disco.sh).

## Quick Start

Run with demo data without hardware:

```bash
python3 observer/metrics_dashboard.py --source demo --port 8765
```

Then open it in the browser:

```text
http://127.0.0.1:8765
```

For the ST-LINK Virtual COM Port on the STM32F429I-DISC1:

```bash
python3 -m pip install -r observer/requirements.txt
python3 observer/metrics_dashboard.py --source serial --serial-port auto --baud 115200
```

Quickly verify that the board is detected and that the firmware is really printing metrics:

```bash
python3 observer/metrics_dashboard.py --list-serial-ports
python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200
```

If `bytes_rx` increases and `messages_rx` is greater than 0 in the `--probe-serial` output, the STM32 -> ST-LINK Virtual COM Port -> observer parser path is working. If `bytes_rx=0`, check the firmware flashed to the board, whether the video demo is running, the port, and the baud rate. If `bytes_rx` increases but `messages_rx=0`, the baud rate or firmware output format may not match.

The `ids=` field in the probe result lists the metrics available from the firmware. If `ids=fps` is shown, the issue is not in dashboard drawing; the target project is only producing FPS.

To provide the port manually:

```bash
python3 observer/metrics_dashboard.py --source serial --serial-port /dev/cu.usbmodemXXXX --baud 115200
python3 observer/metrics_dashboard.py --source serial --serial-port COM5 --baud 115200
```

To read the existing SWO/ITM flow:

```bash
python3 observer/metrics_dashboard.py --source stlink
```

To use a command's stdout output as the source:

```bash
python3 observer/metrics_dashboard.py --source cmd --cmd "your_metric_command"
```

## Endpoints

```text
GET  /                  Dashboard UI
GET  /api/latest        Latest normalized sample
GET  /api/history       Recent sample history
GET  /api/health        Bridge and transport status
GET  /api/metrics       Metric list in the latest sample
WS   /ws/metrics        Live sample stream
GET  /events            SSE fallback stream
```

## Accepted Data Formats

### 1. Plain JSON/NDJSON

The firmware or a test command can print line-delimited JSON:

```json
{"type":"video_metrics","seq":42,"uptime_ms":12000,"actual_fps":59.7,"cpu_load_percent":28.4,"flash_used_bytes":286720,"flash_total_bytes":2097152}
```

### 2. Nested metric envelope

The `metrics` field can be used for new metric families:

```json
{
  "type": "thermal_metrics",
  "seq": 43,
  "uptime_ms": 12100,
  "metrics": {
    "temperature": {
      "mcu_c": 41.5,
      "board_c": 38.2
    },
    "power": {
      "vdda_mv": 3294
    }
  }
}
```

These fields appear on the dashboard side as `temperature.mcu_c`, `temperature.board_c`, and `power.vdda_mv`. Non-numeric fields are considered metadata and are not included in the chart list.

### 3. Binary TELM v1

The `TELM` frame design in `observer/architecture.md` is also supported:

```text
magic/version/type/payload_len/seq/uptime_ms/payload/crc16
```

The parser performs a CRC16-CCITT check and increments the `dropped_packets` counter if there is a sequence gap.

## Adding a New Metric

To add a new metric without changing code on the dashboard side, it is enough to add a new numeric field to the firmware output.

Example:

```json
{"type":"dma2d_metrics","seq":10,"uptime_ms":5000,"metrics":{"dma2d":{"fill_rate_mp_s":24.8,"jobs_total":192}}}
```

The UI automatically:

- Adds these metrics to the latest metric list.
- Displays them as dynamic cards when suitable.
- Adds them to the chart selection menu.
- Includes them in `/api/latest` and `/api/history` responses.

Metrics arriving in different packets from the same serial source are merged with their latest known values. Still, the most robust integration is to send the CPU/FPS/memory values for one measurement moment as a full snapshot with a single `Observer_SendSample()` call.

## Notes

- The ST-LINK VCP line comes from USART1 PA9/PA10 on the STM32 side.
- 115200 baud is enough for the first prototype; 460800 or 921600 can be tried for more frequent telemetry.
- For continuous telemetry, a ring buffer + DMA TX should be preferred on the firmware side instead of blocking `printf`.
- The dashboard does not write logs to STM32 flash. If desired, an NDJSON log can be kept on the PC side:

```bash
python3 observer/metrics_dashboard.py --source serial --log-file observer/session.ndjson
```
