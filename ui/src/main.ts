import "./style.css";
import {
  analyzeSampleData,
  getPluginInfo,
  importSample,
  isRunningInPlugin,
  notifyUiReady,
  onAnalysis,
  onTransport,
  type SampleAnalysisState,
  type TransportState,
} from "./bridge";
import { divisionLabel, divisionMs, reverbTimes, type Division } from "./reverbCalc";
import { AMBIENCES, PRESETS, SOURCES, type AmbienceId, type SourceId } from "./presets";
import { resolveBpm, type BpmSourceId } from "./bpmSource";
import { brightness, keyConfidence, level, percussiveness, type Trait } from "./soundTraits";

const el = <T extends HTMLElement>(id: string): T => {
  const node = document.getElementById(id);
  if (!node) throw new Error(`élément #${id} introuvable`);
  return node as T;
};

const transportPill = el<HTMLSpanElement>("transport-pill");
const audioPill = el<HTMLSpanElement>("audio-pill");
const bpmValue = el<HTMLSpanElement>("bpm-value");
const bpmSourceText = el<HTMLSpanElement>("bpm-source");
const bpmSourcesChips = el<HTMLDivElement>("bpm-sources");
const timesig = el<HTMLSpanElement>("timesig");
const manualBpmLabel = el<HTMLLabelElement>("manual-bpm-label");
const manualBpmInput = el<HTMLInputElement>("manual-bpm");
const sourceSelect = el<HTMLSelectElement>("source-select");
const ambienceSelect = el<HTMLSelectElement>("ambience-select");
const predelayMsEl = el<HTMLSpanElement>("predelay-ms");
const predelayDivEl = el<HTMLSpanElement>("predelay-div");
const decayMsEl = el<HTMLSpanElement>("decay-ms");
const decayBarsEl = el<HTMLSpanElement>("decay-bars");
const presetWhy = el<HTMLParagraphElement>("preset-why");
const presetCaution = el<HTMLParagraphElement>("preset-caution");
const divisionsBody = el<HTMLTableSectionElement>("divisions-table").querySelector("tbody")!;
const pluginInfoEl = el<HTMLSpanElement>("plugin-info");
const importBtn = el<HTMLButtonElement>("import-btn");
const sampleStatus = el<HTMLSpanElement>("sample-status");
const liveKeyCard = el<HTMLElement>("live-key-card");
const liveKeyEl = el<HTMLSpanElement>("live-key");
const liveKeyNote = el<HTMLSpanElement>("live-key-note");
const liveChromaEl = el<HTMLDivElement>("live-chroma");
const sampleChromaEl = el<HTMLDivElement>("sample-chroma");
const dropOverlay = el<HTMLDivElement>("drop-overlay");
const dropHint = el<HTMLSpanElement>("drop-hint");
const sampleResult = el<HTMLDivElement>("sample-result");
const sampleBpmEl = el<HTMLSpanElement>("sample-bpm");
const sampleBpmNote = el<HTMLSpanElement>("sample-bpm-note");
const sampleKeyEl = el<HTMLSpanElement>("sample-key");
const sampleKeyNote = el<HTMLSpanElement>("sample-key-note");
const sampleDuration = el<HTMLSpanElement>("sample-duration");
const sampleFormat = el<HTMLSpanElement>("sample-format");
const bpmCandidatesEl = el<HTMLDivElement>("bpm-candidates");
const traitsEl = el<HTMLDivElement>("traits");
const sampleError = el<HTMLParagraphElement>("sample-error");

interface UiState {
  hostBpm: number | null;
  sampleBpm: number | null;
  manualBpm: number;
  bpmChoice: BpmSourceId | null;
  timeSigNumerator: number;
  timeSigDenominator: number;
  source: SourceId;
  ambience: AmbienceId;
  analysis: SampleAnalysisState | null;
}

