/* Chiri core runtime — lean zero-dependency shell + on-demand module loader */
(function () {
  'use strict';

  const modules = new Map();
  const loadedScripts = new Map();
  const cacheClearers = [];
  let searchCtrl = null;
  let searchLoading = null;
  let musicLoading = null;
  let pageAbort = null;
  let pageCleanups = [];

  function addCleanup(fn) {
    if (typeof fn === 'function') pageCleanups.push(fn);
  }

  function unmountPage() {
    if (pageAbort) {
      pageAbort.abort();
      pageAbort = null;
    }
    while (pageCleanups.length) {
      const fn = pageCleanups.pop();
      try { fn(); } catch (_) {}
    }
  }

  function getConfig() {
    const body = document.body;
    const widthStr = body.dataset.contentWidth || '35rem';
    const widthVal = Math.min(Math.max(parseFloat(widthStr) || 35, 25), 50);
    return {
      contentWidth: widthVal,
      centeredLayout: body.dataset.centered !== 'false',
      tocEnabled: body.dataset.toc !== 'false',
      copyCode: body.dataset.copyCode !== 'disabled',
      imageViewer: body.dataset.imageViewer !== 'false',
      searchEnabled: body.dataset.search !== 'false',
      hmrEnabled: body.dataset.hmr === 'true'
    };
  }

  function loadScript(src, modName) {
    if (!src) return Promise.resolve();
    if (modName && modules.has(modName)) return Promise.resolve();
    const key = modName || src;
    if (loadedScripts.has(key)) return loadedScripts.get(key);
    if (document.querySelector('script[src="' + src.replace(/"/g, '\\"') + '"]')) {
      return Promise.resolve();
    }
    const p = new Promise(function (resolve) {
      const s = document.createElement('script');
      s.src = src;
      if (modName) s.dataset.chiriMod = modName;
      let done = false;
      const finish = function () {
        if (done) return;
        done = true;
        resolve();
      };
      s.addEventListener('load', finish, { once: true });
      s.addEventListener('error', finish, { once: true });
      setTimeout(finish, 3000);
      document.head.appendChild(s);
    });
    loadedScripts.set(key, p);
    return p;
  }

  /* 1. Theme Toggle binding */
  function initThemeToggle(signal) {
    const btn = document.getElementById('theme-toggle');
    if (!btn || !window.ThemeManager || btn.dataset.bound) return;
    btn.dataset.bound = '1';
    btn.addEventListener('click', function (e) {
      e.preventDefault();
      e.stopPropagation();
      window.ThemeManager.toggle();
    }, { signal: signal });
  }

  /* 2. Gradient Mask on scroll */
  function initGradientMask(signal) {
    const mask = document.querySelector('.gradient-mask');
    if (!mask) return;
    let ticking = false;
    function update() {
      mask.style.opacity = window.scrollY >= 64 ? '1' : '0';
      ticking = false;
    }
    update();
    window.addEventListener('scroll', function () {
      if (!ticking) {
        ticking = true;
        requestAnimationFrame(update);
      }
    }, { passive: true, signal: signal });
  }

  /* 3. Floating Back-to-Top button */
  function initBackToTop(signal) {
    const btn = document.getElementById('back-to-top');
    if (!btn || btn.dataset.bound) return;
    btn.dataset.bound = '1';
    addCleanup(function () { delete btn.dataset.bound; });

    const threshold = 240;
    let visible = false;
    let ticking = false;

    function update() {
      const next = window.scrollY >= threshold;
      if (next !== visible) {
        visible = next;
        btn.classList.toggle('visible', visible);
        btn.setAttribute('aria-hidden', visible ? 'false' : 'true');
        btn.tabIndex = visible ? 0 : -1;
      }
      ticking = false;
    }

    update();
    window.addEventListener('scroll', function () {
      if (!ticking) {
        ticking = true;
        requestAnimationFrame(update);
      }
    }, { passive: true, signal: signal });

    btn.addEventListener('click', function (e) {
      e.preventDefault();
      const prefersReduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
      window.scrollTo({ top: 0, behavior: prefersReduced ? 'auto' : 'smooth' });
      if (e.detail) btn.blur();
    }, { signal: signal });
  }

  /* 4. KaTeX hydration (only runs when katex.min.js is loaded on math posts) */
  function initKaTeX() {
    const eqs = document.querySelectorAll('x-equation');
    if (!eqs.length || typeof window.katex === 'undefined') return;
    eqs.forEach(function (el) {
      if (el.dataset.katexDone) return;
      el.dataset.katexDone = '1';
      const displayMode = el.getAttribute('type') === 'display';
      const tex = (el.textContent || '').trim();
      try {
        window.katex.render(tex, el, { displayMode: displayMode, throwOnError: false, strict: false });
      } catch (_) {}
    });
  }

  /* 5. Lazy Search Trigger (0 KB search bundle until first click or Ctrl+K / '/') */
  function openSearchLazy(toggle) {
    if (document.body.dataset.search === 'false') return;
    if (window.ChiriMusic && window.ChiriMusic.closePanel) window.ChiriMusic.closePanel();
    if (searchCtrl) {
      if (toggle && searchCtrl.isOpen()) searchCtrl.close();
      else searchCtrl.open();
      return;
    }
    const src = document.body.dataset.jsSearch;
    if (!src) return;
    if (!searchLoading) {
      searchLoading = loadScript(src, 'search').finally(function () {
        searchLoading = null;
      });
    }
    searchLoading.then(function () {
      if (searchCtrl) searchCtrl.open();
    });
  }

  function loadStylePersist(href, persistKey) {
    if (!href) return Promise.resolve();
    if (persistKey && document.head.querySelector('link[data-chiri-persist="' + persistKey + '"]')) {
      return Promise.resolve();
    }
    return new Promise(function (resolve) {
      const link = document.createElement('link');
      link.rel = 'stylesheet';
      link.href = href;
      if (persistKey) link.setAttribute('data-chiri-persist', persistKey);
      let done = false;
      const finish = function () {
        if (done) return;
        done = true;
        resolve();
      };
      link.addEventListener('load', finish, { once: true });
      link.addEventListener('error', finish, { once: true });
      setTimeout(finish, 2500);
      document.head.appendChild(link);
    });
  }

  function loadMusicPartial(partialSrc) {
    if (document.getElementById('music-panel')) return Promise.resolve();
    if (!partialSrc) return Promise.resolve();
    return fetch(partialSrc, { credentials: 'same-origin', headers: { Accept: 'text/html' } })
      .then(function (r) { return r.ok ? r.text() : ''; })
      .then(function (html) {
        if (!html || document.getElementById('music-panel')) return;
        const doc = new DOMParser().parseFromString(html, 'text/html');
        ['music-panel', 'music-fab', 'floating-lyrics'].forEach(function (id) {
          const el = doc.getElementById(id);
          if (el && !document.getElementById(id)) {
            document.body.appendChild(document.importNode(el, true));
          }
        });
      })
      .catch(function () {});
  }

  /* 5b. Lazy Music Player Trigger (0 KB playlist/CSS/JS until first click or Alt+M) */
  function toggleMusicLazy() {
    if (document.body.dataset.music !== 'true') return;
    if (window.ChiriMusic && window.ChiriMusic.__initialized) {
      window.ChiriMusic.togglePanel();
      return;
    }
    const cssSrc = document.body.dataset.cssMusic;
    const jsSrc = document.body.dataset.jsMusic;
    const partialSrc = document.body.dataset.partialMusic;
    if (!jsSrc || !partialSrc) return;
    if (!musicLoading) {
      musicLoading = Promise.all([
        loadStylePersist(cssSrc, 'music'),
        loadMusicPartial(partialSrc)
      ]).then(function () {
        return loadScript(jsSrc, 'music');
      }).finally(function () {
        musicLoading = null;
      });
    }
    musicLoading.then(function () {
      if (window.ChiriMusic && window.ChiriMusic.__initialized) {
        window.ChiriMusic.openPanel();
      }
    });
  }

  function initMusicTrigger(signal) {
    if (document.body.dataset.music !== 'true') return;
    const btn = document.getElementById('music-toggle');
    if (btn) {
      btn.addEventListener('click', function (e) {
        e.preventDefault();
        e.stopPropagation();
        toggleMusicLazy();
      }, { signal: signal });
    }
    if (window.ChiriMusic && window.ChiriMusic.__initialized) {
      window.ChiriMusic.syncPage();
    }
  }

  function initSearchTrigger(cfg, signal) {
    if (!cfg.searchEnabled) return;
    const btn = document.getElementById('search-toggle');
    if (!btn) return;
    btn.addEventListener('click', function (e) {
      e.preventDefault();
      openSearchLazy(false);
    }, { signal: signal });
  }

  function initGlobalSearchShortcuts() {
    document.addEventListener('keydown', function (e) {
      if (document.body.dataset.search === 'false') return;
      const viewer = document.getElementById('image-viewer');
      if (viewer && viewer.classList.contains('active')) return;

      if ((e.ctrlKey || e.metaKey) && !e.altKey && (e.key === 'k' || e.key === 'K')) {
        e.preventDefault();
        openSearchLazy(true);
        return;
      }

      if (e.altKey && !e.ctrlKey && !e.metaKey && (e.key === 'm' || e.key === 'M')) {
        if (document.body.dataset.music === 'true') {
          e.preventDefault();
          toggleMusicLazy();
          return;
        }
      }

      if (e.key === '/' && !e.ctrlKey && !e.metaKey && !e.altKey) {
        const tag = (e.target && e.target.tagName) ? e.target.tagName.toUpperCase() : '';
        if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || (e.target && e.target.isContentEditable)) {
          return;
        }
        if (!searchCtrl || !searchCtrl.isOpen()) {
          e.preventDefault();
          openSearchLazy(false);
        }
      }
    });
  }

  /* 6. Hover Prefetch + Soft View-Transition Navigation + On-demand Module Sync */
  const prefetchCache = new Map();
  const inflightPrefetch = new Map();
  const PREFETCH_MAX = 24;
  const PREFETCH_TTL_MS = 60 * 1000;
  let navToken = 0;
  let currentNavKey = location.pathname + location.search;

  function isNonPagePath(pathname) {
    if (/^\/(?:en\/)?(?:rss\.xml|atom\.xml|api\/|partials\/)/.test(pathname)) return true;
    if (pathname === '/sitemap.xml' || pathname === '/robots.txt' || pathname === '/__hmr') return true;
    if (/\.(?:css|js|json|xml|svg|png|jpe?g|gif|webp|ico|woff2?|ttf|pdf|zip|txt)$/i.test(pathname)) return true;
    return false;
  }

  function isInternalNavLink(a) {
    if (!a || !a.getAttribute('href')) return false;
    if (a.hasAttribute('download')) return false;
    if (a.target && a.target !== '_self') return false;
    if (a.dataset.noSpa === 'true') return false;
    let url;
    try { url = new URL(a.href, location.href); } catch (_) { return false; }
    if (url.origin !== location.origin) return false;
    if (url.protocol !== 'http:' && url.protocol !== 'https:') return false;
    if (isNonPagePath(url.pathname)) return false;
    if (url.pathname === location.pathname && url.search === location.search && url.hash) return false;
    return true;
  }

  function cacheKey(urlStr) {
    const u = new URL(urlStr, location.href);
    return u.pathname + u.search;
  }

  function readPrefetch(key) {
    const entry = prefetchCache.get(key);
    if (!entry) return null;
    if (Date.now() - entry.ts > PREFETCH_TTL_MS) {
      prefetchCache.delete(key);
      return null;
    }
    return entry;
  }

  function writePrefetch(key, html, finalUrl) {
    if (prefetchCache.size >= PREFETCH_MAX) {
      const oldest = prefetchCache.keys().next().value;
      if (oldest !== undefined) prefetchCache.delete(oldest);
    }
    prefetchCache.set(key, { html: html, url: finalUrl, ts: Date.now() });
  }

  function fetchPageHtml(urlStr, bypassCache) {
    const key = cacheKey(urlStr);
    if (!bypassCache) {
      const cached = readPrefetch(key);
      if (cached) return Promise.resolve(cached);
      if (inflightPrefetch.has(key)) return inflightPrefetch.get(key);
    }

    const req = fetch(urlStr, {
      credentials: 'same-origin',
      cache: bypassCache ? 'no-store' : 'default',
      headers: { Accept: 'text/html' }
    }).then(function (res) {
      const ct = res.headers.get('content-type') || '';
      if (!ct.includes('text/html')) return null;
      if (!res.ok && res.status !== 404) return null;
      return res.text().then(function (html) {
        const result = { html: html, url: res.url || urlStr, ts: Date.now() };
        if (res.ok) writePrefetch(cacheKey(result.url), html, result.url);
        return result;
      });
    }).catch(function () {
      return null;
    }).finally(function () {
      if (inflightPrefetch.get(key) === req) inflightPrefetch.delete(key);
    });

    if (!bypassCache) inflightPrefetch.set(key, req);
    return req;
  }

  function syncAssets(newDoc) {
    const waits = [];
    const nextStylePaths = new Set();
    const byPath = new Map();

    document.head.querySelectorAll('link[rel="stylesheet"]').forEach(function (link) {
      try {
        byPath.set(new URL(link.getAttribute('href'), location.origin).pathname, link);
      } catch (_) {}
    });

    newDoc.head.querySelectorAll('link[rel="stylesheet"]').forEach(function (nextLink) {
      const rawHref = nextLink.getAttribute('href');
      if (!rawHref) return;
      let nextUrl;
      try { nextUrl = new URL(rawHref, location.origin); } catch (_) { return; }
      nextStylePaths.add(nextUrl.pathname);
      const cur = byPath.get(nextUrl.pathname);
      if (cur && (cur.getAttribute('href') || '') === rawHref) return;

      const fresh = document.createElement('link');
      fresh.rel = 'stylesheet';
      fresh.href = rawHref;
      waits.push(new Promise(function (resolve) {
        let done = false;
        const finish = function () {
          if (done) return;
          done = true;
          if (cur) cur.remove();
          resolve();
        };
        fresh.addEventListener('load', finish, { once: true });
        fresh.addEventListener('error', finish, { once: true });
        setTimeout(finish, 1500);
      }));
      if (cur) cur.after(fresh);
      else document.head.appendChild(fresh);
    });

    /* Load any required on-demand Chiri JS modules for the target page */
    newDoc.querySelectorAll('script[data-chiri-mod]').forEach(function (sc) {
      const mod = sc.getAttribute('data-chiri-mod');
      const src = sc.getAttribute('src');
      if (mod && src && !modules.has(mod)) {
        waits.push(loadScript(src, mod));
      }
    });

    /* On-demand KaTeX script loading */
    const katexScript = newDoc.querySelector('script[src*="/vendor/katex/katex.min.js"]');
    if (katexScript && typeof window.katex === 'undefined') {
      waits.push(loadScript(katexScript.getAttribute('src'), null));
    }

    const done = waits.length ? Promise.all(waits) : Promise.resolve();
    return done.then(function () {
      return function pruneUnusedStyles() {
        document.head.querySelectorAll('link[rel="stylesheet"]').forEach(function (link) {
          if (link.hasAttribute('data-chiri-persist')) return;
          try {
            if (!nextStylePaths.has(new URL(link.getAttribute('href'), location.origin).pathname)) {
              link.remove();
            }
          } catch (_) {}
        });
      };
    });
  }

  function applyBodyMeta(newBody) {
    Array.from(document.body.attributes).forEach(function (attr) {
      if (attr.name.startsWith('data-')) document.body.removeAttribute(attr.name);
    });
    Array.from(newBody.attributes).forEach(function (attr) {
      if (attr.name.startsWith('data-') || attr.name === 'style') {
        document.body.setAttribute(attr.name, attr.value);
      }
    });
  }

  function navigateTo(urlStr, opts) {
    const options = opts || {};
    const token = ++navToken;

    if (options.push) {
      try {
        const curState = (history.state && typeof history.state === 'object') ? history.state : {};
        history.replaceState(Object.assign({}, curState, { scrollY: window.scrollY }), '', location.href);
      } catch (_) {}
    }

    return fetchPageHtml(urlStr, Boolean(options.bypassCache)).then(function (fetched) {
      if (token !== navToken) return;
      if (!fetched || !fetched.html) {
        if (!options.preserveScroll) location.href = urlStr;
        return;
      }

      const newDoc = new DOMParser().parseFromString(fetched.html, 'text/html');
      const newWrapper = newDoc.querySelector('.layout-wrapper');
      const curWrapper = document.querySelector('.layout-wrapper');
      if (!newWrapper || !curWrapper) {
        if (!options.preserveScroll) location.href = urlStr;
        return;
      }

      return syncAssets(newDoc).then(function (pruneUnusedStyles) {
        if (token !== navToken) return;

        const savedScrollY = window.scrollY;
        const targetUrl = new URL(fetched.url || urlStr, location.href);
        const origUrl = new URL(urlStr, location.href);
        const hash = origUrl.hash || targetUrl.hash || '';
        const finalHref = targetUrl.pathname + targetUrl.search + hash;

        function commitSwap() {
          if (searchCtrl && searchCtrl.isOpen()) searchCtrl.close(false);
          unmountPage();
          if (typeof pruneUnusedStyles === 'function') pruneUnusedStyles();

          document.title = newDoc.title;
          if (newDoc.documentElement.lang) {
            document.documentElement.lang = newDoc.documentElement.lang;
          }
          applyBodyMeta(newDoc.body);

          const liveWrapper = document.querySelector('.layout-wrapper');
          if (liveWrapper) liveWrapper.replaceWith(document.importNode(newWrapper, true));

          const newBtt = newDoc.getElementById('back-to-top');
          const curBtt = document.getElementById('back-to-top');
          if (newBtt && curBtt) {
            curBtt.setAttribute('aria-label', newBtt.getAttribute('aria-label') || '');
            curBtt.setAttribute('title', newBtt.getAttribute('title') || '');
          }

          if (options.push) {
            history.pushState({ scrollY: 0 }, '', finalHref);
          } else if (options.replace) {
            history.replaceState({ scrollY: savedScrollY }, '', finalHref);
          }
          currentNavKey = targetUrl.pathname + targetUrl.search;

          if (typeof window.gtag === 'function') {
            try {
              window.gtag('event', 'page_view', {
                page_path: finalHref,
                page_title: document.title
              });
            } catch (_) {}
          }

          mountPage();

          if (options.preserveScroll) {
            window.scrollTo({ top: savedScrollY, behavior: 'instant' });
          } else if (typeof options.scrollY === 'number') {
            window.scrollTo({ top: options.scrollY, behavior: 'instant' });
          } else if (hash && hash.length > 1) {
            const el = document.getElementById(decodeURIComponent(hash.slice(1)));
            if (el) {
              const top = el.getBoundingClientRect().top + window.scrollY - 96;
              window.scrollTo({ top: Math.max(0, top), behavior: 'instant' });
            } else {
              window.scrollTo({ top: 0, behavior: 'instant' });
            }
          } else {
            window.scrollTo({ top: 0, behavior: 'instant' });
          }
        }

        const prefersReduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
        if (!options.skipTransition && !prefersReduced && typeof document.startViewTransition === 'function') {
          try {
            document.startViewTransition(commitSwap);
            return;
          } catch (_) {}
        }
        commitSwap();
      });
    });
  }

  function initPrefetchAndSoftNav() {
    let hoverTimer = 0;

    function maybePrefetch(a) {
      if (!isInternalNavLink(a)) return;
      if (navigator.connection && navigator.connection.saveData) return;
      const target = new URL(a.href, location.href);
      if (target.pathname === location.pathname && target.search === location.search) return;
      fetchPageHtml(target.href, false);
    }

    document.addEventListener('pointerenter', function (e) {
      if (e.pointerType === 'touch') return;
      const a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (!a || !isInternalNavLink(a)) return;
      clearTimeout(hoverTimer);
      hoverTimer = setTimeout(function () { maybePrefetch(a); }, 45);
    }, true);

    document.addEventListener('pointerleave', function (e) {
      const a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (a) clearTimeout(hoverTimer);
    }, true);

    document.addEventListener('focusin', function (e) {
      const a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (a) maybePrefetch(a);
    });

    document.addEventListener('touchstart', function (e) {
      const a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (a) maybePrefetch(a);
    }, { passive: true });

    document.addEventListener('click', function (e) {
      if (e.defaultPrevented || e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
      const a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (!isInternalNavLink(a)) return;
      e.preventDefault();
      navigateTo(a.href, { push: true });
    });

    window.addEventListener('popstate', function (e) {
      const nextKey = location.pathname + location.search;
      if (nextKey === currentNavKey) {
        if (location.hash && location.hash.length > 1) {
          const el = document.getElementById(decodeURIComponent(location.hash.slice(1)));
          if (el) {
            const top = el.getBoundingClientRect().top + window.scrollY - 96;
            window.scrollTo({ top: Math.max(0, top), behavior: 'smooth' });
          }
        }
        return;
      }
      const scrollY = (e.state && typeof e.state.scrollY === 'number') ? e.state.scrollY : 0;
      navigateTo(location.href, { push: false, scrollY: scrollY });
    });
  }

  function mountPage() {
    unmountPage();
    pageAbort = new AbortController();
    const signal = pageAbort.signal;
    const cfg = getConfig();
    initThemeToggle(signal);
    initMusicTrigger(signal);
    initSearchTrigger(cfg, signal);
    initGradientMask(signal);
    initBackToTop(signal);
    initKaTeX();

    const ctx = {
      cfg: cfg,
      signal: signal,
      addCleanup: addCleanup,
      navigateTo: navigateTo
    };
    modules.forEach(function (fn) {
      try { fn(ctx); } catch (_) {}
    });
  }

  /* Public internal runtime API for on-demand modules */
  window.Chiri = {
    register: function (name, fn) {
      if (name && typeof fn === 'function') modules.set(name, fn);
    },
    addCleanup: addCleanup,
    navigateTo: navigateTo,
    clearCaches: function () {
      prefetchCache.clear();
      cacheClearers.forEach(function (fn) {
        try { fn(); } catch (_) {}
      });
    },
    onClearCache: function (fn) {
      if (typeof fn === 'function') cacheClearers.push(fn);
    },
    setSearchController: function (ctrl) {
      searchCtrl = ctrl;
    }
  };

  document.addEventListener('DOMContentLoaded', function () {
    mountPage();
    initGlobalSearchShortcuts();
    initPrefetchAndSoftNav();
  });
})();
