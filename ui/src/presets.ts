import type { Division } from "./reverbCalc";

// Matrice de presets : type de source × ambiance → cible musicale.
// Ce sont des points de départ éprouvés, pas des lois — l'oreille tranche.

export interface PresetCell {
  // Fin de queue visée, en mesures (0.5 = la queue meurt à la moitié de la mesure).
  bars: number;
  predelay: Division;
  // Le « pourquoi » pédagogique, affiché sous la recommandation.
  why: string;
  // Avertissement éventuel (basses fréquences…).
  caution?: string;
}

export const SOURCES = [
  { id: "vocal", label: "Voix" },
  { id: "drumsBus", label: "Drums (bus)" },
  { id: "snare", label: "Snare / clap" },
  { id: "lead", label: "Lead / mélodie" },
  { id: "padKeys", label: "Pad / keys" },
  { id: "bass808", label: "808 / basse" },
] as const;

export const AMBIENCES = [
  { id: "room", label: "Room" },
  { id: "plate", label: "Plate" },
  { id: "chamber", label: "Chamber" },
  { id: "hall", label: "Hall" },
] as const;

export type SourceId = (typeof SOURCES)[number]["id"];
export type AmbienceId = (typeof AMBIENCES)[number]["id"];

const CAUTION_LOW_END =
  "Sous ~150 Hz la reverb crée de la boue : envoie la 808 vers la reverb via un send filtré (high-pass 150–300 Hz), jamais en insert direct.";

export const PRESETS: Record<SourceId, Record<AmbienceId, PresetCell>> = {
  vocal: {
    room: {
      bars: 0.5,
      predelay: { base: 64, kind: "dotted" },
      why: "Petite pièce discrète : la voix garde sa place devant, l'espace se sent plus qu'il ne s'entend.",
    },
    plate: {
      bars: 1,
      predelay: { base: 64, kind: "straight" },
      why: "Le classique voix : dense et brillant, sans réflexions précoces qui brouillent l'intelligibilité.",
    },
    chamber: {
      bars: 1,
      predelay: { base: 64, kind: "dotted" },
      why: "Plus feutré qu'une plate — bon choix de couplet, garde de la place pour le refrain.",
    },
    hall: {
      bars: 2,
      predelay: { base: 64, kind: "dotted" },
      why: "Grand format de refrain : le pre-delay détache la voix de la nappe pour qu'elle reste lisible.",
    },
  },
  drumsBus: {
    room: {
      bars: 0.25,
      predelay: { base: 128, kind: "straight" },
      why: "Colle le kit dans une même pièce ; decay très court pour préserver le punch.",
    },
    plate: {
      bars: 0.5,
      predelay: { base: 128, kind: "straight" },
      why: "Épaissit le kit sans traîner entre les coups.",
    },
    chamber: {
      bars: 0.5,
      predelay: { base: 128, kind: "straight" },
      why: "Comme une room mais plus sombre — utile si le kit est déjà brillant.",
    },
    hall: {
      bars: 1,
      predelay: { base: 64, kind: "straight" },
      why: "À doser prudemment : la queue remplit très vite le bas-médium du mix.",
    },
  },
  snare: {
    room: {
      bars: 0.5,
      predelay: { base: 128, kind: "straight" },
      why: "Donne du corps immédiat ; la queue meurt avant le coup suivant.",
    },
    plate: {
      bars: 1,
      predelay: { base: 64, kind: "straight" },
      why: "LA reverb de snare : longue et brillante, calée pour mourir sur la fin de mesure.",
    },
    chamber: {
      bars: 0.5,
      predelay: { base: 128, kind: "straight" },
      why: "Version plus discrète et sombre de la plate — snare naturelle.",
    },
    hall: {
      bars: 1,
      predelay: { base: 64, kind: "straight" },
      why: "Snare épique — attention au masquage si la mesure est chargée.",
    },
  },
  lead: {
    room: {
      bars: 0.5,
      predelay: { base: 64, kind: "straight" },
      why: "Ancre le lead sans le reculer dans le mix.",
    },
    plate: {
      bars: 1,
      predelay: { base: 64, kind: "straight" },
      why: "Brillance et densité, le lead reste devant.",
    },
    chamber: {
      bars: 1,
      predelay: { base: 64, kind: "dotted" },
      why: "Espace naturel qui n'attire pas l'attention sur la reverb.",
    },
    hall: {
      bars: 2,
      predelay: { base: 64, kind: "dotted" },
      why: "Lead planant — le pre-delay généreux garde l'attaque nette.",
    },
  },
  padKeys: {
    room: {
      bars: 1,
      predelay: { base: 32, kind: "straight" },
      why: "Un pad supporte un pre-delay long : l'attaque est déjà douce.",
    },
    plate: {
      bars: 1,
      predelay: { base: 64, kind: "dotted" },
      why: "Ajoute du scintillement au clavier sans allonger exagérément.",
    },
    chamber: {
      bars: 2,
      predelay: { base: 32, kind: "straight" },
      why: "Nappe chaleureuse, decay long acceptable car le spectre est doux.",
    },
    hall: {
      bars: 4,
      predelay: { base: 32, kind: "straight" },
      why: "La nappe fond dans le décor — c'est la reverb qui devient l'instrument.",
    },
  },
  bass808: {
    room: {
      bars: 0.25,
      predelay: { base: 128, kind: "straight" },
      why: "Au mieux une sensation d'espace très courte.",
      caution: CAUTION_LOW_END,
    },
    plate: {
      bars: 0.25,
      predelay: { base: 128, kind: "straight" },
      why: "Uniquement pour les harmoniques hautes de la 808.",
      caution: CAUTION_LOW_END,
    },
    chamber: {
      bars: 0.5,
      predelay: { base: 128, kind: "straight" },
      why: "Possible sur une 808 mélodique, toujours via send filtré.",
      caution: CAUTION_LOW_END,
    },
    hall: {
      bars: 0.5,
      predelay: { base: 64, kind: "straight" },
      why: "À réserver aux effets (impacts, transitions), pas au groove principal.",
      caution: CAUTION_LOW_END,
    },
  },
};