const state: UiState = {
  hostBpm: null,
  sampleBpm: null,
  manualBpm: 120,
  bpmChoice: null,
  timeSigNumerator: 4,
  timeSigDenominator: 4,
  source: "vocal",
  ambience: "hall",
  analysis: null,
};

const currentResolution = () =>
  resolveBpm(state.bpmChoice, {
    hostBpm: state.hostBpm,
    sampleBpm: state.sampleBpm,
    manualBpm: state.manualBpm,
  });

const fmtMs = (ms: number): string =>
  ms >= 1000 ? `${(ms / 1000).toFixed(2)} s` : `${ms.toFixed(1)} ms`;

const fmtBars = (bars: number): string =>
  bars === 1 ? "1 mesure" : bars < 1 ? `${bars} mesure` : `${bars} mesures`;

const SOURCE_LABELS: Record<BpmSourceId, { chip: string; detail: string }> = {
  host: { chip: "Host", detail: "tempo du host (FL Studio)" },
  sample: { chip: "Sample", detail: "tempo du sample importé" },
  manual: { chip: "Manuel", detail: "tempo saisi à la main" },
};

const DIVISION_TABLE_BASES = [4, 8, 16, 32, 64, 128];

const PITCH_LABELS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

// Barres de chromagramme : construites une fois par conteneur, puis seules
// les hauteurs sont mises à jour (appelé jusqu'à 15×/s pour le live).
function renderChroma(container: HTMLDivElement, values: number[], rootPc: number): void {
  if (container.childElementCount === 0) {
    for (const label of PITCH_LABELS) {
      const bar = document.createElement("div");
      bar.className = "cbar";
      const track = document.createElement("div");
      track.className = "cbar-track";
      const fill = document.createElement("div");
      fill.className = "cbar-fill";
      track.appendChild(fill);
      const name = document.createElement("span");
      name.className = "cbar-label";
      name.textContent = label;
      bar.append(track, name);
      container.appendChild(bar);
    }
  }

  for (let pc = 0; pc < 12; pc++) {
    const bar = container.children[pc] as HTMLDivElement;
    const fill = bar.querySelector<HTMLDivElement>(".cbar-fill")!;
    fill.style.height = `${Math.round((values[pc] ?? 0) * 100)}%`;
    bar.classList.toggle("cbar-root", pc === rootPc);
  }
}

let overlayTimeout: ReturnType<typeof setTimeout> | undefined;

function setDropOverlay(active: boolean): void {
  clearTimeout(overlayTimeout);
  dropOverlay.hidden = !active;
  // Filet de sécurité : si le signal « drag terminé » se perd (drop hors
  // fenêtre…), l'overlay se retire tout seul.
  if (active) overlayTimeout = setTimeout(() => (dropOverlay.hidden = true), 900);
}

// ── glisser-déposer HTML5 ────────────────────────────────────────────────
// La WebView2 livre les fichiers droppés à la page (File API) mais jamais
// leur chemin : on lit les octets et on les envoie au C++ via le bridge.

const AUDIO_EXTENSIONS = [".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3", ".wma"];
const MAX_DROP_BYTES = 80 * 1024 * 1024;

const isAudioFileName = (name: string): boolean =>
  AUDIO_EXTENSIONS.some((extension) => name.toLowerCase().endsWith(extension));

const dragHasFiles = (event: DragEvent): boolean =>
  event.dataTransfer !== null && Array.from(event.dataTransfer.types).includes("Files");

async function fileToBase64(file: File): Promise<string> {
  const bytes = new Uint8Array(await file.arrayBuffer());
  const parts: string[] = [];
  const chunkSize = 0x8000;
  for (let i = 0; i < bytes.length; i += chunkSize)
    parts.push(String.fromCharCode(...bytes.subarray(i, i + chunkSize)));
  return btoa(parts.join(""));
}

