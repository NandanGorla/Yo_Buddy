import assert from 'node:assert/strict';
import test from 'node:test';
import { canvasSceneRenderer } from '../ui/js/canvas-scene.js';
import { validateHostMessage } from '../ui/js/protocol.js';

function pose(x) {
  return [
    { type: 'label', x, y: 60, text: 'Centre' },
    { type: 'arrow', x1: x - 50, y1: 50, x2: x, y2: 50 },
    { type: 'circle', x, y: 50, radius: 10 + x / 10 },
  ];
}
const frames = [pose(0), pose(700), pose(200)];
const payload = { shapes: frames.at(-1), frames };

test('the bridge accepts static and bounded animated scenes with corresponding poses', () => {
  const accepts = p => validateHostMessage({ v: 1, type: 'canvas.scene', payload: p }).ok;
  assert(accepts({ shapes: [] }));
  assert(accepts({ shapes: frames[0] }));
  assert(accepts(payload));
  for (const invalid of [
    [], [frames[0]], Array(10).fill(payload.shapes), [[], payload.shapes],
    [[...frames[0]].reverse(), payload.shapes], [frames[0], pose(201)],
    [[{ ...frames[0][0], x: Infinity }, ...frames[0].slice(1)], payload.shapes],
  ]) assert.equal(accepts({ shapes: payload.shapes, frames: invalid }), false);
});

// Minimal SVG fixture to observe scheduling and geometry writes. The browser supplies real text
// metrics. The fixture records every circle present at the moment those extents are requested.
class Svg {
  constructor(tag) { this.tag = tag; }
  children = [];
  attrs = new Map();
  get childElementCount() { return this.children.length; }
  setAttribute(k, v) { this.attrs.set(k, String(v)); }
  getAttribute(k) { return this.attrs.get(k); }
  append(...nodes) { for (const node of nodes) { this.children.push(node); node.parent = this; } }
  replaceChildren(...nodes) { this.children = []; this.append(...nodes); }
  remove() { this.parent.children = this.parent.children.filter(node => node !== this); }
  getBBox() {
    const circles = [];
    function collect(node) {
      if (node.tag === 'circle') circles.push(Number(node.getAttribute('cx')));
      node.children.forEach(collect);
    }
    collect(this);
    return { x: -50, y: 20, width: Math.max(0, ...circles) + 50, height: 100 };
  }
}

test('action playback interpolates, keeps the viewport and ink stable, and cancels stale frames', t => {
  let now = 0, next = 0, onPreferenceChange;
  const pending = new Map();
  const preference = { matches: false, addEventListener(type, cb) { onPreferenceChange = cb; } };
  const globals = {
    window: { matchMedia: () => preference }, document: { createElementNS: (_, tag) => new Svg(tag) },
    requestAnimationFrame: cb => { pending.set(++next, cb); return next; },
    cancelAnimationFrame: id => pending.delete(id),
  };
  for (const [key, value] of Object.entries(globals)) {
    Object.defineProperty(globalThis, key, { configurable: true, value });
    t.after(() => { delete globalThis[key]; });
  }
  t.mock.method(performance, 'now', () => now);
  function tick(time) {
    now = time;
    const callbacks = [...pending.values()];
    pending.clear();
    callbacks.forEach(cb => cb(time));
  }

  const canvas = new Svg('svg'), scene = new Svg('g'), ink = new Svg('g');
  ink.append(new Svg('polyline'));
  const render = canvasSceneRenderer(canvas, scene, ink);
  render(payload);
  const [arrow, circle, label] = scene.children;
  const view = canvas.getAttribute('viewBox');
  assert.equal(view, '-58 0 766 352'); // includes the middle pose beyond the final pose
  assert.equal(label.tag, 'text');
  assert.equal(label.textContent, 'Centre');
  assert.equal(circle.getAttribute('cx'), '0');
  tick(75);
  assert.equal(circle.getAttribute('cx'), '109.375'); // first action, smoothstep at one quarter
  assert.equal(label.getAttribute('x'), circle.getAttribute('cx'));
  assert.equal(arrow.getAttribute('x2'), circle.getAttribute('cx'));
  tick(300);
  assert.equal(circle.getAttribute('cx'), '700');
  tick(450);
  assert.equal(circle.getAttribute('r'), '55');
  tick(650);
  assert.equal(circle.getAttribute('cx'), '200');
  assert.equal(canvas.getAttribute('viewBox'), view);
  assert.equal(pending.size, 0);

  render(payload);
  const stale = [...pending.values()][0];
  render({ shapes: pose(123) });
  stale(800);
  assert.equal(scene.children[1].getAttribute('cx'), '123');
  assert.equal(pending.size, 0);
  render(payload);
  preference.matches = true;
  onPreferenceChange();
  assert.equal(scene.children[1].getAttribute('cx'), '200');
  assert.equal(pending.size, 0);
  render(payload);
  assert.equal(pending.size, 0);
  assert.equal(scene.children[1].getAttribute('cx'), '200');
  preference.matches = false;
  render(payload);
  render({ shapes: [] });
  assert.equal(scene.childElementCount, 0);
  assert.equal(ink.childElementCount, 1);
  assert.equal(pending.size, 0);
  assert.equal(canvas.getAttribute('viewBox'), view);
});
