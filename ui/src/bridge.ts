import { getNativeFunction } from "juce-framework-frontend";

// Seule porte d'entrée vers window.__JUCE__ : le reste de l'UI consomme des
// fonctions typées. Voir docs/ui-bridge.md.

export interface PluginInfo {
  name: string;
  version: string;
}

// Miroir du payload construit dans WinsightAudioProcessorEditor::timerCallback.
export interface TransportState {
  bpm: number;
  timeSigNumerator: number;
  timeSigDenominator: number;
  isPlaying: boolean;
  hasHostInfo: boolean;
  audioActive: boolean;
  analysisBusy: boolean;
  liveKeyValid: boolean;
  liveKeyName: string;
  liveKeyCamelot: string;
  liveKeyStrength: number;
  liveKeyMargin: number;
  liveKeySeconds: number;
  liveKeyRoot: number;
  liveChroma: number[] | null;
}

// Miroir de SampleAnalysis (src/analysis/SampleAnalysis.h) via analysisToVar.
export interface SampleAnalysisState {
  fileName: string;
  valid: boolean;
  error: string;
  sampleRate: number;
  numChannels: number;
  durationSeconds: number;
  bpm: number;
  bpmCandidates: number[];
  peakDb: number;
  rmsDb: number;
  crestDb: number;
  spectralCentroidHz: number;
  chroma: number[];
  keyRoot: number;
  keyValid: boolean;
  keyName: string;
  keyCamelot: string;
  keyStrength: number;
  keyMargin: number;
}

declare global {
  interface Window {
    __JUCE__: {
      initialisationData: {
        __juce__platform: string[];
        __juce__functions: string[];
      };
      backend: {
        addEventListener(
          eventId: string,
          callback: (payload: unknown) => void
        ): [string, number];
      };
    };
  }
}

// Vrai uniquement quand la page tourne dans la WebView du plugin (le package
// JUCE polyfille window.__JUCE__ avec des listes vides en dev navigateur).
export function isRunningInPlugin(): boolean {
  return window.__JUCE__.initialisationData.__juce__platform.length > 0;
}

export function getPluginInfo(): Promise<PluginInfo> {
  return getNativeFunction("getPluginInfo")() as Promise<PluginInfo>;
}

// Signale au C++ que la page est chargée : il n'émet aucun événement avant
// (émettre vers une page non chargée fige le DAW).
export function notifyUiReady(): void {
  void getNativeFunction("uiReady")();
}

export function onTransport(callback: (state: TransportState) => void): void {
  window.__JUCE__.backend.addEventListener("transport", (payload) => {
    callback(payload as TransportState);
  });
}

export function onAnalysis(callback: (analysis: SampleAnalysisState) => void): void {
  window.__JUCE__.backend.addEventListener("analysis", (payload) => {
    callback(payload as SampleAnalysisState);
  });
}

// Ouvre le sélecteur de fichier natif ; le résultat arrive via onAnalysis.
export function importSample(): Promise<boolean> {
  return getNativeFunction("importSample")() as Promise<boolean>;
}

// Envoie le contenu d'un fichier déposé sur la page (la WebView2 n'expose pas
// les chemins des fichiers droppés) ; le résultat arrive via onAnalysis.
export function analyzeSampleData(fileName: string, base64: string): Promise<boolean> {
  return getNativeFunction("analyzeSampleData")(fileName, base64) as Promise<boolean>;
}
