/* Chiri core runtime — lean zero-dependency shell + on-demand module loader */
(function () {
  'use strict';

  const modules = new Map();
  const loadedScripts = new Map();
  const loadedStyles = new Map();
  const readyStyles = new Set();
  const cacheClearers = [];
  let searchCtrl = null, searchLoading = null, musicLoading = null;
  let pageAbort = null, pageCleanups = [];

  const el = (tag, cls, text) => {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text !== undefined && text !== null) n.textContent = String(text);
    return n;
  };

  const addCleanup = (fn) => { if (typeof fn === 'function') pageCleanups.push(fn); };

  function unmountPage() {
    if (pageAbort) { pageAbort.abort(); pageAbort = null; }
    while (pageCleanups.length) { try { pageCleanups.pop()(); } catch (_) {} }
  }

  function getConfig() {
    const d = document.body.dataset;
    return {
      contentWidth: Math.min(Math.max(parseFloat(d.contentWidth || '35rem') || 35, 25), 50),
      centeredLayout: d.centered !== 'false',
      tocEnabled: d.toc !== 'false',
      copyCode: d.copyCode !== 'disabled',
      imageViewer: d.imageViewer !== 'false',
      searchEnabled: d.search !== 'false',
      hmrEnabled: d.hmr === 'true'
    };
  }

  function onScrollRaf(fn, signal) {
    let ticking = false;
    fn();
    window.addEventListener('scroll', () => {
      if (ticking) return;
      ticking = true;
      requestAnimationFrame(() => { ticking = false; fn(); });
    }, { passive: true, signal });
  }

  function awaitElement(node, timeoutMs, onDone) {
    return new Promise((resolve) => {
      let done = false;
      const finish = () => { if (!done) { done = true; onDone?.(); resolve(); } };
      node.addEventListener('load', finish, { once: true });
      node.addEventListener('error', finish, { once: true });
      setTimeout(finish, timeoutMs);
    });
  }

  function loadScript(src, modName) {
    if (!src || (modName && modules.has(modName))) return Promise.resolve();
    const key = modName || src;
    if (loadedScripts.has(key)) return loadedScripts.get(key);
    if (document.querySelector('script[src="' + src.replace(/"/g, '\\"') + '"]')) return Promise.resolve();
    const s = document.createElement('script');
    s.src = src;
    if (modName) s.dataset.chiriMod = modName;
    const p = awaitElement(s, 3000);
    document.head.appendChild(s);
    loadedScripts.set(key, p);
    return p;
  }

  function loadStylePersist(href, persistKey) {
    if (!href) return Promise.resolve();
    const key = persistKey || href;
    if (loadedStyles.has(key)) return loadedStyles.get(key);
    if (persistKey && document.head.querySelector(`link[data-chiri-persist="${persistKey}"]`)) {
      readyStyles.add(key);
      return Promise.resolve();
    }
    const link = document.createElement('link');
    link.rel = 'stylesheet';
    link.href = href;
    if (persistKey) link.setAttribute('data-chiri-persist', persistKey);
    const p = awaitElement(link, 2500, () => { readyStyles.add(key); });
    document.head.appendChild(link);
    loadedStyles.set(key, p);
    return p;
  }

  const isConstrainedNet = () => Boolean(
    navigator.connection?.saveData || /(^|-)2g$/i.test(navigator.connection?.effectiveType || '')
  );

  function onIdle(fn, signal) {
    if (typeof fn !== 'function' || isConstrainedNet() || signal?.aborted) return;
    const run = () => {
      if (signal?.aborted) return;
      if ('requestIdleCallback' in window) {
        const id = requestIdleCallback(() => { if (!signal?.aborted) fn(); }, { timeout: 1200 });
        signal?.addEventListener('abort', () => cancelIdleCallback(id), { once: true });
      } else {
        const id = setTimeout(() => { if (!signal?.aborted) fn(); }, 180);
        signal?.addEventListener('abort', () => clearTimeout(id), { once: true });
      }
    };
    if (document.readyState === 'complete') run();
    else window.addEventListener('load', run, { once: true, signal });
  }

  /* Core UI Initializers */
  function initThemeToggle(signal) {
    const btn = document.getElementById('theme-toggle');
    if (!btn || !window.ThemeManager || btn.dataset.bound) return;
    btn.dataset.bound = '1';
    btn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); window.ThemeManager.toggle(); }, { signal });
  }

  function initBackButton(cfg, signal) {
    const btn = document.querySelector('.back-button');
    if (!btn) return;
    const hasTocRail = !btn.closest('.bangumi-page') && cfg.tocEnabled;
    const adjust = () => {
      if (!cfg.centeredLayout) { btn.classList.remove('fixed-position'); btn.style.left = ''; return; }
      const margin = (window.innerWidth - cfg.contentWidth * 16) / 2;
      const base = 176;
      if (margin >= base + (hasTocRail ? 52 : 12)) {
        btn.classList.add('fixed-position');
        btn.style.left = (hasTocRail ? margin - base - 40 : margin - base) + 'px';
      } else {
        btn.classList.remove('fixed-position');
        btn.style.left = '';
      }
    };
    adjust();
    window.addEventListener('resize', adjust, { passive: true, signal });
  }

  function initGradientMask(signal) {
    const mask = document.querySelector('.gradient-mask');
    if (mask) onScrollRaf(() => { mask.style.opacity = window.scrollY >= 64 ? '1' : '0'; }, signal);
  }

  function initBackToTop(signal) {
    const btn = document.getElementById('back-to-top');
    if (!btn || btn.dataset.bound) return;
    btn.dataset.bound = '1';
    addCleanup(() => { delete btn.dataset.bound; });
    let visible = false;
    onScrollRaf(() => {
      const next = window.scrollY >= 240;
      if (next === visible) return;
      visible = next;
      btn.classList.toggle('visible', visible);
      btn.setAttribute('aria-hidden', visible ? 'false' : 'true');
      btn.tabIndex = visible ? 0 : -1;
    }, signal);
    btn.addEventListener('click', (e) => {
      e.preventDefault();
      const reduced = window.matchMedia?.('(prefers-reduced-motion: reduce)').matches;
      window.scrollTo({ top: 0, behavior: reduced ? 'auto' : 'smooth' });
      if (e.detail) btn.blur();
    }, { signal });
  }

  function initKaTeX() {
    if (typeof window.katex === 'undefined') return;
    document.querySelectorAll('x-equation').forEach((node) => {
      if (node.dataset.katexDone) return;
      node.dataset.katexDone = '1';
      try {
        window.katex.render((node.textContent || '').trim(), node, {
          displayMode: node.getAttribute('type') === 'display',
          throwOnError: false,
          strict: false
        });
      } catch (_) {}
    });
  }

  /* Lazy Search & Music Loaders (0 B on critical path, warmed on idle/intent) */
  function warmSearch() {
    if (document.body.dataset.search === 'false') return Promise.resolve();
    if (searchCtrl) { searchCtrl.prefetch?.(); return Promise.resolve(); }
    const { cssSearch, jsSearch } = document.body.dataset;
    if (!jsSearch) return Promise.resolve();
    searchLoading ||= Promise.all([loadStylePersist(cssSearch, 'search'), loadScript(jsSearch, 'search')])
      .finally(() => { searchLoading = null; });
    return searchLoading;
  }

  function openSearchLazy(toggle) {
    if (document.body.dataset.search === 'false') return;
    window.ChiriMusic?.closePanel?.();
    if (searchCtrl) { toggle && searchCtrl.isOpen() ? searchCtrl.close() : searchCtrl.open(); return; }
    warmSearch().then(() => { searchCtrl?.open(); });
  }

  function fetchMusicPartial(partialSrc) {
    if (document.getElementById('music-panel') || !partialSrc) return Promise.resolve('');
    return fetch(partialSrc, { credentials: 'same-origin', headers: { Accept: 'text/html' } })
      .then((r) => r.ok ? r.text() : '')
      .catch(() => '');
  }

  function mountMusicPartial(html) {
    if (!html || document.getElementById('music-panel')) return;
    const doc = new DOMParser().parseFromString(html, 'text/html');
    ['music-panel', 'music-fab', 'floating-lyrics'].forEach((id) => {
      const node = doc.getElementById(id);
      if (node && !document.getElementById(id)) document.body.appendChild(document.importNode(node, true));
    });
  }

  function warmMusic() {
    if (document.body.dataset.music !== 'true' || window.ChiriMusic?.__initialized) return Promise.resolve();
    const { cssMusic, jsMusic, partialMusic } = document.body.dataset;
    if (!jsMusic || !partialMusic) return Promise.resolve();
    // Load CSS, partial HTML, and JS in parallel; mount DOM only after CSS is ready to avoid FOUC.
    musicLoading ||= Promise.all([
      loadStylePersist(cssMusic, 'music'),
      fetchMusicPartial(partialMusic),
      loadScript(jsMusic, 'music')
    ]).then(([, html]) => {
      mountMusicPartial(html);
      window.ChiriMusicInit?.();
    }).finally(() => { musicLoading = null; });
    return musicLoading;
  }

  function toggleMusicLazy() {
    if (document.body.dataset.music !== 'true') return;
    if (window.ChiriMusic?.__initialized) { window.ChiriMusic.togglePanel(); return; }
    warmMusic().then(() => { if (window.ChiriMusic?.__initialized) window.ChiriMusic.openPanel(); });
  }

  function bindWarmup(btn, fn, signal) {
    if (!btn) return;
    btn.addEventListener('pointerenter', fn, { signal });
    btn.addEventListener('focus', fn, { signal });
    btn.addEventListener('touchstart', fn, { passive: true, signal });
  }

  function initHeaderTriggers(cfg, signal) {
    if (document.body.dataset.music === 'true') {
      const musicBtn = document.getElementById('music-toggle');
      bindWarmup(musicBtn, warmMusic, signal);
      musicBtn?.addEventListener('click', (e) => {
        e.preventDefault(); e.stopPropagation(); toggleMusicLazy();
      }, { signal });
      if (window.ChiriMusic?.__initialized) window.ChiriMusic.syncPage();
    }
    if (cfg.searchEnabled) {
      const searchBtn = document.getElementById('search-toggle');
      bindWarmup(searchBtn, warmSearch, signal);
      searchBtn?.addEventListener('click', (e) => {
        e.preventDefault(); openSearchLazy(false);
      }, { signal });
    }
  }

  function initGlobalShortcuts() {
    document.addEventListener('keydown', (e) => {
      if (document.body.dataset.search === 'false') return;
      if (document.getElementById('image-viewer')?.classList.contains('active')) return;
      if ((e.ctrlKey || e.metaKey) && !e.altKey && (e.key === 'k' || e.key === 'K')) {
        e.preventDefault(); openSearchLazy(true); return;
      }
      if (e.altKey && !e.ctrlKey && !e.metaKey && (e.key === 'm' || e.key === 'M') && document.body.dataset.music === 'true') {
        e.preventDefault(); toggleMusicLazy(); return;
      }
      if (e.key === '/' && !e.ctrlKey && !e.metaKey && !e.altKey) {
        const tag = e.target?.tagName?.toUpperCase() || '';
        if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || e.target?.isContentEditable) return;
        if (!searchCtrl?.isOpen()) { e.preventDefault(); openSearchLazy(false); }
      }
    });
  }

  /* Hover Prefetch + Soft View-Transition Navigation + On-demand Module Sync */
  const prefetchCache = new Map();
  const inflightPrefetch = new Map();
  const PREFETCH_MAX = 24, PREFETCH_TTL_MS = 60000;
  let navToken = 0, currentNavKey = location.pathname + location.search;

  const isNonPagePath = (p) =>
    /^\/(?:en\/)?(?:rss\.xml|atom\.xml|api\/|partials\/)/.test(p) ||
    p === '/sitemap.xml' || p === '/robots.txt' || p === '/__hmr' ||
    /\.(?:css|js|json|xml|svg|png|jpe?g|gif|webp|ico|woff2?|ttf|pdf|zip|txt)$/i.test(p);

  function isInternalNavLink(a) {
    if (!a?.getAttribute('href') || a.hasAttribute('download') || (a.target && a.target !== '_self') || a.dataset.noSpa === 'true') return false;
    let u;
    try { u = new URL(a.href, location.href); } catch (_) { return false; }
    if (u.origin !== location.origin || (u.protocol !== 'http:' && u.protocol !== 'https:') || isNonPagePath(u.pathname)) return false;
    return !(u.pathname === location.pathname && u.search === location.search && u.hash);
  }

  const cacheKey = (urlStr) => { const u = new URL(urlStr, location.href); return u.pathname + u.search; };

  function readPrefetch(key) {
    const entry = prefetchCache.get(key);
    if (!entry) return null;
    if (Date.now() - entry.ts > PREFETCH_TTL_MS) { prefetchCache.delete(key); return null; }
    return entry;
  }

  function writePrefetch(key, html, url) {
    if (prefetchCache.size >= PREFETCH_MAX) prefetchCache.delete(prefetchCache.keys().next().value);
    prefetchCache.set(key, { html, url, ts: Date.now() });
  }

  function fetchPageHtml(urlStr, bypassCache) {
    const key = cacheKey(urlStr);
    if (!bypassCache) {
      const cached = readPrefetch(key);
      if (cached) return Promise.resolve(cached);
      if (inflightPrefetch.has(key)) return inflightPrefetch.get(key);
    }
    const req = fetch(urlStr, { credentials: 'same-origin', cache: bypassCache ? 'no-store' : 'default', headers: { Accept: 'text/html' } })
      .then((res) => {
        if (!(res.headers.get('content-type') || '').includes('text/html') || (!res.ok && res.status !== 404)) return null;
        return res.text().then((html) => {
          const result = { html, url: res.url || urlStr, ts: Date.now() };
          if (res.ok) writePrefetch(cacheKey(result.url), html, result.url);
          return result;
        });
      })
      .catch(() => null)
      .finally(() => { if (inflightPrefetch.get(key) === req) inflightPrefetch.delete(key); });
    if (!bypassCache) inflightPrefetch.set(key, req);
    return req;
  }

  function syncAssets(newDoc) {
    const waits = [], nextStylePaths = new Set(), byPath = new Map();
    document.head.querySelectorAll('link[rel="stylesheet"]').forEach((link) => {
      try { byPath.set(new URL(link.getAttribute('href'), location.origin).pathname, link); } catch (_) {}
    });
    newDoc.head.querySelectorAll('link[rel="stylesheet"]').forEach((nextLink) => {
      const rawHref = nextLink.getAttribute('href');
      if (!rawHref) return;
      let path;
      try { path = new URL(rawHref, location.origin).pathname; } catch (_) { return; }
      nextStylePaths.add(path);
      const cur = byPath.get(path);
      if (cur && (cur.getAttribute('href') || '') === rawHref) return;
      const fresh = document.createElement('link');
      fresh.rel = 'stylesheet';
      fresh.href = rawHref;
      waits.push(awaitElement(fresh, 1500, () => { cur?.remove(); }));
      cur ? cur.after(fresh) : document.head.appendChild(fresh);
    });
    newDoc.querySelectorAll('script[data-chiri-mod]').forEach((sc) => {
      const mod = sc.getAttribute('data-chiri-mod'), src = sc.getAttribute('src');
      if (mod && src && !modules.has(mod)) waits.push(loadScript(src, mod));
    });
    const katexScript = newDoc.querySelector('script[src*="/vendor/katex/katex.min.js"]');
    if (katexScript && typeof window.katex === 'undefined') waits.push(loadScript(katexScript.getAttribute('src'), null));

    return (waits.length ? Promise.all(waits) : Promise.resolve()).then(() => () => {
      document.head.querySelectorAll('link[rel="stylesheet"]').forEach((link) => {
        if (link.hasAttribute('data-chiri-persist')) return;
        try { if (!nextStylePaths.has(new URL(link.getAttribute('href'), location.origin).pathname)) link.remove(); } catch (_) {}
      });
    });
  }

  function applyBodyMeta(newBody) {
    Array.from(document.body.attributes).forEach((a) => { if (a.name.startsWith('data-')) document.body.removeAttribute(a.name); });
    Array.from(newBody.attributes).forEach((a) => { if (a.name.startsWith('data-') || a.name === 'style') document.body.setAttribute(a.name, a.value); });
  }

  function scrollToHash(hash, behavior) {
    if (!hash || hash.length <= 1) return false;
    const target = document.getElementById(decodeURIComponent(hash.slice(1)));
    if (!target) return false;
    window.scrollTo({ top: Math.max(0, target.getBoundingClientRect().top + window.scrollY - 96), behavior });
    return true;
  }

  function navigateTo(urlStr, opts = {}) {
    const token = ++navToken;
    if (opts.push) {
      try {
        const cur = (history.state && typeof history.state === 'object') ? history.state : {};
        history.replaceState(Object.assign({}, cur, { scrollY: window.scrollY }), '', location.href);
      } catch (_) {}
    }

    return fetchPageHtml(urlStr, Boolean(opts.bypassCache)).then((fetched) => {
      if (token !== navToken) return;
      if (!fetched?.html) { if (!opts.preserveScroll) location.href = urlStr; return; }
      const newDoc = new DOMParser().parseFromString(fetched.html, 'text/html');
      const newWrapper = newDoc.querySelector('.layout-wrapper');
      if (!newWrapper || !document.querySelector('.layout-wrapper')) { if (!opts.preserveScroll) location.href = urlStr; return; }

      return syncAssets(newDoc).then((pruneUnusedStyles) => {
        if (token !== navToken) return;
        const savedScrollY = window.scrollY;
        const targetUrl = new URL(fetched.url || urlStr, location.href);
        const origUrl = new URL(urlStr, location.href);
        const hash = origUrl.hash || targetUrl.hash || '';
        const finalHref = targetUrl.pathname + targetUrl.search + hash;

        const commitSwap = () => {
          if (searchCtrl?.isOpen()) searchCtrl.close();
          unmountPage();
          pruneUnusedStyles?.();
          document.title = newDoc.title;
          if (newDoc.documentElement.lang) document.documentElement.lang = newDoc.documentElement.lang;
          applyBodyMeta(newDoc.body);
          document.querySelector('.layout-wrapper')?.replaceWith(document.importNode(newWrapper, true));

          const newBtt = newDoc.getElementById('back-to-top'), curBtt = document.getElementById('back-to-top');
          if (newBtt && curBtt) {
            curBtt.setAttribute('aria-label', newBtt.getAttribute('aria-label') || '');
            curBtt.setAttribute('title', newBtt.getAttribute('title') || '');
          }
          if (opts.push) history.pushState({ scrollY: 0 }, '', finalHref);
          else if (opts.replace) history.replaceState({ scrollY: savedScrollY }, '', finalHref);
          currentNavKey = targetUrl.pathname + targetUrl.search;

          if (typeof window.gtag === 'function') {
            try { window.gtag('event', 'page_view', { page_path: finalHref, page_title: document.title }); } catch (_) {}
          }
          mountPage();
          if (opts.preserveScroll) window.scrollTo({ top: savedScrollY, behavior: 'instant' });
          else if (typeof opts.scrollY === 'number') window.scrollTo({ top: opts.scrollY, behavior: 'instant' });
          else if (!scrollToHash(hash, 'instant')) window.scrollTo({ top: 0, behavior: 'instant' });
        };

        const reduced = window.matchMedia?.('(prefers-reduced-motion: reduce)').matches;
        if (!opts.skipTransition && !reduced && typeof document.startViewTransition === 'function') {
          try { document.startViewTransition(commitSwap); return; } catch (_) {}
        }
        commitSwap();
      });
    });
  }

  function initPrefetchAndSoftNav() {
    let hoverTimer = 0;
    const maybePrefetch = (a) => {
      if (!isInternalNavLink(a) || navigator.connection?.saveData) return;
      const target = new URL(a.href, location.href);
      if (target.pathname !== location.pathname || target.search !== location.search) fetchPageHtml(target.href, false);
    };

    document.addEventListener('pointerenter', (e) => {
      if (e.pointerType === 'touch') return;
      const a = e.target?.closest?.('a[href]');
      if (!isInternalNavLink(a)) return;
      clearTimeout(hoverTimer);
      hoverTimer = setTimeout(() => maybePrefetch(a), 45);
    }, true);
    document.addEventListener('pointerleave', (e) => { if (e.target?.closest?.('a[href]')) clearTimeout(hoverTimer); }, true);
    document.addEventListener('focusin', (e) => { const a = e.target?.closest?.('a[href]'); if (a) maybePrefetch(a); });
    document.addEventListener('touchstart', (e) => { const a = e.target?.closest?.('a[href]'); if (a) maybePrefetch(a); }, { passive: true });
    document.addEventListener('click', (e) => {
      if (e.defaultPrevented || e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
      const a = e.target?.closest?.('a[href]');
      if (!isInternalNavLink(a)) return;
      e.preventDefault();
      navigateTo(a.href, { push: true });
    });
    window.addEventListener('popstate', (e) => {
      const nextKey = location.pathname + location.search;
      if (nextKey === currentNavKey) { scrollToHash(location.hash, 'smooth'); return; }
      navigateTo(location.href, { push: false, scrollY: typeof e.state?.scrollY === 'number' ? e.state.scrollY : 0 });
    });
  }

  function mountPage() {
    unmountPage();
    pageAbort = new AbortController();
    const signal = pageAbort.signal;
    const cfg = getConfig();
    initThemeToggle(signal);
    initBackButton(cfg, signal);
    initHeaderTriggers(cfg, signal);
    initGradientMask(signal);
    initBackToTop(signal);
    initKaTeX();
    const ctx = { cfg, signal, addCleanup, navigateTo };
    modules.forEach((fn) => { try { fn(ctx); } catch (_) {} });
  }

  window.Chiri = {
    el,
    register: (name, fn) => { if (name && typeof fn === 'function') modules.set(name, fn); },
    loadStylePersist,
    isStyleReady: (key) => readyStyles.has(key),
    onIdle,
    addCleanup,
    navigateTo,
    clearCaches: () => { prefetchCache.clear(); cacheClearers.forEach((fn) => { try { fn(); } catch (_) {} }); },
    onClearCache: (fn) => { if (typeof fn === 'function') cacheClearers.push(fn); },
    setSearchController: (ctrl) => { searchCtrl = ctrl; }
  };

  document.addEventListener('DOMContentLoaded', () => {
    mountPage();
    initGlobalShortcuts();
    initPrefetchAndSoftNav();
    onIdle(() => { warmSearch(); warmMusic(); });
  });
})();
