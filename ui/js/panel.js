import * as bridge from './bridge.js';
import { applyTheme } from './theme.js';

const byId = id => document.getElementById(id);
const canvas = byId('canvas');
const scene = byId('scene');
const ink = byId('ink');
let panelOptions;
let stroke;
let pointer;
let points;

function svgElement(tag, attrs) {
  const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
  for (const [key, value] of Object.entries(attrs)) node.setAttribute(key, value);
  return node;
}

function drawShape(shape) {
  const { type, x, y, width, height } = shape;
  switch (type) {
    case 'label': {
      const label = svgElement('text', { x, y });
      label.textContent = shape.text;
      return label;
    }
    case 'line':
      return svgElement('line', { class: type, x1: shape.x1, y1: shape.y1, x2: shape.x2, y2: shape.y2 });
    case 'arrow':
      return svgElement('line', { class: type, x1: shape.x1, y1: shape.y1, x2: shape.x2,
        y2: shape.y2, 'marker-end': 'url(#arrowhead)' });
    case 'circle':
      return svgElement('circle', { class: type, cx: x, cy: y, r: shape.radius });
    default:
      return svgElement('rect', { class: type, x, y, width, height, rx: 6 });
  }
}

function updateInkTools() {
  const hasInk = Boolean(ink.childElementCount);
  byId('undo').disabled = byId('clear-ink').disabled = !hasInk;
  byId('canvas-hint').hidden = hasInk || Boolean(scene.childElementCount);
}

// Both the lesson and the pen use the same coordinates as the canvas resizes.
function penPoint(event) {
  const p = canvas.createSVGPoint();
  p.x = event.clientX;
  p.y = event.clientY;
  return p.matrixTransform(canvas.getScreenCTM().inverse());
}

canvas.addEventListener('pointerdown', event => {
  if (event.button !== 0 || stroke || ink.childElementCount >= 512) return;
  event.preventDefault();
  pointer = event.pointerId;
  canvas.setPointerCapture(pointer);
  points = 1;
  const p = penPoint(event);
  stroke = svgElement('polyline', {});
  stroke.points.appendItem(p);
  stroke.points.appendItem(p);
  ink.append(stroke);
  updateInkTools();
});
canvas.addEventListener('pointermove', event => {
  if (!stroke || event.pointerId !== pointer || points >= 4096) return;
  stroke.points.appendItem(penPoint(event));
  ++points;
});
function endStroke(event) {
  if (event.pointerId === pointer) stroke = null;
}
canvas.addEventListener('pointerup', endStroke);
canvas.addEventListener('pointercancel', endStroke);
canvas.addEventListener('lostpointercapture', event => {
  if (!event.buttons) endStroke(event);
});
canvas.addEventListener('pointerleave', event => {
  if (!canvas.hasPointerCapture(event.pointerId)) endStroke(event);
});
byId('undo').onclick = () => { ink.lastElementChild?.remove(); updateInkTools(); };
byId('clear-ink').onclick = () => { ink.replaceChildren(); updateInkTools(); };

bridge.on('app.state', state => {
  const theme = state.themes.find(t => t.id === state.theme) || state.themes[0];
  if (document.documentElement.dataset.theme !== theme.id) applyTheme(theme);
  panelOptions = state.panel;
  byId('pin-button').setAttribute('aria-pressed', String(panelOptions.pinned));
  byId('pin-button').textContent = panelOptions.pinned ? 'Pinned' : 'Pin';
});
bridge.on('canvas.scene', ({ shapes }) => {
  scene.replaceChildren(...shapes.map(drawShape));
  const paper = shapes.find(shape => shape.type === 'backdrop');
  if (paper) {
    const margin = 24;
    canvas.setAttribute('viewBox', [paper.x - margin, paper.y - margin,
      paper.width + 2 * margin, paper.height + 2 * margin].join(' '));
  } else if (shapes.length) {
    const box = scene.getBBox();
    const left = Math.min(0, box.x - 8), top = Math.min(0, box.y - 8);
    canvas.setAttribute('viewBox', [left, top, Math.max(576, box.x + box.width + 8) - left,
      Math.max(352, box.y + box.height + 8) - top].join(' '));
  } else if (!ink.childElementCount) {
    canvas.setAttribute('viewBox', '0 0 576 352');
  }
  updateInkTools();
});
const controls = document.querySelectorAll('[data-lesson]');
bridge.on('lesson.state', ({ step, count, caption, playing, rotatable }) => {
  byId('lesson').hidden = !count;
  byId('lesson-position').textContent = count ? 'Step ' + step + ' of ' + count : '';
  byId('lesson-sentence').textContent = caption;
  for (const button of controls) {
    const action = button.dataset.lesson;
    if (action.startsWith('rotate_')) button.hidden = !rotatable;
    button.disabled = (action === 'previous' && step <= 1) || (action === 'next' && step >= count) ||
      (action === 'pause' && !playing);
  }
});
for (const button of controls) {
  button.onclick = () => bridge.send('lesson.control', { action: button.dataset.lesson });
}
byId('pin-button').onclick = () => {
  if (panelOptions) bridge.send('settings.set_panel', { ...panelOptions, pinned: !panelOptions.pinned });
};
byId('hide-button').onclick = () => bridge.send('window.hide');
document.addEventListener('keydown', event => {
  if (event.key === 'Escape') bridge.send('window.hide');
});
bridge.on('ui.focus_input', () => canvas.focus());
bridge.start();
bridge.send('app.ready');
