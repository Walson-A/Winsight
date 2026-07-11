// Interprétation pédagogique des stats d'analyse : chaque trait relie une
// mesure brute à un réglage de reverb concret. Les seuils sont des ordres de
// grandeur usuels, pas des vérités absolues.

export interface Trait {
  label: string;
  advice: string;
}

// Crest factor (peak − RMS, en dB) : écart entre les crêtes et l'énergie
// moyenne. Grand = transitoires marqués (drums), petit = son tenu (pad).
export function percussiveness(crestDb: number): Trait {
  if (crestDb >= 15)
    return {
      label: "très percussif",
      advice:
        "Privilégie les decays courts (room, plate) : chaque coup relance la reverb, une queue longue se transforme en brouillard.",
    };
  if (crestDb >= 10)
    return {
      label: "percussif",
      advice: "Decay court à moyen ; le pre-delay protège l'attaque des transitoires.",
    };
  return {
    label: "soutenu",
    advice:
      "Un decay long passe bien : peu de transitoires pour relancer la reverb, la queue reste propre.",
  };
}

// Centroïde spectral : centre de gravité du spectre. Bas = sombre, haut = brillant.
export function brightness(centroidHz: number): Trait {
  if (centroidHz < 1200)
    return {
      label: "sombre",
      advice: "Peu d'aigus à adoucir : garde le damping de la reverb léger, sinon la queue disparaît.",
    };
  if (centroidHz <= 3000)
    return {
      label: "équilibré",
      advice: "Commence avec le damping et l'EQ de la reverb au neutre, ajuste à l'oreille.",
    };
  return {
    label: "brillant",
    advice: "Active le damping / high-cut de la reverb pour éviter une queue métallique et sifflante.",
  };
}

// Confiance dans la tonalité détectée : force = corrélation du meilleur
// candidat, marge = écart avec le deuxième. Seuils calés sur le corpus.
export function keyConfidence(strength: number, margin: number): Trait {
  if (strength >= 0.55 && margin >= 0.08)
    return {
      label: "confiance haute",
      advice: "Le contenu harmonique est net — tu peux caler tes mélodies dessus.",
    };
  if (strength >= 0.35 && margin >= 0.03)
    return {
      label: "confiance moyenne",
      advice: "Plausible, mais vérifie à l'oreille (joue la fondamentale par-dessus).",
    };
  return {
    label: "confiance faible",
    advice:
      "Peu de matière harmonique exploitable (percussions ? bruit ?) — à prendre avec des pincettes.",
  };
}

// Niveau : peak proche de 0 dBFS = risque d'écrêtage ; trop bas = gain staging à revoir.
export function level(peakDb: number): Trait {
  if (peakDb > -0.3)
    return {
      label: "au taquet",
      advice: "Le sample frôle 0 dBFS : baisse son gain avant tout traitement pour garder de la marge.",
    };
  if (peakDb < -12)
    return {
      label: "faible",
      advice: "Beaucoup de marge : remonte le gain d'entrée pour travailler à niveau confortable.",
    };
  return {
    label: "sain",
    advice: "Niveau confortable pour traiter sans écrêter.",
  };
}
