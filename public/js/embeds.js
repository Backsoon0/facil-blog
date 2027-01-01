/* Chiri on-demand lazy embed hydration: GitHub Cards, X Posts, NeoDB Cards */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el;
  const TTL = 60 * 60 * 1000;

  const readCache = (k) => {
    try { const o = JSON.parse(localStorage.getItem(k) || 'null'); return o && Date.now() - o.ts <= TTL ? o.data : null; }
    catch (_) { return null; }
  };
  const writeCache = (k, data) => { try { localStorage.setItem(k, JSON.stringify({ ts: Date.now(), data })); } catch (_) {} };

  function observeOnce(elements, onEnter, addCleanup) {
    if (!elements.length) return;
    if (!('IntersectionObserver' in window)) { elements.forEach(onEnter); return; }
    const io = new IntersectionObserver((entries) => {
      entries.forEach((e) => { if (e.isIntersecting) { io.unobserve(e.target); onEnter(e.target); } });
    }, { rootMargin: '200px 0px' });
    elements.forEach((n) => io.observe(n));
    addCleanup(() => io.disconnect());
  }

  function initGitHubCards(addCleanup) {
    const cards = Array.from(document.querySelectorAll('.gc-container[data-repo]'));
    if (!cards.length) return;
    const nf = new Intl.NumberFormat('en', { notation: 'compact', maximumFractionDigits: 1 });
    const apply = (card, d) => {
      const av = card.querySelector('.gc-owner-avatar');
      if (av && typeof d.owner?.avatar_url === 'string') {
        try { const u = new URL(d.owner.avatar_url); if (u.protocol === 'https:') av.style.backgroundImage = `url(${JSON.stringify(u.toString())})`; } catch (_) {}
      }
      const set = (sel, val) => { const n = card.querySelector(sel); if (n) n.textContent = val; };
      set('.gc-repo-description', d.description || 'No description');
      set('.gc-stars-count', nf.format(d.stargazers_count || 0));
      set('.gc-forks-count', nf.format(d.forks_count || 0));
      set('.gc-license-info', d.license?.spdx_id || 'No License');
    };
    observeOnce(cards, (card) => {
      const repo = card.dataset.repo;
      if (!repo) return;
      const key = 'chiri-gh-' + repo, cached = readCache(key);
      if (cached) { apply(card, cached); return; }
      fetch('https://api.github.com/repos/' + repo, { headers: { Accept: 'application/vnd.github+json' } })
        .then((r) => { if (!r.ok) throw 0; return r.json(); })
        .then((d) => { writeCache(key, d); apply(card, d); })
        .catch(() => {});
    }, addCleanup);
  }

  function initXCards() {
    const tweets = document.querySelectorAll('.twitter-tweet');
    if (!tweets.length) return;
    const theme = window.ThemeManager?.getEffective?.() || (document.documentElement.classList.contains('dark') ? 'dark' : 'light');
    tweets.forEach((n) => n.setAttribute('data-theme', theme));
    if (document.querySelector('script[src*="platform.twitter.com/widgets.js"]')) { window.twttr?.widgets?.load?.(); return; }
    const load = () => { const s = el('script'); s.src = 'https://platform.twitter.com/widgets.js'; s.async = true; document.head.appendChild(s); };
    'requestIdleCallback' in window ? requestIdleCallback(load, { timeout: 2000 }) : setTimeout(load, 150);
  }

  function initNeoDBCards(addCleanup) {
    const containers = Array.from(document.querySelectorAll('.neodb-card-container[data-url]'));
    if (!containers.length) return;
    const zh = (document.body.dataset.lang || 'zh') === 'zh';
    const listStr = (v) => (Array.isArray(v) ? v : (v ? [v] : [])).map((x) => String(x || '').trim()).filter(Boolean).join(', ');
    const firstStr = (v) => (Array.isArray(v) ? v[0] : v) ? String(Array.isArray(v) ? v[0] : v).trim() : '';
    const L = (z, e) => zh ? z : e;
    const genre = [L('类型', 'Genre'), (d) => listStr(d.genre)];
    const released = [L('发行时间', 'Released'), (d) => d.release_date ? String(d.release_date) : ''];
    const musicFields = [[L('艺术家', 'Artist'), (d) => firstStr(d.artist)], genre, released];
    const fieldDefs = {
      movie: [[L('导演', 'Director'), (d) => listStr(d.director)], [L('演员', 'Cast'), (d) => listStr(d.actor)], genre, [L('上映时间', 'Year'), (d) => d.year ? String(d.year) : '']],
      tv: [[L('导演', 'Director'), (d) => listStr(d.director)], genre, [L('首播', 'Year'), (d) => d.year ? String(d.year) : '']],
      music: musicFields, album: musicFields,
      book: [[L('作者', 'Author'), (d) => listStr(d.author)], [L('出版社', 'Publisher'), (d) => listStr(d.publisher || d.pub_house || d.company)]],
      game: [[L('开发者', 'Developer'), (d) => listStr(d.developer)], genre, released],
      podcast: [[L('主播', 'Host'), (d) => listStr(d.host || d.artist || d.creator)], genre]
    };

    const mkAnchor = (cls, url) => { const a = el('a', cls); a.href = url; a.target = '_blank'; a.rel = 'noopener noreferrer'; return a; };
    const renderFallback = (box, url) => {
      const a = mkAnchor('neodb-card', url);
      a.appendChild(el('div', 'neodb-fallback', 'NeoDB · ' + url.replace(/^https?:\/\//, '')));
      box.replaceChildren(a);
    };

    function renderCard(box, d, url) {
      const cat = String(d.category || ''), isSq = cat === 'music' || cat === 'album' || cat === 'podcast';
      const card = mkAnchor('neodb-card ' + (isSq ? 'compact' : 'standard'), url);
      const cover = d.cover_image_url || d.cover_url || '';
      if (/^https?:\/\//.test(cover)) {
        const img = el('img', 'neodb-cover ' + (isSq ? 'music' : 'other'));
        img.src = cover; img.alt = String(d.title || d.name || ''); img.loading = 'lazy';
        card.appendChild(img);
      }
      const info = el('div', 'neodb-info');
      info.appendChild(el('div', 'neodb-title', d.display_title || d.title || d.name || url));
      const rating = parseFloat(d.rating);
      if (Number.isFinite(rating) && rating > 0) {
        const r = el('div', 'rating'), bg = el('span', 'allstarbg'), fg = el('span', 'allstarfg');
        fg.style.width = Math.max(0, Math.min(100, Math.round(rating * 10))) + '%';
        bg.appendChild(fg);
        r.append(bg, el('span', 'rating_nums', rating.toFixed(1)));
        info.appendChild(r);
      }
      (fieldDefs[cat] || []).forEach(([label, fn]) => {
        const val = fn(d);
        if (val) info.appendChild(el('div', 'neodb-field', `${label}: ${val}`));
      });
      card.appendChild(info);
      box.replaceChildren(card);
    }

    observeOnce(containers, (box) => {
      const url = box.getAttribute('data-url');
      if (!url) return;
      const m = url.match(/^https?:\/\/(?:www\.)?neodb\.social\/(movie|book|music|album|game|tv\/season|tv|podcast)\/([\w-]+)/);
      if (!m) { renderFallback(box, url); return; }
      const key = `chiri-neodb-${m[1]}-${m[2]}`, cached = readCache(key);
      if (cached) { renderCard(box, cached, url); return; }
      fetch(`https://neodb.social/api/${m[1]}/${m[2]}`, { mode: 'cors', headers: { Accept: 'application/json' } })
        .then((r) => { if (!r.ok) throw 0; return r.json(); })
        .then((j) => {
          const data = (j?.data && typeof j.data === 'object') ? j.data : j;
          if (!data || typeof data !== 'object') throw 0;
          writeCache(key, data); renderCard(box, data, url);
        })
        .catch(() => renderFallback(box, url));
    }, addCleanup);
  }

  window.Chiri.register('embeds', (ctx) => {
    initGitHubCards(ctx.addCleanup);
    initXCards();
    initNeoDBCards(ctx.addCleanup);
  });
})();