async function handleDroppedFile(file: File): Promise<void> {
  sampleError.hidden = true;

  if (file.size > MAX_DROP_BYTES) {
    sampleError.hidden = false;
    sampleError.textContent = `${file.name} : trop lourd pour le glisser-déposer (limite 80 Mo) — utilise le bouton Importer.`;
    return;
  }

  sampleStatus.textContent = "analyse en cours…";

  try {
    await analyzeSampleData(file.name, await fileToBase64(file));
  } catch {
    sampleError.hidden = false;
    sampleError.textContent = `${file.name} : le transfert vers le plugin a échoué — utilise le bouton Importer.`;
    sampleStatus.textContent = "échec du transfert";
  }
}

function installDropHandlers(): void {
  window.addEventListener("dragover", (event) => {
    if (!dragHasFiles(event)) return;
    event.preventDefault();
    setDropOverlay(true);
  });

  window.addEventListener("dragleave", (event) => {
    if (event.relatedTarget === null) setDropOverlay(false);
  });

  window.addEventListener("drop", (event) => {
    event.preventDefault();
    setDropOverlay(false);

    const files = Array.from(event.dataTransfer?.files ?? []);
    const audioFile = files.find((file) => isAudioFileName(file.name));

    if (audioFile) {
      void handleDroppedFile(audioFile);
    } else if (files.length > 0) {
      sampleError.hidden = false;
      sampleError.textContent = "format non pris en charge (wav, aiff, flac, ogg, mp3, wma).";
    }
  });
}

function renderRecommendation(): void {
  const { bpm } = currentResolution();
  const preset = PRESETS[state.source][state.ambience];
  const times = reverbTimes(
    bpm,
    state.timeSigNumerator,
    state.timeSigDenominator,
    preset.bars,
    preset.predelay
  );

  predelayMsEl.textContent = fmtMs(times.predelayMs);
  predelayDivEl.textContent = divisionLabel(preset.predelay);
  decayMsEl.textContent = fmtMs(times.decayMs);
  decayBarsEl.textContent = `queue sur ${fmtBars(preset.bars)}`;
  presetWhy.textContent = preset.why;

  presetCaution.hidden = preset.caution === undefined;
  presetCaution.textContent = preset.caution ?? "";
}

function renderDivisionsTable(): void {
  const { bpm } = currentResolution();
  divisionsBody.replaceChildren(
    ...DIVISION_TABLE_BASES.map((base) => {
      const row = document.createElement("tr");
      const name = document.createElement("th");
      name.textContent = `1/${base}`;
      row.appendChild(name);

      for (const kind of ["straight", "dotted", "triplet"] as const) {
        const cell = document.createElement("td");
        const division: Division = { base, kind };
        cell.textContent = fmtMs(divisionMs(bpm, division));
        row.appendChild(cell);
      }
      return row;
    })
  );
}

function renderTempo(): void {
  const resolution = currentResolution();

  bpmValue.textContent = resolution.bpm.toFixed(resolution.bpm % 1 === 0 ? 0 : 1);
  timesig.textContent = `${state.timeSigNumerator}/${state.timeSigDenominator}`;
  bpmSourceText.textContent = SOURCE_LABELS[resolution.source].detail;
  manualBpmLabel.hidden = resolution.source !== "manual";

  const availability: Record<BpmSourceId, boolean> = {
    host: state.hostBpm !== null,
    sample: state.sampleBpm !== null,
    manual: true,
  };

  bpmSourcesChips.replaceChildren(
    ...(["host", "sample", "manual"] as const).map((id) => {
      const chip = document.createElement("button");
      chip.type = "button";
      chip.className = "chip";
      chip.textContent = SOURCE_LABELS[id].chip;
      chip.disabled = !availability[id];
      chip.classList.toggle("chip-active", resolution.source === id);
      chip.addEventListener("click", () => {
        state.bpmChoice = id;
        renderAll();
      });
      return chip;
    })
  );
}

