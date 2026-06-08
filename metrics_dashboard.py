#!/usr/bin/env python3
"""Future-compatible local dashboard for STM32 telemetry metrics.

The dashboard accepts JSON/NDJSON metrics, legacy SWO/ITM text metrics, and the
binary TELM frame described in observer/architecture.md. It serves a local web
UI plus REST/SSE endpoints without requiring a Python web framework.
"""

from __future__ import annotations

import argparse
import atexit
import base64
import glob
import hashlib
import json
import math
import os
import queue
import random
import socket
import struct
import subprocess
import sys
import threading
import time
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any, Iterable, Optional


INDEX_HTML = r"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>STM32 Observer</title>
  <style>
    :root {
      color-scheme: light;
      --bg: #f7f8fb;
      --band: #ffffff;
      --panel: #ffffff;
      --panel-strong: #f0f4f8;
      --text: #1f2733;
      --muted: #667085;
      --line: #d8dee8;
      --grid: #e7ebf1;
      --green: #148f77;
      --blue: #266fd5;
      --amber: #b86d00;
      --red: #c63d4a;
      --violet: #7556c8;
      --ink: #111827;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      background: var(--bg);
      color: var(--text);
      font: 14px/1.45 -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
    }
    header {
      position: sticky;
      top: 0;
      z-index: 10;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 18px;
      padding: 14px 20px;
      background: rgba(255, 255, 255, 0.95);
      border-bottom: 1px solid var(--line);
      backdrop-filter: blur(12px);
    }
    h1 {
      margin: 0;
      font-size: 19px;
      line-height: 1;
      letter-spacing: 0;
    }
    .status {
      display: flex;
      align-items: center;
      justify-content: flex-end;
      flex-wrap: wrap;
      gap: 10px;
      color: var(--muted);
      min-width: 0;
    }
    .pill {
      display: inline-flex;
      align-items: center;
      gap: 7px;
      min-height: 30px;
      padding: 5px 10px;
      border: 1px solid var(--line);
      border-radius: 999px;
      background: var(--panel);
      white-space: nowrap;
    }
    .dot {
      width: 9px;
      height: 9px;
      border-radius: 50%;
      background: var(--red);
    }
    .dot.live { background: var(--green); }
    main {
      width: min(1240px, 100%);
      margin: 0 auto;
      padding: 18px;
      display: grid;
      gap: 14px;
    }
    .summary {
      display: grid;
      grid-template-columns: repeat(6, minmax(0, 1fr));
      gap: 12px;
    }
    .tile, .chart, .table-panel, .memory {
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 8px;
      min-width: 0;
    }
    .tile {
      min-height: 112px;
      padding: 13px;
      display: grid;
      align-content: space-between;
      gap: 8px;
    }
    .tile.primary { border-top: 4px solid var(--green); }
    .tile.blue { border-top: 4px solid var(--blue); }
    .tile.amber { border-top: 4px solid var(--amber); }
    .tile.red { border-top: 4px solid var(--red); }
    .tile.violet { border-top: 4px solid var(--violet); }
    .label {
      color: var(--muted);
      font-size: 12px;
      font-weight: 700;
      text-transform: uppercase;
      letter-spacing: .07em;
      overflow-wrap: anywhere;
    }
    .value {
      color: var(--ink);
      font-size: 29px;
      font-weight: 800;
      line-height: 1;
      overflow-wrap: anywhere;
    }
    .sub {
      color: var(--muted);
      font-size: 13px;
      min-height: 18px;
      overflow-wrap: anywhere;
    }
    .memory {
      padding: 14px;
      display: grid;
      grid-template-columns: repeat(3, minmax(0, 1fr));
      gap: 12px;
    }
    .bar-row {
      display: grid;
      gap: 8px;
      min-width: 0;
    }
    .bar-meta {
      display: flex;
      justify-content: space-between;
      gap: 10px;
      color: var(--muted);
      min-width: 0;
    }
    .bar-meta strong {
      color: var(--text);
      font-size: 13px;
    }
    .bar {
      height: 10px;
      background: var(--panel-strong);
      border: 1px solid var(--line);
      border-radius: 999px;
      overflow: hidden;
    }
    .fill {
      width: 0%;
      height: 100%;
      background: var(--green);
      transition: width .2s ease;
    }
    .fill.sdram { background: var(--blue); }
    .fill.flash { background: var(--amber); }
    .body-grid {
      display: grid;
      grid-template-columns: minmax(0, 1.45fr) minmax(320px, .9fr);
      gap: 12px;
    }
    .chart {
      padding: 14px;
      display: grid;
      gap: 12px;
    }
    .chart-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
    }
    select {
      min-width: 180px;
      height: 34px;
      padding: 0 10px;
      border: 1px solid var(--line);
      border-radius: 8px;
      background: #fff;
      color: var(--text);
      font: inherit;
    }
    .pause {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      color: var(--muted);
      white-space: nowrap;
    }
    canvas {
      width: 100%;
      height: 260px;
      display: block;
      background: #fbfcfe;
      border: 1px solid var(--grid);
      border-radius: 8px;
    }
    .table-panel {
      display: grid;
      align-content: start;
      gap: 0;
      overflow: hidden;
    }
    .table-head {
      display: flex;
      justify-content: space-between;
      gap: 12px;
      padding: 13px 14px;
      border-bottom: 1px solid var(--line);
      background: var(--panel-strong);
    }
    .metric-list {
      display: grid;
      max-height: 462px;
      overflow: auto;
    }
    .metric-row {
      display: grid;
      grid-template-columns: minmax(120px, 1fr) auto;
      gap: 12px;
      padding: 10px 14px;
      border-bottom: 1px solid var(--grid);
      align-items: center;
    }
    .metric-row:last-child { border-bottom: 0; }
    .metric-name {
      color: var(--text);
      font-weight: 700;
      min-width: 0;
      overflow-wrap: anywhere;
    }
    .metric-id {
      color: var(--muted);
      font: 12px/1.35 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
      overflow-wrap: anywhere;
    }
    .metric-value {
      color: var(--ink);
      font-weight: 800;
      white-space: nowrap;
    }
    .dynamic {
      display: grid;
      grid-template-columns: repeat(4, minmax(0, 1fr));
      gap: 12px;
    }
    .empty {
      padding: 20px;
      color: var(--muted);
    }
    @media (max-width: 1050px) {
      .summary { grid-template-columns: repeat(3, minmax(0, 1fr)); }
      .body-grid { grid-template-columns: 1fr; }
      .dynamic { grid-template-columns: repeat(2, minmax(0, 1fr)); }
    }
    @media (max-width: 680px) {
      header { align-items: flex-start; flex-direction: column; }
      main { padding: 12px; }
      .summary, .memory, .dynamic { grid-template-columns: 1fr; }
      .chart-head { align-items: stretch; flex-direction: column; }
      select { width: 100%; }
      .value { font-size: 25px; }
    }
  </style>
