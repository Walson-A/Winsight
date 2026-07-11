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

# Boucles harmoniques pour la détection de tonalité : (nom, classe de hauteur
# de la tonique avec 0 = C, mode mineur ?). Rendues à 22 050 Hz (suffisant pour
# le contenu harmonique, deux fois plus rapide à générer) — ça diversifie
# aussi les sample rates du corpus.
KEY_SAMPLE_RATE = 22050
KEYS = [
    ("Cmaj", 0, False),
    ("Gmaj", 7, False),
    ("Fmaj", 5, False),
    ("Bbmaj", 10, False),
    ("Amin", 9, True),
    ("Emin", 4, True),
    ("Dmin", 2, True),
    ("Fsmin", 6, True),
]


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


def midi_to_freq(midi: float) -> float:
    return 440.0 * 2.0 ** ((midi - 69.0) / 12.0)


def render_key_loop(root_pc: int, minor: bool) -> list[float]:
    """Progression I-IV-V-I (majeur) ou i-iv-v-i (mineur naturel), triades +
    basse à l'octave, 3 partiels par note, 2 s par accord, jouée deux fois."""
    chord_s = 2.0
    root_midi = 60 + root_pc if root_pc < 6 else 60 + root_pc - 12
    third = 3 if minor else 4

    degrees = [0, 5, 7, 0]  # I/i, IV/iv, V/v, I/i
    chords = []
    for degree in degrees:
        base = root_midi + degree
        chords.append([base - 12, base, base + third, base + 7])
    chords = chords * 2

    n_chord = int(chord_s * KEY_SAMPLE_RATE)
    out = [0.0] * (n_chord * len(chords))
    partials = [(1, 0.5), (2, 0.2), (3, 0.1)]

    for chord_index, notes in enumerate(chords):
        offset = chord_index * n_chord
        for midi in notes:
            freq = midi_to_freq(midi)
            for mult, amp in partials:
                omega = 2.0 * math.pi * freq * mult / KEY_SAMPLE_RATE
                for i in range(n_chord):
                    envelope = min(i / 220.0, 1.0) * math.exp(-i / (KEY_SAMPLE_RATE * 1.5))
                    out[offset + i] += amp * envelope * math.sin(omega * i)

    peak = max(abs(v) for v in out)
    scale = 0.7 / peak if peak > 0 else 1.0
    return [v * scale for v in out]


def write_wav(path: Path, samples: list[float], sample_rate: int = SAMPLE_RATE) -> None:
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(sample_rate)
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

    for name, root_pc, minor in KEYS:
        path = out_dir / f"loop_key_{name}.wav"
        if path.exists():
            print(f"existe déjà : {path}")
            continue
        print(f"génération : {path}")
        write_wav(path, render_key_loop(root_pc, minor), KEY_SAMPLE_RATE)

    print("corpus prêt.")


if __name__ == "__main__":
    main()
