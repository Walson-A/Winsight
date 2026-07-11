// Résolution de la source de tempo utilisée par le calcul reverb.
// Préférence explicite de l'utilisateur si sa source est disponible,
// sinon repli dans l'ordre : host > sample > manuel.

export type BpmSourceId = "host" | "sample" | "manual";

export interface BpmInputs {
  hostBpm: number | null;
  sampleBpm: number | null;
  manualBpm: number;
}

export interface BpmResolution {
  source: BpmSourceId;
  bpm: number;
}

export function resolveBpm(choice: BpmSourceId | null, inputs: BpmInputs): BpmResolution {
  const available: Record<BpmSourceId, number | null> = {
    host: inputs.hostBpm,
    sample: inputs.sampleBpm,
    manual: inputs.manualBpm,
  };

  if (choice !== null && available[choice] !== null)
    return { source: choice, bpm: available[choice] };

  if (inputs.hostBpm !== null) return { source: "host", bpm: inputs.hostBpm };
  if (inputs.sampleBpm !== null) return { source: "sample", bpm: inputs.sampleBpm };
  return { source: "manual", bpm: inputs.manualBpm };
}