function renderTraits(analysis: SampleAnalysisState): void {
  const traits: Array<[string, string, Trait]> = [
    ["Percussivité", `${analysis.crestDb.toFixed(1)} dB de crête/RMS`, percussiveness(analysis.crestDb)],
    ["Brillance", `centroïde ${Math.round(analysis.spectralCentroidHz)} Hz`, brightness(analysis.spectralCentroidHz)],
    ["Niveau", `peak ${analysis.peakDb.toFixed(1)} dBFS`, level(analysis.peakDb)],
  ];

  traitsEl.replaceChildren(
    ...traits.map(([name, measure, trait]) => {
      const row = document.createElement("div");
      row.className = "trait";

      const head = document.createElement("div");
      head.className = "trait-head";
      const nameEl = document.createElement("span");
      nameEl.className = "trait-name";
      nameEl.textContent = name;
      const valueEl = document.createElement("span");
      valueEl.className = "trait-value";
      valueEl.textContent = trait.label;
      const measureEl = document.createElement("span");
      measureEl.className = "muted";
      measureEl.textContent = measure;
      head.append(nameEl, valueEl, measureEl);

      const advice = document.createElement("p");
      advice.className = "muted trait-advice";
      advice.textContent = trait.advice;

      row.append(head, advice);
      return row;
    })
  );
}

function renderSample(): void {
  const analysis = state.analysis;

  if (analysis === null) {
    sampleResult.hidden = true;
    sampleError.hidden = true;
    return;
  }

  if (!analysis.valid) {
    sampleResult.hidden = true;
    sampleError.hidden = false;
    sampleError.textContent = `${analysis.fileName} : ${analysis.error}`;
    sampleStatus.textContent = "échec de l'analyse";
    return;
  }

  sampleError.hidden = true;
  sampleResult.hidden = false;
  sampleStatus.textContent = analysis.fileName;

  const detected = analysis.bpm > 0;
  sampleBpmEl.textContent = detected ? analysis.bpm.toFixed(1) : "—";
  sampleBpmNote.textContent = detected
    ? state.sampleBpm !== null && Math.abs(state.sampleBpm - analysis.bpm) > 0.05
      ? `candidat choisi : ${state.sampleBpm.toFixed(1)}`
      : "meilleure estimation"
    : "pas de tempo détectable (clip trop court ?)";

  if (analysis.keyValid) {
    sampleKeyEl.textContent = analysis.keyName;
    const confidence = keyConfidence(analysis.keyStrength, analysis.keyMargin);
    sampleKeyNote.textContent = `${analysis.keyCamelot} · ${confidence.label}`;
    sampleKeyNote.title = confidence.advice;
  } else {
    sampleKeyEl.textContent = "—";
    sampleKeyNote.textContent = "pas de tonalité détectable";
    sampleKeyNote.title = "";
  }

  const minutes = Math.floor(analysis.durationSeconds / 60);
  const seconds = analysis.durationSeconds - minutes * 60;
  sampleDuration.textContent =
    minutes > 0 ? `${minutes}:${seconds.toFixed(1).padStart(4, "0")}` : `${seconds.toFixed(2)} s`;
  sampleFormat.textContent = `${Math.round(analysis.sampleRate)} Hz · ${analysis.numChannels === 1 ? "mono" : `${analysis.numChannels} canaux`}`;

  renderChroma(sampleChromaEl, analysis.chroma ?? new Array(12).fill(0),
    analysis.keyValid ? analysis.keyRoot : -1);

  bpmCandidatesEl.replaceChildren(
    ...analysis.bpmCandidates.slice(0, 6).map((candidate) => {
      const chip = document.createElement("button");
      chip.type = "button";
      chip.className = "chip";
      chip.textContent = candidate.toFixed(1);
      const active = state.sampleBpm !== null && Math.abs(state.sampleBpm - candidate) < 0.05;
      chip.classList.toggle("chip-active", active);
      chip.addEventListener("click", () => {
        state.sampleBpm = candidate;
        state.bpmChoice = "sample";
        renderAll();
      });
      return chip;
    })
  );

  renderTraits(analysis);
}

function renderAll(): void {
  renderTempo();
  renderRecommendation();
  renderDivisionsTable();
  renderSample();
}

