"""Send read-only SagapSat station telemetry to the Pass Console over USB."""
import argparse
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import time

NO_SNR = -999999
MAX_AGE_MS = 3_600_000


def age_ms(timestamp, now):
    if not isinstance(timestamp, str):
        return MAX_AGE_MS
    try:
        parsed = datetime.fromisoformat(timestamp.replace("Z", "+00:00"))
        if parsed.tzinfo is None:
            return MAX_AGE_MS
        seconds = (now - parsed).total_seconds()
    except (ValueError, OverflowError):
        return MAX_AGE_MS
    if seconds < -5:
        return MAX_AGE_MS
    return min(MAX_AGE_MS, max(0, round(seconds * 1000)))


def encode_station(data, now):
    if not isinstance(data, dict):
        return None
    raw_snr = data.get("snr_db")
    snr = NO_SNR
    if type(raw_snr) in (int, float) and -100 <= raw_snr <= 100 and math.isfinite(raw_snr):
        snr = round(raw_snr * 1000)
    lock = data.get("frame_lock")
    frames = data.get("frames")
    if type(frames) is not int or not 0 <= frames <= 0xFFFFFFFF:
        frames = 0
    active = data.get("satdump_running") is True
    station_age = age_ms(data.get("sampled_utc"), now)
    if station_age >= 360_000:
        return None
    rf_age = age_ms(data.get("telemetry_utc"), now)
    fields = (int(active), snr, int(lock) if type(lock) is bool else -1,
              int(data.get("frames_growing") is True), frames, rf_age, station_age)
    return ("T," + ",".join(map(str, fields)) + "\n").encode("ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Console USB serial port")
    parser.add_argument("station", type=Path, help="SagapSat station-live.json")
    args = parser.parse_args()

    import serial

    while True:
        try:
            with serial.Serial(args.port, 115200, write_timeout=2, dsrdtr=False) as port:
                # Some ESP32 USB bridges reset when opened. Send again each cycle.
                while True:
                    try:
                        data = json.loads(args.station.read_text())
                    except (OSError, ValueError):
                        data = None
                    record = encode_station(data, datetime.now(timezone.utc))
                    if record is not None:
                        port.write(record)
                    time.sleep(2)
        except serial.SerialException as exc:
            print(f"Waiting for console: {exc}", flush=True)
            time.sleep(2)


if __name__ == "__main__":
    main()
