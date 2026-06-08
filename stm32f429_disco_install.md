# STM32F429I-DISCO Project Install

> [!NOTE]
> This is a project-specific installation guide for the **STM32F429I-DISC1** reference board.
> - For general installation steps on **any other** STM32 microcontroller or board, please see the [Generic STM32 Integration Guide (observer_setup.md)](observer_setup.md), which explains how to adapt and port Observer.
> - For the main overview and usage of the dashboard, see [README.md](README.md) (or [README_tr.md](README_tr.md) for Turkish).

This file records, in a project-specific way, how the `observer` app layer is connected to this LVGL STM32F429I-DISCO project. Setup-related documentation and helper scripts are kept under `observer/`.

## Installed Components

Files included in the firmware build:

```text
observer/firmware/observer_stm32.h -> inc/observer_stm32.h
observer/firmware/observer_stm32.c -> src/observer_stm32.c
observer/firmware/observer_stm32_config_template.h -> inc/observer_stm32_config.h
observer/firmware/observer_video_metrics.h -> inc/observer_video_metrics.h
observer/firmware/observer_video_metrics.c -> src/observer_video_metrics.c
observer/firmware/app_observer_stm32f429_disco.h -> inc/app_observer.h
observer/firmware/app_observer_stm32f429_disco.c -> src/app_observer.c
```

Dashboard files that run on the PC side remain inside `observer/`:

```text
observer/metrics_dashboard.py
observer/requirements.txt
observer/test_metrics_dashboard.py
```

The `observer/` folder is kept outside the CubeIDE source path. This way, the Python dashboard and setup documents are not compiled into the STM32 firmware.

## Firmware Connection

No Observer detail code is kept inside `src/main.c`. The main file only:

- Includes `app_observer.h`.
- Calls `AppObserver_Init()` after the LVGL demo/UI is set up.
- Calls `AppObserver_LvTaskHandler()` in the main loop.

The actual Observer integration is inside `src/app_observer.c`:

- USART1 is initialized at 115200 baud with `MX_USART1_UART_Init()`.
- In `HAL_UART_MspInit()`, PA9/PA10 are connected to the ST-LINK VCP line with `GPIO_AF7_USART1`.
- `Observer_InitUart(&observer, &observer_uart)` is called after UART init.
- The DWT cycle counter is enabled and the duration of `lv_task_handler()` is measured.
- A `video_metrics` snapshot is sent every 1000 ms.

Main metrics sent:

```text
fps
actual_fps
cpu_load_percent
render_time_avg_us
avg_render_ms
render_load_percent
internal_ram_percent
internal_ram_used_bytes
internal_ram_total_bytes
sdram_percent
sdram_used_bytes
sdram_total_bytes
flash_percent
flash_used_bytes
flash_total_bytes
framebuffer_bytes
uart_tx_dropped
```

This integration calculates `lv_task_handler()` durations with the DWT cycle counter, the actual screen refresh count with the LVGL display monitor callback, SRAM/flash values with linker symbols, and SDRAM usage from the framebuffer size. The code boundary is intentionally kept outside `main.c`; `main.c` owns the application flow, while `app_observer.c` owns the Observer transport/snapshot/collector flow.

## Resynchronization

To copy the Observer firmware files from the `observer/firmware` source back into the main project and check the basic hooks:

```bash
bash observer/install_stm32f429_disco.sh
```

The script does not automatically write the two clean hooks inside `main.c`; it checks that the existing integration is in place. The reason is that the main application startup order and loop are project-specific. In a new setup, Observer state, UART init, snapshot preparation, and metric calculations should be written into the project-specific `app_observer.c` adapter instead of `main.c` (as explained in detail in the [Generic STM32 Integration Guide (observer_setup.md)](observer_setup.md)).

## PC Dashboard

Dependency:

```bash
python3 -m pip install -r observer/requirements.txt
```

Demo without hardware:

```bash
python3 observer/metrics_dashboard.py --source demo --port 8765
```

Data check from the board over ST-LINK VCP:

```bash
python3 observer/metrics_dashboard.py --list-serial-ports
python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200
python3 observer/metrics_dashboard.py --source serial --serial-port auto --baud 115200 --port 8765
```

Browser:

```text
http://127.0.0.1:8765
```

## Verification

PC dashboard tests:

```bash
python3 -m unittest discover -s observer -p 'test_*.py'
```

Firmware build:

```bash
make -C Debug all -j4
```

For this command, `arm-none-eabi-gcc` must be in `PATH`. If CubeIDE is installed, add the CubeIDE GNU Arm toolchain directory to the terminal `PATH`, or build from inside CubeIDE.
