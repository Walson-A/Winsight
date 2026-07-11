import { describe, expect, it } from "vitest";
import { resolveBpm } from "./bpmSource";
import { brightness, keyConfidence, level, percussiveness } from "./soundTraits";

describe("resolveBpm — repli automatique", () => {
  it("host > sample > manuel quand pas de préférence", () => {
    expect(resolveBpm(null, { hostBpm: 140, sampleBpm: 90, manualBpm: 120 }))
      .toEqual({ source: "host", bpm: 140 });
    expect(resolveBpm(null, { hostBpm: null, sampleBpm: 90, manualBpm: 120 }))
      .toEqual({ source: "sample", bpm: 90 });
    expect(resolveBpm(null, { hostBpm: null, sampleBpm: null, manualBpm: 120 }))
      .toEqual({ source: "manual", bpm: 120 });
  });

  it("respecte la préférence quand la source est disponible", () => {
    expect(resolveBpm("sample", { hostBpm: 140, sampleBpm: 90, manualBpm: 120 }))
      .toEqual({ source: "sample", bpm: 90 });
    expect(resolveBpm("manual", { hostBpm: 140, sampleBpm: 90, manualBpm: 120 }))
      .toEqual({ source: "manual", bpm: 120 });
  });

  it("retombe en automatique si la source préférée disparaît", () => {
    expect(resolveBpm("sample", { hostBpm: 140, sampleBpm: null, manualBpm: 120 }))
      .toEqual({ source: "host", bpm: 140 });
    expect(resolveBpm("host", { hostBpm: null, sampleBpm: null, manualBpm: 120 }))
      .toEqual({ source: "manual", bpm: 120 });
  });
});

describe("soundTraits — seuils", () => {
  it("percussivité par crest factor", () => {
    expect(percussiveness(18).label).toBe("très percussif");
    expect(percussiveness(12).label).toBe("percussif");
    expect(percussiveness(6).label).toBe("soutenu");
  });

  it("brillance par centroïde", () => {
    expect(brightness(800).label).toBe("sombre");
    expect(brightness(2000).label).toBe("équilibré");
    expect(brightness(5000).label).toBe("brillant");
  });

  it("niveau par peak", () => {
    expect(level(-0.1).label).toBe("au taquet");
    expect(level(-6).label).toBe("sain");
    expect(level(-20).label).toBe("faible");
  });

  it("confiance de tonalité par force + marge", () => {
    expect(keyConfidence(0.8, 0.2).label).toBe("confiance haute");
    expect(keyConfidence(0.45, 0.05).label).toBe("confiance moyenne");
    expect(keyConfidence(0.2, 0.01).label).toBe("confiance faible");
    expect(keyConfidence(0.8, 0.01).label).toBe("confiance faible");
  });
});
