const SVG_NS = 'http://www.w3.org/2000/svg';
const ACTION_MS = 300;
const endpoints = [['x1', 'x1'], ['y1', 'y1'], ['x2', 'x2'], ['y2', 'y2']];
const position = [['x', 'x'], ['y', 'y']];
const rectangle = [...position, ['width', 'width'], ['height', 'height']];
const attributes = {
  line: endpoints, arrow: endpoints, circle: [['x', 'cx'], ['y', 'cy'], ['radius', 'r']],
  label: position, highlight: rectangle, backdrop: rectangle,
};
const tags = { line: 'line', arrow: 'line', circle: 'circle', label: 'text', highlight: 'rect', backdrop: 'rect' };

function createShape(shape) {
  const node = document.createElementNS(SVG_NS, tags[shape.type]);
  if (shape.type === 'label') node.textContent = shape.text;
  else node.setAttribute('class', shape.type);
  if (shape.type === 'arrow') node.setAttribute('marker-end', 'url(#arrowhead)');
  if (tags[shape.type] === 'rect') node.setAttribute('rx', 6);
  for (const [field, attr] of attributes[shape.type]) node.setAttribute(attr, shape[field]);
  return node;
}

function updateFrame(nodes, from, to, progress) {
  for (let index = 0; index < nodes.length; index++) {
    const node = nodes[index], start = from[index], end = to[index];
    for (const [field, attr] of attributes[start.type]) {
      const value = progress === 1 ? end[field] : start[field] + (end[field] - start[field]) * progress;
      if (node.getAttribute(attr) !== String(value)) node.setAttribute(attr, value);
    }
    if (start.type === 'label') {
      const text = progress === 1 ? end.text : start.text;
      if (node.textContent !== text) node.textContent = text;
    }
  }
}

function fitScene(canvas, scene, shapes, frames, ink) {
  const paper = shapes.find(shape => shape.type === 'backdrop');
  if (!frames && paper) {
    canvas.setAttribute('viewBox', [paper.x - 24, paper.y - 24, paper.width + 48, paper.height + 48].join(' '));
    return;
  }
  if (!shapes.length) {
    if (!ink.childElementCount) canvas.setAttribute('viewBox', '0 0 576 352');
    return;
  }
  // Measure all poses in one layout, including the browser's actual text extents.
  // The temporary nodes are removed before paint. Interpolated coordinates stay inside this union.
  let poses;
  if (frames) {
    poses = document.createElementNS(SVG_NS, 'g');
    for (const frame of frames) {
      for (const shape of frame) poses.append(createShape(shape));
    }
    scene.append(poses);
  }
  const box = scene.getBBox();
  poses?.remove();
  const margin = paper ? 24 : 8;
  let left = box.x - margin, top = box.y - margin;
  let right = box.x + box.width + margin, bottom = box.y + box.height + margin;
  if (!paper) {
    left = Math.min(0, left);
    top = Math.min(0, top);
    right = Math.max(576, right);
    bottom = Math.max(352, bottom);
  }
  canvas.setAttribute('viewBox', [left, top, right - left, bottom - top].join(' '));
}

// Each received scene owns its animation. The ink layer stays in the same SVG coordinate system.
export function canvasSceneRenderer(canvas, scene, ink) {
  const reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  let active = null;

  function cancel() {
    if (!active) return;
    cancelAnimationFrame(active.request);
    active = null;
  }
  reducedMotion.addEventListener('change', () => {
    if (reducedMotion.matches && active) {
      updateFrame(active.nodes, active.final, active.final, 1);
      cancel();
    }
  });

  return ({ shapes, frames }) => {
    cancel();
    const animate = frames && !reducedMotion.matches;
    const initial = animate ? frames[0] : shapes;
    const nodes = initial.map(createShape);
    scene.replaceChildren(...nodes.filter((_, i) => initial[i].type !== 'label'),
      ...nodes.filter((_, i) => initial[i].type === 'label'));
    fitScene(canvas, scene, initial, frames, ink);
    if (!animate) return;

    const motion = { nodes, final: shapes, request: null };
    active = motion;
    const start = performance.now();
    function advance(now) {
      if (active !== motion) return;
      const elapsed = Math.max(0, (now - start) / ACTION_MS);
      if (elapsed >= frames.length - 1) {
        updateFrame(nodes, shapes, shapes, 1);
        active = null;
        return;
      }
      const action = Math.floor(elapsed);
      const t = elapsed - action;
      updateFrame(nodes, frames[action], frames[action + 1], t * t * (3 - 2 * t));
      motion.request = requestAnimationFrame(advance);
    }
    motion.request = requestAnimationFrame(advance);
  };
}
