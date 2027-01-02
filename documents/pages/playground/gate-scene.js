// Renderer for request.mn. Mana decides which actions run and in what order.
// The VM can finish in milliseconds, so play its cues on a separate visual clock.
class GateScene {
  constructor(figure, japanese, onChange) {
    this.figure = figure;
    this.canvas = figure.querySelector("canvas");
    this.caption = figure.querySelector("figcaption");
    this.ctx = this.canvas.getContext("2d");
    this.ctx.imageSmoothingEnabled = false;
    this.onChange = onChange;
    this.idle = japanese ? "Run で城門の場面を再生" : "Press Run to play the scene";
    if (japanese) this.canvas.setAttribute("aria-label", "城門の前の旅人、門番、釣鐘");
    this.sprites = new Image();
    this.sprites.onload = () => this.draw();
    this.playing = false;
  }

  select(active) {
    this.figure.hidden = !active;
    if (active && !this.sprites.src) this.sprites.src = "../assets/common/gate-sprites.webp";
  }

  stop() {
    if (!this.playing) return;
    cancelAnimationFrame(this.frame);
    this.playing = false;
    this.onChange();
  }

  reset() {
    this.stop();
    delete this.figure.dataset.cue;
    this.caption.textContent = this.idle;
    this.state = { traveler: 76, depth: 0, guard: 607, lift: 0 };
    if (!this.figure.hidden) this.draw();
  }

  play(output) {
    const actions = {
      arrive: { ms: 1050, traveler: 230, depth: 0 },
      halt: { ms: 1100, guard: 536 },
      ring: { ms: 1300 },
      pass: { ms: 900, guard: 607 },
      open: { ms: 1100, lift: 1 },
      enter: { ms: 1650, traveler: 406, depth: 1 },
    };
    const cues = [];
    // Keep arbitrary print output and unrecognized commands intact. Never
    // interpret a caption as markup or execute user-supplied JavaScript.
    const text = output.textContent.replace(/^@scene ([a-z]+) (.*)$/gm, (line, name, caption) => {
      if (!Object.hasOwn(actions, name)) return line;
      if (cues.length < 60) cues.push({ name, caption, action: actions[name] });
      return caption;
    });
    if (!cues.length) return;
    output.textContent = text;
    const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    this.playing = true;
    this.onChange();
    const next = () => {
      const cue = cues.shift();
      if (!cue) {
        this.stop();
        return;
      }
      this.figure.dataset.cue = cue.name;
      this.caption.textContent = cue.caption;
      const initial = { ...this.state };
      const start = performance.now();
      const tick = (now) => {
        const t = Math.min(1, (now - start) / cue.action.ms);
        const walk = cue.action.traveler !== undefined;
        const progress = reduced ? 1 : Math.min(1, t * (walk ? 1 : 1.6));
        const distance = walk ? progress : progress * progress * (3 - 2 * progress);
        for (const key of Object.keys(initial)) {
          if (cue.action[key] !== undefined) {
            this.state[key] = initial[key] + (cue.action[key] - initial[key]) * distance;
          }
        }
        const swing = cue.name === "ring" && !reduced ? Math.sin(t * Math.PI * 5) * (1 - t) : 0;
        this.draw(walk && progress < 1 ? (now - start) / 120 : 0, swing);
        if (t < 1) this.frame = requestAnimationFrame(tick);
        else next();
      };
      this.frame = requestAnimationFrame(tick);
    };
    next();
  }

  draw(step = 0, swing = 0) {
    const ctx = this.ctx;
    const { lift, traveler, guard, depth } = this.state;
    ctx.clearRect(0, 0, 768, 512);
    this.drawGate(lift);
    if (!this.sprites.naturalWidth) return;

    // Six square cells: three walking poses above, guards and bell below.
    const sprite = (column, row, x, y, size) => {
      const cell = this.sprites.width / 3;
      ctx.drawImage(this.sprites, column * cell, row * cell, cell, cell,
        Math.round(x - size / 2), Math.round(y), size, size);
    };
    ctx.save();
    ctx.translate(384, 23);
    ctx.rotate(swing * 0.55);
    sprite(2, 1, 0, -25, 196);
    ctx.restore();

    const shadow = (x, y, width) => {
      ctx.fillStyle = "#120d34aa";
      ctx.beginPath();
      ctx.ellipse(x, y, width, width / 6, 0, 0, 2 * Math.PI);
      ctx.fill();
    };
    shadow(guard, 438, 63);
    sprite(0, 1, guard, 237, 224);
    const size = Math.round(212 - 146 * depth);
    const ground = 452 - 55 * depth;
    const pose = [0, 1, 0, 2][Math.floor(step) % 4];
    shadow(traveler, ground, size * 0.26);
    sprite(pose, 0, traveler, ground - size * 0.84 - (pose ? 3 : 0), size);
  }

  drawGate(lift) {
    const ctx = this.ctx;
    ctx.save();
    ctx.beginPath();
    ctx.moveTo(177, 410);
    ctx.lineTo(177, 195);
    ctx.bezierCurveTo(185, 6, 568, 6, 578, 195);
    ctx.lineTo(578, 410);
    ctx.clip();
    ctx.translate(0, -Math.round(lift * 266));
    // Iron portcullis, clipped to the stone arch.
    for (let x = 183; x < 580; x += 39) {
      ctx.fillStyle = "#100f25";
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x + 14, 0);
      ctx.lineTo(x + 14, 385);
      ctx.lineTo(x + 7, 406);
      ctx.lineTo(x, 385);
      ctx.fill();
      ctx.fillStyle = "#494064";
      ctx.fillRect(x + 2, 0, 8, 385);
      ctx.fillStyle = "#a47374";
      ctx.fillRect(x + 2, 0, 2, 385);
    }
    for (let y = 20; y < 382; y += 54) {
      ctx.fillStyle = "#16122c";
      ctx.fillRect(170, y, 416, 16);
      ctx.fillStyle = "#514463";
      ctx.fillRect(170, y + 2, 416, 10);
      for (let x = 187; x < 580; x += 39) {
        ctx.fillStyle = "#211a36";
        ctx.fillRect(x, y + 4, 7, 7);
        ctx.fillStyle = "#ac97a9";
        ctx.fillRect(x + 1, y + 4, 4, 3);
      }
    }
    ctx.restore();
  }
}
