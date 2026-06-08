#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
project_root="$(CDPATH= cd -- "$script_dir/.." && pwd)"

copy_file() {
  local source_path="$1"
  local target_path="$2"

  mkdir -p "$(dirname -- "$target_path")"
  cp "$source_path" "$target_path"
  printf 'synced %s\n' "${target_path#$project_root/}"
}

require_hook() {
  local pattern="$1"
  local file_path="$2"
  local message="$3"

  if ! grep -Fq "$pattern" "$file_path"; then
    printf 'missing hook: %s\n' "$message" >&2
    printf 'see observer/stm32f429_disco_install.md\n' >&2
    exit 1
  fi
}

copy_file "$script_dir/firmware/observer_stm32.h" "$project_root/inc/observer_stm32.h"
copy_file "$script_dir/firmware/observer_stm32.c" "$project_root/src/observer_stm32.c"
copy_file "$script_dir/firmware/observer_stm32_config_template.h" "$project_root/inc/observer_stm32_config.h"
copy_file "$script_dir/firmware/observer_video_metrics.h" "$project_root/inc/observer_video_metrics.h"
copy_file "$script_dir/firmware/observer_video_metrics.c" "$project_root/src/observer_video_metrics.c"
copy_file "$script_dir/firmware/app_observer_stm32f429_disco.h" "$project_root/inc/app_observer.h"
copy_file "$script_dir/firmware/app_observer_stm32f429_disco.c" "$project_root/src/app_observer.c"

require_hook '#include "app_observer.h"' "$project_root/src/main.c" 'app_observer.h include in src/main.c'
require_hook 'AppObserver_Init();' "$project_root/src/main.c" 'one-line Observer init in src/main.c'
require_hook 'AppObserver_LvTaskHandler();' "$project_root/src/main.c" 'one-line Observer/LVGL tick in src/main.c'
require_hook 'ObserverVideoMetricsSnapshot_SendSample(&observer, &snapshot);' "$project_root/src/app_observer.c" 'full Observer video sample send in app_observer.c'
require_hook 'GPIO_PIN_9 | GPIO_PIN_10' "$project_root/src/app_observer.c" 'USART1 PA9/PA10 VCP pins in app_observer.c'
require_hook '|observer' "$project_root/.cproject" 'observer folder excluded from CubeIDE source path'

printf 'observer STM32F429I-DISCO install check OK\n'
