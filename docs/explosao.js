(() => {
  // Fala tocada no clique. Para trocar, mude o caminho; '' desliga.
  const VOICE_FILE = 'audio/dannig_19_02.ogg';
  // Navegador sem ogg (ex.: Safari): fica sem som, sem erro.
  const voice = VOICE_FILE && new Audio().canPlayType('audio/ogg; codecs="vorbis"') ? new Audio(VOICE_FILE) : null;
  if (voice) { voice.preload = 'auto'; voice.volume = .8; }
  const mute = document.querySelector('button.mute');
  let muted = false;
  try { muted = localStorage.getItem('voiceMuted') === '1'; } catch {}
  const showMute = () => { mute.setAttribute('aria-pressed', muted); mute.title = 'Voice on download click: ' + (muted ? 'off' : 'on'); };
  if (mute && voice) { mute.hidden = false; showMute(); mute.addEventListener('click', () => { muted = !muted; if (muted) voice.pause(); try { localStorage.setItem('voiceMuted', muted ? '1' : '0'); } catch {} showMute(); }); }
  const calm = () => matchMedia('(prefers-reduced-motion: reduce)').matches;

  // ---- pavio: corda de cânhamo com textura própria, serpenteando entre os cards; queima conforme a rolagem ----
  // A corda é desenhada em pedaços presos à página (rolam junto com ela). Cada pedaço ocupa só uma área sem conteúdo:
  // as margens e as faixas vazias entre os blocos. Por isso nada do desenho pode ficar em cima de texto ou imagem.
  const el = (tag, cls, parent) => { const d = parent.appendChild(document.createElement(tag)); d.className = cls; d.setAttribute('aria-hidden', 'true'); return d; };
  const goal = document.querySelector('.card.dl a.btn[href$=".exe"]');
  const fuse = el('div', 'fuse', document.body), keg = el('div', 'keg', goal.parentElement);
  const clamp = (v, a = 0, b = 1) => v < a ? a : v > b ? b : v, soft = (a, b, v) => { v = clamp((v - a) / (b - a)); return v * v * (3 - 2 * v); };
  const canvas = (w, h) => { const c = document.createElement('canvas'); c.width = w; c.height = h; return c; };
  // ruído suave que se repete a cada 256 células
  const RND = Float32Array.from({length: 65536}, () => Math.random());
  const noise = (x, y) => { const i = Math.floor(x), j = Math.floor(y); let u = x - i, v = y - j; u *= u * (3 - 2 * u); v *= v * (3 - 2 * v);
    const at = (a, b) => RND[((b & 255) << 8) | (a & 255)], p = at(i, j), q = at(i, j + 1); return (p + (at(i + 1, j) - p) * u) * (1 - v) + (q + (at(i + 1, j + 1) - q) * u) * v; };
  const FIRE = Array.from({length: 512}, (_, i) => { const t = i / 400; return [soft(0, .42, t) * 255, soft(.22, .95, t) * 235, soft(.62, 1.15, t) * 200]; }), fire = t => FIRE[Math.min(511, t * 400 | 0)]; // cor do calor: vermelho escuro, laranja, amarelo claro

  // ---- texturas: 4 colunas (cânhamo, carvão, cinza, mapa de calor) viram uma coluna por estágio da queima ----
  // 0 = cânhamo | 1..EDGE = o fogo avançando pelas fibras | EDGE+1..EDGE+BACK = a corda se refazendo na volta | COLD = cinza fria | COLD+1..COLD+HEAT = brasa, da mais apagada à mais viva
  const EDGE = 8, BACK = 6, COLD = EDGE + BACK + 1, HEAT = 15;
  const ROPE = {src: 'images/corda.webp', w: 112, h: 640, axis: 56}, KNOT = {src: 'images/no.webp', w: 240, h: 480, axis: 168, map: 'images/no-volta.webp'}, KNOT_END = 2.3921 * 40;
  // manchas (repetem a cada 160 px, como a torção, para a corda e o nó emendarem)
  const ring = (x, y, n) => { const v = y / 160 % 1 * n, k = soft(.7, 1, v / n); return noise(x, v) * (1 - k) + noise(x, v - n) * k; };
  const spots = (u, y, hemp) => [clamp(ring(u / 8, y, 22) * .5 + hemp / 255 * .75), clamp((ring(u / 26, y, 7) * .7 + ring(u / 11, y, 15) * .3 - .2) / .6)];
  // cor de um ponto esfriando em manchas: brasa -> cinza
  const ember = ({coal, ash, heat, big, fine}, d, p, k, stage, more = 0) => { const n = big[k], hot = clamp(stage * 1.4 - n * .4), m = soft(.04, .4, hot), dirt = (.7 + .3 * n) * (.84 + .22 * fine[k]), f = fire((heat[p] / 255 * 1.02 + .1 + more) * (.3 + hot * .78) * (.72 + .34 * n)), lit = soft(0, .3, hot);
    for (let q = 0; q < 3; q++) d[p + q] = ash[p + q] * dirt * (1 - m) + coal[p + q] * m + f[q] * lit;
    d[p + 3] = ash[p + 3] * (1 - m) + coal[p + 3] * m; };
  const nap = () => new Promise(r => setTimeout(r));
  const bake = async t => {
    t.asked = true;
    const i = new Image(); i.src = t.src; await i.decode();
    const {w, h} = t, cols = COLD + HEAT + 1, all = canvas(w * cols, h), g = all.getContext('2d'), c = canvas(w * 4, h).getContext('2d', {willReadFrequently: true});
    c.drawImage(i, 0, 0); g.drawImage(i, 0, 0, w, h, 0, 0, w, h);
    t.all = all; t.done = 0; refresh(); // o cânhamo já aparece; os estágios da queima chegam logo depois
    const [hemp, coal, ash, heat] = [0, 1, 2, 3].map(k => c.getImageData(k * w, 0, w, h).data), big = new Float32Array(w * h), fine = new Float32Array(w * h);
    for (let y = 0, k = 0; y < h; y++) for (let x = 0; x < w; x++, k++) [fine[k], big[k]] = spots(x - t.axis + 200, y, hemp[k * 4]);
    const T = {coal, ash, heat, big, fine};
    for (let col = 1; col < cols; col++) {
      const out = g.createImageData(w, h), d = out.data;
      for (let k = 0, p = 0; k < big.length; k++, p += 4) {
        if (col >= COLD) { ember(T, d, p, k, (col - COLD) / HEAT); continue; }
        // borda irregular, seguindo as fibras: à frente dela o cânhamo escurece; atrás já é brasa (indo) ou ainda cinza (voltando)
        const back = col > EDGE, stage = back ? (col - EDGE) / BACK : col / EDGE, e = stage * 1.5 - big[k] * .85 - fine[k] * .5;
        if (e > 0) ember(T, d, p, k, back ? .12 * soft(.3, 0, e) : 1); else { const dark = 1 - (back ? .3 : .8) * soft(-.5, 0, e); d[p] = hemp[p] * dark; d[p + 1] = hemp[p + 1] * dark * .95; d[p + 2] = hemp[p + 2] * dark * .9; d[p + 3] = hemp[p + 3]; }
        const line = (back ? .5 : 1) * soft(-.09, 0, e) * soft(.16, 0, e) * d[p + 3] / 255, f = fire(.62); d[p] += f[0] * line; d[p + 1] += f[1] * line; d[p + 2] += f[2] * line;
      }
      g.putImageData(out, col * w, 0); if (col % 2) await nap(); // uma coluna por vez, para não travar a página
    }
    t.done = cols; refresh();
  };
  // ---- nó: queima ponto a ponto, seguindo as voltas da própria corda ----
  // no-volta.webp diz, para cada ponto visível, a que altura do caminho da corda ele está (preto = entrada, branco = saída).
  // WAY: o mesmo caminho em 41 passos (lado, altura, profundidade), para a chama andar junto. Unidade: meia largura da corda.
  const WAY = [0,-6,0,.1,-5.37,.7,.22,-5.03,1.63,.31,-4.7,2.56,.37,-4.3,3.47,.23,-3.48,3.67,-.02,-2.6,3.28,-.29,-1.79,2.77,-.57,-1.04,2.17,-.92,-.58,1.37,-1.32,-.63,.48,-2,-.72,-.21,-2.66,-.29,-.8,-2.98,.52,-1.27,-2.84,1.46,-1.53,-2.28,2.27,-1.53,-1.45,2.73,-1.28,-.53,2.69,-.93,.23,2.15,-.62,.61,1.29,-.33,.6,.31,-.13,.58,-.67,.06,.32,-1.59,.31,-.34,-2.23,.67,-1.22,-2.43,1.06,-2.06,-2.08,1.44,-2.69,-1.34,1.58,-2.95,-.4,1.42,-2.77,.48,1.03,-2.21,1.05,.45,-1.5,1.13,-.23,-1.08,.87,-1.08,-.73,1.12,-1.97,-.41,1.78,-2.63,-.12,2.57,-3.17,.15,3.43,-3.59,.32,4.27,-3.46,.28,4.69,-2.56,.2,5.02,-1.62,.09,5.38,-.7,0,6,0];
  const BINS = 40, LICK = [[5, .8], [9, 1], [13, .8], [16, .7], [20, .95], [23, 1.15], [26, 1], [29, .85], [35, .7]]; // LICK: voltas de onde saem chamas, e o tamanho
  const along = (K, u) => { u = clamp(u) * BINS; const i = Math.min(BINS - 1, u | 0), f = u - i, at = c => WAY[i * 3 + c] + (WAY[i * 3 + 3 + c] - WAY[i * 3 + c]) * f; return {x: K.x + at(0) * W / 2, y: K.y + at(1) * W / 2, z: at(2), a: 0}; };
  let ties = []; // os nós da página
  const loadKnot = async () => { KNOT.asked = true; const [a, b] = await Promise.all([KNOT.src, KNOT.map].map(async src => { const i = new Image(); i.src = src; await i.decode(); return i; })); KNOT.img = a; KNOT.road = b; fitKnot(); refresh(); };
  // texturas já no tamanho em que o nó aparece na tela: menos pontos para calcular
  const fitKnot = () => { if (!KNOT.img) return; const w = Math.round(KNOT.w * W / 80 * dpr), h = Math.round(KNOT.h * W / 80 * dpr), key = w + 'x' + h;
    if (KNOT.key !== key) { KNOT.key = key; const g = canvas(w, h).getContext('2d', {willReadFrequently: true}); g.imageSmoothingQuality = 'high';
      const [hemp, coal, ash, heat] = [0, 1, 2, 3].map(k => { g.clearRect(0, 0, w, h); g.drawImage(KNOT.img, k * KNOT.w, 0, KNOT.w, KNOT.h, 0, 0, w, h); return g.getImageData(0, 0, w, h).data; });
      g.imageSmoothingEnabled = false; g.drawImage(KNOT.road, 0, 0, w, h); const way = g.getImageData(0, 0, w, h).data, big = new Float32Array(w * h), fine = new Float32Array(w * h), far = new Float32Array(w * h), on = [];
      for (let y = 0, k = 0; y < h; y++) for (let x = 0; x < w; x++, k++) { [fine[k], big[k]] = spots(x / w * KNOT.w - KNOT.axis + 200, y / h * KNOT.h, hemp[k * 4]); far[k] = way[k * 4] / 255 + (big[k] * .6 + fine[k] * .4 - .5) * .07; if (hemp[k * 4 + 3]) on.push(k); }
      Object.assign(KNOT, {tw: w, th: h, hemp, tex: {coal, ash, heat, big, fine}, way, far, on: Int32Array.from(on)}); }
    for (const K of ties) { K.cv = canvas(w, h); K.g = K.cv.getContext('2d'); K.img = K.g.createImageData(w, h); K.dirty = true; } };
  // cor de cada ponto: antes do fogo é cânhamo (escurece e recebe a luz da chama); depois, brasa conforme o calor daquela volta; fria, vira cinza
  const drawKnot = (K, now) => { const {tw, th, hemp, tex, way, far, on} = KNOT, d = K.img.data, S = K.s <= 0 ? -1 : K.s >= 1 ? 2 : -.05 + 1.13 * K.s, tip = along(K, K.s), px = (tip.x - K.x) * dpr + KNOT.axis * tw / KNOT.w, py = (tip.y - K.y) * dpr + th / 2, rr = 1 / Math.pow(W * 1.9 * dpr, 2);
    const inside = K.s > 0 && K.s < 1, pow = inside ? K.back ? .55 : .35 + .65 * power : 0, h = K.heat.map((v, j) => v * (1 - .16 * noise(j / 3, now / 170))), spot = fire(.62), glow = K.mean * .5; K.dirty = false;
    for (let n = 0; n < on.length; n++) { const k = on[n], p = k * 4, e = S - far[k];
      if (e > 0) { const u = way[p] / 255 * BINS, j = Math.min(BINS - 1, u | 0), v = h[j] + (h[j + 1] - h[j]) * (u - j); ember(tex, d, p, k, Math.max(v, inside ? (1 - e / .09) * (.4 + .6 * pow) : 0), K.flare * .2); }
      else { const dark = 1 - (K.back ? .45 : .85) * soft(-.07, 0, e), dx = k % tw - px, dy = (k / tw | 0) - py, q = inside ? Math.max(0, 1 - (dx * dx + dy * dy) * rr) * pow + glow * (1 - soft(.45, .8, Math.abs(k / tw / th * 2 - 1))) : 0; d[p] = hemp[p] * dark * (1 + q * .6); d[p + 1] = hemp[p + 1] * dark * (.96 + q * .25); d[p + 2] = hemp[p + 2] * dark * .92; d[p + 3] = hemp[p + 3]; }
      if (inside) { const line = soft(-.025, 0, e) * soft(.04, 0, e) * (.35 + .65 * pow); if (line > 0) { d[p] += spot[0] * line; d[p + 1] += spot[1] * line; d[p + 2] += spot[2] * line; } } }
    K.g.putImageData(K.img, 0, 0); };
  // calor de cada volta: acende quando o fogo passa, segura enquanto ele está no nó, o nó todo arde um instante na saída e só então esfria
  const heatKnot = (K, now, el, on) => { const s = clamp((front - K.i0) / (K.i1 - K.i0)), was = K.s, inside = s > 0 && s < 1; let sum = 0;
    if (s > was) { K.back = false; K.out = s === 1 ? now : 0; } else if (s < was) { K.back = true; K.out = 0; }
    const blaze = K.out && now - K.out < 1500; K.flare = clamp(K.flare + (blaze ? el * 4 : -el * .8));
    for (let j = 0; j <= BINS; j++) { const c = j / BINS; let h = K.heat[j];
      if (c > s + .02) h = 0; else if (s > was && c >= was - .02) h = 1; else if (h > 0) h = blaze ? Math.min(1, h + el * 3) : K.back ? h - el * 1.4 : inside ? Math.max(Math.min(h, .74), h - el * .5) : h - el * (.24 + .2 * K.fade[j]);
      K.heat[j] = h = Math.max(0, h); sum += h; }
    K.mean = sum / (BINS + 1); K.live = s !== was || (inside ? on || power > 0 : sum > 0) || K.flare > 0 || (inside && K.back && sum > 0); K.s = s; if (K.live || K.was) K.dirty = true; K.was = K.live; };
  const syncKnots = () => { for (const K of ties) { K.s = clamp((front - K.i0) / (K.i1 - K.i0)); K.dirty = true; } }; // sem acender: o que já queimou está frio
  const refresh = () => { tiles.forEach(t => { t.dirty = true; }); go(); };

  let W = 10, R = 15, dpr = 1, step = 2, pts = [], rings = [], tiles = [], sign = '';
  // posição na página sem contar o deslize de entrada dos blocos
  const pos = e => { let x = 0, y = 0, n = e; while (n) { x += n.offsetLeft; y += n.offsetTop; n = n.offsetParent; } return {x, y, w: e.offsetWidth, h: e.offsetHeight}; };
  const blocks = [...document.querySelectorAll('main section > *:not(.steps):not(.cards), .steps > li, .cards > .card')];
  const build = () => {
    if (calm()) return;
    const cw = document.documentElement.clientWidth, card = pos(document.querySelector('.card.dl')), b = pos(goal), boxes = blocks.map(pos).filter(q => q.h).sort((p, q) => p.y - q.y);
    const now = JSON.stringify([cw, devicePixelRatio, b, boxes]); if (now === sign) return; sign = now; // nada mudou de lugar
    dpr = Math.min(2, devicePixelRatio || 1);
    const margin = card.x, small = cw <= 600;
    W = small ? 9 : clamp(margin * .3, 11, 26);
    // distância da corda até o conteúdo, em cada lado; o nó pende para a esquerda e precisa caber inteiro na margem
    const near = small ? Math.max(W / 2 + 1.5, margin / 2) : clamp(margin - W * 2.2, W * .95, 48), far = small ? near : Math.max(Math.min(48, margin / 2), Math.min(W * 2.2, margin - W));
    const left = margin - near, right = cw - margin + far, amp = clamp(Math.min(near, far) - W / 2 - 8, 0, 9); R = small ? margin - near : Math.max(W * 1.2, Math.min(46, near - 2)); // R: alcance do fogo para os lados
    const r = Math.max(10, W * .8), by = b.y + b.h / 2;
    // faixas vazias de lado a lado, medidas pelos blocos de verdade: só nelas a corda atravessa a página
    const gaps = []; let floor = boxes[0].y - 58;
    for (const q of boxes) { if (q.y - floor >= W + 9) gaps.push({y0: floor + 2, y1: q.y - (q.y - floor > 40 ? 5 : 1), /* a letra do título passa um pouco da caixa */ y: floor + (q.y - floor) * (q.y - floor > W + 30 ? .57 : .5)}); floor = Math.max(floor, q.y + q.h); }
    let cross = [], last = 0;
    for (const q of gaps) if (q.y - last > (small ? 1100 : 750) && q.y < card.y - 300) { cross.push(q); last = q.y; }
    if (cross.length % 2) cross.pop(); // termina do lado esquerdo, onde está o explosivo
    const row = pos(goal.parentElement), kw = Math.max(16, Math.min(62, b.x - card.x - (small ? 8 : 30))), kegLeft = b.x - kw - 4;
    keg.style.width = kw + 'px'; keg.style.height = kw * 1.2 + 'px';
    keg.style.left = kegLeft - row.x + 'px'; keg.style.top = by - row.y - kw * .6 + 'px';
    // nós: só onde cabem inteiros na margem
    const stops = [0, ...cross.map(q => q.y), by], knots = [], half = W * 3;
    for (let i = 0; i + 1 < stops.length; i++) if (!small && (i % 2 ? far : left) > W * 2.12 && (i % 2 ? margin - far : near) > W * .9 && stops[i + 1] - stops[i] > half * 4) knots.push(stops[i] + (stops[i + 1] - stops[i]) * (i ? .5 : .62));
    // traçado
    const pts0 = pts.length, f0 = pts0 > 1 ? burnAt / (pts0 - 1) : -1; pts = []; rings = [];
    let x = left, y = 0, side = 0;
    const add = (px, py, v) => pts.push({x: px, y: py, v, t: ROPE, o: 0, k: 1});
    const down = (to, vTo) => { const y0 = y, v0 = pts.length ? pts[pts.length - 1].v : 0, n = Math.max(1, Math.round((to - y0) / step));
      for (let i = 1; i <= n; i++) { const py = y0 + (to - y0) * i / n; let edge = Math.min(1, (py - y0) / 70, (to - py) / 70);
        for (const k of knots) edge = Math.min(edge, Math.max(0, (Math.abs(py - k) - half) / 70));
        edge = Math.max(0, edge); add(x + Math.sin(py / 80) * amp * edge * edge * (3 - 2 * edge), py, v0 + (vTo - v0) * i / n); } y = to; };
    const turn = (to, v0, v1) => { const d = Math.sign(to - x), x0 = x, len = Math.abs(to - x0), line = [], m = Math.ceil(r * 1.57 / step);
      const arc = (cx, cy, a0, a1) => { for (let i = 1; i <= m; i++) { const a = a0 + (a1 - a0) * i / m; line.push([cx + Math.cos(a) * r, cy + Math.sin(a) * r]); } };
      arc(x0 + d * r, y, d > 0 ? Math.PI : 0, Math.PI / 2);
      const yy = y + r, n = Math.max(1, Math.round((len - 2 * r) / step));
      for (let i = 1; i <= n; i++) line.push([x0 + d * (r + (len - 2 * r) * i / n), yy]);
      arc(to - d * r, yy + r, -Math.PI / 2, d > 0 ? 0 : -Math.PI);
      line.forEach(([px, py], i) => add(px, py, v0 + (v1 - v0) * (i + 1) / line.length));
      const mid = i => pts.length - line.length + i;
      rings.push(mid(Math.floor(m / 2)), mid(line.length - Math.ceil(m / 2)));
      x = to; y = yy + r; };
    for (const {y: gy} of cross) { down(gy - r, gy - 130); side ^= 1; turn(side ? right : left, gy - 130, gy + 130); }
    // trecho final: desce e entra no bocal do barril
    down(by - r, by - r);
    const end = kegLeft + kw * .1, m = Math.ceil(r * 1.57 / step);
    if (end - left > r) {
      rings.push(pts.length + Math.floor(m / 2) - 1);
      for (let i = 1; i <= m; i++) { const a = Math.PI - Math.PI / 2 * i / m; add(left + r + Math.cos(a) * r, by - r + Math.sin(a) * r, by - r + i); }
      const n = Math.max(1, Math.round((end - left - r) / step)), base = pts.length;
      for (let i = 1; i <= n; i++) add(left + r + (end - left - r) * i / n, by, by + i * .3);
      for (let i = base; i < pts.length; i++) pts[i].k = Math.min(1, Math.max(.7, .7 + (pts.length - 1 - i) * step / (W * 1.6) * .3)); // afina para caber no bocal
    }
    // qual pedaço da textura vai em cada ponto (a torção continua certinha depois do nó)
    const tx = 80 / W; let o = 0, was = null, from = 0;
    pts.forEach((p, i) => { const q = pts[i - 1]; const d = q ? Math.hypot(p.x - q.x, p.y - q.y) : 0; p.a = 0;
      const k = knots.find(k => Math.abs(p.y - k) < half && (p.x === left || p.x === right));
      if (k !== undefined) { if (was === null) { const fix = (160 - o % 160) % 160; for (let j = from; j < i; j++) pts[j].o = (pts[j].o + fix * (j - from) / (i - from)) % 640; } // chega ao nó na torção certa
        p.t = KNOT; p.o = (p.y - k + half) * tx; was = k; }
      else { if (was !== null) { o = KNOT_END; was = null; from = i; } o = (o + d * tx) % 640; p.o = o; } });
    pts.forEach((p, i) => { const a = pts[Math.max(0, i - 1)], b = pts[Math.min(pts.length - 1, i + 1)]; p.a = Math.atan2(b.y - a.y, b.x - a.x) - Math.PI / 2;
      p.t0 = -1e9; p.t1 = -1e9; p.life = 1500 + noise(i / 9, 3) * 1500; }); // t0: hora em que queimou; t1: hora em que voltou; life: quanto a brasa dura
    ties = knots.map(k => { const i0 = pts.findIndex(p => p.t === KNOT && Math.abs(p.y - k) < half); let i1 = i0; while (pts[i1 + 1].t === KNOT) i1++; return {x: pts[i0].x, y: k, i0, i1, s: 0, heat: new Float32Array(BINS + 1), fade: Float32Array.from({length: BINS + 1}, (_, j) => noise(j / 4, k)), out: 0, flare: 0, mean: 0, back: false, live: false, dirty: true}; });
    fitKnot();
    // pedaços: coluna na margem, faixa que atravessa, coluna do outro lado...
    tiles.forEach(t => { t.cv.remove(); t.fx.remove(); }); tiles = [];
    const tile = (x0, y0, x1, y1, flat) => { x0 = Math.floor(Math.max(0, x0)); x1 = Math.ceil(Math.min(cw, x1)); y0 = Math.round(y0); y1 = Math.round(y1); if (y1 <= y0) return;
      const list = []; pts.forEach((p, i) => { const m = (p.t === KNOT ? 3.3 : 1.8) * W; if (p.x > x0 - m && p.x < x1 + m && p.y > y0 - m && p.y < y1 + m) list.push(i); }); if (!list.length) return;
      const [cv, fx] = ['rope', 'fx'].map(c => { const e = el('canvas', c, fuse); e.style.cssText = `left:${x0}px;top:${y0}px;width:${x1 - x0}px;height:${y1 - y0}px`; return e; });
      cv.width = Math.round((x1 - x0) * dpr); cv.height = Math.round((y1 - y0) * dpr); fx.width = fx.height = 0;
      tiles.push({x0, y0, x1, y1, flat, in0: margin, in1: cw - margin, list, a: list[0], b: list[list.length - 1], cv, fx, g: cv.getContext('2d'), f: fx.getContext('2d'), dirty: true, cool: 0}); };
    let top = 0; side = 0;
    const column = to => { const n = Math.max(1, Math.ceil((to - top) / 460)), wide = Math.max(R * 1.25, W * 3.4); for (let i = 0; i < n; i++) { const a = top + (to - top) * i / n, z = top + (to - top) * (i + 1) / n; side ? tile(cw - margin + 2, a, right + wide, z) : tile(left - wide, a, margin - 2, z); } };
    for (const q of cross) { column(q.y0); tile(0, q.y0, cw, q.y1, true); top = Math.round(q.y1); side ^= 1; }
    column(b.y - 6); tile(0, b.y - 6, end + 3, b.y + b.h + 6, true);
    if (!ROPE.asked) bake(ROPE).catch(() => {}); if (knots.length && !KNOT.asked) loadKnot().catch(() => {});
    front = f0 < 0 ? -1 : f0 * (pts.length - 1); burnAt = Math.max(0, Math.round(front)); if (front >= 0) syncKnots(); bits = []; hot = 0; frame(performance.now(), true);
  };

  // ---- queima ----
  let front = -1, burnAt = 0, rush = null, bits = [], hot = 0; // rush: fração queimada à força depois do clique (null = segue a rolagem)
  let last = 0, painted = 0, awake = 0, power = 0, reach = 0, retreat = 0, raf = 0, timer = 0;
  const target = () => {
    const max = document.documentElement.scrollHeight - innerHeight, sy = scrollY, p = max > 0 ? clamp(sy / max) : 1, aim = sy + innerHeight * (.27 + .33 * p);
    let lo = 0, hi = pts.length - 1;
    while (lo < hi) { const m = (lo + hi + 1) >> 1; if (pts[m].v <= aim) lo = m; else hi = m - 1; }
    const v = lo + (pts.length - 1 - lo) * Math.max(0, 1 - (max - sy) / 220); // no fim da página a brasa chega ao barril
    return rush === null ? v : Math.max(v, rush * (pts.length - 1));
  };
  // quando o fogo entra num nó, ele vai até o fim das voltas (rolando para cima, desfaz até o começo), mesmo que a rolagem pare no meio
  let seenAim = -1, rising = false;
  const settle = aim => { if (seenAim >= 0 && Math.abs(aim - seenAim) > .5) rising = aim < seenAim; seenAim = aim;
    if (rush === null && front >= 0) for (const K of ties) if (aim > K.i0 + 1 && aim < K.i1) return rising ? K.i0 : K.i1;
    return aim; };
  const level = (i, now) => { const p = pts[i];
    if (i <= burnAt) { const near = 1 - (burnAt - i) * step / (W * 2.2); let h = Math.max(near, 1 - (now - p.t0) / p.life);
      for (const K of ties) { const d = i < K.i0 ? K.i0 - i : i > K.i1 ? i - K.i1 : 1e9, k = K.heat[i < K.i0 ? 0 : BINS] * 1.1; if (k > 0 && d * step < W * 2.6) h = Math.max(h, k * .8 * (1 - d * step / (W * 2.6))); } // perto do nó aceso a corda reta também fica quente // na ponta a brasa fica acesa
      return h <= 0 ? COLD : COLD + clamp(Math.round(HEAT * Math.min(1, h * 1.25) * (1 - .16 * noise(i / 7, now / 170))), 1, HEAT); }
    const s = 1 - (i - burnAt) * step / (W * 1.15), k = 1 - (now - p.t1) / p.life * 5; return s > 0 && s > k ? Math.ceil(s * EDGE) : k > 0 ? EDGE + Math.ceil(k * BACK) : 0; };
  const halo = (() => { const c = canvas(64, 64), g = c.getContext('2d'), k = g.createRadialGradient(32, 32, 0, 32, 32, 32); k.addColorStop(0, 'rgba(255,96,20,1)'); k.addColorStop(.4, 'rgba(225,60,10,.38)'); k.addColorStop(1, 'rgba(180,30,0,0)'); g.fillStyle = k; g.fillRect(0, 0, 64, 64); return c; })();
  const puff = (() => { const c = canvas(64, 64), g = c.getContext('2d'), k = g.createRadialGradient(32, 32, 0, 32, 32, 32); k.addColorStop(0, 'rgba(168,158,150,1)'); k.addColorStop(.5, 'rgba(150,142,136,.45)'); k.addColorStop(1, 'rgba(140,132,128,0)'); g.fillStyle = k; g.fillRect(0, 0, 64, 64); return c; })();
  const room = (t, q, z) => t.flat && q.y > t.y0 && q.y < t.y1 && q.x > t.in0 && q.x < t.in1 ? Math.max(W * .6, Math.min(z, Math.min(q.y - t.y0, t.y1 - q.y) * 1.15)) : z; // nas travessias o brilho termina antes da borda da faixa
  const touches = (K, t) => K.x > t.x0 - W * 2 && K.x < t.x1 + W * 2 && K.y + W * 5.5 > t.y0 && K.y - W * 5.5 < t.y1;
  const tip = () => { const K = ties.find(K => K.s > 0 && K.s < 1); return K ? along(K, K.s) : pts[burnAt]; }; // onde está o fogo: na corda reta ou numa volta do nó
  const blazing = (K, j) => clamp(K.heat[j] * 1.5 - .45) * (K.out ? 1 : power); // força da chama em cada volta
  let full = true, fullAt = 0; // rolando, só a ponta do fogo é refeita a cada quadro do monitor; o resto (brasas, nó, desenho da chama), cerca de 30 vezes por segundo
  const paint = (t, now) => { const {g, x0, y0, list} = t, s = W / 80;
    t.dirty = false; g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, t.cv.width, t.cv.height);
    if (!ROPE.all) return;
    g.setTransform(dpr, 0, 0, dpr, -x0 * dpr, -y0 * dpr); g.lineJoin = 'round';
    for (const [w, a] of [[1.35, .16], [1.05, .26]]) { g.strokeStyle = `rgba(0,0,0,${a})`; g.lineWidth = W * w; g.beginPath(); let was = -9; for (const i of list) { const q = pts[i]; g[i - was > 1 ? 'moveTo' : 'lineTo'](q.x + W * .14, q.y + W * .2); was = i; } g.stroke(); }
    const lv = list.map(i => level(i, now));
    list.forEach((i, k) => { const q = pts[i]; if (i % 5 || lv[k] <= COLD || q.t === KNOT) return; const h = (lv[k] - COLD) / HEAT, z = room(t, q, W * 1.7); g.globalAlpha = h * h * .2; g.drawImage(halo, q.x - z, q.y - z, z * 2, z * 2); }); g.globalAlpha = 1;
    list.forEach((i, n) => { const q = pts[i], t = q.t; if (t === KNOT || !t.all) return; const h = Math.min(t.h, step / s + 2.5), ty = clamp(q.o - h / 2, 0, t.h - h), k = s * q.k, c = Math.cos(q.a) * dpr, m = Math.sin(q.a) * dpr;
      g.setTransform(c, m, -m, c, (q.x - x0) * dpr, (q.y - y0) * dpr); g.drawImage(t.all, (lv[n] < t.done ? lv[n] : 0) * t.w, ty, t.w, h, -t.axis * k, -h * s / 2, t.w * k, h * s); });
    g.setTransform(1, 0, 0, 1, 0, 0);
    for (const K of ties) if (K.cv && touches(K, t)) { if (K.dirty && full) drawKnot(K, now); if (K.mean > .02) { const z = W * 2.9 * dpr; g.globalAlpha = Math.min(1, K.mean * .5); g.drawImage(halo, (K.x - W * .55 - x0) * dpr - z, (K.y - y0) * dpr - z, z * 2, z * 2); g.globalAlpha = 1; }
      g.drawImage(K.cv, Math.round((K.x - KNOT.axis * s - x0) * dpr), Math.round((K.y - W * 3 - y0) * dpr)); }
    // argola de ferro abraçando a corda, com o cravo que a prende; esquenta junto com a brasa
    for (const i of rings) { const q = pts[i]; if (!q || q.x < x0 - W * 2 || q.x > x0 + (t.x1 - x0) + W * 2 || q.y < y0 - W * 2 || q.y > t.y1 + W * 2) continue;
      const at = level(i, now), h = at >= COLD ? (at - COLD) / HEAT : at && at <= EDGE ? at / EDGE : 0, half = room(t, q, W * 1.02), bw = Math.max(3.6, W * .42), pr = Math.min(bw * .72, half * .34);
      g.setTransform(dpr * Math.cos(q.a), dpr * Math.sin(q.a), -dpr * Math.sin(q.a), dpr * Math.cos(q.a), (q.x - x0) * dpr, (q.y - y0) * dpr);
      const iron = g.createLinearGradient(-half, 0, half, 0);
      [[0, '#141316'], [.22, '#6f6c72'], [.4, '#b9b4ae'], [.58, '#57545a'], [1, '#101013']].forEach(s => iron.addColorStop(...s));
      g.fillStyle = 'rgba(0,0,0,.45)'; g.beginPath(); g.roundRect(-half + 1.5, -bw / 2 + 2, half * 2, bw, bw * .35); g.fill();
      g.fillStyle = iron; g.strokeStyle = '#08080a'; g.lineWidth = 1; g.beginPath(); g.roundRect(-half, -bw / 2, half * 2, bw, bw * .35); g.fill(); g.stroke();
      for (const s of [-1, 1]) { const cx = s * (half - pr * .5); g.fillStyle = '#4a474d'; g.strokeStyle = '#0b0b0d'; g.beginPath(); g.arc(cx, 0, pr, 0, 7); g.fill(); g.stroke(); g.fillStyle = '#17161a'; g.beginPath(); g.arc(cx, 0, pr * .52, 0, 7); g.fill(); g.fillStyle = '#d8d0c2'; g.beginPath(); g.arc(cx - pr * .18, -pr * .18, pr * .26, 0, 7); g.fill(); }
      if (h > 0) { g.globalAlpha = h * .5; g.fillStyle = '#ff5a12'; g.beginPath(); g.roundRect(-half, -bw / 2, half * 2, bw, bw * .35); g.fill(); g.globalAlpha = 1; } }
    fuse.dataset.draws = +(fuse.dataset.draws || 0) + 1;
  };

  // ---- chama: calculada ponto a ponto numa imagem pequena (línguas de fogo que sobem e se desfazem) ----
  const FW = 40, FH = 72, flames = [canvas(FW, FH), canvas(FW, FH)], fgs = flames.map(c => c.getContext('2d')), flameData = fgs[0].createImageData(FW, FH); // a segunda só é usada nos nós
  const flame = (now, fg = fgs[0]) => { const d = flameData.data, t = now / 1000, sway = (noise(t * 1.1, 9) - .5) * .55;
    const tongue = [[-.2, .62, .23], [.17, .7, .22], [0, .98, .3]].map(([x, tall, wide], j) => [x + (noise(t * 2.1, 30 + j * 7) - .5) * .22, tall * (.62 + .42 * noise(t * 4.2, 60 + j * 9)), wide]); // [lugar, altura, largura]
    for (let y = 0, p = 0; y < FH; y++) { const v = 1 - (y + .5) / FH, foot = soft(0, .1, v); // v: 0 na corda, 1 no alto
      for (let x = 0; x < FW; x++, p += 4) {
        const n = noise(x / 11 + 40, y / 15 + t * 5.2), n2 = noise(x / 5 + 90, y / 8 + t * 9), u = (x + .5) / FW * 2 - 1 - sway * v * v - (n - .5) * .62 * v - (n2 - .5) * .2 * v; let i = 0;
        for (const [c, tall, wide] of tongue) { const up = v / tall; if (up < 1) { const k = 1 - Math.abs(u - c * (1 - up * .5)) / (wide * Math.pow(1 - up, .7) * (.75 + .5 * soft(0, .25, up)) + .01); if (k > 0) i += k * (1 - up * .72); } }
        i = (i * 1.05 - (n2 * .5 + n * .3) * (.12 + v * .75)) * foot;
        const c = fire(clamp(i * .6 + .2)); d[p] = Math.min(255, c[0] * 1.1); d[p + 1] = c[1]; d[p + 2] = c[2]; d[p + 3] = 235 * soft(0, .55, i); } }
    fg.putImageData(flameData, 0, 0); };
  const spark = (q, v, up, life, r) => { const a = Math.random() * 6.283, s = v * (.25 + Math.random()); bits.push({x: q.x + (Math.random() - .5) * W * .7, y: q.y + (Math.random() - .5) * W * .5, vx: Math.cos(a) * s, vy: Math.sin(a) * s - up, r, t: 0, life: life * (.5 + Math.random())}); };
  const fly = dt => { const q = tip(), z = clamp(R / 40, .3, 1);
    for (const K of ties) if (K.live && !K.back && bits.length < 150) for (const [j] of LICK) { const h = blazing(K, j); if (h < .1) continue; if (Math.random() < dt * 5 * h) spark(along(K, j / BINS), 85 * z, 60 * z, .55, .7 + Math.random() * z * .8); if (Math.random() < dt * .8 * h) { const b = along(K, j / BINS); bits.push({smoke: 1, x: b.x, y: b.y - W * 1.2, vx: 0, vy: -30 * (z + .3), r: W * .4, t: 0, life: 1.7}); } }
    if (power > .25) {
      const n = noise(last / 190, 50) > .62 ? 3 : Math.random() < .55 ? 1 : 0; // estala em rajadas curtas
      for (let i = 0; i < n * dt / .033; i++) spark(q, 120 * z, 45 * z, .42, .7 + Math.random() * z * .8);
      if (Math.random() < dt * 9) bits.push({smoke: 1, x: q.x + (Math.random() - .5) * W * .4, y: q.y - reach * .75, vx: (Math.random() - .5) * 9 * z, vy: -(26 + Math.random() * 20) * (z + .3), r: W * .34, t: 0, life: 1.7});
      if (Math.random() < dt * 2) { const b = pts[Math.max(0, burnAt - Math.floor(Math.random() * 60))]; bits.push({ash: 1, x: b.x, y: b.y, vx: (Math.random() - .5) * 22 * z, vy: -14 * z, r: .7 + Math.random() * z, t: 0, life: 1.6}); } }
    for (const b of bits) { b.t += dt; b.x += b.vx * dt; b.y += b.vy * dt; if (b.smoke) b.vx += (noise(b.y / 24, last / 500) - .5) * 60 * z * dt; else { b.vy += (b.ash ? 26 : 210 * z) * dt; b.vx *= 1 - 1.6 * dt; } }
    bits = bits.filter(b => b.t < b.life); };
  const effects = (t, now) => { const {f, x0, y0, x1, y1} = t, q = tip(), hot = ties.filter(K => K.live && touches(K, t) && LICK.some(([j]) => blazing(K, j) > .02)), here = bits.filter(b => b.x > x0 - 20 && b.x < x1 + 20 && b.y > y0 - 20 && b.y < y1 + 20);
    const big = Math.max(R, W * 1.6), lit = q.x > x0 - big && q.x < x1 + big && q.y > y0 - big && q.y - reach - 4 < y1; // a chama pode passar de um pedaço para o de cima
    if (!here.length && !lit && !hot.length) { if (t.fx.width) t.fx.width = t.fx.height = 0; return; }
    if (!t.fx.width) { t.fx.width = t.cv.width; t.fx.height = t.cv.height; }
    f.setTransform(dpr, 0, 0, dpr, -x0 * dpr, -y0 * dpr); f.clearRect(x0, y0, x1 - x0, y1 - y0);
    const edge = b => clamp(Math.min(b.x - x0, x1 - b.x) / 7); // some antes da borda da área livre
    for (const b of here) if (b.smoke) { const k = b.t / b.life, r = Math.min(b.r * (1 + k * 2.4), t.flat ? 99 : Math.max(2, Math.min(b.x - x0, x1 - b.x))); f.globalAlpha = Math.sin(Math.PI * Math.sqrt(k)) * .2; f.drawImage(puff, b.x - r, b.y - r, r * 2, r * 2); }
    for (const K of hot) for (const [j, size] of LICK) { const h = blazing(K, j); if (h <= .02) continue; const b = along(K, j / BINS), n = noise(now / 130, j * 5 + 7), w = W * 1.75 * size * (.6 + .4 * h), tall = W * 2.7 * size * (.35 + .65 * h) * (.62 + .6 * n); // chamas nas voltas acesas, cada uma no seu ritmo
      f.globalAlpha = Math.min(1, h * 1.4) * .82; f.save(); f.translate(b.x, b.y + W * .3); f.scale(j & 1 ? -1 : 1, 1); f.drawImage(flames[j % 2], -w / 2, -tall, w, tall); f.restore(); }
    if (lit) { const beat = .85 + .15 * noise(now / 60, 70), z = room(t, q, Math.min(big, W * 2.4) * beat); f.globalAlpha = .3 + .3 * power; f.drawImage(halo, q.x - z, q.y - z, z * 2, z * 2);
      if (power > .02) { const flat = Math.abs(Math.sin(q.a)), w = W * (2.5 + flat * .3) * (.55 + .45 * power), h = reach; f.globalAlpha = Math.min(1, power * 1.6); f.imageSmoothingQuality = 'high'; f.drawImage(flames[0], q.x - w / 2, q.y + W * .3 - h, w, h); } }
    f.lineCap = 'round';
    for (const b of here) if (!b.smoke) { const k = 1 - b.t / b.life; f.globalAlpha = clamp(k * 1.5) * edge(b) * (b.ash ? .55 : 1);
      if (b.ash) { f.fillStyle = '#c9c5be'; f.beginPath(); f.arc(b.x, b.y, b.r, 0, 7); f.fill(); continue; }
      f.strokeStyle = k > .62 ? '#fff0c4' : k > .34 ? '#ffb04a' : '#e2560f'; f.lineWidth = b.r * (.5 + .4 * k); f.beginPath(); f.moveTo(b.x, b.y); f.lineTo(b.x - b.vx * .042, b.y - b.vy * .042); f.stroke(); }
    f.globalAlpha = 1; };

  // ---- um quadro: anda com a queima, solta fagulhas, redesenha só os pedaços que mudaram e dorme quando tudo esfria ----
  const frame = (now, force) => {
    if (!pts.length || calm()) return;
    const dt = clamp((now - last) / 1000, 0, .05); last = now;
    const aim = settle(target()), old = front, first = front < 0; let was = burnAt;
    if (first) { front = aim; was = burnAt = clamp(Math.round(front), 0, pts.length - 1); syncKnots(); } // página aberta já no meio: o que ficou para trás é cinza
    else front = rush !== null || Math.abs(aim - front) < .6 ? aim : front + (aim - front) * (1 - Math.exp(-dt / .07));
    // o fogo leva um tempo para dar as voltas do nó, mesmo com rolagem rápida; fora da tela ele não espera
    if (rush === null && !first) for (const K of ties) { if (K.y + W * 3 < scrollY || K.y - W * 3 > scrollY + innerHeight) continue; const n = K.i1 - K.i0;
      if (front > old && old < K.i1 && front > K.i0) front = Math.min(front, Math.max(old, K.i0) + n * dt / 1.7); else if (front < old && old > K.i0 && front < K.i1) front = Math.max(front, Math.min(old, K.i1) - n * dt / 1.2); }
    burnAt = clamp(Math.round(front), 0, pts.length - 1);
    const moving = Math.abs(aim - front) >= .6 || burnAt !== was;
    if (force || burnAt !== was) dispatchEvent(new CustomEvent('fuse', {detail: pts[burnAt].v}));
    if (burnAt > was) { for (let i = was + 1; i <= burnAt; i++) { const p = pts[i]; p.t0 = now - (burnAt - i) / (burnAt - was) * dt * 1000; p.t1 = -1e9; } hot = now + 3000; retreat = 0; }
    if (burnAt < was) { // voltou: a corda se refaz e solta pequenas fagulhas
      const lo = scrollY - 40, hi = scrollY + innerHeight + 40; let n = Math.min(9, 1 + (was - burnAt) * step / 16);
      for (let i = burnAt + 1; i <= was; i++) { pts[i].t0 = -1e9; pts[i].t1 = now; }
      for (; n > 0 && bits.length < 160; n--) { const k = pts[burnAt + Math.ceil(Math.random() * (was - burnAt))], q = k.t === KNOT ? tip() : k; if (q.y > lo && q.y < hi) spark(q, 60 * clamp(R / 40, .35, 1), 26, .5, .6 + Math.random() * .7); }
      hot = Math.max(hot, now + 400); retreat = 1; }
    if (!moving) retreat = 0;
    const due = force || now - painted > 30;
    if (moving || due) {
      const el = Math.min(.1, (now - painted) / 1000); painted = now; full = force || !moving || now - fullAt > 28; if (full) fullAt = now;
      const on = now < awake, band = tiles.find(t => t.flat && pts[burnAt].y > t.y0 && pts[burnAt].y < t.y1), tall = band ? Math.min(W * 3, pts[burnAt].y - band.y0 + W * .3) : W * 3.5;
      power = clamp(power + (on ? el * 3 : -el * 1.2)); if (retreat) power = Math.min(power, .55);
      const goalReach = tall * (.45 + .55 * power); reach += (goalReach - reach) * (reach ? clamp(el * 12) : 1); if (band) reach = Math.min(reach, tall);
      for (const K of ties) heatKnot(K, now, el, on);
      const live = ties.filter(K => K.live); if (full && (power > .02 || live.length)) flame(now); if (full && live.length) flame(now + 7300, fgs[1]); fly(el);
      const lo = scrollY - innerHeight * .8, hi = scrollY + innerHeight * 1.8, a = Math.min(was, burnAt) - W * 2, b = Math.max(was, burnAt) + W * 2;
      for (const t of tiles) {
        if (moving && t.a <= b && t.b >= a) t.cool = Math.max(t.cool, now + 3200); // este pedaço tem brasa ou está se refazendo
        if (live.some(K => touches(K, t))) t.cool = Math.max(t.cool, now + 120);
        const near = t.y1 > lo && t.y0 < hi, tip = t.a <= burnAt + W && t.b >= burnAt - W * 1.2 && power > 0;
        if (t.cool > now || tip || (t.cool && now >= t.cool)) { t.dirty = true; if (now >= t.cool) t.cool = 0; }
        if (t.dirty && near && (full || (moving && t.a <= b && t.b >= a))) paint(t, now);
        if (near || t.fx.width) effects(t, now); }
      if (full) tiles.filter(t => t.dirty && t.cool <= now).slice(0, 2).forEach(t => paint(t, now)); // os de fora da tela, aos poucos
      keg.classList.toggle('lit', burnAt >= pts.length - 1); fuse.dataset.burn = burnAt + '/' + pts.length; fuse.dataset.frames = +(fuse.dataset.frames || 0) + 1;
    }
    cancelAnimationFrame(raf); clearTimeout(timer); raf = timer = 0;
    if (document.hidden) return;
    if (moving) raf = requestAnimationFrame(frame);
    else if (now < awake || power > 0 || now < hot || bits.length || tiles.some(t => t.dirty || t.cool)) timer = setTimeout(() => { timer = 0; raf = requestAnimationFrame(frame); }, 26);
  };
  const go = () => { if (!raf) { clearTimeout(timer); timer = 0; raf = requestAnimationFrame(frame); } };
  const wake = () => { if (pts.length && !calm()) { awake = performance.now() + 12000; go(); } };
  const draw = () => { wake(); frame(performance.now()); };
  let rebuild = 0, running = false;
  const relayout = () => { cancelAnimationFrame(rebuild); rebuild = requestAnimationFrame(build); };
  addEventListener('scroll', () => { if (!running) rush = null; if (document.readyState !== 'complete' && !running) front = -1; /* o navegador voltando ao ponto em que a página estava: não é o visitante rolando */ wake(); }, {passive: true}); addEventListener('resize', relayout); addEventListener('load', relayout);
  for (const t of ['pointermove', 'keydown', 'visibilitychange']) addEventListener(t, wake, {passive: true});
  matchMedia('(prefers-reduced-motion: reduce)').addEventListener('change', () => { sign = ''; relayout(); });
  if ('ResizeObserver' in window) { const ro = new ResizeObserver(build); ro.observe(document.body); blocks.forEach(b => ro.observe(b)); } // algo mudou de tamanho: refaz antes de aparecer na tela
  build(); wake();

  // ---- no clique, o que falta do pavio corre rápido até o barril; só então vem a explosão ----
  const burnRest = done => {
    if (running) return;
    const from = pts.length > 1 ? burnAt / (pts.length - 1) : 1;
    if (from >= 1) return done();
    const ms = 420, start = performance.now();
    running = true;
    const frame = now => {
      const t = Math.min(1, Math.max(0, now - start) / ms);
      rush = from + (1 - from) * t; draw();
      if (t < 1) return requestAnimationFrame(frame);
      running = false; done();
    };
    requestAnimationFrame(frame);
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
    if (voice && !muted) { voice.currentTime = 0; voice.play().catch(() => {}); } // na hora do clique, senão o navegador bloqueia
    const char = () => { btn.classList.remove('charred'); void btn.offsetWidth; btn.classList.add('charred'); clearTimeout(btn.cool); btn.cool = setTimeout(() => btn.classList.remove('charred'), 5000); };
    if (calm()) return char();
    const r = btn.getBoundingClientRect();
    const x = e.detail ? e.clientX : r.left + r.width / 2, y = e.detail ? e.clientY : r.top + r.height / 2;
    burnRest(() => { blast(x, y); btn.classList.remove('kick'); void btn.offsetWidth; btn.classList.add('kick'); char(); });
  }));
})();
