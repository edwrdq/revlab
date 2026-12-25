// The calls the page can make to the program, typed.
interface CloseEvent_ { preventDefault(): void }
interface AppWindow { minimize(): Promise<void>; toggleMaximize(): Promise<void>; close(): Promise<void>; destroy(): Promise<void>; onCloseRequested(f: (e: CloseEvent_) => void | Promise<void>): Promise<() => void> }
interface Tauri {
  core: { invoke<T>(cmd: string, args?: Record<string, unknown>): Promise<T> };
  window: { getCurrentWindow(): AppWindow };
}
const tauri = (window as unknown as { __TAURI__: Tauri }).__TAURI__;
export const appWindow = tauri.window.getCurrentWindow();

export interface AudioState {
  running: boolean; device: string; backend: string; null_device: boolean; underruns: number;
  callbacks: number; played_s: number; busy_s: number; period_frames: number; buffer_frames: number; volume: number;
}
export interface EngineState {
  id: string; name: string; rpm: number; torque_Nm: number; throttle: number; manifold_bar: number; spark_deg: number;
  redline_rpm: number; limit_rpm: number; limiting: boolean; coarseness: number; cells: number; load: number; note: string; fresh: boolean; gauges: Gauge[]; why: string;
}
export interface Gauge { id: string; name: string; v: string; unit: string; state: '' | 'cold' | 'warn' | 'hot' }
export interface SessionState {
  log_rev: number; form_rev: number; result_rev: number; title: string; status: string; solving: boolean; solved: boolean; stale: boolean;
  dirty: boolean; file: string; sound: boolean; code: string;
  throttle: number; brake: number; air_C: number; radiator: number; thermostat_C: number; warmup: number; fan: string;
}
export interface SolidState { inside: boolean; edges: boolean; explode: number; finish: string; paint: string; zoom: number; yaw: number; pitch: number; select: number; fresh: boolean; triangles: number; render: string; share: number; axes: number[] }
export interface ViewState {
  plot: string; mesh: boolean; show: number; units: number; unit_word: string; deg: number; deg_per_s: number; name: string; unit: string; foot: string;
  levels: number[]; min?: number; max?: number; labels: { t: string; x: number; y: number }[]; w: number; h: number; solid?: SolidState;
}
export interface State { audio: AudioState; frames_drawn: number; engine?: EngineState; session: SessionState; view: ViewState }

export interface Field { cmd: string; label: string; part: string; lo: number; hi: number; step: number; unit: string; more: boolean; value: number | null; start?: number }
export interface Choice { cmd: string; label: string; part: string; more: boolean; options: { value: string; label: string; on: boolean }[] }
export interface Table { cmd: string; label: string; part: string; rpm: number[]; load: number[]; v: number[]; set: boolean }
export interface Form { layout: string; title: string; example: string; parts: { name: string; value: string; note: string }[]; fields: Field[]; choices: Choice[]; tables: Table[] }
export interface Curve { rpm: number[]; hp: number[]; tq: number[]; peak_hp?: number; peak_hp_rpm?: number; peak_tq?: number; peak_tq_rpm?: number; limit?: number; title?: string }
export interface Results { now: Curve; before: Curve }
export interface Pressure { cycle: number; note: string; chosen: number; curves: number[][] }
export interface LogLine { t: string; bad: boolean }

export async function ask<T>(line: string): Promise<T> { return JSON.parse(await tauri.core.invoke<string>('command', { line })) as T; }
export const command = (line: string): Promise<Record<string, unknown>> => ask(line);
export async function state(): Promise<State> { return JSON.parse(await tauri.core.invoke<string>('state')) as State; }
export function frame(w: number, h: number): Promise<ArrayBuffer> { return tauri.core.invoke<ArrayBuffer>('frame', { w, h }); }
export const pickFile = (saveAs?: string): Promise<string | null> => tauri.core.invoke('pick_file', { saveAs: saveAs ?? null });  // a name ending in .png asks for a picture
