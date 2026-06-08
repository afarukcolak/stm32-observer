#!/usr/bin/env python3
import importlib.util
import pathlib
import unittest


MODULE_PATH = pathlib.Path(__file__).with_name("metrics_dashboard.py")
SPEC = importlib.util.spec_from_file_location("metrics_dashboard", MODULE_PATH)
metrics_dashboard = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(metrics_dashboard)


class MetricsDashboardTests(unittest.TestCase):
    def test_parse_metric_line_accepts_json_inside_text(self):
        payload = metrics_dashboard.parse_metric_line(
            'itm: {"type":"video_metrics","seq":7,"uptime_ms":1200,"actual_fps":59.7}\r\n'
        )

        self.assertIsNotNone(payload)
        assert payload is not None
        self.assertEqual(payload["type"], "video_metrics")
        self.assertEqual(payload["seq"], 7)
        self.assertEqual(payload["actual_fps"], 59.7)

    def test_normalize_payload_flattens_nested_metrics(self):
        sample = metrics_dashboard.normalize_payload(
            {
                "type": "thermal_metrics",
                "seq": 3,
                "uptime_ms": 500,
                "metrics": {"temperature": {"mcu_c": 41.5}, "power": {"vdda_mv": 3294}},
            },
            "test",
        )

        metric_ids = {metric["id"] for metric in sample["metrics"]}
        self.assertEqual(sample["family"], "thermal")
        self.assertIn("temperature.mcu_c", metric_ids)
        self.assertIn("power.vdda_mv", metric_ids)
        self.assertNotIn("uptime_ms", metric_ids)

    def test_normalize_payload_keeps_full_video_snapshot_fields(self):
        sample = metrics_dashboard.normalize_payload(
            {
                "type": "video_metrics",
                "seq": 42,
                "uptime_ms": 12000,
                "ms": 12000,
                "scene": "WAVES",
                "width": 240,
                "height": 320,
                "target_fps": 60,
                "frame_count": 59,
                "frame_count_total": 600,
                "actual_fps": 59.8,
                "cpu_load_percent": 23.4,
                "touchgfx_mcu_load_pct": 17.0,
                "avg_render_ms": 8.1,
                "max_render_ms": 12.4,
                "min_render_ms": 7.7,
                "jitter_ms": 4.7,
                "render_time_avg_us": 8100,
                "render_load_percent": 48.6,
                "deadline_miss_count": 1,
                "deadline_miss_percent": 1.7,
                "dropped_frames_total": 3,
                "dropped_frames_1s": 1,
                "dropped_frames_per_sec": 1.0,
                "internal_ram_percent": 14,
                "internal_ram_used_bytes": 37000,
                "internal_ram_total_bytes": 262144,
                "internal_ram_free_bytes": 225144,
                "sdram_percent": 4,
                "sdram_used_bytes": 307200,
                "sdram_total_bytes": 8388608,
                "sdram_free_bytes": 8081408,
                "flash_percent": 14,
                "flash_used_bytes": 286720,
                "flash_total_bytes": 2097152,
                "flash_free_bytes": 1800432,
                "heap_free_bytes": 10240,
                "stack_min_free_bytes": 4096,
                "framebuffer_location_code": 2,
            },
            "serial",
        )

        metric_ids = {metric["id"] for metric in sample["metrics"]}
        self.assertEqual(sample["title"], "WAVES")
        self.assertTrue(
            {
                "actual_fps",
                "cpu_load_percent",
                "touchgfx_mcu_load_pct",
                "avg_render_ms",
                "max_render_ms",
                "min_render_ms",
                "jitter_ms",
                "render_time_avg_us",
                "render_load_percent",
                "deadline_miss_count",
                "deadline_miss_percent",
                "dropped_frames_total",
                "internal_ram_used_bytes",
                "internal_ram_free_bytes",
                "sdram_used_bytes",
                "sdram_free_bytes",
                "flash_used_bytes",
                "flash_free_bytes",
                "heap_free_bytes",
                "stack_min_free_bytes",
                "framebuffer_location_code",
            }
            <= metric_ids
        )

    def test_normalize_payload_supports_full_collector_sample(self):
        sample = metrics_dashboard.normalize_payload(
            {
                "type": "video_metrics",
                "family": "video",
                "seq": 7,
                "uptime_ms": 12000,
                "title": "WAVES",
                "metrics": {
                    "ms": 12000,
                    "width": 240,
                    "height": 320,
                    "target_fps": 60,
                    "actual_fps": 59.8,
                    "cpu_load_percent": 23.4,
                    "touchgfx_mcu_load_pct": 17.0,
                    "render_time_avg_us": 8100,
                    "max_render_us": 12400,
                    "min_render_us": 7700,
                    "jitter_us": 4700,
                    "avg_render_ms": 8.1,
                    "max_render_ms": 12.4,
                    "min_render_ms": 7.7,
                    "jitter_ms": 4.7,
                    "render_load_percent": 48.6,
                    "frame_count": 59,
                    "frame_count_total": 600,
                    "deadline_miss_count": 1,
                    "deadline_miss_percent": 1.7,
                    "dropped_frames_total": 3,
                    "dropped_frames_1s": 1,
                    "dropped_frames_per_sec": 1.0,
                    "internal_ram_percent": 14,
                    "internal_ram_used_bytes": 37000,
                    "internal_ram_total_bytes": 262144,
                    "internal_ram_free_bytes": 225144,
                    "sdram_percent": 4,
                    "sdram_used_bytes": 307200,
                    "sdram_total_bytes": 8388608,
                    "sdram_free_bytes": 8081408,
                    "flash_percent": 14,
                    "flash_used_bytes": 286720,
                    "flash_total_bytes": 2097152,
                    "flash_free_bytes": 1800432,
                    "heap_free_bytes": 10240,
                    "stack_min_free_bytes": 4096,
                    "framebuffer_bytes": 307200,
                    "framebuffer_width": 240,
                    "framebuffer_height": 320,
                    "framebuffer_bpp": 2,
                    "framebuffer_count": 2,
                    "framebuffer_location_code": 2,
                    "uart_tx_dropped": 0,
                },
            },
            "serial",
        )

        metric_ids = {metric["id"] for metric in sample["metrics"]}
        self.assertEqual(sample["title"], "WAVES")
        self.assertTrue(
            {
                "width",
                "height",
                "target_fps",
                "touchgfx_mcu_load_pct",
                "render_time_avg_us",
                "heap_free_bytes",
                "stack_min_free_bytes",
                "framebuffer_location_code",
                "uart_tx_dropped",
            }
            <= metric_ids
        )

    def test_binary_decoder_accepts_valid_telm_metrics_frame(self):
        payload = metrics_dashboard.TELM_METRICS_V1.pack(
            234,
            120,
            598,
            8100,
            262144,
            37000,
            225144,
            10240,
            4096,
            8388608,
            307200,
            8081408,
            307200,
            240,
            320,
            2,
            2,
            2,
            0,
            0,
        )
        header = metrics_dashboard.TELM_HEADER.pack(b"TELM", 1, 1, len(payload), 9, 12345)
        crc = metrics_dashboard.TELM_CRC.pack(metrics_dashboard.crc16_ccitt(header + payload))

        frames = metrics_dashboard.BinaryTelemetryDecoder().feed(header + payload + crc)

        self.assertEqual(len(frames), 1)
        self.assertEqual(frames[0]["type"], "telemetry_metrics")
        self.assertEqual(frames[0]["seq"], 9)
        self.assertEqual(frames[0]["fps"], 59.8)
        self.assertEqual(frames[0]["framebuffer_location"], "SDRAM")

    def test_store_merges_partial_metric_frames_from_same_source(self):
        store = metrics_dashboard.StateStore()

        first = store.publish(
            {
                "type": "system_metrics",
                "family": "system",
                "seq": 1,
                "metrics": {"cpu_load_percent": 23.4, "sram_used_bytes": 37000},
            },
            "serial",
        )
        second = store.publish(
            {
                "type": "video_metrics",
                "family": "video",
                "seq": 1,
                "metrics": {"fps": 59.8},
            },
            "serial",
        )

        self.assertEqual(first["frame_metric_count"], 2)
        self.assertEqual(second["frame_metric_count"], 1)
        self.assertEqual(
            {metric["id"] for metric in second["metrics"]},
            {"cpu_load_percent", "sram_used_bytes", "fps"},
        )

    def test_store_replaces_existing_metric_value(self):
        store = metrics_dashboard.StateStore()

        store.publish({"family": "video", "seq": 1, "metrics": {"fps": 59.8}}, "serial")
        sample = store.publish({"family": "video", "seq": 2, "metrics": {"fps": 58.1}}, "serial")

        values = {metric["id"]: metric["value"] for metric in sample["metrics"]}
        self.assertEqual(values["fps"], 58.1)

    def test_store_tracks_sequence_per_metric_family(self):
        store = metrics_dashboard.StateStore()

        store.publish({"family": "system", "seq": 10, "metrics": {"cpu_load_percent": 10}}, "serial")
        store.publish({"family": "video", "seq": 1, "metrics": {"fps": 60}}, "serial")

        self.assertEqual(store.health_snapshot()["sequence_resets"], 0)

    def test_serial_match_score_prefers_stlink(self):
        self.assertEqual(metrics_dashboard.serial_match_score("STM32 STLink STMicroelectronics"), 2)
        self.assertEqual(metrics_dashboard.serial_match_score("/dev/cu.usbmodem31303"), 1)
        self.assertEqual(metrics_dashboard.serial_match_score("/dev/ttyACM0"), 1)
        self.assertEqual(metrics_dashboard.serial_match_score("/dev/cu.Bluetooth-Incoming-Port"), 0)


if __name__ == "__main__":
    unittest.main()
