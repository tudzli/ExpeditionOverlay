// animação das runas: pausar, ver passo a passo e ampliar
(() => {
  const img = document.querySelector('#runes-gif img'); if (!img) return;
  const gif = img.getAttribute('src'), steps = [1, 2, 3, 4].map(n => `images/runes-step${n}.png`);
  let step = 0;
  const box = document.createElement('div'); box.className = 'player';
  const make = (label, fn) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = label; b.onclick = fn; box.appendChild(b); return b; };
  const play = make('Pause', () => img.src.endsWith('.gif') ? show(0) : run());
  const next = make('Next step', () => show((step + 1) % steps.length));
  const show = n => { step = n; img.src = steps[n]; play.textContent = 'Play'; next.hidden = false; };
  const run = () => { img.src = gif; play.textContent = 'Pause'; next.hidden = true; };
  const zoom = () => {
    const d = document.createElement('dialog'); d.className = 'zoom';
    const b = document.createElement('button'); b.type = 'button'; b.textContent = 'Close'; b.onclick = () => d.close();
    const big = new Image(); big.src = img.src; big.alt = img.alt;
    d.append(b, big); d.onclose = () => d.remove(); d.onclick = e => { if (e.target === d) d.close(); };
    document.body.appendChild(d); d.showModal();
  };
  make('Enlarge', zoom); img.onclick = zoom;
  img.after(box);
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) show(0); else run();
})();
