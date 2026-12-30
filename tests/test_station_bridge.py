"""Unit tests for SagapSat USB telemetry encoding and freshness guards."""
from datetime import datetime, timedelta, timezone
import math
import unittest

import station_bridge as sb


class StationBridgeTests(unittest.TestCase):
    def setUp(self):
        self.now = datetime(2026, 11, 4, 13, 18, 0, tzinfo=timezone.utc)

    def iso(self, delta_seconds: float) -> str:
        ts = self.now - timedelta(seconds=delta_seconds)
        return ts.isoformat().replace("+00:00", "Z")

    def test_encode_valid_locked_packet(self):
        payload = {
            "satdump_running": True,
            "snr_db": 3.4596,
            "frame_lock": True,
            "frames_growing": True,
            "frames": 18,
            "telemetry_utc": self.iso(10),
            "sampled_utc": self.iso(3),
        }
        self.assertEqual(
            sb.encode_station(payload, self.now),
            b"T,1,3460,1,1,18,10000,3000\n",
        )

    def test_stale_station_snapshot_is_dropped(self):
        payload = {
            "satdump_running": True,
            "snr_db": 2.1,
            "frame_lock": False,
            "frames_growing": False,
            "frames": 4,
            "telemetry_utc": self.iso(30),
            "sampled_utc": self.iso(360),
        }
        self.assertIsNone(sb.encode_station(payload, self.now))

    def test_missing_or_boolean_fields_use_safe_sentinels(self):
        payload = {
            "satdump_running": False,
            "snr_db": True,  # bool is a subclass of int in Python; must be rejected
            "frame_lock": None,
            "frames_growing": 1,  # non-bool truthy value must not count as True
            "frames": -5,
            "telemetry_utc": "not-a-timestamp",
            "sampled_utc": self.iso(1.2),
        }
        self.assertEqual(
            sb.encode_station(payload, self.now),
            b"T,0,-999999,-1,0,0,3600000,1200\n",
        )

    def test_non_finite_snr_and_future_clock_skew_are_guarded(self):
        self.assertEqual(sb.age_ms(self.iso(-2.0), self.now), 0)
        self.assertEqual(sb.age_ms(self.iso(-10.0), self.now), sb.MAX_AGE_MS)
        payload = {
            "satdump_running": True,
            "snr_db": math.nan,
            "frame_lock": False,
            "frames": 135,
            "telemetry_utc": self.iso(5),
            "sampled_utc": self.iso(2),
        }
        self.assertEqual(
            sb.encode_station(payload, self.now),
            b"T,1,-999999,0,0,135,5000,2000\n",
        )


if __name__ == "__main__":
    unittest.main()
