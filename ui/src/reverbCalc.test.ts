import { describe, expect, it } from "vitest";
import {
  barMs,
  beatMs,
  divisionFraction,
  divisionLabel,
  divisionMs,
  reverbTimes,
  wholeNoteMs,
} from "./reverbCalc";
import { AMBIENCES, PRESETS, SOURCES } from "./presets";

describe("durées de base", () => {
  it("beat = 60000/BPM", () => {
    expect(beatMs(120)).toBe(500);
    expect(beatMs(140)).toBeCloseTo(428.571, 3);
  });

  it("ronde = 4 noires", () => {
    expect(wholeNoteMs(120)).toBe(2000);
  });

  it("mesure en 4/4 = 4 noires, en 6/8 = 6 croches", () => {
    expect(barMs(120, 4, 4)).toBe(2000);
    expect(barMs(120, 3, 4)).toBe(1500);
    expect(barMs(120, 6, 8)).toBe(1500);
  });
});

describe("divisions", () => {
  it("fractions droites, pointées, triolets", () => {
    expect(divisionFraction({ base: 64, kind: "straight" })).toBeCloseTo(1 / 64);
    expect(divisionFraction({ base: 64, kind: "dotted" })).toBeCloseTo(1.5 / 64);
    expect(divisionFraction({ base: 64, kind: "triplet" })).toBeCloseTo(2 / (3 * 64));
  });

  it("1/64 à 140 BPM ≈ 26,79 ms", () => {
    expect(divisionMs(140, { base: 64, kind: "straight" })).toBeCloseTo(26.786, 2);
  });

  it("étiquettes lisibles", () => {
    expect(divisionLabel({ base: 64, kind: "straight" })).toBe("1/64");
    expect(divisionLabel({ base: 64, kind: "dotted" })).toBe("1/64 pointée");
    expect(divisionLabel({ base: 32, kind: "triplet" })).toBe("1/32 triolet");
  });
});

describe("reverbTimes — l'exemple de référence du plan", () => {
  it("140 BPM 4/4, cible 2 mesures, pre-delay 1/64", () => {
    const times = reverbTimes(140, 4, 4, 2, { base: 64, kind: "straight" });
    expect(times.totalMs).toBeCloseTo(3428.57, 1);
    expect(times.predelayMs).toBeCloseTo(26.79, 1);
    expect(times.decayMs).toBeCloseTo(3401.79, 1);
    // Invariant : la fin de la queue tombe exactement sur la fin de mesure.
    expect(times.predelayMs + times.decayMs).toBeCloseTo(times.totalMs, 6);
  });

  it("le decay reste positif pour tous les presets à tous les tempos usuels", () => {
    for (const bpm of [60, 90, 140, 180, 200]) {
      for (const source of SOURCES) {
        for (const ambience of AMBIENCES) {
          const preset = PRESETS[source.id][ambience.id];
          const times = reverbTimes(bpm, 4, 4, preset.bars, preset.predelay);
          expect(times.decayMs, `${source.id}×${ambience.id}@${bpm}`).toBeGreaterThan(0);
        }
      }
    }
  });
});

describe("intégrité de la matrice de presets", () => {
  it("chaque source × ambiance a une cellule complète", () => {
    for (const source of SOURCES) {
      for (const ambience of AMBIENCES) {
        const cell = PRESETS[source.id][ambience.id];
        expect(cell, `${source.id}×${ambience.id}`).toBeDefined();
        expect(cell.bars).toBeGreaterThan(0);
        expect([16, 32, 64, 128]).toContain(cell.predelay.base);
        expect(cell.why.length).toBeGreaterThan(10);
      }
    }
  });
});
