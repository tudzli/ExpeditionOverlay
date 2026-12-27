// v3: enfeites da proposta. Sem este arquivo a página continua completa.
(() => {
  const still = matchMedia('(prefers-reduced-motion: reduce)');

  // pedras rúnicas: acendem quando o fogo do pavio passa por elas (e apagam se a rolagem voltar)
  const steps = [...document.querySelectorAll('ol.steps > li')];
  let fireY = -1;
  const top = e => { let y = 0; while (e) { y += e.offsetTop; e = e.offsetParent; } return y; }; // sem contar o deslize de entrada
  const runes = () => steps.forEach(li => li.classList.toggle('lit', still.matches || fireY >= top(li) + 39));
  addEventListener('fuse', e => { fireY = e.detail; runes(); });
  addEventListener('resize', runes); still.addEventListener('change', runes); runes();

  // fagulhas nas duas margens, ao longo da página inteira. Cada tela ocupa só a margem: nunca chega a texto, cartão ou botão.
  // As telas são pedaços presos à página: quem as move na rolagem é o navegador, no ritmo do monitor, junto com o resto
  const main = document.querySelector('.card.dl') || document.querySelector('main section');
  const box = document.body.appendChild(document.createElement('div')); box.className = 'margins'; box.setAttribute('aria-hidden', 'true');
  const dot = (() => { const c = document.createElement('canvas'); c.width = c.height = 32; const g = c.getContext('2d'), r = g.createRadialGradient(16, 16, 0, 16, 16, 16); r.addColorStop(0, 'rgba(255,226,160,1)'); r.addColorStop(.2, 'rgba(255,170,74,.95)'); r.addColorStop(.36, 'rgba(255,106,20,.3)'); r.addColorStop(1, 'rgba(255,80,10,0)'); g.fillStyle = r; g.fillRect(0, 0, 32, 32); return c; })();
  const rnd = (a, b) => a + Math.random() * (b - a), TALL = 512, REST = 12000;
  let w = 0, sign = '', cols = [], raf = 0, timer = 0, last = 0, awake = 0, pace = 1; // pace: 1 = andando, 0 = paradas
  const born = (y0, h, e = {}) => Object.assign(e, {x: rnd(6, w - 6), y: y0 + rnd(0, h), v: rnd(16, 46), r: rnd(2.4, 6.5), f: rnd(0, 6.28), t: 0, life: rnd(4, 10)});
  const place = () => {
    const cw = document.documentElement.clientWidth; let x = 0, e = main; while (e) { x += e.offsetLeft; e = e.offsetParent; }
    const page = Math.floor(document.body.getBoundingClientRect().bottom + scrollY), now = [cw, x, page, innerHeight].join(); if (now === sign) return; sign = now;
    w = x >= 44 ? Math.floor(x - 12) : 0; // margem pequena (celular): sem fagulhas
    box.textContent = ''; const each = Math.max(5, Math.min(22, w * innerHeight / 9000)) / innerHeight; // quantas por ponto de altura
    cols = [0, cw - w].map(left => Array.from({length: w ? Math.ceil(page / TALL) : 0}, (_, i) => {
      const y0 = i * TALL, h = Math.min(TALL, page - y0), cv = document.createElement('canvas'), n = h * each;
      cv.className = 'sparks'; cv.width = cv.height = 0; cv.style.cssText = `left:${left}px;top:${y0}px;width:${w}px;height:${h}px`; box.appendChild(cv);
      return {cv, g: cv.getContext('2d'), y0, h, on: false, list: Array.from({length: Math.floor(n) + (Math.random() < n % 1)}, () => { const b = born(y0, h); b.t = rnd(0, b.life); return b; })}; }));
    draw(0); run();
  };
  // anda e redesenha os pedaços na tela; os vizinhos já ficam prontos para a rolagem, e os distantes devolvem a memória
  const draw = dt => {
    const y = scrollY, H = innerHeight;
    for (const col of cols) {
      for (const t of col) {
        const seen = t.y0 < y + H + 60 && t.y0 + t.h > y - 60, near = t.y0 < y + H * 2.2 && t.y0 + t.h > y - H * 1.2;
        t.on = seen || (near && !t.cv.width);
        if (!near) { if (t.cv.width) t.cv.width = t.cv.height = 0; }
        else if (!t.cv.width) { t.cv.width = w; t.cv.height = t.h; }
        else if (seen) { t.g.globalAlpha = 1; t.g.clearRect(0, 0, w, t.h); }
      }
      for (const t of col) if (t.on) for (const e of t.list) {
        e.t += dt; e.f += dt * 1.7; if (e.t > e.life) born(t.y0, t.h, e);
        e.x += Math.sin(e.f) * 11 * dt; e.y -= e.v * dt;
        const x = Math.max(e.r, Math.min(w - e.r, e.x)), a = Math.max(0, Math.sin(Math.PI * e.t / e.life)) * (.72 + .28 * Math.sin(e.f * 5));
        for (let i = Math.max(0, Math.floor((e.y - e.r) / TALL)); i <= Math.floor((e.y + e.r) / TALL); i++) { const c = col[i]; if (c && c.on) { c.g.globalAlpha = a; c.g.drawImage(dot, x - e.r, e.y - e.r - c.y0, e.r * 2, e.r * 2); } } // na emenda, metade em cada pedaço
      }
    }
    box.dataset.frames = +(box.dataset.frames || 0) + 1;
  };
  const frame = now => {
    raf = 0; const dt = Math.min(.1, (now - last) / 1000); last = now;
    pace = Math.max(0, Math.min(1, pace + (now < awake ? dt * 2.5 : -dt / 2))); draw(dt * pace);
    if (pace > 0 || now < awake) timer = setTimeout(() => { timer = 0; raf = requestAnimationFrame(frame); }, 30); // cerca de 30 quadros por segundo bastam; sem ninguém mexendo, elas param aos poucos e o trabalho acaba
  };
  const run = () => {
    const on = w > 0 && !document.hidden && !still.matches;
    if (on && !raf && !timer) { last = performance.now(); raf = requestAnimationFrame(frame); }
    else if (!on) { cancelAnimationFrame(raf); clearTimeout(timer); raf = timer = 0; }
  };
  const wake = () => { awake = performance.now() + REST; run(); };
  awake = performance.now() + REST; place(); addEventListener('resize', place); addEventListener('load', place);
  if ('ResizeObserver' in window) new ResizeObserver(place).observe(document.body);
  addEventListener('scroll', () => { wake(); if (cols[0].some(t => !t.cv.width && t.y0 < scrollY + innerHeight && t.y0 + t.h > scrollY)) draw(0); }, {passive: true}); // salto para longe: desenha antes de aparecer
  for (const t of ['pointermove', 'keydown']) addEventListener(t, wake, {passive: true});
  document.addEventListener('visibilitychange', wake); still.addEventListener('change', run);

  // topo: luz da lanterna na arte
  const hero = document.querySelector('.hero');
  if (!hero) return;
  const lamp = document.createElement('div'); lamp.setAttribute('aria-hidden', 'true'); lamp.className = 'lantern'; hero.insertBefore(lamp, hero.querySelector('.wrap')); // antes do texto: passa sempre por trás dele
  const art = new Image();
  // acha a lanterna mesmo com a arte cortada ("cover"): ponto 96,4% x 19,6% da imagem
  const hang = () => {
    if (!art.naturalWidth) return;
    const W = hero.clientWidth, H = hero.clientHeight, s = Math.max(W / art.naturalWidth, H / art.naturalHeight), iw = art.naturalWidth * s, ih = art.naturalHeight * s;
    const posX = parseFloat(getComputedStyle(hero).backgroundPositionX) / 100;
    const x = (W - iw) * posX + iw * .964, y = (H - ih) * .5 + ih * .196, r = Math.max(34, iw * .055);
    lamp.hidden = x < 0 || x > W;
    Object.assign(lamp.style, {left: x - r + 'px', top: y - r + 'px', width: r * 2 + 'px', height: r * 2 + 'px'});
  };
  art.onload = hang; art.src = 'images/hero.jpg';
  addEventListener('resize', hang); if ('ResizeObserver' in window) new ResizeObserver(hang).observe(hero);
  let seen = true; const glow = () => hero.classList.toggle('off', !seen || document.hidden || still.matches);
  if ('IntersectionObserver' in window) new IntersectionObserver(es => { seen = es[0].isIntersecting; glow(); }).observe(hero);
  document.addEventListener('visibilitychange', glow); still.addEventListener('change', glow); glow();
})();
