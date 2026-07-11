"""Harnais de non-régression MIR : passe le corpus dans winsight-analyze et
vérifie les BPM détectés.

Verdicts par fichier :
  OK      — BPM détecté à ±2 BPM de la vérité terrain
  OCTAVE  — la vérité terrain (ou son double/moitié) est dans les candidats
            (erreur d'octave classique, tolérée mais signalée)
  FAIL    — rien de tout ça

Usage :
    python tests/run_mir_tests.py [chemin_du_cli]
(le CLI par défaut : build/WinsightAnalyzeCli_artefacts/Release/winsight-analyze.exe)
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).parent.parent
DEFAULT_CLI = ROOT / "build" / "WinsightAnalyzeCli_artefacts" / "Release" / "WinsightAnalyzeCli.exe"
CORPUS = Path(__file__).parent / "corpus"
TOLERANCE_BPM = 2.0


def parse_output(text: str) -> dict[str, dict[str, str]]:
    results: dict[str, dict[str, str]] = {}
    for block in text.strip().split("\n\n"):
        entry: dict[str, str] = {}
        for line in block.splitlines():
            if "=" in line:
                key, value = line.split("=", 1)
                entry[key] = value
        if "file" in entry:
            results[Path(entry["file"]).name] = entry
    return results


def main() -> int:
    cli = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_CLI
    if not cli.exists():
        print(f"CLI introuvable : {cli} (builder d'abord)")
        return 2

    wavs = sorted(CORPUS.glob("loop_*bpm.wav"))
    if not wavs:
        print("corpus vide — lancer tests/generate_corpus.py d'abord")
        return 2

    output = subprocess.run(
        [str(cli), *[str(w) for w in wavs]], capture_output=True, text=True, cwd=ROOT
    )
    results = parse_output(output.stdout)

    ok = octave = fail = 0
    for wav in wavs:
        truth = float(re.search(r"loop_(\d+)bpm", wav.name).group(1))
        entry = results.get(wav.name)
        if entry is None or entry.get("valid") != "1":
            print(f"FAIL    {wav.name} : pas de résultat valide")
            fail += 1
            continue

        bpm = float(entry["bpm"])
        candidates = [float(c) for c in entry.get("bpm_candidates", "").split(",") if c]

        if abs(bpm - truth) <= TOLERANCE_BPM:
            print(f"OK      {wav.name} : {bpm:.2f} (vérité {truth:.0f})")
            ok += 1
        elif any(
            abs(c - target) <= TOLERANCE_BPM
            for c in candidates
            for target in (truth, truth * 2, truth / 2)
        ):
            print(f"OCTAVE  {wav.name} : {bpm:.2f}, candidats {candidates} (vérité {truth:.0f})")
            octave += 1
        else:
            print(f"FAIL    {wav.name} : {bpm:.2f}, candidats {candidates} (vérité {truth:.0f})")
            fail += 1

    total = ok + octave + fail
    print(f"\nrésultat : {ok} OK, {octave} OCTAVE, {fail} FAIL sur {total}")
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
