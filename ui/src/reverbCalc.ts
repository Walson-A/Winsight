// Calcul reverb ↔ tempo. Toutes les durées sont en millisecondes.
// Convention DAW : le BPM compte des noires (quarter notes).

export const beatMs = (bpm: number): number => 60000 / bpm;

// Une ronde (whole note) = 4 noires.
export const wholeNoteMs = (bpm: number): number => 4 * beatMs(bpm);

// Durée d'une mesure pour une signature numerator/denominator.
export const barMs = (bpm: number, numerator: number, denominator: number): number =>
  wholeNoteMs(bpm) * (numerator / denominator);

export type DivisionKind = "straight" | "dotted" | "triplet";

// Une division rythmique : base = dénominateur de la fraction de ronde
// (64 → 1/64), éventuellement pointée (×1,5) ou en triolet (×2/3).
export interface Division {
  base: number;
  kind: DivisionKind;
}

export function divisionFraction(division: Division): number {
  const straight = 1 / division.base;
  switch (division.kind) {
    case "dotted":
      return straight * 1.5;
    case "triplet":
      return straight * (2 / 3);
    default:
      return straight;
  }
}

export function divisionMs(bpm: number, division: Division): number {
  return wholeNoteMs(bpm) * divisionFraction(division);
}

export function divisionLabel(division: Division): string {
  const suffix =
    division.kind === "dotted" ? " pointée" : division.kind === "triplet" ? " triolet" : "";
  return `1/${division.base}${suffix}`;
}

export interface ReverbTimes {
  predelayMs: number;
  decayMs: number;
  // predelay + decay : la fin de la queue, calée sur une fin de mesure.
  totalMs: number;
}

// La queue de reverb doit mourir sur une fin de mesure pour « respirer » avec
// le morceau : total = bars mesures pleines, et le pre-delay est retranché du
// decay pour ne pas décaler cette fin.
export function reverbTimes(
  bpm: number,
  numerator: number,
  denominator: number,
  bars: number,
  predelay: Division
): ReverbTimes {
  const totalMs = bars * barMs(bpm, numerator, denominator);
  const predelayMs = divisionMs(bpm, predelay);
  return { predelayMs, decayMs: totalMs - predelayMs, totalMs };
}
