"""Record the default Windows render device while a game runner is active."""

import argparse
import subprocess
import wave
from datetime import UTC, datetime
from pathlib import Path


def capture(path, command):
    import pyaudiowpatch as audio

    with audio.PyAudio() as api, wave.open(str(path), "wb") as target:
        device = api.get_default_wasapi_loopback()
        channels = device["maxInputChannels"]
        rate = int(device["defaultSampleRate"])
        target.setparams((channels, 2, rate, 0, "NONE", ""))
        print(
            device["name"],
            rate,
            channels,
            datetime.now(UTC).astimezone().isoformat(),
            flush=True,
        )

        def record(data, count, timing, status):
            target.writeframesraw(data)
            if status:
                print("WASAPI status", status, flush=True)
            return None, audio.paContinue

        with api.open(
            format=audio.paInt16,
            channels=channels,
            rate=rate,
            input=True,
            input_device_index=device["index"],
            stream_callback=record,
        ):
            return subprocess.run(command, check=False).returncode


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("command", nargs="+")
    args = parser.parse_args()
    raise SystemExit(capture(args.output, args.command))
