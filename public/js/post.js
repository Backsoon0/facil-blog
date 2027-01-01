/* Chiri post runtime — TOC scrollspy, delegated Copy Code, Tabs, Code Fold, Table Dialog & Waline */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el;

  const COPY_ICON =
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor">' +
    '<path d="M0 6.75C0 5.784.784 5 1.75 5h1.5a.75.75 0 0 1 0 1.5h-1.5a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-1.5a.75.75 0 0 1 1.5 0v1.5A1.75 1.75 0 0 1 9.25 16h-7.5A1.75 1.75 0 0 1 0 14.25Z"></path>' +
    '<path d="M5 1.75C5 .784 5.784 0 6.75 0h7.5C15.216 0 16 .784 16 1.75v7.5A1.75 1.75 0 0 1 14.25 11h-7.5A1.75 1.75 0 0 1 5 9.25Zm1.75-.25a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-7.5a.25.25 0 0 0-.25-.25Z"></path></svg>';
  const COPIED_ICON =
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="16" height="16" fill="currentColor">' +
    '<path d="M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z"></path></svg>';
  const CHEVRON_ICON =
    '<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 6l4 4 4-4"/></svg>';
  const EXPAND_ICON =
    '<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.45" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<path d="M9.5 2.5H13.5V6.5"/><path d="M6.5 13.5H2.5V9.5"/><path d="M13.5 2.5L9 7"/><path d="M2.5 13.5L7 9"/></svg>';
  const CLOSE_ICON =
    '<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" aria-hidden="true"><path d="M4 4L12 12M12 4L4 12"/></svg>';

  function initToc(cfg, signal) {
    const container = document.querySelector('.toc-container');
    if (!container) return;
    const links = Array.from(container.querySelectorAll('.toc-link'));
    const titleLink = container.querySelector('.toc-link.toc-title');
    if (!cfg.tocEnabled || !links.some((l) => !l.classList.contains('toc-title'))) {
      container.style.display = 'none';
      return;
    }

    const headings = Array.from(document.querySelectorAll('.prose .content h1, .prose .content h2, .prose .content h3')).filter((h) => h.id);
    const headingMap = new Map();
    links.forEach((l) => {
      const href = l.getAttribute('href');
      if (href && href.startsWith('#') && href.length > 1) headingMap.set(href.slice(1), l);
    });

    let activeLink = null, scrollFrame = null;

    const adjustPos = () => {
      const margin = (window.innerWidth - cfg.contentWidth * 16) / 2;
      if (cfg.centeredLayout && margin >= 228) {
        container.style.display = 'block';
        container.classList.add('fixed-position');
        container.style.left = (margin - 216) + 'px';
      } else {
        container.style.display = 'none';
        container.classList.remove('fixed-position');
        container.style.left = '';
      }
    };

    const setActive = (id) => {
      const next = (id && headingMap.get(id)) || titleLink;
      if (next === activeLink) return;
      activeLink?.classList.remove('active');
      next?.classList.add('active');
      activeLink = next;
    };

    const refreshActive = () => {
      if (!headings.length || window.scrollY < 16 || headings[0].getBoundingClientRect().top > 128) {
        setActive(null);
        return;
      }
      for (let i = headings.length - 1; i >= 0; i--) {
        if (headings[i].getBoundingClientRect().top <= 128) { setActive(headings[i].id); return; }
      }
    };

    container.addEventListener('click', (e) => {
      const link = e.target.closest('.toc-link');
      if (!link) return;
      e.preventDefault();
      if (link.classList.contains('toc-title')) {
        window.scrollTo({ top: 0, behavior: 'smooth' });
        history.pushState(null, '', '#');
      } else {
        const href = link.getAttribute('href');
        const target = href?.startsWith('#') ? document.getElementById(href.slice(1)) : null;
        if (target) {
          window.scrollTo({ top: target.getBoundingClientRect().top + window.scrollY - 96, behavior: 'smooth' });
          history.pushState(null, '', href);
        }
      }
    }, { signal });

    adjustPos();
    refreshActive();
    window.addEventListener('resize', () => requestAnimationFrame(() => { adjustPos(); refreshActive(); }), { signal });
    window.addEventListener('scroll', () => {
      if (scrollFrame) return;
      scrollFrame = requestAnimationFrame(() => { scrollFrame = null; refreshActive(); });
    }, { passive: true, signal });
  }

  function initCopyCode(cfg, signal) {
    const content = cfg.copyCode && document.querySelector('.prose .content');
    if (!content) return;
    const copyLabel = document.body.dataset.copyLabel;
    if (copyLabel) {
      content.querySelectorAll('.copy-button').forEach((b) => { b.setAttribute('aria-label', copyLabel); b.title = copyLabel; });
    }
    const timers = new WeakMap();
    content.addEventListener('click', (e) => {
      const btn = e.target?.closest?.('.copy-button');
      const code = btn?.closest('.copy-code-wrapper')?.querySelector('pre > code');
      if (!code) return;
      const text = code.textContent || '';
      const done = () => {
        clearTimeout(timers.get(btn));
        btn.dataset.copyState = 'copied';
        btn.innerHTML = COPIED_ICON;
        timers.set(btn, setTimeout(() => { btn.dataset.copyState = 'idle'; btn.innerHTML = COPY_ICON; }, 1500));
      };
      if (navigator.clipboard?.writeText) {
        navigator.clipboard.writeText(text).then(done).catch(() => {});
      } else {
        const ta = el('textarea');
        ta.value = text;
        ta.style.cssText = 'position:fixed;opacity:0';
        document.body.appendChild(ta);
        ta.select();
        try { document.execCommand('copy'); done(); } catch (_) {}
        ta.remove();
      }
    }, { signal });
  }

  function initTabs(signal) {
    const content = document.querySelector('.prose .content');
    if (!content) return;
    const selectTab = (box, idx, focusBtn) => {
      const btns = Array.from(box.querySelectorAll(':scope > .chiri-tabs-bar > .chiri-tab-btn'));
      const panels = Array.from(box.querySelectorAll(':scope > .chiri-tabs-panels > .chiri-tab-panel'));
      if (!btns.length) return;
      const safe = ((idx % btns.length) + btns.length) % btns.length;
      btns.forEach((b, i) => { b.setAttribute('aria-selected', i === safe ? 'true' : 'false'); b.tabIndex = i === safe ? 0 : -1; });
      panels.forEach((p, i) => { p.hidden = i !== safe; });
      if (focusBtn) btns[safe]?.focus();
    };
    const getCtx = (e) => {
      const btn = e.target?.closest?.('.chiri-tab-btn');
      const box = btn?.closest('[data-chiri-tabs]');
      if (!box) return null;
      const btns = Array.from(box.querySelectorAll(':scope > .chiri-tabs-bar > .chiri-tab-btn'));
      const idx = btns.indexOf(btn);
      return idx >= 0 ? { box, btns, idx } : null;
    };
    content.addEventListener('click', (e) => { const c = getCtx(e); if (c) selectTab(c.box, c.idx, false); }, { signal });
    content.addEventListener('keydown', (e) => {
      const c = getCtx(e);
      if (!c) return;
      const map = { ArrowRight: c.idx + 1, ArrowLeft: c.idx - 1, Home: 0, End: c.btns.length - 1 };
      if (e.key in map) { e.preventDefault(); selectTab(c.box, map[e.key], true); }
    }, { signal });
  }

  function initCodeFold(signal) {
    if (document.body.dataset.codeFold === 'false') return;
    const minLines = Math.max(5, parseInt(document.body.dataset.codeFoldLines || '15', 10) || 15);
    const isZh = (document.body.dataset.lang || 'zh') !== 'en';
    const [labelExpand, labelCollapse] = isZh ? ['展开', '收起'] : ['Expand', 'Collapse'];

    document.querySelectorAll('.prose .copy-code-wrapper').forEach((wrapper) => {
      if (wrapper.dataset.foldInit || (parseInt(wrapper.dataset.lines || '0', 10) || 0) < minLines) return;
      wrapper.dataset.foldInit = '1';
      wrapper.classList.add('code-collapsible', 'is-collapsed');

      const overlay = el('div', 'code-fold-overlay');
      overlay.setAttribute('aria-hidden', 'true');
      const footer = el('div', 'code-fold-footer');
      const btn = el('button', 'code-fold-btn');
      btn.type = 'button';
      btn.setAttribute('aria-expanded', 'false');
      btn.innerHTML = `<span>${labelExpand}</span>${CHEVRON_ICON}`;

      btn.addEventListener('click', () => {
        const collapsed = wrapper.classList.toggle('is-collapsed');
        btn.setAttribute('aria-expanded', collapsed ? 'false' : 'true');
        const span = btn.querySelector('span');
        if (span) span.textContent = collapsed ? labelExpand : labelCollapse;
      }, { signal });

      footer.appendChild(btn);
      wrapper.append(overlay, footer);
    });
  }

  function initTableExpand(signal, addCleanup) {
    const tables = Array.from(document.querySelectorAll('.prose table'));
    if (!tables.length) return;
    const isZh = (document.body.dataset.lang || 'zh') !== 'en';
    const [labelExpand, labelTitle, labelClose] = isZh ? ['放大查看表格', '表格预览', '关闭'] : ['Expand table', 'Table view', 'Close'];

    let viewer = document.getElementById('table-viewer');
    let bodyEl = viewer?.querySelector('.table-viewer-body') || null;
    let closeBtn = viewer?.querySelector('.table-viewer-close') || null;
    let titleEl = viewer?.querySelector('.table-viewer-title') || null;

    const closeViewer = () => {
      if (viewer?.open) viewer.close();
      if (viewer) viewer.style.display = 'none';
    };

    const ensureViewer = () => {
      if (viewer && document.contains(viewer)) return;
      viewer = el('dialog', 'table-viewer');
      viewer.id = 'table-viewer';
      viewer.style.display = 'none';
      const bar = el('div', 'table-viewer-bar');
      titleEl = el('span', 'table-viewer-title');
      closeBtn = el('button', 'table-viewer-close');
      closeBtn.type = 'button';
      closeBtn.innerHTML = CLOSE_ICON;
      bar.append(titleEl, closeBtn);
      bodyEl = el('div', 'table-viewer-body');
      viewer.append(bar, bodyEl);
      document.body.appendChild(viewer);
      viewer.addEventListener('click', (e) => { if (e.target === viewer) closeViewer(); });
      viewer.addEventListener('close', () => { viewer.style.display = 'none'; if (bodyEl) bodyEl.textContent = ''; });
      closeBtn.addEventListener('click', closeViewer);
    };

    const openViewer = (table) => {
      ensureViewer();
      titleEl.textContent = labelTitle;
      closeBtn.setAttribute('aria-label', labelClose);
      closeBtn.title = labelClose;
      viewer.setAttribute('aria-label', labelTitle);
      bodyEl.replaceChildren(table.cloneNode(true));
      viewer.style.display = '';
      if (!viewer.open) viewer.showModal();
    };

    addCleanup?.(() => {
      closeViewer();
      viewer?.remove();
      viewer = bodyEl = closeBtn = titleEl = null;
    });

    tables.forEach((table) => {
      if (table.closest('.table-wrapper') || table.dataset.expandInit) return;
      table.dataset.expandInit = '1';
      const wrapper = el('div', 'table-wrapper');
      const scroll = el('div', 'table-scroll');
      table.parentNode.insertBefore(wrapper, table);
      scroll.appendChild(table);
      const btn = el('button', 'table-expand-btn');
      btn.type = 'button';
      btn.setAttribute('aria-label', labelExpand);
      btn.title = labelExpand;
      btn.innerHTML = EXPAND_ICON;
      btn.addEventListener('click', (e) => { e.preventDefault(); openViewer(table); }, { signal });
      wrapper.append(scroll, btn);
    });
  }

  function initWaline(signal, addCleanup) {
    const node = document.getElementById('waline-comments');
    if (!node) return;
    let cfg = {};
    try { cfg = JSON.parse(node.dataset.walineConfig || '{}') || {}; } catch (_) { return; }
    if (!cfg.serverURL) return;

    window.Chiri.loadStylePersist('https://unpkg.com/@waline/client@v3/dist/waline.css', 'waline');
    let instance = null, cancelled = false;
    addCleanup?.(() => { cancelled = true; try { instance?.destroy?.(); } catch (_) {} instance = null; });

    import('https://unpkg.com/@waline/client@v3/dist/waline.js').then((mod) => {
      if (cancelled || signal.aborted || !document.contains(node)) return;
      const init = mod?.init || mod?.default?.init;
      if (typeof init !== 'function') return;
      const opts = {
        el: '#waline-comments',
        serverURL: cfg.serverURL,
        path: location.pathname.replace(/^\/en(?=\/)/, ''),
        lang: cfg.lang || 'zh-CN',
        dark: 'html.dark',
        login: cfg.login || 'enable',
        pageview: Boolean(cfg.pageview)
      };
      if (Array.isArray(cfg.emoji) && cfg.emoji.length) opts.emoji = cfg.emoji;
      instance = init(opts);
    }).catch(() => {});
  }

  window.Chiri.register('post', (ctx) => {
    initToc(ctx.cfg, ctx.signal);
    initCopyCode(ctx.cfg, ctx.signal);
    initCodeFold(ctx.signal);
    initTableExpand(ctx.signal, ctx.addCleanup);
    initWaline(ctx.signal, ctx.addCleanup);
    initTabs(ctx.signal);
  });
})();