</head>
<body>
  <header>
    <h1>STM32 Observer</h1>
    <div class="status">
      <span class="pill"><span id="dot" class="dot"></span><span id="liveText">waiting</span></span>
      <span id="source" class="pill">source --</span>
      <span id="age" class="pill">age --</span>
      <label class="pause pill"><input id="pause" type="checkbox">Pause</label>
    </div>
  </header>
  <main>
    <section id="summary" class="summary"></section>
    <section id="memory" class="memory"></section>
    <section class="body-grid">
      <section class="chart">
        <div class="chart-head">
          <div>
            <div class="label">Trend</div>
            <div id="chartValue" class="sub">--</div>
          </div>
          <select id="chartMetric"></select>
        </div>
        <canvas id="trend" width="920" height="320"></canvas>
      </section>
      <section class="table-panel">
        <div class="table-head">
          <div>
            <div class="label">Latest Metrics</div>
            <div id="sampleInfo" class="sub">--</div>
          </div>
          <div id="metricCount" class="sub">0</div>
        </div>
        <div id="metricList" class="metric-list"></div>
      </section>
    </section>
    <section id="dynamic" class="dynamic"></section>
  </main>
  <script>
    const ids = Object.fromEntries([
      "dot", "liveText", "source", "age", "pause", "summary", "memory",
      "trend", "chartMetric", "chartValue", "metricList", "sampleInfo",
      "metricCount", "dynamic"
    ].map(id => [id, document.getElementById(id)]));

    const history = [];
    const maxPoints = 240;
    let latest = null;
    let lastSampleAt = 0;
    let chartMetric = "";

    const preferredChartIds = [
      "actual_fps", "fps", "cpu_load_percent", "cpu_load_pct",
      "avg_render_ms", "render_time_avg_ms", "render_load_percent",
      "internal_ram_percent", "sram.percent", "sdram_percent", "flash_percent"
    ];

    const summarySlots = [
      { label: "FPS", aliases: ["actual_fps", "fps"], color: "primary", sub: ["target_fps"] },
      { label: "CPU", aliases: ["cpu_load_percent", "cpu_load_pct"], color: "blue", sub: ["render_load_percent", "touchgfx_mcu_load_pct"] },
      { label: "Render Avg", aliases: ["avg_render_ms", "render_time_avg_ms"], color: "amber", sub: ["max_render_ms", "jitter_ms"] },
      { label: "Dropped", aliases: ["dropped_frames_total", "transport.dropped_packets", "bus.uart_tx_dropped"], color: "red", sub: ["dropped_frames_1s"] },
      { label: "RAM", aliases: ["internal_ram_percent", "sram.percent"], color: "violet", sub: ["internal_ram_used_bytes", "sram.used_bytes"] },
      { label: "Flash", aliases: ["flash_percent", "flash.percent"], color: "amber", sub: ["flash_used_bytes", "flash.used_bytes"] },
    ];

    const memorySlots = [
      {
        label: "Internal RAM",
        pct: ["internal_ram_percent", "sram.percent"],
        used: ["internal_ram_used_bytes", "sram.used_bytes"],
        total: ["internal_ram_total_bytes", "sram.total_bytes"],
        fill: ""
      },
      {
        label: "SDRAM",
        pct: ["sdram_percent", "sdram.percent"],
        used: ["sdram_used_bytes", "sdram.used_bytes"],
        total: ["sdram_total_bytes", "sdram.total_bytes"],
        fill: "sdram"
      },
      {
        label: "Flash",
        pct: ["flash_percent", "flash.percent"],
        used: ["flash_used_bytes", "flash.used_bytes"],
        total: ["flash_total_bytes", "flash.total_bytes"],
        fill: "flash"
      },
    ];

    function byId(sample) {
      return Object.fromEntries((sample?.metrics || []).map(m => [m.id, m]));
    }

    function metric(sample, aliases) {
      const map = byId(sample);
      for (const alias of aliases) {
        if (map[alias]) return map[alias];
      }
      return null;
    }

    function fmt(value, unit = "", kind = "scalar") {
      if (value === null || value === undefined || Number.isNaN(Number(value))) return "--";
      const n = Number(value);
      if (kind === "bytes") return fmtBytes(n);
      if (unit === "%") return `${n.toFixed(n >= 10 ? 0 : 1)}%`;
      if (unit === "fps") return n.toFixed(1);
      if (unit === "ms") return `${n.toFixed(1)} ms`;
      if (unit === "us") return `${n.toFixed(0)} us`;
      if (Number.isInteger(n) && Math.abs(n) < 100000) return `${n}`;
      if (Math.abs(n) >= 1000000) return n.toExponential(2);
      return n.toFixed(Math.abs(n) >= 100 ? 0 : 2);
    }

    function fmtBytes(value) {
      const v = Number(value || 0);
      if (v >= 1024 * 1024) return `${(v / 1024 / 1024).toFixed(2)} MB`;
      if (v >= 1024) return `${(v / 1024).toFixed(1)} KB`;
      return `${v.toFixed(0)} B`;
    }

    function compactSub(sample, aliases) {
      const parts = [];
      for (const alias of aliases || []) {
        const m = metric(sample, [alias]);
        if (m) parts.push(`${m.label} ${fmt(m.value, m.unit, m.kind)}`);
      }
      return parts.slice(0, 2).join("  ");
    }

    function renderSummary(sample) {
      ids.summary.innerHTML = summarySlots.map(slot => {
        const m = metric(sample, slot.aliases);
        const value = m ? fmt(m.value, m.unit, m.kind) : "--";
        const sub = compactSub(sample, slot.sub);
        return `<article class="tile ${slot.color}">
          <div class="label">${slot.label}</div>
          <div class="value">${value}</div>
          <div class="sub">${sub || "--"}</div>
        </article>`;
      }).join("");
    }

    function renderMemory(sample) {
      ids.memory.innerHTML = memorySlots.map(slot => {
        const pctMetric = metric(sample, slot.pct);
        const usedMetric = metric(sample, slot.used);
        const totalMetric = metric(sample, slot.total);
        const pct = pctMetric ? Number(pctMetric.value) :
          (usedMetric && totalMetric && totalMetric.value > 0 ? Number(usedMetric.value) * 100 / Number(totalMetric.value) : 0);
        const pctText = pctMetric || usedMetric ? `${Math.max(0, Math.min(100, pct)).toFixed(0)}%` : "--";
        const usage = usedMetric && totalMetric ? `${fmtBytes(usedMetric.value)} / ${fmtBytes(totalMetric.value)}` : "--";
        return `<div class="bar-row">
          <div class="bar-meta"><strong>${slot.label}</strong><span>${pctText}</span></div>
          <div class="bar"><div class="fill ${slot.fill}" style="width:${Math.max(0, Math.min(100, pct))}%"></div></div>
          <div class="sub">${usage}</div>
        </div>`;
      }).join("");
    }

    function renderMetricList(sample) {
      const metrics = sample?.metrics || [];
      ids.metricCount.textContent = `${metrics.length}`;
      ids.metricList.innerHTML = metrics.length ? metrics.map(m => `
        <div class="metric-row">
          <div>
            <div class="metric-name">${m.label}</div>
            <div class="metric-id">${m.id}</div>
          </div>
          <div class="metric-value">${fmt(m.value, m.unit, m.kind)}</div>
        </div>`).join("") : `<div class="empty">No metrics yet</div>`;
    }

    function renderDynamic(sample) {
      const used = new Set(summarySlots.flatMap(s => s.aliases).concat(memorySlots.flatMap(s => s.pct.concat(s.used, s.total))));
      const cards = (sample?.metrics || [])
        .filter(m => !used.has(m.id))
        .filter(m => ["percent", "duration", "rate", "counter"].includes(m.kind))
        .slice(0, 12);
      ids.dynamic.innerHTML = cards.map((m, i) => `
        <article class="tile ${["primary","blue","amber","red","violet"][i % 5]}">
          <div class="label">${m.category}</div>
          <div class="value">${fmt(m.value, m.unit, m.kind)}</div>
          <div class="sub">${m.label}</div>
        </article>`).join("");
    }

    function updateSelect(sample) {
      const options = (sample?.metrics || []).filter(m => typeof m.value === "number");
      const idsAvailable = new Set(options.map(m => m.id));
      if (!chartMetric || !idsAvailable.has(chartMetric)) {
        chartMetric = preferredChartIds.find(id => idsAvailable.has(id)) || (options[0]?.id || "");
      }
      ids.chartMetric.innerHTML = options.map(m =>
        `<option value="${m.id}" ${m.id === chartMetric ? "selected" : ""}>${m.label}</option>`
      ).join("");
    }

    function drawChart() {
      const canvas = ids.trend;
      const ctx = canvas.getContext("2d");
      const w = canvas.width;
      const h = canvas.height;
      ctx.clearRect(0, 0, w, h);
      ctx.fillStyle = "#fbfcfe";
      ctx.fillRect(0, 0, w, h);
      ctx.strokeStyle = "#e7ebf1";
      ctx.lineWidth = 1;
      for (let i = 1; i < 5; i++) {
        const y = Math.round((h * i) / 5);
        ctx.beginPath();
        ctx.moveTo(0, y);
        ctx.lineTo(w, y);
        ctx.stroke();
      }
      const values = history
        .map(sample => metric(sample, [chartMetric]))
        .filter(Boolean)
        .map(m => Number(m.value));
      const current = metric(latest, [chartMetric]);
      ids.chartValue.textContent = current ? `${current.label} ${fmt(current.value, current.unit, current.kind)}` : "--";
      if (values.length < 2) return;
      let min = Math.min(...values);
      let max = Math.max(...values);
      if (current && current.unit === "%") {
        min = 0;
        max = 100;
      } else if (max === min) {
        max += 1;
        min -= 1;
      } else {
        const pad = (max - min) * 0.12;
        max += pad;
        min -= pad;
      }
      const span = Math.max(1e-9, max - min);
      ctx.strokeStyle = "#266fd5";
      ctx.lineWidth = 3;
      ctx.beginPath();
      values.forEach((value, i) => {
        const x = (i / Math.max(1, values.length - 1)) * w;
        const y = h - ((value - min) / span) * h;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      });
      ctx.stroke();
      ctx.fillStyle = "#1f2733";
      ctx.font = "12px ui-monospace, SFMono-Regular, Menlo, Consolas, monospace";
      ctx.fillText(fmt(max), 10, 18);
      ctx.fillText(fmt(min), 10, h - 10);
    }

    function update(sample) {
      if (ids.pause.checked) return;
      latest = sample;
      lastSampleAt = Date.now();
      history.push(sample);
      if (history.length > maxPoints) history.shift();
      ids.source.textContent = `source ${sample.source || "--"}`;
      ids.sampleInfo.textContent = [
        sample.family || sample.type || "metrics",
        sample.seq !== null && sample.seq !== undefined ? `seq ${sample.seq}` : "",
        sample.uptime_ms !== null && sample.uptime_ms !== undefined ? `up ${(sample.uptime_ms / 1000).toFixed(1)}s` : "",
        sample.title || ""
      ].filter(Boolean).join("  ");
      renderSummary(sample);
      renderMemory(sample);
      renderMetricList(sample);
      renderDynamic(sample);
      updateSelect(sample);
      drawChart();
    }

    function updateAge() {
      const age = lastSampleAt ? (Date.now() - lastSampleAt) / 1000 : Infinity;
      const live = age < 3.5;
      ids.dot.classList.toggle("live", live);
      ids.liveText.textContent = live ? "live" : "waiting";
      ids.age.textContent = Number.isFinite(age) ? `age ${age.toFixed(1)}s` : "age --";
    }

    ids.chartMetric.addEventListener("change", event => {
      chartMetric = event.target.value;
      drawChart();
    });

    function handleLiveMessage(text) {
      const message = JSON.parse(text);
      if (message.kind === "sample") update(message.sample);
    }

    let fallbackStarted = false;

    function connectSse() {
      if (fallbackStarted) return;
      fallbackStarted = true;
      const events = new EventSource("/events");
      events.onmessage = event => handleLiveMessage(event.data);
      events.onerror = () => updateAge();
    }

    function connectWebSocket() {
      const proto = location.protocol === "https:" ? "wss" : "ws";
      const ws = new WebSocket(`${proto}://${location.host}/ws/metrics`);
      let opened = false;
      ws.onopen = () => { opened = true; };
      ws.onmessage = event => handleLiveMessage(event.data);
      ws.onerror = () => { if (!opened) connectSse(); };
      ws.onclose = () => { if (opened) setTimeout(connectWebSocket, 1000); };
      setTimeout(() => {
        if (!opened && ws.readyState !== WebSocket.OPEN) {
          try { ws.close(); } catch (_) {}
          connectSse();
        }
      }, 1200);
    }

    connectWebSocket();
    setInterval(updateAge, 500);
    updateAge();
  </script>