function onTransportState(t: TransportState): void {
  const before = JSON.stringify(currentResolution()) + timesig.textContent;

  state.hostBpm = t.hasHostInfo && t.bpm > 0 ? t.bpm : null;
  state.timeSigNumerator = t.timeSigNumerator;
  state.timeSigDenominator = t.timeSigDenominator;

  transportPill.textContent = t.isPlaying ? "▶ lecture" : "■ arrêt";
  transportPill.classList.toggle("pill-on", t.isPlaying);
  audioPill.textContent = t.audioActive ? "flux audio actif" : "flux audio inactif";
  audioPill.classList.toggle("pill-warn", !t.audioActive);
  audioPill.title = t.audioActive
    ? ""
    : "FL n'appelle plus le plugin — vérifie « Allow smart disable » dans le wrapper.";

  if (t.analysisBusy) sampleStatus.textContent = "analyse en cours…";

  if (t.liveKeyValid) {
    liveKeyEl.textContent = t.liveKeyName;
    const confidence = keyConfidence(t.liveKeyStrength, t.liveKeyMargin);
    liveKeyNote.textContent =
      `${t.liveKeyCamelot} · ${confidence.label} · ${Math.round(t.liveKeySeconds)} s de matière`;
    liveKeyNote.title = confidence.advice;
  } else {
    liveKeyEl.textContent = "—";
    liveKeyNote.textContent = t.audioActive
      ? "en écoute… (lance la lecture d'un élément harmonique)"
      : "flux audio inactif";
    liveKeyNote.title = "";
  }

  renderChroma(
    liveChromaEl,
    Array.isArray(t.liveChroma) ? t.liveChroma : new Array(12).fill(0),
    t.liveKeyValid ? t.liveKeyRoot : -1
  );

  const after = JSON.stringify(currentResolution()) + `${t.timeSigNumerator}/${t.timeSigDenominator}`;
  if (before !== after) renderAll();
}

function onAnalysisState(analysis: SampleAnalysisState): void {
  state.analysis = analysis;
  state.sampleBpm = analysis.valid && analysis.bpm > 0 ? analysis.bpm : null;
  renderAll();
}

function populateSelectors(): void {
  for (const source of SOURCES) {
    const option = document.createElement("option");
    option.value = source.id;
    option.textContent = source.label;
    sourceSelect.appendChild(option);
  }
  for (const ambience of AMBIENCES) {
    const option = document.createElement("option");
    option.value = ambience.id;
    option.textContent = ambience.label;
    ambienceSelect.appendChild(option);
  }
  sourceSelect.value = state.source;
  ambienceSelect.value = state.ambience;

  sourceSelect.addEventListener("change", () => {
    state.source = sourceSelect.value as SourceId;
    renderRecommendation();
  });
  ambienceSelect.addEventListener("change", () => {
    state.ambience = ambienceSelect.value as AmbienceId;
    renderRecommendation();
  });
  manualBpmInput.addEventListener("input", () => {
    const value = Number(manualBpmInput.value);
    if (Number.isFinite(value) && value >= 20 && value <= 300) {
      state.manualBpm = value;
      renderAll();
    }
  });
  importBtn.addEventListener("click", () => {
    void importSample();
  });
}

populateSelectors();
renderAll();

if (isRunningInPlugin()) {
  onTransport(onTransportState);
  onAnalysis(onAnalysisState);
  installDropHandlers();
  getPluginInfo()
    .then((info) => { pluginInfoEl.textContent = `${info.name} v${info.version}`; })
    .catch(() => { pluginInfoEl.textContent = ""; });
  notifyUiReady();
} else {
  bpmSourceText.textContent = "dev navigateur — tempo manuel";
  transportPill.textContent = "hors plugin";
  audioPill.hidden = true;
  importBtn.disabled = true;
  sampleStatus.textContent = "import disponible uniquement dans le plugin";
  liveKeyCard.hidden = true;
  dropHint.textContent = "";
}
