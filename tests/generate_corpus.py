"""Génère le corpus de référence MIR : des boucles batterie synthétiques à BPM
connus (kick sinusoïdal, snare/hat en bruit), en WAV 16 bits mono 44,1 kHz.

Pas de dépendance externe (stdlib uniquement). Usage :
    python tests/generate_corpus.py [dossier_sortie=tests/corpus]
"""

from __future__ import annotations

import math
import random
import struct
import sys
import wave
from pathlib import Path

SAMPLE_RATE = 44100
BARS = 8
BPMS = [70, 85, 100, 120, 140, 160, 174]


def kick(t: float) -> float:
    """Sinus qui glisse de 120 à 50 Hz avec décroissance rapide."""
    if t < 0:
        return 0.0
    freq = 50.0 + 70.0 * math.exp(-t * 30.0)
    return math.sin(2 * math.pi * freq * t) * math.exp(-t * 18.0)


def noise_burst(t: float, decay: float) -> float:
    if t < 0:
        return 0.0
    return random.uniform(-1.0, 1.0) * math.exp(-t * decay)


def add_event(out: list[float], start_s: float, duration_s: float, gain: float, voice) -> None:
    """Rend un événement additivement dans le buffer (bien plus rapide qu'un
    scan de tous les événements à chaque échantillon)."""
    start = int(start_s * SAMPLE_RATE)
    length = int(duration_s * SAMPLE_RATE)
    for i in range(length):
        index = start + i
        if index >= len(out):
            break
        out[index] += gain * voice(i / SAMPLE_RATE)


def render_loop(bpm: float) -> list[float]:
    random.seed(int(bpm))  # corpus reproductible
    beat_s = 60.0 / bpm
    total_s = BARS * 4 * beat_s
    n = int(total_s * SAMPLE_RATE)
    out = [0.0] * n

    for bar in range(BARS):
        bar_start = bar * 4 * beat_s
        for beat in (0, 2):
            add_event(out, bar_start + beat * beat_s, 0.4, 0.9, kick)
        for beat in (1, 3):
            add_event(out, bar_start + beat * beat_s, 0.25, 0.5, lambda t: noise_burst(t, 35.0))
        for eighth in range(8):
            add_event(out, bar_start + eighth * beat_s / 2, 0.08, 0.15, lambda t: noise_burst(t, 90.0))

    return [max(-1.0, min(1.0, value * 0.8)) for value in out]


def write_wav(path: Path, samples: list[float]) -> None:
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(SAMPLE_RATE)
        frames = b"".join(struct.pack("<h", int(s * 32767)) for s in samples)
        f.writeframes(frames)


def main() -> None:
    out_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent / "corpus"
    out_dir.mkdir(parents=True, exist_ok=True)

    for bpm in BPMS:
        path = out_dir / f"loop_{bpm}bpm.wav"
        if path.exists():
            print(f"existe déjà : {path}")
            continue
        print(f"génération : {path}")
        write_wav(path, render_loop(bpm))

    print("corpus prêt.")


if __name__ == "__main__":
    main()
