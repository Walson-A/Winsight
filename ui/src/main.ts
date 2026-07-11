import "./style.css";
import {
  getPluginInfo,
  isRunningInPlugin,
  notifyUiReady,
  onTransport,
  type TransportState,
} from "./bridge";
import {
  barMs,
  divisionLabel,
  divisionMs,
  reverbTimes,
  type Division,
} from "./reverbCalc";
import { AMBIENCES, PRESETS, SOURCES, type AmbienceId, type SourceId } from "./presets";

const el = <T extends HTMLElement>(id: string): T => {
  const node = document.getElementById(id);
  if (!node) throw new Error(`élément #${id} introuvable`);
  return node as T;
};

const transportPill = el<HTMLSpanElement>("transport-pill");
const audioPill = el<HTMLSpanElement>("audio-pill");
const bpmValue = el<HTMLSpanElement>("bpm-value");
const bpmSource = el<HTMLSpanElement>("bpm-source");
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

interface UiState {
  hostBpm: number | null;
  manualBpm: number;
  timeSigNumerator: number;
  timeSigDenominator: number;
  source: SourceId;
  ambience: AmbienceId;
}

const state: UiState = {
  hostBpm: null,
  manualBpm: 120,
  timeSigNumerator: 4,
  timeSigDenominator: 4,
  source: "vocal",
  ambience: "hall",
};

const currentBpm = (): number => state.hostBpm ?? state.manualBpm;

const fmtMs = (ms: number): string =>
  ms >= 1000 ? `${(ms / 1000).toFixed(2)} s` : `${ms.toFixed(1)} ms`;

const fmtBars = (bars: number): string =>
  bars === 1 ? "1 mesure" : bars < 1 ? `${bars} mesure` : `${bars} mesures`;

const DIVISION_TABLE_BASES = [4, 8, 16, 32, 64, 128];

function renderRecommendation(): void {
  const bpm = currentBpm();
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
  const bpm = currentBpm();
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
  bpmValue.textContent = currentBpm().toFixed(currentBpm() % 1 === 0 ? 0 : 1);
  timesig.textContent = `${state.timeSigNumerator}/${state.timeSigDenominator}`;
  bpmSource.textContent =
    state.hostBpm !== null ? "tempo du host (FL Studio)" : "tempo manuel (pas d'info host)";
  manualBpmLabel.hidden = state.hostBpm !== null;
}

function renderAll(): void {
  renderTempo();
  renderRecommendation();
  renderDivisionsTable();
}

function onTransportState(t: TransportState): void {
  const previousBpm = currentBpm();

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

  if (currentBpm() !== previousBpm || timesig.textContent !== `${t.timeSigNumerator}/${t.timeSigDenominator}`)
    renderAll();
  else
    renderTempo();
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
}

populateSelectors();
renderAll();

if (isRunningInPlugin()) {
  onTransport(onTransportState);
  getPluginInfo()
    .then((info) => { pluginInfoEl.textContent = `${info.name} v${info.version}`; })
    .catch(() => { pluginInfoEl.textContent = ""; });
  notifyUiReady();
} else {
  bpmSource.textContent = "dev navigateur — tempo manuel";
  transportPill.textContent = "hors plugin";
  audioPill.hidden = true;
}
