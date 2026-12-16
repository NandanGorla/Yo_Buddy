import * as bridge from './bridge.js';
import { canvasSceneRenderer } from './canvas-scene.js';
import { applyTheme } from './theme.js';

const byId = id => document.getElementById(id);
const canvas = byId('canvas');
const scene = byId('scene');
const ink = byId('ink');
const renderScene = canvasSceneRenderer(canvas, scene, ink);
const example = byId('example');
const exampleError = byId('example-error');
const axisSelection = byId('axis-selection');
let panelOptions;
let stroke;
let pointer;
let points;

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
  stroke = document.createElementNS('http://www.w3.org/2000/svg', 'polyline');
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
function markSelectedAxis() {
  for (const node of scene.querySelectorAll('.selected-axis')) node.classList.remove('selected-axis');
  if (!axisSelection.value) return;
  // The prepared cube emits local XYZ then world XYZ, each with a matching label.
  const index = axisSelection.selectedIndex - 1;
  scene.querySelectorAll('.arrow')[index]?.classList.add('selected-axis');
  scene.querySelectorAll('text')[index]?.classList.add('selected-axis');
}
bridge.on('canvas.scene', payload => {
  renderScene(payload);
  markSelectedAxis();
  updateInkTools();
});
example.onchange = () => {
  exampleError.hidden = true;
  bridge.send('lesson.control', { action: example.value });
  example.value = '';
};
axisSelection.onchange = () => bridge.send('lesson.axis_select', { axis: axisSelection.value });
bridge.on('host.error', ({ code, message }) => {
  if (code === 'lesson_example_busy' || code === 'lesson_example_invalid') {
    exampleError.textContent = message;
    exampleError.hidden = false;
  }
});
const controls = document.querySelectorAll('[data-lesson]');
bridge.on('lesson.state', ({ step, count, caption, playing, rotatable, prepared = false,
  axis_selectable = false, selected_axis = '', axis_locked = false }) => {
  scene.classList.toggle('prepared', prepared);
  exampleError.hidden = true;
  byId('lesson').hidden = !count;
  byId('lesson-position').hidden = axis_selectable;
  axisSelection.hidden = !axis_selectable;
  axisSelection.disabled = axis_locked;
  axisSelection.value = axis_selectable ? selected_axis : '';
  markSelectedAxis();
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
