// Versão e SHA-256 vêm da release mais recente no GitHub. Se a consulta falhar, fica o texto que já está na página.
fetch('https://api.github.com/repos/tudzli/ExpeditionOverlay/releases/latest')
  .then(r => r.ok ? r.json() : null)
  .then(rel => {
    if (!rel) return;
    const ver = /^v(\d+\.\d+\.\d+)$/.exec(rel.tag_name || '');
    const exe = (rel.assets || []).find(a => a.name === 'ExpeditionOverlay.exe');
    const sha = /^sha256:([0-9a-f]{64})$/i.exec((exe && exe.digest) || '');
    if (!ver || !sha) return; // versão e código mudam juntos, ou nada muda
    document.querySelectorAll('[data-ver]').forEach(el => el.textContent = ver[1]);
    document.querySelectorAll('[data-sha]').forEach(el => el.textContent = sha[1].toUpperCase());
  })
  .catch(() => {});
