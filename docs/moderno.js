(() => {
  const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
  // barra de leitura
  const bar = document.body.appendChild(document.createElement('div'));
  bar.className = 'progress'; bar.setAttribute('aria-hidden', 'true');
  // seção atual no menu
  const links = [...document.querySelectorAll('nav a[href^="#"]')];
  let here;
  const onScroll = () => {
    const max = document.documentElement.scrollHeight - innerHeight;
    let cur = null;
    for (const a of links) if (document.querySelector(a.hash).getBoundingClientRect().top < innerHeight * .4) cur = a;
    bar.style.transform = `scaleX(${max > 0 ? Math.min(1, scrollY / max) : 0})`; // mede primeiro, escreve depois: a página não é recalculada duas vezes
    if (cur !== here) { here = cur; links.forEach(a => a.classList.toggle('here', a === cur)); }
  };
  addEventListener('scroll', onScroll, {passive: true}); addEventListener('resize', onScroll); onScroll();
  if (calm || !('IntersectionObserver' in window)) return;
  // blocos entram ao chegar na tela; o aviso de risco fica de fora
  const io = new IntersectionObserver(es => es.forEach(e => {
    if (e.isIntersecting) { e.target.classList.add('in'); io.unobserve(e.target); }
  }), {threshold: .08});
  document.querySelectorAll('.feat, ol.steps > li, .cards .card, .card.dl').forEach(el => { el.classList.add('reveal'); io.observe(el); });
  // a rota do desenho vai sendo traçada
  document.querySelectorAll('svg.art').forEach(svg => {
    const route = [...svg.querySelectorAll('path[stroke-width="3"][fill="none"]')];
    if (!route.length) return;
    route.forEach((p, i) => { p.setAttribute('pathLength', '1'); p.setAttribute('stroke-dasharray', '1'); p.classList.add('d' + i); });
    svg.classList.add('draw'); io.observe(svg);
  });
})();
