(() => {
  // Fala tocada junto com o "boom". Para trocar, mude o caminho; '' desliga.
  const VOICE_FILE = 'audio/dannig_19_02.ogg';
  // Navegador sem ogg (ex.: Safari): fica só o boom, sem erro.
  const voice = VOICE_FILE && new Audio().canPlayType('audio/ogg; codecs="vorbis"') ? new Audio(VOICE_FILE) : null;
  if (voice) { voice.preload = 'auto'; voice.volume = .8; }
  const calm = () => matchMedia('(prefers-reduced-motion: reduce)').matches;

  // ---- pavio: corda trançada desenhada em canvas, serpenteando entre os cards; queima conforme a rolagem ----
  const el = (tag, cls, parent) => { const d = parent.appendChild(document.createElement(tag)); d.className = cls; d.setAttribute('aria-hidden', 'true'); return d; };
  const goal = document.querySelector('.card.dl a.btn[href$=".exe"]');
  const cv = el('canvas', 'fuse', document.body), ctx = cv.getContext('2d');
  const keg = el('div', 'keg', goal.parentElement);
  let W = 10, R = 15, dpr = 1, pts = [], knots = [], art = {};
  // posição na página sem contar o deslize de entrada dos blocos
  const pos = e => { let x = 0, y = 0, n = e; while (n) { x += n.offsetLeft; y += n.offsetTop; n = n.offsetParent; } return {x, y, w: e.offsetWidth, h: e.offsetHeight}; };
  const sprite = (w, h, paint) => { const c = document.createElement('canvas'); c.width = Math.ceil(w * dpr); c.height = Math.ceil(h * dpr); const g = c.getContext('2d'); g.scale(dpr, dpr); g.translate(w / 2, h / 2); paint(g); return {c, w, h}; };
  // um gomo torcido da corda (a corda "corre" para baixo)
  const lobe = (g, w, [dark, mid, light]) => {
    g.save(); g.rotate(-.62);
    const gr = g.createLinearGradient(0, -w * .34, 0, w * .34);
    gr.addColorStop(0, dark); gr.addColorStop(.38, light); gr.addColorStop(.62, mid); gr.addColorStop(1, dark);
    g.fillStyle = gr; g.beginPath(); g.ellipse(0, 0, w * .6, w * .31, 0, 0, 7); g.fill();
    g.lineWidth = Math.max(.5, w * .05); g.strokeStyle = 'rgba(20,12,6,.85)'; g.stroke(); g.clip();
    for (const [o, c] of [[-.14, dark], [.03, light], [.17, dark]]) { // fibras
      g.strokeStyle = c; g.globalAlpha = .55; g.beginPath(); g.moveTo(-w * .6, w * o); g.quadraticCurveTo(0, w * (o - .09), w * .6, w * o); g.stroke();
    }
    g.restore();
  };
  // nó: voltas da mesma corda cruzadas
  const knot = (tone, W) => sprite(W * 2.3, W * 2.8, g => { // aqui W é o tamanho do nó, para caber na margem
    const loop = (p0, p1, p2) => { for (let i = 0; i <= 11; i++) { const t = i / 11, u = 1 - t;
      const x = u * u * p0[0] + 2 * u * t * p1[0] + t * t * p2[0], y = u * u * p0[1] + 2 * u * t * p1[1] + t * t * p2[1];
      g.save(); g.translate(x * W, y * W); g.rotate(Math.atan2(u * (p1[1] - p0[1]) + t * (p2[1] - p1[1]), u * (p1[0] - p0[0]) + t * (p2[0] - p1[0])) - Math.PI / 2); lobe(g, W * .72, tone); g.restore(); } };
    loop([-.3, -1], [1.1, -.5], [-.4, .05]); loop([.4, -.55], [-1.15, .1], [.35, .5]); loop([-.45, .1], [1.15, .55], [.1, 1]);
  });
  const HEMP = ['#4a2f17', '#a97c43', '#e9c88c'], BURNT = ['#120d0a', '#362a22', '#6a5546'], HOT = ['#5a1c06', '#c4501a', '#ffb35c'];
  const build = () => {
    const root = document.documentElement, cw = root.clientWidth;
    dpr = Math.min(2, devicePixelRatio || 1);
    cv.width = cw * dpr; cv.height = innerHeight * dpr; cv.style.width = cw + 'px'; cv.style.height = innerHeight + 'px';
    const card = pos(document.querySelector('.card.dl')), margin = card.x;
    W = cw <= 600 ? 7.5 : Math.max(10, Math.min(18, margin * .7));
    const off = Math.max(W / 2 + 1, Math.min(34, margin / 2)), K = Math.min(W, (margin - off - 1) / 1.6); // K: nó sem passar da margem
    for (const [n, t] of [['hemp', HEMP], ['burnt', BURNT], ['hot', HOT]]) art[n] = {lobe: sprite(W * 1.35, W * 1.35, g => lobe(g, W, t)), knot: knot(t, K)};
    R = cw <= 600 ? margin - off : W * 1.5; // alcance da faísca, sem cobrir o texto ao lado
    const left = margin - off, right = cw - left, amp = Math.max(0, Math.min(7, off - W / 2 - 5));
    // vãos vazios por onde a corda pode atravessar a página
    const gaps = [...document.querySelectorAll('main section')].map(s => pos(s).y + 28);
    document.querySelectorAll('.feat + .feat, ol.steps > li + li').forEach(e => { const a = pos(e.previousElementSibling), b = pos(e); if (b.y - a.y - a.h >= W + 2) gaps.push((a.y + a.h + b.y) / 2); });
    const b = pos(goal), by = b.y + b.h / 2;
    let cross = [], last = 0;
    for (const y of gaps.sort((p, q) => p - q)) if (y - last > (cw <= 600 ? 1100 : 750) && y < card.y - 300) { cross.push(y); last = y; }
    if (cross.length % 2) cross.pop(); // termina do lado esquerdo, onde está o explosivo
    keg.style.display = '';
    const kegLeft = b.x - keg.offsetWidth - 7, row = pos(goal.parentElement);
    keg.style.left = kegLeft - row.x + 'px'; keg.style.top = by - row.y - keg.offsetHeight / 2 + 'px';
    // traçado
    const step = W * .4, r = 11; pts = []; knots = [];
    let x = left, y = 0, side = 0, prevY = 0;
    const add = (px, py, v) => pts.push({x: px, y: py, v});
    const down = (to, vTo) => { const y0 = y, v0 = pts.length ? pts[pts.length - 1].v : 0, n = Math.max(1, Math.round((to - y0) / step));
      for (let i = 1; i <= n; i++) { const py = y0 + (to - y0) * i / n, edge = Math.min(1, (py - y0) / 60, (to - py) / 60);
        add(x + Math.sin(py / 75) * amp * Math.max(0, edge), py, v0 + (vTo - v0) * i / n); } y = to; };
    const turn = (to, v0, v1) => { const d = Math.sign(to - x), x0 = x, len = Math.abs(to - x0), line = [];
      const arc = (cx, cy, a0, a1) => { for (let i = 1; i <= 4; i++) { const a = a0 + (a1 - a0) * i / 4; line.push([cx + Math.cos(a) * r, cy + Math.sin(a) * r]); } };
      arc(x0 + d * r, y, d > 0 ? Math.PI : 0, d > 0 ? Math.PI / 2 : Math.PI / 2);
      const yy = y + r, n = Math.max(1, Math.round((len - 2 * r) / step));
      for (let i = 1; i <= n; i++) line.push([x0 + d * (r + (len - 2 * r) * i / n), yy]);
      arc(to - d * r, yy + r, -Math.PI / 2, d > 0 ? 0 : -Math.PI);
      line.forEach(([px, py], i) => add(px, py, v0 + (v1 - v0) * (i + 1) / line.length));
      x = to; y = yy + r; };
    for (const gy of cross) { down(gy - r, gy - 130); side ^= 1; turn(side ? right : left, gy - 130, gy + 130); }
    // trecho final: desce e entra no bloco até o barril
    down(by - r, by - r);
    const end = kegLeft - 3;
    if (end - left > r + step) {
      for (let i = 1; i <= 4; i++) { const a = Math.PI - Math.PI / 2 * i / 4; add(left + r + Math.cos(a) * r, by - r + Math.sin(a) * r, by - r + i * 2); }
      const n = Math.max(1, Math.round((end - left - r) / step));
      for (let i = 1; i <= n; i++) add(left + r + (end - left - r) * i / n, by, by + i * .5);
    } else down(by, by);
    // um nó ou outro nos trechos verticais, longe das curvas
    const stops = [0, ...cross, by];
    for (let i = 0; i + 1 < stops.length; i += 2) {
      const ky = stops[i] + (stops[i + 1] - stops[i]) * .55;
      const k = pts.findIndex(p => p.y >= ky);
      if (k > 0 && pts[k].x + K * 1.55 <= margin) knots.push(k);
    }
    draw();
  };
  let burnAt = 0, tick = 0;
  const draw = () => {
    if (!pts.length || calm()) return;
    const max = document.documentElement.scrollHeight - innerHeight, sy = scrollY, p = max > 0 ? Math.min(1, Math.max(0, sy / max)) : 1;
    const aim = sy + innerHeight * (.14 + .46 * p);
    let lo = 0, hi = pts.length - 1;
    while (lo < hi) { const m = (lo + hi + 1) >> 1; if (pts[m].v <= aim) lo = m; else hi = m - 1; }
    const finish = Math.max(0, 1 - (max - sy) / 220); // no fim da página a brasa chega ao barril
    burnAt = Math.round(lo + (pts.length - 1 - lo) * finish);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0); ctx.clearRect(0, 0, cv.width, cv.height);
    const seen = q => q.y - sy > -40 && q.y - sy < innerHeight + 40;
    const stamp = (i, spr) => { const q = pts[i], a = pts[Math.max(0, i - 1)], b = pts[Math.min(pts.length - 1, i + 1)];
      ctx.save(); ctx.translate(q.x, q.y - sy); ctx.rotate(Math.atan2(b.y - a.y, b.x - a.x) - Math.PI / 2); ctx.drawImage(spr.c, -spr.w / 2, -spr.h / 2, spr.w, spr.h); ctx.restore(); };
    const tone = i => i > burnAt ? art.hemp : burnAt - i < 7 ? art.hot : art.burnt;
    for (let i = pts.length - 1; i >= 0; i--) if (seen(pts[i])) stamp(i, tone(i).lobe);
    for (const k of knots) if (seen(pts[k])) stamp(k, tone(k).knot);
    // brasa e faíscas na ponta
    const q = pts[burnAt], qx = q.x, qy = q.y - sy, s = R * (.85 + (tick % 2) * .15);
    const gr = ctx.createRadialGradient(qx, qy, 0, qx, qy, s);
    gr.addColorStop(0, '#fffbe0'); gr.addColorStop(.28, '#ffc342'); gr.addColorStop(.6, 'rgba(255,100,20,.45)'); gr.addColorStop(1, 'rgba(255,80,0,0)');
    ctx.fillStyle = gr; ctx.beginPath(); ctx.arc(qx, qy, s, 0, 7); ctx.fill();
    ctx.lineCap = 'round'; ctx.lineWidth = 1.4;
    for (let i = 0; i < 6; i++) { const a = i * 1.05 + tick * 2.4, d = R * (.45 + ((tick * 7 + i * 5) % 9) / 9 * .35);
      ctx.strokeStyle = i % 2 ? '#ffd766' : '#ff8a2a'; ctx.beginPath(); ctx.moveTo(qx + Math.cos(a) * d * .55, qy + Math.sin(a) * d * .55); ctx.lineTo(qx + Math.cos(a) * d * 1.25, qy + Math.sin(a) * d * 1.25); ctx.stroke(); }
    keg.classList.toggle('lit', burnAt >= pts.length - 1);
    cv.dataset.burn = burnAt + '/' + pts.length;
  };
  let queued = 0, rebuild = 0;
  const later = () => { queued = queued || requestAnimationFrame(() => { queued = 0; draw(); }); };
  const relayout = () => { cancelAnimationFrame(rebuild); rebuild = requestAnimationFrame(build); };
  addEventListener('scroll', later, {passive: true}); addEventListener('resize', relayout); addEventListener('load', relayout);
  if ('ResizeObserver' in window) new ResizeObserver(relayout).observe(document.body);
  setInterval(() => { if (!document.hidden) { tick++; draw(); } }, 110); // faísca viva
  build();

  // ---- "boom" sintetizado: estouro de ruído grave + pancada ----
  const boomSound = ac => {
    const t = ac.currentTime, out = ac.createGain(); out.gain.value = .35; out.connect(ac.destination);
    const len = Math.floor(ac.sampleRate * .7), buf = ac.createBuffer(1, len, ac.sampleRate), d = buf.getChannelData(0);
    for (let i = 0; i < len; i++) d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / len, 2);
    const noise = ac.createBufferSource(); noise.buffer = buf;
    const low = ac.createBiquadFilter(); low.type = 'lowpass';
    low.frequency.setValueAtTime(1800, t); low.frequency.exponentialRampToValueAtTime(90, t + .6);
    noise.connect(low).connect(out); noise.start(t);
    const osc = ac.createOscillator(), g = ac.createGain();
    osc.frequency.setValueAtTime(120, t); osc.frequency.exponentialRampToValueAtTime(35, t + .4);
    g.gain.setValueAtTime(1, t); g.gain.exponentialRampToValueAtTime(.001, t + .5);
    osc.connect(g).connect(out); osc.start(t); osc.stop(t + .5);
  };
  let ac;
  const sound = () => {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (AC) { ac = ac || new AC(); ac.resume(); boomSound(ac); }
    if (voice) { voice.currentTime = 0; voice.play().catch(() => {}); }
  };

  // ---- faíscas e fumaça em canvas, só em volta do ponto clicado ----
  const blast = (x, y) => {
    const c = document.body.appendChild(document.createElement('canvas'));
    c.className = 'boom'; c.setAttribute('aria-hidden', 'true');
    const k = Math.min(2, devicePixelRatio || 1); c.width = innerWidth * k; c.height = innerHeight * k;
    const g = c.getContext('2d'); g.scale(k, k);
    const colors = ['#ffd766', '#ff9d2e', '#ff5a1f', '#69afff'];
    const bits = Array.from({length: 56}, (_, i) => {
      const a = Math.random() * Math.PI * 2, v = 80 + Math.random() * 300;
      return {vx: Math.cos(a) * v, vy: Math.sin(a) * v - 90, r: 1.5 + Math.random() * 3, c: colors[i % 4]};
    });
    const smoke = Array.from({length: 9}, () => ({dx: Math.random() * 60 - 30, dy: Math.random() * 30 - 15, r: 12 + Math.random() * 16}));
    const start = performance.now(), DUR = 800;
    const glow = (r, alpha) => {
      const gr = g.createRadialGradient(x, y, 0, x, y, r);
      gr.addColorStop(0, `rgba(255,214,120,${alpha})`); gr.addColorStop(.5, `rgba(255,130,30,${alpha * .6})`); gr.addColorStop(1, 'rgba(255,90,20,0)');
      g.fillStyle = gr; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill();
    };
    const frame = now => {
      const s = Math.max(0, now - start) / 1000, p = s * 1000 / DUR;
      g.clearRect(0, 0, innerWidth, innerHeight);
      if (p >= 1) return c.remove();
      g.globalAlpha = .35 * (1 - p); g.fillStyle = '#6b6560';
      for (const m of smoke) { g.beginPath(); g.arc(x + m.dx * (1 + p * 2), y + m.dy - p * 50, m.r * (.5 + p), 0, 7); g.fill(); }
      g.globalAlpha = 1;
      if (p < .35) glow(30 + p * 200, .7 * (1 - p / .35)); // clarão pequeno, nunca a tela toda
      g.globalAlpha = 1 - p; g.lineCap = 'round';
      for (const b of bits) {
        const px = x + b.vx * s, py = y + b.vy * s + 320 * s * s;
        g.strokeStyle = b.c; g.lineWidth = b.r; g.beginPath(); g.moveTo(px, py);
        g.lineTo(px - b.vx * .025, py - (b.vy + 640 * s) * .025); g.stroke();
      }
      g.globalAlpha = 1;
      requestAnimationFrame(frame);
    };
    requestAnimationFrame(frame);
  };

  // ---- botões de download: o link segue normal (sem preventDefault e sem espera) ----
  document.querySelectorAll('a.btn[href$=".exe"]').forEach(btn => btn.addEventListener('click', e => {
    try { sound(); } catch {}
    if (calm()) return;
    const r = btn.getBoundingClientRect();
    blast(e.detail ? e.clientX : r.left + r.width / 2, e.detail ? e.clientY : r.top + r.height / 2);
    btn.classList.remove('kick'); void btn.offsetWidth; btn.classList.add('kick');
  }));
})();
