// The three calls the page can make, typed.
interface Tauri {
  core: { invoke<T>(cmd: string, args?: Record<string, unknown>): Promise<T> };
}
const tauri = (window as unknown as { __TAURI__: Tauri }).__TAURI__;

export interface AudioState {
  running: boolean; device: string; backend: string; null_device: boolean; underruns: number;
  callbacks: number; played_s: number; busy_s: number; period_frames: number; buffer_frames: number; volume: number;
}
export interface State { audio: AudioState; frames_drawn: number }

export async function command(line: string): Promise<Record<string, unknown>> {
  return JSON.parse(await tauri.core.invoke<string>('command', { line })) as Record<string, unknown>;
}
export async function state(): Promise<State> {
  return JSON.parse(await tauri.core.invoke<string>('state')) as State;
}
export function frame(w: number, h: number): Promise<ArrayBuffer> {
  return tauri.core.invoke<ArrayBuffer>('frame', { w, h });
}
