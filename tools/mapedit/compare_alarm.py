"""Compare a recorded game event to an isolated stock event and a quiet control."""

import argparse
import wave
from pathlib import Path

import numpy as np
from scipy import signal


def read(path, start, duration):
    with wave.open(str(path)) as source:
        if source.getsampwidth() != 2:
            raise ValueError(f"{path} requires 16-bit PCM")
        rate = source.getframerate()
        count = round(rate * duration)
        source.setpos(round(start * rate))
        data = np.frombuffer(source.readframes(count), dtype="<i2")
        if data.size != count * source.getnchannels():
            raise ValueError(f"incomplete window in {path}")
        return rate, data.reshape(count, -1).mean(axis=1)


def spectrum(rate, samples):
    freq, power = signal.welch(samples, rate, nperseg=rate // 2)
    peaks = signal.find_peaks(power, distance=12)[0]
    strongest = peaks[np.argsort(power[peaks])[::-1][:6]]
    print(f"RMS {np.std(samples):.2f}, strongest peaks (Hz)", freq[strongest].tolist())
    return np.sqrt(power)


def compare(rate, event, reference, ref_spectrum):
    """Match the whole reference at every lag with full overlap."""
    spec = spectrum(rate, event)
    cosine = np.dot(spec, ref_spectrum) / (
        np.linalg.norm(spec) * np.linalg.norm(ref_spectrum)
    )
    dot = signal.correlate(event, reference, mode="valid")
    energy = np.cumsum(np.r_[0, event * event])
    windows = energy[len(reference) :] - energy[: -len(reference)]
    corr = dot / (np.linalg.norm(reference) * np.sqrt(np.maximum(windows, 1)))
    lag = np.argmax(corr)
    print(
        f"spectrum cosine {cosine:.4f}, waveform correlation {corr[lag]:.4f} at +{lag / rate:.4f} s"
    )
    return cosine, corr[lag]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("recording", type=Path)
    parser.add_argument("--reference-start", type=float, required=True)
    parser.add_argument("--before", type=float, required=True)
    parser.add_argument("--after", type=float, required=True)
    args = parser.parse_args()
    print("Stock reference", args.reference_start)
    rate, reference = read(args.reference, args.reference_start, 3)
    ref_spectrum = spectrum(rate, reference)
    results = []
    for label, offset in (("Control", args.before), ("Alarm", args.after)):
        print(label, offset)
        sample_rate, event = read(args.recording, offset, 6)
        if sample_rate != rate:
            parser.error("Recordings need the same sample rate")
        results.append(compare(rate, event, reference, ref_spectrum))
    control, event = results
    if not (event[0] > max(0.8, control[0]) and event[1] > max(0.5, control[1])):
        raise SystemExit("No clear match to stock alarm")


if __name__ == "__main__":
    main()
