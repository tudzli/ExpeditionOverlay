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

  // fagulhas nas duas margens, ao longo da página inteira. Cada tela ocupa só a margem: nunca chega a texto, cartão ou botão
  const main = document.querySelector('.card.dl') || document.querySelector('main section');
  const sides = [0, 1].map(k => { const cv = document.createElement('canvas'); cv.className = 'sparks'; cv.setAttribute('aria-hidden', 'true'); document.body.appendChild(cv); return {k, cv, g: cv.getContext('2d'), list: []}; });
  const dot = (() => { const c = document.createElement('canvas'); c.width = c.height = 32; const g = c.getContext('2d'), r = g.createRadialGradient(16, 16, 0, 16, 16, 16); r.addColorStop(0, 'rgba(255,226,160,1)'); r.addColorStop(.2, 'rgba(255,170,74,.95)'); r.addColorStop(.36, 'rgba(255,106,20,.3)'); r.addColorStop(1, 'rgba(255,80,10,0)'); g.fillStyle = r; g.fillRect(0, 0, 32, 32); return c; })();
  const rnd = (a, b) => a + Math.random() * (b - a);
  let w = 0, h = 0, raf = 0, timer = 0, last = 0, sy = 0, page = 0;
  const born = (e = {}) => Object.assign(e, {x: rnd(6, w - 6), y: rnd(0, h), v: rnd(16, 46), r: rnd(2.4, 6.5), f: rnd(0, 6.28), t: 0, life: rnd(4, 10)});
  const place = () => {
    const cw = document.documentElement.clientWidth; let x = 0, e = main; while (e) { x += e.offsetLeft; e = e.offsetParent; }
    const nw = x >= 44 ? Math.floor(x - 12) : 0, nh = innerHeight; if (nw === w && nh === h && cw === page) return; page = cw; // margem pequena (celular): sem fagulhas
    w = nw; h = nh;
    for (const s of sides) { s.cv.hidden = !w; s.cv.width = w || 1; s.cv.height = w ? h : 1; s.cv.style.cssText = `width:${w}px;height:${h}px;${s.k ? 'left:' + (cw - w) : 'left:0'}px`;
      s.list = Array.from({length: w ? Math.max(5, Math.min(22, Math.round(w * h / 9000))) : 0}, () => { const b = born(); b.t = rnd(0, b.life); return b; }); }
    run();
  };
  const frame = now => {
    raf = 0; timer = setTimeout(() => { raf = requestAnimationFrame(frame); }, 30); // cerca de 30 quadros por segundo bastam
    const dt = Math.min(.1, (now - last) / 1000), dy = scrollY - sy; last = now; sy = scrollY;
    for (const {cv, g, list} of sides) {
      g.globalAlpha = 1; g.clearRect(0, 0, w, h);
      for (const e of list) {
        e.t += dt; e.f += dt * 1.7; if (e.t > e.life) born(e);
        e.x += Math.sin(e.f) * 11 * dt; e.y -= e.v * dt + dy; e.y = ((e.y + 10) % (h + 20) + h + 20) % (h + 20) - 10; // presas à página: rolam com ela
        const x = Math.max(e.r, Math.min(w - e.r, e.x));
        g.globalAlpha = Math.max(0, Math.sin(Math.PI * e.t / e.life)) * (.72 + .28 * Math.sin(e.f * 5)); g.drawImage(dot, x - e.r, e.y - e.r, e.r * 2, e.r * 2);
      }
      cv.dataset.frames = +(cv.dataset.frames || 0) + 1;
    }
  };
  const run = () => {
    const on = w > 0 && !document.hidden && !still.matches;
    if (on && !raf && !timer) { last = performance.now(); sy = scrollY; raf = requestAnimationFrame(frame); }
    else if (!on) { cancelAnimationFrame(raf); clearTimeout(timer); raf = timer = 0; }
  };
  place(); addEventListener('resize', place); addEventListener('load', place);
  if ('ResizeObserver' in window) new ResizeObserver(place).observe(document.body);
  document.addEventListener('visibilitychange', run); still.addEventListener('change', run); run();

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