</body>
</html>
"""


MAX_BINARY_PAYLOAD = 4096
TELM_HEADER = struct.Struct("<4sBBHII")
TELM_CRC = struct.Struct("<H")
TELM_METRICS_V1 = struct.Struct("<HHHHIIIIIIIIIHHBBBBI")
TELM_MAGICS = (b"TELM", b"MLET")
SERIAL_PORT_PATTERNS = [
    "/dev/cu.usbmodem*",
    "/dev/tty.usbmodem*",
    "/dev/cu.usbserial*",
    "/dev/ttyUSB*",
    "/dev/ttyACM*",
]

METADATA_KEYS = {
    "type",
    "family",
    "source",
    "title",
    "scene",
    "name",
    "units",
    "unit",
    "labels",
    "tags",
    "status",
    "message",
    "raw",
}
TIME_KEYS = {"seq", "sequence", "ms", "uptime_ms", "timestamp_ms", "timestamp", "ts"}
ACRONYMS = {
    "adc",
    "api",
    "bpp",
    "crc",
    "cpu",
    "dma",
    "dma2d",
    "fps",
    "gui",
    "hal",
    "i2c",
    "itm",
    "lcd",
    "mcu",
    "pc",
    "ram",
    "rx",
    "sdram",
    "sram",
    "swo",
    "swv",
    "tx",
    "uart",
    "usb",
    "vcp",
}


class Broker:
    def __init__(self) -> None:
        self.clients: set[queue.Queue[str]] = set()
        self.lock = threading.Lock()

    def publish(self, message: dict[str, Any]) -> None:
        text = json.dumps(message, separators=(",", ":"))
        with self.lock:
            clients = list(self.clients)
        for client in clients:
            try:
                client.put_nowait(text)
            except queue.Full:
                pass

    def add_client(self) -> queue.Queue[str]:
        client: queue.Queue[str] = queue.Queue(maxsize=16)
        with self.lock:
            self.clients.add(client)
        latest = STORE.latest_snapshot()
        if latest is not None:
            client.put_nowait(json.dumps({"kind": "sample", "sample": latest}, separators=(",", ":")))
        return client

    def remove_client(self, client: queue.Queue[str]) -> None:
        with self.lock:
            self.clients.discard(client)


class StateStore:
    def __init__(self, history_limit: int = 300) -> None:
        self.lock = threading.Lock()
        self.latest: Optional[dict[str, Any]] = None
        self.history: deque[dict[str, Any]] = deque(maxlen=history_limit)
        self.metrics_by_source: dict[str, dict[str, dict[str, Any]]] = {}
        self.log_file = None
        self.transport: dict[str, Any] = {
            "status": "starting",
            "source": "unknown",
            "detail": "",
            "bytes_rx": 0,
            "messages_rx": 0,
            "json_errors": 0,
            "crc_errors": 0,
            "binary_frames": 0,
            "text_frames": 0,
            "dropped_packets": 0,
            "sequence_resets": 0,
            "reconnects": 0,
            "last_error": "",
            "last_message_at": 0.0,
            "started_at": time.time(),
        }
        self.last_seq_by_stream: dict[str, int] = {}

    def set_log_path(self, path: Optional[str]) -> None:
        if path:
            self.log_file = open(path, "a", encoding="utf-8")

    def close(self) -> None:
        if self.log_file is not None:
            self.log_file.close()
            self.log_file = None

    def set_source(self, source: str, detail: str = "") -> None:
        with self.lock:
            self.transport["source"] = source
            self.transport["detail"] = detail

    def set_status(self, status: str, detail: str = "") -> None:
        with self.lock:
            self.transport["status"] = status
            if detail:
                self.transport["detail"] = detail

    def set_error(self, error: str) -> None:
        with self.lock:
            self.transport["status"] = "error"
            self.transport["last_error"] = error

    def inc(self, key: str, amount: int = 1) -> None:
        with self.lock:
            self.transport[key] = int(self.transport.get(key, 0)) + amount

    def record_bytes(self, count: int) -> None:
        if count > 0:
            self.inc("bytes_rx", count)

    def publish(self, payload: dict[str, Any], source: str) -> dict[str, Any]:
        sample = normalize_payload(payload, source)
        with self.lock:
            stream = f"{source}:{sample.get('family') or sample.get('type') or 'metrics'}"
            self._update_sequence_locked(stream, sample.get("seq"))
            self.transport["messages_rx"] = int(self.transport["messages_rx"]) + 1
            self.transport["last_message_at"] = time.time()
            self.transport["status"] = "live"

            frame_metrics = sample["metrics"]
            metric_state = self.metrics_by_source.setdefault(source, {})
            for metric in frame_metrics:
                metric_state[metric["id"]] = metric
            sample["frame_metric_count"] = len(frame_metrics)
            sample["metrics"] = sorted(
                metric_state.values(),
                key=lambda item: (item["category"], item["label"], item["id"]),
            )

            self.latest = sample
            self.history.append(sample)
            dropped_packets = self.transport["dropped_packets"]
        sample["transport"] = {
            "dropped_packets": dropped_packets,
            "crc_errors": self.transport["crc_errors"],
            "bytes_rx": self.transport["bytes_rx"],
        }
        if self.log_file is not None:
            self.log_file.write(json.dumps(sample, separators=(",", ":")) + "\n")
            self.log_file.flush()
        BROKER.publish({"kind": "sample", "sample": sample})
        return sample

    def _update_sequence_locked(self, stream: str, seq: Any) -> None:
        if not isinstance(seq, int):
            return
        last_seq = self.last_seq_by_stream.get(stream)
        if last_seq is not None:
            if seq > last_seq + 1:
                self.transport["dropped_packets"] = int(self.transport["dropped_packets"]) + (seq - last_seq - 1)
            elif seq < last_seq:
                self.transport["sequence_resets"] = int(self.transport["sequence_resets"]) + 1
        self.last_seq_by_stream[stream] = seq

    def latest_snapshot(self) -> Optional[dict[str, Any]]:
        with self.lock:
            return json.loads(json.dumps(self.latest)) if self.latest is not None else None

    def history_snapshot(self, limit: int = 120) -> list[dict[str, Any]]:
        with self.lock:
            items = list(self.history)[-limit:]
        return json.loads(json.dumps(items))

    def health_snapshot(self) -> dict[str, Any]:
        with self.lock:
            health = dict(self.transport)
        health["uptime_s"] = round(time.time() - float(health["started_at"]), 3)
        if health["last_message_at"]:
            health["sample_age_s"] = round(time.time() - float(health["last_message_at"]), 3)
        else:
            health["sample_age_s"] = None
        return health


BROKER = Broker()
STORE = StateStore()
STOP = threading.Event()
CHILDREN: list[subprocess.Popen] = []


class ProcessLog:
    def __init__(self, name: str, proc: subprocess.Popen, echo: bool) -> None:
        self.name = name
        self.proc = proc
        self.echo = echo
        self.lines: deque[str] = deque(maxlen=40)
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self) -> None:
        if self.proc.stdout is None:
            return
        for raw in iter(self.proc.stdout.readline, b""):
            text = raw.decode("utf-8", errors="replace").rstrip()
            if not text:
                continue
            self.lines.append(text)
            if self.echo:
                print(f"{self.name}: {text}", flush=True)

    def tail(self) -> str:
        return "\n".join(f"{self.name}: {line}" for line in self.lines)


def log(args: argparse.Namespace, message: str) -> None:
    if getattr(args, "verbose", False):
        print(message, flush=True)


def first_present(payload: dict[str, Any], keys: Iterable[str]) -> Any:
    for key in keys:
        if key in payload:
            return payload[key]
    return None


def normalize_payload(payload: dict[str, Any], source: str) -> dict[str, Any]:
    payload_type = str(payload.get("type") or "metrics")
    family = str(payload.get("family") or payload_type.replace("_metrics", "") or "metrics")
    seq = first_present(payload, ("seq", "sequence"))
    uptime_ms = first_present(payload, ("uptime_ms", "ms"))
    title = str(payload.get("title") or payload.get("scene") or payload.get("name") or "")
    metrics = flatten_numeric_metrics(payload)
    metric_list = [
        metric_descriptor(metric_id, value)
        for metric_id, value in metrics.items()
    ]
    metric_list.sort(key=lambda item: (item["category"], item["label"], item["id"]))
    return {
        "type": payload_type,
        "family": family,
        "source": source,
        "seq": int(seq) if isinstance(seq, (int, float)) else None,
        "uptime_ms": int(uptime_ms) if isinstance(uptime_ms, (int, float)) else None,
        "title": title,
        "received_at_ms": int(time.time() * 1000),
        "metrics": metric_list,
        "raw": payload,
    }


def flatten_numeric_metrics(payload: dict[str, Any]) -> dict[str, float | int]:
    result: dict[str, float | int] = {}

    def walk(value: Any, prefix: str = "") -> None:
        if isinstance(value, dict):
            for key, child in value.items():
                if not isinstance(key, str):
                    continue
                if not prefix and key in METADATA_KEYS:
                    continue
                if not prefix and key in TIME_KEYS:
                    continue
                if not prefix and key == "metrics":
                    walk(child, "")
                    continue
                child_id = normalize_metric_id(key if not prefix else f"{prefix}.{key}")
                walk(child, child_id)
            return
        if isinstance(value, bool):
            return
        if isinstance(value, (int, float)) and math.isfinite(float(value)):
            result[prefix] = value

    walk(payload)
    return result


def normalize_metric_id(metric_id: str) -> str:
    clean = metric_id.strip().replace(" ", "_").replace("-", "_")
    while ".." in clean:
        clean = clean.replace("..", ".")
    return clean.strip("._")


def metric_descriptor(metric_id: str, value: float | int) -> dict[str, Any]:
    unit, kind = infer_unit_and_kind(metric_id)
    return {
        "id": metric_id,
        "label": human_label(metric_id),
        "value": value,
        "unit": unit,
        "kind": kind,
        "category": infer_category(metric_id),
    }


def human_label(metric_id: str) -> str:
    words = metric_id.replace(".", " ").replace("_", " ").split()
    rendered = []
    for word in words:
        lower = word.lower()
        if lower in ACRONYMS:
            rendered.append(lower.upper())
        elif lower == "pct":
            rendered.append("%")
        elif lower == "percent":
            rendered.append("%")
        else:
            rendered.append(lower.capitalize())
    return " ".join(rendered)


def infer_unit_and_kind(metric_id: str) -> tuple[str, str]:
    low = metric_id.lower()
    if low.endswith("_percent") or low.endswith(".percent") or low.endswith("_pct") or low.endswith(".pct"):
        return "%", "percent"
    if "percent" in low and not low.endswith("_x10"):
        return "%", "percent"
    if low.endswith("_bytes") or low.endswith(".bytes") or low.endswith("_byte") or low.endswith(".byte"):
        return "B", "bytes"
    if low.endswith("_ms") or low.endswith(".ms"):
        return "ms", "duration"
    if low.endswith("_us") or low.endswith(".us"):
        return "us", "duration"
    if low.endswith("_fps") or low.endswith(".fps") or low == "fps" or low.endswith("actual_fps"):
        return "fps", "rate"
    if "rate" in low or low.endswith("_per_sec") or low.endswith(".per_sec"):
        return "/s", "rate"
    if "count" in low or "dropped" in low or low.endswith("_total") or low.endswith(".total"):
        return "", "counter"
    if low.endswith("_width") or low.endswith("_height") or low in {"width", "height"}:
        return "px", "dimension"
    return "", "scalar"


def infer_category(metric_id: str) -> str:
    low = metric_id.lower()
    joined = low.replace(".", "_")
    tokens = set(joined.split("_"))
    if (
        {"ram", "sdram", "sram", "flash", "heap", "stack"} & tokens
        or "internal_ram" in joined
        or "framebuffer" in joined
    ):
        return "Memory"
    if (
        {"fps", "render", "cpu", "mcu", "deadline", "jitter", "frames"} & tokens
        or "mcu_load" in joined
    ):
        return "Performance"
    if {"uart", "crc", "packet", "packets", "rx", "tx", "transport"} & tokens:
        return "Transport"
    if {"width", "height", "bpp", "lcd"} & tokens:
        return "Display"
    if {"temp", "temperature", "volt", "voltage", "adc"} & tokens:
        return "Board"
    if {"count", "total", "dropped"} & tokens:
        return "Counters"
    return "Other"


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args: object) -> None:
        return

    def do_GET(self) -> None:
        path = self.path.split("?", 1)[0]
        if path == "/":
            self.send_bytes(INDEX_HTML.encode("utf-8"), "text/html; charset=utf-8")
        elif path == "/ws/metrics":
            self.handle_websocket()
        elif path == "/events":
            self.handle_events()
        elif path in {"/api/latest", "/latest"}:
            self.send_json(STORE.latest_snapshot() or {})
        elif path == "/api/history":
            self.send_json(STORE.history_snapshot())
        elif path == "/api/health":
            self.send_json(STORE.health_snapshot())
        elif path == "/api/metrics":
            latest = STORE.latest_snapshot() or {}
            self.send_json(latest.get("metrics", []))
        else:
            self.send_response(404)
            self.end_headers()

    def send_json(self, payload: Any) -> None:
        body = json.dumps(payload, indent=2).encode("utf-8")
        self.send_bytes(body, "application/json; charset=utf-8")

    def send_bytes(self, body: bytes, content_type: str) -> None:
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def handle_events(self) -> None:
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Cache-Control", "no-cache")
        self.send_header("Connection", "keep-alive")
        self.end_headers()
        client = BROKER.add_client()
        try:
            while not STOP.is_set():
                try:
                    item = client.get(timeout=15)
                    self.wfile.write(f"data: {item}\n\n".encode("utf-8"))
                    self.wfile.flush()
                except queue.Empty:
                    self.wfile.write(b": keepalive\n\n")
                    self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError):
            pass
        finally:
            BROKER.remove_client(client)

    def handle_websocket(self) -> None:
        key = self.headers.get("Sec-WebSocket-Key")
        if not key:
            self.send_response(400)
            self.end_headers()
            return
        accept = base64.b64encode(
            hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode("ascii")).digest()
        ).decode("ascii")
        self.send_response(101, "Switching Protocols")
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", accept)
        self.end_headers()
        client = BROKER.add_client()
        try:
            while not STOP.is_set():
                try:
                    item = client.get(timeout=15)
                    self.write_ws_text(item)
                except queue.Empty:
                    self.write_ws_ping()
        except (BrokenPipeError, ConnectionResetError, OSError):
            pass
        finally:
            BROKER.remove_client(client)

    def write_ws_text(self, text: str) -> None:
        self.write_ws_frame(0x1, text.encode("utf-8"))

    def write_ws_ping(self) -> None:
        self.write_ws_frame(0x9, b"")

    def write_ws_frame(self, opcode: int, payload: bytes) -> None:
        header = bytearray([0x80 | opcode])
        length = len(payload)
        if length < 126:
            header.append(length)
        elif length <= 0xFFFF:
            header.extend((126, (length >> 8) & 0xFF, length & 0xFF))
        else:
            header.append(127)
            header.extend(length.to_bytes(8, "big"))
        self.wfile.write(bytes(header) + payload)
        self.wfile.flush()


def strip_protocol_noise(raw: str) -> str:
    return "".join(ch for ch in raw if ch in "\r\n\t" or ord(ch) >= 32)


def parse_metric_line(raw: str) -> Optional[dict[str, Any]]:
    clean = strip_protocol_noise(raw)
    start = clean.find("{")
    end = clean.rfind("}")
    if start < 0 or end <= start:
        return None
    try:
        payload = json.loads(clean[start:end + 1])
    except json.JSONDecodeError:
        STORE.inc("json_errors")
        return None
    if not isinstance(payload, dict):
        return None
    if "type" not in payload:
        payload["type"] = "metrics"
    return payload


def publish_payload(args: argparse.Namespace, payload: dict[str, Any]) -> None:
    source = getattr(args, "source", "unknown")
    sample = STORE.publish(payload, source)
    STORE.inc("text_frames")
    log(args, f"metric: type={sample['type']} seq={sample.get('seq')} count={len(sample['metrics'])}")


def crc16_ccitt(data: bytes, initial: int = 0xFFFF) -> int:
    crc = initial
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc & 0xFFFF


class BinaryTelemetryDecoder:
    def __init__(self) -> None:
        self.buffer = bytearray()

    def feed(self, data: bytes) -> list[dict[str, Any]]:
        self.buffer.extend(data)
        frames: list[dict[str, Any]] = []
        while True:
            start = self._find_magic()
            if start < 0:
                if len(self.buffer) > 3:
                    del self.buffer[:-3]
                break
            if start > 0:
                del self.buffer[:start]
            if len(self.buffer) < TELM_HEADER.size + TELM_CRC.size:
                break
            magic, version, frame_type, payload_len, seq, uptime_ms = TELM_HEADER.unpack_from(self.buffer)
            if magic not in TELM_MAGICS or payload_len > MAX_BINARY_PAYLOAD:
                del self.buffer[0]
                continue
            frame_len = TELM_HEADER.size + payload_len + TELM_CRC.size
            if len(self.buffer) < frame_len:
                break
            body = bytes(self.buffer[:TELM_HEADER.size + payload_len])
            expected_crc = TELM_CRC.unpack_from(self.buffer, TELM_HEADER.size + payload_len)[0]
            actual_crc = crc16_ccitt(body)
            if expected_crc != actual_crc:
                STORE.inc("crc_errors")
                del self.buffer[0]
                continue
            payload_bytes = bytes(self.buffer[TELM_HEADER.size:TELM_HEADER.size + payload_len])
            del self.buffer[:frame_len]
            frames.append(decode_telm_payload(version, frame_type, seq, uptime_ms, payload_bytes))
        return frames

    def _find_magic(self) -> int:
        positions = [self.buffer.find(magic) for magic in TELM_MAGICS]
        positions = [pos for pos in positions if pos >= 0]
        return min(positions) if positions else -1


def decode_telm_payload(
    version: int,
    frame_type: int,
    seq: int,
    uptime_ms: int,
    payload: bytes,
) -> dict[str, Any]:
    if version == 1 and frame_type == 1 and len(payload) >= TELM_METRICS_V1.size:
        values = TELM_METRICS_V1.unpack_from(payload)
        (
            cpu_x10,
            touchgfx_x10,
            fps_x10,
            render_time_avg_us,
            sram_total,
            sram_used,
            sram_free,
            heap_free,
            stack_min_free,
            sdram_total,
            sdram_used,
            sdram_free,
            framebuffer_bytes,
            framebuffer_width,
            framebuffer_height,
            framebuffer_bpp,
            framebuffer_count,
            framebuffer_location,
            _reserved0,
            uart_tx_dropped,
        ) = values
        location = {1: "SRAM", 2: "SDRAM"}.get(framebuffer_location, "unknown")
        return {
            "type": "telemetry_metrics",
            "family": "telemetry",
            "seq": seq,
            "uptime_ms": uptime_ms,
            "cpu_load_pct": cpu_x10 / 10.0,
            "touchgfx_mcu_load_pct": touchgfx_x10 / 10.0,
            "fps": fps_x10 / 10.0,
            "render_time_avg_us": render_time_avg_us,
            "sram": {
                "total_bytes": sram_total,
                "used_bytes": sram_used,
                "free_bytes": sram_free,
                "percent": (sram_used * 100.0 / sram_total) if sram_total else 0,
            },
            "heap": {"free_bytes": heap_free},
            "stack": {"min_free_bytes": stack_min_free},
            "sdram": {
                "total_bytes": sdram_total,
                "used_bytes": sdram_used,
                "free_bytes": sdram_free,
                "percent": (sdram_used * 100.0 / sdram_total) if sdram_total else 0,
            },
            "framebuffer": {
                "bytes": framebuffer_bytes,
                "width": framebuffer_width,
                "height": framebuffer_height,
                "bpp": framebuffer_bpp,
                "count": framebuffer_count,
                "location_code": framebuffer_location,
            },
            "framebuffer_location": location,
            "bus": {"uart_tx_dropped": uart_tx_dropped},
        }
    return {
        "type": "telemetry_binary",
        "family": "transport",
        "seq": seq,
        "uptime_ms": uptime_ms,
        "binary_version": version,
        "binary_type": frame_type,
        "binary_payload_bytes": len(payload),
    }


class ItmPort0Decoder:
    def __init__(self) -> None:
        self.pending_port = 0
        self.pending_size = 0
        self.pending_payload = bytearray()

    def feed(self, data: bytes) -> str:
        output = bytearray()
        index = 0

        while index < len(data):
            if self.pending_size > 0:
                take = min(self.pending_size - len(self.pending_payload), len(data) - index)
                self.pending_payload.extend(data[index:index + take])
                index += take
                if len(self.pending_payload) == self.pending_size:
                    if self.pending_port == 0:
                        output.extend(self.pending_payload)
                    self.pending_payload.clear()
                    self.pending_size = 0
                continue

            header = data[index]
            index += 1

            if header == 0:
                continue

            if (header & 0x04) == 0:
                size_code = header & 0x03
                if size_code == 0:
                    continue
                self.pending_port = header >> 3
                self.pending_size = 4 if size_code == 3 else size_code
                self.pending_payload.clear()
                continue

            size_code = header & 0x03
            skip = 4 if size_code == 3 else size_code
            index = min(len(data), index + skip)

        return output.decode("utf-8", errors="ignore")


class MetricByteDecoder:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.binary = BinaryTelemetryDecoder()
        self.itm = ItmPort0Decoder()
        self.buffers = {"plain": "", "itm": ""}
        self.seen: deque[str] = deque(maxlen=24)
        self.last_progress = time.monotonic()

    def feed(self, data: bytes) -> None:
        if not data:
            return
        STORE.record_bytes(len(data))
        for payload in self.binary.feed(data):
            STORE.inc("binary_frames")
            STORE.publish(payload, getattr(self.args, "source", "binary"))

        self._consume_text("plain", data.decode("utf-8", errors="ignore"))
        itm_text = self.itm.feed(data)
        if itm_text:
            self._consume_text("itm", itm_text)

        now = time.monotonic()
        if self.args.verbose and now - self.last_progress >= 5:
            health = STORE.health_snapshot()
            print(
                f"rx: bytes={health['bytes_rx']} messages={health['messages_rx']} "
                f"crc_errors={health['crc_errors']}",
                flush=True,
            )
            self.last_progress = now

    def _consume_text(self, key: str, text: str) -> None:
        if not text:
            return
        self.buffers[key] += text
        while "\n" in self.buffers[key]:
            line, self.buffers[key] = self.buffers[key].split("\n", 1)
            payload = parse_metric_line(line)
            if payload is None:
                continue
            identity = json.dumps(
                [
                    payload.get("type"),
                    payload.get("seq"),
                    payload.get("ms"),
                    payload.get("uptime_ms"),
                    payload.get("frame_count_total"),
                    payload.get("scene"),
                ],
                separators=(",", ":"),
            )
            if identity in self.seen:
                continue
            self.seen.append(identity)
            publish_payload(self.args, payload)
        if len(self.buffers[key]) > 8192:
            self.buffers[key] = self.buffers[key][-8192:]


def consume_lines(args: argparse.Namespace, lines: Iterable[str]) -> None:
    for raw in lines:
        if STOP.is_set():
            break
        payload = parse_metric_line(raw.strip())
        if payload is not None:
            publish_payload(args, payload)


def consume_bytes(args: argparse.Namespace, stream: Any) -> None:
    decoder = MetricByteDecoder(args)
    while not STOP.is_set():
        data = stream.read(4096)
        if not data:
            break
        if isinstance(data, str):
            data = data.encode("utf-8", errors="ignore")
        decoder.feed(data)


def stdin_reader(args: argparse.Namespace) -> None:
    STORE.set_source(args.source, "stdin")
    consume_bytes(args, sys.stdin.buffer)


def command_reader(args: argparse.Namespace) -> None:
    if not args.cmd:
        raise SystemExit("--cmd is required when --source cmd is selected")
    STORE.set_source(args.source, args.cmd)
    proc = subprocess.Popen(
        args.cmd,
        shell=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        bufsize=0,
    )
    CHILDREN.append(proc)
    assert proc.stdout is not None
    consume_bytes(args, proc.stdout)


def tcp_reader(args: argparse.Namespace) -> None:
    host, port = parse_host_port(args.tcp)
    STORE.set_source(args.source, f"{host}:{port}")
    read_tcp_with_args(args, host, port)


def serial_reader(args: argparse.Namespace) -> None:
    try:
        import serial
    except ModuleNotFoundError as exc:
        raise SystemExit("pyserial is required for --source serial. Install it with: python3 -m pip install pyserial") from exc

    port = args.serial_port
    if port == "auto":
        port = autodetect_serial_port()
        if not port:
            raise SystemExit("No ST-LINK VCP serial port found. Pass --serial-port explicitly.")
    STORE.set_source(args.source, f"{port} @ {args.baud}")
    decoder = MetricByteDecoder(args)
    while not STOP.is_set():
        try:
            STORE.set_status("connecting", port)
            with serial.Serial(port, args.baud, timeout=0.25) as ser:
                STORE.set_status("connected", port)
                log(args, f"serial: connected to {port} at {args.baud}")
                while not STOP.is_set():
                    data = ser.read(4096)
                    if data:
                        decoder.feed(data)
        except Exception as exc:  # SerialException varies by platform and pyserial version.
            STORE.inc("reconnects")
            STORE.set_error(str(exc))
            log(args, f"serial: {exc}; reconnecting")
            time.sleep(args.reconnect_delay)


def serial_match_score(text: str) -> int:
    lowered = text.lower()
    if any(token in lowered for token in ("stlink", "st-link", "stmicroelectronics", "stm32")):
        return 2
    if any(token in lowered for token in ("usb", "usbmodem", "usbserial", "ttyacm")):
        return 1
    return 0


def serial_port_records() -> list[dict[str, Any]]:
    records: list[dict[str, Any]] = []
    seen: set[str] = set()

    try:
        from serial.tools import list_ports

        for port in list_ports.comports():
            text = " ".join(str(part or "") for part in (port.device, port.description, port.manufacturer, port.hwid)).lower()
            records.append(
                {
                    "device": port.device,
                    "description": str(port.description or ""),
                    "manufacturer": str(port.manufacturer or ""),
                    "hwid": str(port.hwid or ""),
                    "score": serial_match_score(text),
                }
            )
            seen.add(port.device)
    except Exception:
        pass

    for pattern in SERIAL_PORT_PATTERNS:
        for device in sorted(glob.glob(pattern)):
            if device in seen:
                continue
            records.append(
                {
                    "device": device,
                    "description": "",
                    "manufacturer": "",
                    "hwid": "",
                    "score": serial_match_score(device),
                }
            )
            seen.add(device)

    records.sort(key=lambda item: (-int(item["score"]), str(item["device"])))
    return records


def autodetect_serial_port() -> Optional[str]:
    for record in serial_port_records():
        if int(record["score"]) > 0:
            return str(record["device"])
    return None


def print_serial_ports() -> int:
    records = serial_port_records()
    selected = autodetect_serial_port()
    if not records:
        print("No serial ports found.")
        return 1

    print("Detected serial ports:")
    for record in records:
        marker = "*" if record["device"] == selected else " "
        kind = "stlink" if int(record["score"]) >= 2 else ("usb" if int(record["score"]) == 1 else "other")
        details = " | ".join(
            part for part in (record["description"], record["manufacturer"], record["hwid"]) if part
        )
        suffix = f" | {details}" if details else ""
        print(f"{marker} {record['device']} [{kind}]{suffix}")
    if selected:
        print(f"auto: {selected}")
    return 0


def escape_preview(data: bytes) -> str:
    text = data.decode("utf-8", errors="replace")
    text = "".join(ch if ch in "\r\n\t" or ord(ch) >= 32 else "." for ch in text)
    return text.replace("\r", "\\r").replace("\n", "\\n\n")


def probe_serial(args: argparse.Namespace) -> int:
    try:
        import serial
    except ModuleNotFoundError as exc:
        raise SystemExit("pyserial is required for --probe-serial. Install it with: python3 -m pip install pyserial") from exc

    duration = float(args.probe_serial if args.probe_serial is not None else 5.0)
    if duration <= 0:
        duration = 5.0

    port = args.serial_port
    if port == "auto":
        port = autodetect_serial_port()
        if not port:
            raise SystemExit("No ST-LINK VCP serial port found. Pass --serial-port explicitly.")

    args.source = "serial"
    STORE.set_source(args.source, f"{port} @ {args.baud}")
    decoder = MetricByteDecoder(args)
    preview = bytearray()
    preview_limit = max(0, int(args.raw_preview_bytes))

    print(f"serial-probe: opening {port} @ {args.baud} for {duration:.1f}s")
    try:
        with serial.Serial(port, args.baud, timeout=0.25) as ser:
            deadline = time.monotonic() + duration
            while time.monotonic() < deadline and not STOP.is_set():
                data = ser.read(4096)
                if not data:
                    continue
                if len(preview) < preview_limit:
                    preview.extend(data[:preview_limit - len(preview)])
                decoder.feed(data)
    except Exception as exc:
        print(f"serial-probe: failed: {exc}")
        return 2

    health = STORE.health_snapshot()
    print(
        "serial-probe: "
        f"bytes_rx={health['bytes_rx']} "
        f"messages_rx={health['messages_rx']} "
        f"json_errors={health['json_errors']} "
        f"crc_errors={health['crc_errors']}"
    )
    latest = STORE.latest_snapshot()
    if latest is not None:
        metric_ids = ",".join(metric["id"] for metric in latest.get("metrics", []))
        print(
            "serial-probe: latest "
            f"type={latest.get('type')} seq={latest.get('seq')} "
            f"frame_metrics={latest.get('frame_metric_count', len(latest.get('metrics', [])))} "
            f"merged_metrics={len(latest.get('metrics', []))} "
            f"ids={metric_ids or '-'}"
        )
    if preview:
        print("serial-probe: raw preview:")
        print(escape_preview(bytes(preview)))
    elif health["bytes_rx"] == 0:
        print("serial-probe: no bytes received. Check the flashed firmware, VCP port, baud rate, and that the video demo is running.")
    if health["bytes_rx"] > 0 and health["messages_rx"] == 0:
        print("serial-probe: bytes arrived, but no metric frame parsed. Check baud rate or firmware output format.")
    return 0 if health["messages_rx"] > 0 else 1


def is_tcp_open(host: str, port: int, timeout: float = 0.25) -> bool:
    try:
        with socket.create_connection((host, port), timeout=timeout):
            return True
    except OSError:
        return False


def read_tcp_with_args(
    args: argparse.Namespace,
    host: str,
    port: int,
    proc: Optional[subprocess.Popen] = None,
    process_log: Optional[ProcessLog] = None,
) -> None:
    decoder = MetricByteDecoder(args)
    attempts = 0
    while not STOP.is_set():
        try:
            STORE.set_status("connecting", f"{host}:{port}")
            with socket.create_connection((host, port), timeout=3) as sock:
                STORE.set_status("connected", f"{host}:{port}")
                log(args, f"tcp: connected to {host}:{port}")
                sock.settimeout(1)
                while not STOP.is_set():
                    try:
                        data = sock.recv(4096)
                    except socket.timeout:
                        continue
                    if not data:
                        break
                    decoder.feed(data)
        except (OSError, TimeoutError) as exc:
            attempts += 1
            STORE.inc("reconnects")
            STORE.set_error(str(exc))
            if proc is not None and proc.poll() is not None:
                print(f"stlink: ST-LINK_gdbserver exited with code {proc.returncode}", flush=True)
                if process_log is not None and process_log.tail():
                    print(process_log.tail(), flush=True)
                print("stlink: SWO port never opened. Close CubeIDE debug sessions and check the board/ST-LINK connection.", flush=True)
                return
            if attempts == 1 or attempts % 5 == 0:
                gdb_state = ""
                gdb_port = getattr(args, "gdb_port", None)
                if gdb_port is not None:
                    gdb_state = " gdb_port=open" if is_tcp_open(host, int(gdb_port)) else " gdb_port=closed"
                log(args, f"tcp: waiting for {host}:{port} ({exc}){gdb_state}")
            time.sleep(args.reconnect_delay)


def demo_reader(args: argparse.Namespace) -> None:
    STORE.set_source(args.source, "synthetic telemetry")
    scenes = ["WAVES", "BARS", "RINGS", "STRESS", "GRAPHNOISE", "CIRCLEFILL"]
    frame_total = 0
    dropped_total = 0
    seq = 0
    t = 0.0
    while not STOP.is_set():
        scene = scenes[int(t / 8) % len(scenes)]
        avg = 8.8 + 5.5 * (1.0 + math.sin(t * 0.7)) / 2.0
        jitter = 0.8 + 8.5 * max(0.0, math.sin(t * 0.23))
        max_render = avg + jitter
        miss = 1 if max_render > 16.7 and random.random() > 0.55 else 0
        dropped_total += miss
        fps = max(28.0, 60.0 - miss * random.uniform(1.5, 5.5) - random.uniform(0.0, 0.5))
        frame_count = int(round(fps))
        frame_total += frame_count
        sdram_used = 307200 + int(180000 * (1.0 + math.sin(t * 0.21)) / 2.0)
        flash_used = 286720 + int(4096 * (1.0 + math.sin(t * 0.08)) / 2.0)
        payload = {
            "type": "video_metrics",
            "family": "video",
            "seq": seq,
            "uptime_ms": int(t * 1000),
            "scene": scene,
            "width": 240,
            "height": 320,
            "target_fps": 60,
            "frame_count": frame_count,
            "frame_count_total": frame_total,
            "actual_fps": round(fps, 1),
            "cpu_load_percent": round(min(100, avg * 5.7), 1),
            "avg_render_ms": round(avg, 1),
            "max_render_ms": round(max_render, 1),
            "min_render_ms": round(max(0, avg - 0.8), 1),
            "jitter_ms": round(jitter, 1),
            "render_load_percent": round(min(100, avg * 6), 1),
            "deadline_miss_count": miss,
            "deadline_miss_percent": round(miss * 100 / max(1, frame_count), 1),
            "dropped_frames_total": dropped_total,
            "dropped_frames_1s": miss,
            "dropped_frames_per_sec": float(miss),
            "internal_ram_percent": 14,
            "internal_ram_used_bytes": 37000,
            "internal_ram_total_bytes": 262144,
            "sdram_percent": round(sdram_used * 100 / 8388608, 1),
            "sdram_used_bytes": sdram_used,
            "sdram_total_bytes": 8388608,
            "flash_percent": round(flash_used * 100 / 2097152, 1),
            "flash_used_bytes": flash_used,
            "flash_total_bytes": 2097152,
            "metrics": {
                "dma2d": {
                    "fill_rate_mp_s": round(22.0 + 4.0 * math.sin(t * 0.3), 2),
                    "jobs_total": seq * 4,
                },
                "bus": {
                    "uart_tx_dropped": 0 if seq < 40 else int(max(0, math.sin(t * 0.15)) * 3),
                    "rx_rate_bps": 18432 + int(2048 * math.sin(t * 0.12)),
                },
            },
        }
        STORE.publish(payload, args.source)
        seq += 1
        t += 1.0
        time.sleep(1)


def stlink_reader(args: argparse.Namespace) -> None:
    gdbserver = args.stlink_gdbserver or find_stlink_gdbserver()
    if not gdbserver:
        raise SystemExit("ST-LINK_gdbserver was not found. Pass --stlink-gdbserver or use --source serial/tcp/cmd.")
    cubeprogrammer = args.cubeprogrammer_path or find_cubeprogrammer_path()

    cmd = [
        gdbserver,
        "-d",
        "-g",
        "-p",
        str(args.gdb_port),
        "-z",
        str(args.swo_port),
        "-a",
        str(args.cpu_clock),
        "-b",
        str(args.swo_div),
        "-l",
        "8",
    ]
    if args.verbose:
        cmd.append("-v")
    if cubeprogrammer:
        cmd.extend(["-cp", cubeprogrammer])
    STORE.set_source(args.source, f"SWO tcp 127.0.0.1:{args.swo_port}")
    log(args, "stlink: starting " + " ".join(cmd))
    proc = subprocess.Popen(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        bufsize=0,
    )
    CHILDREN.append(proc)
    process_log = ProcessLog("stlink", proc, args.verbose)
    read_tcp_with_args(args, "127.0.0.1", args.swo_port, proc=proc, process_log=process_log)


def find_stlink_gdbserver() -> Optional[str]:
    candidates = glob.glob(
        "/Applications/STM32CubeIDE.app/Contents/Eclipse/plugins/"
        "com.st.stm32cube.ide.mcu.externaltools.stlink-gdb-server.*/tools/bin/ST-LINK_gdbserver"
    )
    candidates.extend(glob.glob("/Applications/STM32CubeProgrammer.app/**/ST-LINK_gdbserver", recursive=True))
    for candidate in sorted(candidates, reverse=True):
        if os.path.exists(candidate) and os.access(candidate, os.X_OK):
            return candidate
    return None


def find_cubeprogrammer_path() -> Optional[str]:
    candidates = glob.glob(
        "/Applications/STM32CubeIDE.app/Contents/Eclipse/plugins/"
        "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.*/tools/bin"
    )
    candidates.extend(glob.glob("/Applications/STM32CubeProgrammer.app/Contents/MacOs/bin"))
    candidates.extend(glob.glob("/Applications/STM32CubeProgrammer.app/Contents/MacOS/bin"))
    for candidate in sorted(candidates, reverse=True):
        if os.path.exists(os.path.join(candidate, "STM32_Programmer_CLI")):
            return candidate
    return None


def parse_host_port(value: str) -> tuple[str, int]:
    if ":" not in value:
        raise argparse.ArgumentTypeError("expected host:port")
    host, port = value.rsplit(":", 1)
    return host, int(port)


def cleanup() -> None:
    STOP.set()
    for proc in CHILDREN:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                proc.kill()
    STORE.close()


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Serve a localhost dashboard for STM32 telemetry metrics.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--source", choices=["serial", "stlink", "tcp", "cmd", "stdin", "demo"], default="demo")
    parser.add_argument("--serial-port", default="auto", help="Serial/VCP port. Use auto, COM5, or /dev/cu.usbmodemXXXX.")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--list-serial-ports", action="store_true", help="List detected serial/VCP ports and exit.")
    parser.add_argument(
        "--probe-serial",
        nargs="?",
        const=5.0,
        type=float,
        metavar="SECONDS",
        help="Read serial bytes for SECONDS, print parser stats, and exit.",
    )
    parser.add_argument("--raw-preview-bytes", type=int, default=360, help="Raw byte preview size used by --probe-serial.")
    parser.add_argument("--reconnect-delay", type=float, default=1.0)
    parser.add_argument("--cmd", help="Command that prints telemetry bytes/text to stdout.")
    parser.add_argument("--tcp", default="127.0.0.1:61235", help="TCP source as host:port.")
    parser.add_argument("--cpu-clock", type=int, default=180000000)
    parser.add_argument("--swo-div", type=int, default=180)
    parser.add_argument("--swo-port", type=int, default=61235)
    parser.add_argument("--gdb-port", type=int, default=61234)
    parser.add_argument("--stlink-gdbserver", help="Path to ST-LINK_gdbserver.")
    parser.add_argument("--cubeprogrammer-path", help="Path to STM32CubeProgrammer bin directory.")
    parser.add_argument("--log-file", help="Append normalized samples as NDJSON.")
    parser.add_argument("--verbose", action="store_true", help="Print connection and decode progress.")
    return parser


def main() -> int:
    args = build_parser().parse_args()
    atexit.register(cleanup)
    STORE.set_log_path(args.log_file)

    if args.list_serial_ports:
        return print_serial_ports()
    if args.probe_serial is not None:
        return probe_serial(args)

    STORE.set_source(args.source)

    readers = {
        "serial": serial_reader,
        "stlink": stlink_reader,
        "tcp": tcp_reader,
        "cmd": command_reader,
        "stdin": stdin_reader,
        "demo": demo_reader,
    }
    thread = threading.Thread(target=readers[args.source], args=(args,), daemon=True)
    thread.start()

    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"Dashboard: http://{args.host}:{args.port}")
    print(f"Source: {args.source}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        STOP.set()
        server.server_close()
        cleanup()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
