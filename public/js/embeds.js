/* Chiri on-demand lazy embed hydration: GitHub Cards, X Posts, NeoDB Cards */
(function () {
  'use strict';
  if (!window.Chiri) return;

  function readCache(key, ttlMs) {
    try {
      const raw = localStorage.getItem(key);
      if (!raw) return null;
      const obj = JSON.parse(raw);
      if (!obj || Date.now() - obj.ts > ttlMs) return null;
      return obj.data;
    } catch (_) {
      return null;
    }
  }

  function writeCache(key, data) {
    try {
      localStorage.setItem(key, JSON.stringify({ ts: Date.now(), data: data }));
    } catch (_) {}
  }

  function observeOnce(elements, onEnter, addCleanup) {
    if (!elements.length) return;
    if (!('IntersectionObserver' in window)) {
      elements.forEach(onEnter);
      return;
    }
    const io = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (entry.isIntersecting) {
          io.unobserve(entry.target);
          onEnter(entry.target);
        }
      });
    }, { rootMargin: '200px 0px' });
    elements.forEach(function (el) { io.observe(el); });
    addCleanup(function () { io.disconnect(); });
  }

  function initGitHubCards(addCleanup) {
    const cards = Array.from(document.querySelectorAll('.gc-container[data-repo]'));
    if (!cards.length) return;

    const nf = new Intl.NumberFormat('en', { notation: 'compact', maximumFractionDigits: 1 });
    const ttl = 60 * 60 * 1000;

    function applyData(card, data) {
      const avatar = card.querySelector('.gc-owner-avatar');
      const desc = card.querySelector('.gc-repo-description');
      const stars = card.querySelector('.gc-stars-count');
      const forks = card.querySelector('.gc-forks-count');
      const lic = card.querySelector('.gc-license-info');
      if (avatar && data.owner && typeof data.owner.avatar_url === 'string') {
        try {
          const parsed = new URL(data.owner.avatar_url);
          if (parsed.protocol === 'https:') {
            avatar.style.backgroundImage = 'url(' + JSON.stringify(parsed.toString()) + ')';
          }
        } catch (_) {}
      }
      if (desc) desc.textContent = data.description || 'No description';
      if (stars) stars.textContent = nf.format(data.stargazers_count || 0);
      if (forks) forks.textContent = nf.format(data.forks_count || 0);
      if (lic) lic.textContent = (data.license && data.license.spdx_id) ? data.license.spdx_id : 'No License';
    }

    observeOnce(cards, function (card) {
      const repo = card.dataset.repo;
      if (!repo) return;
      const cacheKey = 'chiri-gh-' + repo;
      const cached = readCache(cacheKey, ttl);
      if (cached) { applyData(card, cached); return; }
      fetch('https://api.github.com/repos/' + repo, { headers: { Accept: 'application/vnd.github+json' } })
        .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
        .then(function (data) { writeCache(cacheKey, data); applyData(card, data); })
        .catch(function () {});
    }, addCleanup);
  }

  function initXCards() {
    const tweets = document.querySelectorAll('.twitter-tweet');
    if (!tweets.length) return;
    const theme = (window.ThemeManager && window.ThemeManager.getEffective)
      ? window.ThemeManager.getEffective()
      : (document.documentElement.classList.contains('dark') ? 'dark' : 'light');
    tweets.forEach(function (el) { el.setAttribute('data-theme', theme); });
    if (document.querySelector('script[src*="platform.twitter.com/widgets.js"]')) {
      if (window.twttr && window.twttr.widgets && typeof window.twttr.widgets.load === 'function') {
        window.twttr.widgets.load();
      }
      return;
    }
    const loadScript = function () {
      const s = document.createElement('script');
      s.src = 'https://platform.twitter.com/widgets.js';
      s.async = true;
      document.head.appendChild(s);
    };
    if ('requestIdleCallback' in window) requestIdleCallback(loadScript, { timeout: 2000 });
    else setTimeout(loadScript, 150);
  }

  function initNeoDBCards(addCleanup) {
    const containers = Array.from(document.querySelectorAll('.neodb-card-container[data-url]'));
    if (!containers.length) return;

    const isZh = (document.body.dataset.lang || 'zh') === 'zh';
    const ttl = 60 * 60 * 1000;

    function toList(v) {
      if (Array.isArray(v)) return v.map(function (x) { return String(x || '').trim(); }).filter(Boolean);
      return v ? [String(v).trim()] : [];
    }

    const fieldDefs = {
      movie: [
        [isZh ? '导演' : 'Director', function (d) { return toList(d.director).join(', '); }],
        [isZh ? '演员' : 'Cast', function (d) { return toList(d.actor).join(', '); }],
        [isZh ? '类型' : 'Genre', function (d) { return toList(d.genre).join(', '); }],
        [isZh ? '上映时间' : 'Year', function (d) { return d.year ? String(d.year) : ''; }]
      ],
      tv: [
        [isZh ? '导演' : 'Director', function (d) { return toList(d.director).join(', '); }],
        [isZh ? '类型' : 'Genre', function (d) { return toList(d.genre).join(', '); }],
        [isZh ? '首播' : 'Year', function (d) { return d.year ? String(d.year) : ''; }]
      ],
      music: [
        [isZh ? '艺术家' : 'Artist', function (d) { return toList(d.artist)[0] || ''; }],
        [isZh ? '流派' : 'Genre', function (d) { return toList(d.genre).join(', '); }],
        [isZh ? '发行时间' : 'Released', function (d) { return d.release_date ? String(d.release_date) : ''; }]
      ],
      album: [
        [isZh ? '艺术家' : 'Artist', function (d) { return toList(d.artist)[0] || ''; }],
        [isZh ? '流派' : 'Genre', function (d) { return toList(d.genre).join(', '); }],
        [isZh ? '发行时间' : 'Released', function (d) { return d.release_date ? String(d.release_date) : ''; }]
      ],
      book: [
        [isZh ? '作者' : 'Author', function (d) { return toList(d.author).join(', '); }],
        [isZh ? '出版社' : 'Publisher', function (d) { return toList(d.publisher || d.pub_house || d.company).join(', '); }]
      ],
      game: [
        [isZh ? '开发者' : 'Developer', function (d) { return toList(d.developer).join(', '); }],
        [isZh ? '类型' : 'Genre', function (d) { return toList(d.genre).join(', '); }],
        [isZh ? '发行时间' : 'Released', function (d) { return d.release_date ? String(d.release_date) : ''; }]
      ],
      podcast: [
        [isZh ? '主播' : 'Host', function (d) { return toList(d.host || d.artist || d.creator).join(', '); }],
        [isZh ? '类型' : 'Genre', function (d) { return toList(d.genre).join(', '); }]
      ]
    };

    function renderFallback(container, url) {
      const a = document.createElement('a');
      a.className = 'neodb-card';
      a.href = url;
      a.target = '_blank';
      a.rel = 'noopener noreferrer';
      const inner = document.createElement('div');
      inner.className = 'neodb-fallback';
      inner.textContent = 'NeoDB · ' + url.replace(/^https?:\/\//, '');
      a.appendChild(inner);
      container.replaceChildren(a);
    }

    function renderCard(container, data, url) {
      const cat = String(data.category || '');
      const isSq = (cat === 'music' || cat === 'album' || cat === 'podcast');
      const card = document.createElement('a');
      card.className = 'neodb-card ' + (isSq ? 'compact' : 'standard');
      card.href = url;
      card.target = '_blank';
      card.rel = 'noopener noreferrer';

      const coverUrl = data.cover_image_url || data.cover_url || '';
      if (coverUrl && /^https?:\/\//.test(coverUrl)) {
        const img = document.createElement('img');
        img.className = 'neodb-cover ' + (isSq ? 'music' : 'other');
        img.src = coverUrl;
        img.alt = String(data.title || data.name || '');
        img.loading = 'lazy';
        card.appendChild(img);
      }

      const info = document.createElement('div');
      info.className = 'neodb-info';
      const title = document.createElement('div');
      title.className = 'neodb-title';
      title.textContent = String(data.display_title || data.title || data.name || url);
      info.appendChild(title);

      const ratingNum = parseFloat(data.rating);
      if (Number.isFinite(ratingNum) && ratingNum > 0) {
        const r = document.createElement('div');
        r.className = 'rating';
        const bg = document.createElement('span');
        bg.className = 'allstarbg';
        const fg = document.createElement('span');
        fg.className = 'allstarfg';
        fg.style.width = Math.max(0, Math.min(100, Math.round(ratingNum * 10))) + '%';
        bg.appendChild(fg);
        const num = document.createElement('span');
        num.className = 'rating_nums';
        num.textContent = ratingNum.toFixed(1);
        r.appendChild(bg);
        r.appendChild(num);
        info.appendChild(r);
      }

      (fieldDefs[cat] || []).forEach(function (pair) {
        const val = pair[1](data);
        if (val) {
          const f = document.createElement('div');
          f.className = 'neodb-field';
          f.textContent = pair[0] + ': ' + val;
          info.appendChild(f);
        }
      });

      card.appendChild(info);
      container.replaceChildren(card);
    }

    observeOnce(containers, function (container) {
      const url = container.getAttribute('data-url');
      if (!url) return;
      const m = url.match(/^https?:\/\/(?:www\.)?neodb\.social\/(movie|book|music|album|game|tv\/season|tv|podcast)\/([\w-]+)/);
      if (!m) { renderFallback(container, url); return; }
      const apiUrl = 'https://neodb.social/api/' + m[1] + '/' + m[2];
      const cacheKey = 'chiri-neodb-' + m[1] + '-' + m[2];
      const cached = readCache(cacheKey, ttl);
      if (cached) { renderCard(container, cached, url); return; }
      fetch(apiUrl, { mode: 'cors', headers: { Accept: 'application/json' } })
        .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
        .then(function (json) {
          const data = (json && json.data && typeof json.data === 'object') ? json.data : json;
          if (!data || typeof data !== 'object') throw new Error('Bad JSON');
          writeCache(cacheKey, data);
          renderCard(container, data, url);
        })
        .catch(function () { renderFallback(container, url); });
    }, addCleanup);
  }

  window.Chiri.register('embeds', function (ctx) {
    initGitHubCards(ctx.addCleanup);
    initXCards();
    initNeoDBCards(ctx.addCleanup);
  });
})();
