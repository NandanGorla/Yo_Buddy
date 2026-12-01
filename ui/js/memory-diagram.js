// The same memory sketch appears in the example, Appearance and the live lesson.
// Keep text in the DOM so it can scale independently of the drawing.
class MemoryDiagram extends HTMLElement {
  connectedCallback() {
    if (!this.canvas) {
      this.canvas = document.createElement('canvas');
      this.canvas.setAttribute('aria-hidden', 'true');
      this.append(this.canvas);
      for (const name of ['pointer', 'target', 'value']) {
        const label = document.createElement('span');
        label.className = 'diagram-' + name;
        this.append(label);
      }
      this.setFocus({ pointer: 'p', target: 'score', value: 42 });
    }
    this.resize = new ResizeObserver(() => this.draw());
    this.resize.observe(this);
    this.theme = new MutationObserver(() => this.draw());
    this.theme.observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
    this.contrast = matchMedia('(forced-colors: active)');
    this.redraw = () => this.draw();
    this.contrast.addEventListener('change', this.redraw);
  }

  disconnectedCallback() {
    this.resize.disconnect();
    this.theme.disconnect();
    this.contrast.removeEventListener('change', this.redraw);
  }

  setFocus({ pointer, target, value }, animate = false) {
    this.querySelector('.diagram-pointer').textContent = pointer;
    this.querySelector('.diagram-target').textContent = target;
    const number = this.querySelector('.diagram-value');
    number.textContent = String(value);
    number.classList.toggle('wide-value', String(value).length > 5);
    if (animate && !matchMedia('(prefers-reduced-motion: reduce)').matches) {
      number.animate([{ transform: 'translateY(3px)', opacity: 0.55 }, { transform: 'none', opacity: 1 }],
        { duration: 180, easing: 'ease-out' });
    }
  }

  draw() {
    const width = this.clientWidth, height = this.clientHeight;
    if (!width || !height) return;
    const ratio = window.devicePixelRatio || 1;
    this.canvas.width = Math.ceil(width * ratio);
    this.canvas.height = Math.ceil(height * ratio);
    const ctx = this.canvas.getContext('2d');
    if (!ctx) return;
    ctx.scale(this.canvas.width / 360, this.canvas.height / 150);
    const styles = getComputedStyle(this);
    const ink = styles.color;
    const accent = getComputedStyle(this.querySelector('.diagram-value')).color;
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';
    function polygon(points, fill, alpha = 1) {
      ctx.beginPath();
      points.forEach(([x, y], i) => i ? ctx.lineTo(x,y) : ctx.moveTo(x,y));
      ctx.closePath();
      if (fill) {
        ctx.fillStyle = fill;
        ctx.globalAlpha = alpha;
        ctx.fill();
        ctx.globalAlpha = 1;
      }
      ctx.strokeStyle = ink;
      ctx.lineWidth = 1.25;
      ctx.stroke();
    }
    // One storage cell in axonometric projection. The front holds its current value.
    polygon([[183,53],[219,31],[332,31],[296,53]], ink, .08);
    polygon([[296,53],[332,31],[332,99],[296,121]], ink, .14);
    polygon([[183,53],[296,53],[296,121],[183,121]], null);
    ctx.save();
    ctx.clip(new Path2D('M296 53L332 31V99L296 121Z'));
    ctx.strokeStyle = ink;
    ctx.globalAlpha = .23;
    ctx.lineWidth = .7;
    for (let x = 273; x < 420; x += 5) {
      ctx.beginPath(); ctx.moveTo(x,24); ctx.lineTo(x - 62,132); ctx.stroke();
    }
    ctx.restore();
    // A single continuous leader links the pointer to that cell.
    ctx.strokeStyle = accent;
    ctx.lineWidth = 2;
    ctx.beginPath(); ctx.moveTo(66,51); ctx.bezierCurveTo(117,50,93,92,145,92);
    ctx.lineTo(177,92); ctx.moveTo(167,87); ctx.lineTo(177,92); ctx.lineTo(167,97); ctx.stroke();
    ctx.fillStyle = accent;
    ctx.beginPath(); ctx.arc(66,51,2.7,0,Math.PI*2); ctx.fill();
  }
}

customElements.define('memory-diagram', MemoryDiagram);
