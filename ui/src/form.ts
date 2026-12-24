// The model at the left: the tree of parts and the form of the chosen one. Every change goes out as a command.
import type { Field, Form, Table } from './shell.js';

type Send = (line: string) => void;
const make = <K extends keyof HTMLElementTagNameMap>(tag: K, props: Partial<HTMLElementTagNameMap[K]> = {}, ...kids: (Node | string)[]): HTMLElementTagNameMap[K] => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const short = (v: number): string => String(+v.toFixed(3));

export class ModelForm {
  private part = 'Block';
  private more = new Set<string>();
  private form: Form | null = null;
  constructor(private readonly tree: HTMLElement, private readonly name: HTMLElement, private readonly body: HTMLElement, private readonly send: Send, private readonly picked: (part: number) => void) {}
  choose(part: number): void { const p = this.form?.parts[part]; if (p && p.name !== this.part) { this.part = p.name; this.draw(); } }

  show(form: Form): void {
    this.form = form;
    if (!form.parts.some((p) => p.name === this.part)) this.part = this.part === 'Piston' || this.part === 'Rotor' ? form.parts[1]!.name : this.part === 'Cams' || this.part === 'Ports' ? form.parts[2]!.name : 'Block';
    this.draw();
  }
  private draw(): void {
    const form = this.form; if (!form) return;
    // what the user is in the middle of stays: the focus, and a number typed but not entered
    const at = document.activeElement instanceof HTMLElement && (this.body.contains(document.activeElement) || this.tree.contains(document.activeElement)) ? document.activeElement : null;
    const id = at?.id ?? '', draft = at instanceof HTMLInputElement && at.dataset['draft'] ? at.value : null;
    this.tree.replaceChildren(...form.parts.map((p, k) => {
      const b = make('button', { className: 'flat', id: `part-${p.name.toLowerCase().replace(/ /g, '-')}`, onclick: () => { this.part = p.name; this.draw(); this.picked(k); } }, make('span', {}, p.name), make('span', {}, p.value));
      b.setAttribute('aria-pressed', String(p.name === this.part));
      return make('div', {}, make('i'), b);
    }));
    this.name.textContent = this.part;
    const kids: Node[] = [], hidden: Node[] = [];
    for (const c of form.choices.filter((x) => x.part === this.part)) {
      const row = make('div', { className: 'choice' }, ...c.options.map((o) => { const b = make('button', { id: `c-${c.cmd}-${o.value}`.toLowerCase(), onclick: () => this.send(`${c.cmd},${o.value}`) }, o.label); b.setAttribute('aria-pressed', String(o.on)); return b; }));
      row.setAttribute('role', 'group'); row.setAttribute('aria-label', c.label);
      if (c.more) hidden.push(make('div', { className: 'field' }, make('span', { className: 'name' }, c.label), row)); else kids.push(row);
    }
    for (const f of form.fields.filter((x) => x.part === this.part)) (f.more ? hidden : kids).push(this.field(f));
    for (const t of form.tables.filter((x) => x.part === this.part)) hidden.push(...this.table(t));
    const end = make('div', { className: 'end' }, make('p', {}, form.parts.find((p) => p.name === this.part)?.note ?? ''));
    kids.push(end);
    if (hidden.length) {
      const open = this.more.has(this.part), b = make('button', { id: 'more', onclick: () => { if (open) this.more.delete(this.part); else this.more.add(this.part); this.draw(); } }, open ? 'Less' : 'More');
      b.setAttribute('aria-expanded', String(open));
      end.append(b); if (open) kids.push(...hidden);
    }
    this.body.replaceChildren(...kids);
    if (id) { const e = document.getElementById(id); if (e) { e.focus({ preventScroll: true }); if (draft !== null && e instanceof HTMLInputElement) { e.value = draft; e.dataset['draft'] = '1'; } } }
  }
  private number(id: string, label: string, value: string, commit: (v: string) => void): HTMLInputElement {
    const i = make('input', { id, value, inputMode: 'decimal' }), done = (): void => { if (!i.dataset['draft']) return; delete i.dataset['draft']; commit(i.value.trim() || '?'); if (this.form) setTimeout(() => { if (!i.dataset['draft'] && i.isConnected) this.draw(); }, 150); };
    i.setAttribute('aria-label', label);
    i.addEventListener('input', () => { i.dataset['draft'] = '1'; });
    i.addEventListener('blur', done);
    i.addEventListener('keydown', (e) => { if (e.key === 'Enter') done(); if (e.key === 'Escape') { i.value = value; delete i.dataset['draft']; } });
    return i;
  }
  private field(f: Field): HTMLElement {
    const id = `f-${f.cmd.toLowerCase()}`, now = f.value ?? f.start ?? f.lo, go = (d: number) => (): void => { const v = +(now + d * f.step).toFixed(3); if (d > 0 ? now < f.hi : now > f.lo) this.send(`${f.cmd},${short(Math.min(f.hi, Math.max(f.lo, v)))}`); };
    const input = this.number(id, `${f.label}${f.unit ? ', ' + f.unit : ''}`, f.value === null ? 'own' : short(f.value), (v) => this.send(`${f.cmd},${v}`));
    const b = (s: string, t: string, d: number): HTMLButtonElement => { const e = make('button', { id: `${id}-${d > 0 ? 'up' : 'down'}`, onclick: go(d) }, s); e.setAttribute('aria-label', `${t} ${f.label.toLowerCase()}`); return e; };
    return make('div', { className: 'field' }, make('label', { htmlFor: id }, make('span', {}, f.label), make('span', {}, `${short(f.lo)} to ${short(f.hi)}${f.unit ? ' ' + f.unit : ''}`)), make('div', {}, b('−', 'Lower', -1), input, b('+', 'Raise', 1)));
  }
  private table(t: Table): Node[] {
    const cols = t.load.length ? t.load : [NaN], head = make('tr', {}, make('th', {}, 'rpm'), ...cols.map((l) => make('th', {}, Number.isNaN(l) ? 'deg' : String(l))));
    const rows = t.rpm.map((r, i) => make('tr', {}, make('th', {}, String(r)), ...cols.map((l, j) => make('td', {}, this.number(`t-${t.cmd}-${r}-${j}`.toLowerCase(), `${t.label}, ${r} rpm${Number.isNaN(l) ? '' : `, ${l} bar`}`, short(t.v[j * t.rpm.length + i]!), (v) => this.send(`${t.cmd},${r},${Number.isNaN(l) ? '' : l + ','}${v}`))))));
    const table = make('table', { className: t.set ? '' : 'off' }, make('thead', {}, head), make('tbody', {}, ...rows));
    const out: Node[] = [make('span', { className: 'name' }, t.label), table];
    if (t.set && t.load.length) out.push(make('button', { id: `off-${t.cmd.toLowerCase()}`, onclick: () => this.send(`${t.cmd},OFF`) }, 'Remove this table'));
    return out;
  }
}
