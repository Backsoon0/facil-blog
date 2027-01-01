/* Chiri post runtime — BackButton, TOC scrollspy, delegated Copy Code & Tabs
 * (Syntax highlighting, copy-button HTML, callout & tabs DOM are pre-rendered in C) */
(function () {
  'use strict';
  if (!window.Chiri) return;

  const COPY_ICON =
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor">' +
    '<path d="M0 6.75C0 5.784.784 5 1.75 5h1.5a.75.75 0 0 1 0 1.5h-1.5a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-1.5a.75.75 0 0 1 1.5 0v1.5A1.75 1.75 0 0 1 9.25 16h-7.5A1.75 1.75 0 0 1 0 14.25Z"></path>' +
    '<path d="M5 1.75C5 .784 5.784 0 6.75 0h7.5C15.216 0 16 .784 16 1.75v7.5A1.75 1.75 0 0 1 14.25 11h-7.5A1.75 1.75 0 0 1 5 9.25Zm1.75-.25a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-7.5a.25.25 0 0 0-.25-.25Z"></path>' +
    '</svg>';

  const COPIED_ICON =
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="16" height="16" fill="currentColor">' +
    '<path d="M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z"></path>' +
    '</svg>';

  function initBackButton(cfg, signal) {
    const button = document.querySelector('.back-button');
    if (!button) return;

    function adjust() {
      if (!cfg.centeredLayout) {
        button.classList.remove('fixed-position');
        button.style.left = '';
        return;
      }
      const margin = (window.innerWidth - cfg.contentWidth * 16) / 2;
      const baseMinSpace = 11 * 16;
      const minSpace = cfg.tocEnabled ? baseMinSpace + 52 : baseMinSpace + 12;

      if (margin >= minSpace) {
        button.classList.add('fixed-position');
        const basePosition = margin - baseMinSpace;
        button.style.left = (cfg.tocEnabled ? basePosition - 40 : basePosition) + 'px';
      } else {
        button.classList.remove('fixed-position');
        button.style.left = '';
      }
    }

    adjust();
    window.addEventListener('resize', adjust, { signal: signal });
  }

  function initToc(cfg, signal) {
    const container = document.querySelector('.toc-container');
    if (!container) return;

    const linkList = Array.from(container.querySelectorAll('.toc-link'));
    const titleLink = container.querySelector('.toc-link.toc-title');
    const tocItems = linkList.filter(function (l) { return !l.classList.contains('toc-title'); });

    if (!tocItems.length || !cfg.tocEnabled) {
      container.style.display = 'none';
      return;
    }

    const headingList = Array.from(document.querySelectorAll('.prose .content h1, .prose .content h2, .prose .content h3'))
      .filter(function (h) { return Boolean(h.id); });

    const headingMap = new Map();
    linkList.forEach(function (link) {
      const href = link.getAttribute('href');
      if (href && href.startsWith('#') && href.length > 1) {
        headingMap.set(href.slice(1), link);
      }
    });

    const activeOffset = 128;
    const jumpOffset = 96;
    let activeLink = null;
    let scrollFrame = null;

    function adjustPosition() {
      if (!cfg.centeredLayout) {
        container.style.display = 'none';
        return;
      }
      const margin = (window.innerWidth - cfg.contentWidth * 16) / 2;
      const minSpace = 11 * 16 + 52;
      if (margin >= minSpace) {
        container.style.display = 'block';
        container.classList.add('fixed-position');
        container.style.left = (margin - 176 - 40) + 'px';
      } else {
        container.style.display = 'none';
        container.classList.remove('fixed-position');
        container.style.left = '';
      }
    }

    function setActive(id) {
      const next = (id && headingMap.has(id)) ? headingMap.get(id) : titleLink;
      if (next === activeLink) return;
      if (activeLink) activeLink.classList.remove('active');
      if (next) next.classList.add('active');
      activeLink = next;
    }

    function refreshActive() {
      if (!headingList.length) { setActive(null); return; }
      if (window.scrollY < 16 || headingList[0].getBoundingClientRect().top > activeOffset) {
        setActive(null);
        return;
      }
      for (let i = headingList.length - 1; i >= 0; i--) {
        if (headingList[i].getBoundingClientRect().top <= activeOffset) {
          setActive(headingList[i].id);
          return;
        }
      }
    }

    container.addEventListener('click', function (e) {
      const link = e.target.closest('.toc-link');
      if (!link) return;
      e.preventDefault();
      if (link.classList.contains('toc-title')) {
        window.scrollTo({ top: 0, behavior: 'smooth' });
        history.pushState(null, '', '#');
      } else {
        const href = link.getAttribute('href');
        if (href && href.startsWith('#')) {
          const target = document.getElementById(href.slice(1));
          if (target) {
            const top = target.getBoundingClientRect().top + window.scrollY - jumpOffset;
            window.scrollTo({ top: top, behavior: 'smooth' });
            history.pushState(null, '', href);
          }
        }
      }
    }, { signal: signal });

    adjustPosition();
    refreshActive();
    window.addEventListener('resize', function () {
      requestAnimationFrame(function () {
        adjustPosition();
        refreshActive();
      });
    }, { signal: signal });
    window.addEventListener('scroll', function () {
      if (scrollFrame) return;
      scrollFrame = requestAnimationFrame(function () {
        scrollFrame = null;
        refreshActive();
      });
    }, { passive: true, signal: signal });
  }

  function initCopyCode(cfg, signal) {
    if (!cfg.copyCode) return;
    const content = document.querySelector('.prose .content');
    if (!content) return;

    const copyLabel = document.body.dataset.copyLabel;
    if (copyLabel) {
      content.querySelectorAll('.copy-button').forEach(function (btn) {
        btn.setAttribute('aria-label', copyLabel);
        btn.setAttribute('title', copyLabel);
      });
    }

    const timers = new WeakMap();
    content.addEventListener('click', function (e) {
      const btn = e.target && e.target.closest ? e.target.closest('.copy-button') : null;
      if (!btn) return;
      const wrapper = btn.closest('.copy-code-wrapper');
      const code = wrapper ? wrapper.querySelector('pre > code') : null;
      if (!code) return;

      const text = code.textContent || '';
      const done = function () {
        clearTimeout(timers.get(btn));
        btn.dataset.copyState = 'copied';
        btn.innerHTML = COPIED_ICON;
        timers.set(btn, setTimeout(function () {
          btn.dataset.copyState = 'idle';
          btn.innerHTML = COPY_ICON;
        }, 1500));
      };

      if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(text).then(done).catch(function () {});
      } else {
        const ta = document.createElement('textarea');
        ta.value = text;
        ta.style.position = 'fixed';
        ta.style.opacity = '0';
        document.body.appendChild(ta);
        ta.select();
        try { document.execCommand('copy'); done(); } catch (_) {}
        document.body.removeChild(ta);
      }
    }, { signal: signal });
  }

  function initTabs(signal) {
    const content = document.querySelector('.prose .content');
    if (!content) return;

    function selectTab(box, idx, focusBtn) {
      const buttons = Array.from(box.querySelectorAll(':scope > .chiri-tabs-bar > .chiri-tab-btn'));
      const panels = Array.from(box.querySelectorAll(':scope > .chiri-tabs-panels > .chiri-tab-panel'));
      if (!buttons.length) return;
      const safe = ((idx % buttons.length) + buttons.length) % buttons.length;
      buttons.forEach(function (b, i) {
        const on = (i === safe);
        b.setAttribute('aria-selected', on ? 'true' : 'false');
        b.tabIndex = on ? 0 : -1;
      });
      panels.forEach(function (p, i) {
        p.hidden = (i !== safe);
      });
      if (focusBtn && buttons[safe]) buttons[safe].focus();
    }

    content.addEventListener('click', function (e) {
      const btn = e.target && e.target.closest ? e.target.closest('.chiri-tab-btn') : null;
      if (!btn) return;
      const box = btn.closest('[data-chiri-tabs]');
      if (!box) return;
      const buttons = Array.from(box.querySelectorAll(':scope > .chiri-tabs-bar > .chiri-tab-btn'));
      const idx = buttons.indexOf(btn);
      if (idx >= 0) selectTab(box, idx, false);
    }, { signal: signal });

    content.addEventListener('keydown', function (e) {
      const btn = e.target && e.target.closest ? e.target.closest('.chiri-tab-btn') : null;
      if (!btn) return;
      const box = btn.closest('[data-chiri-tabs]');
      if (!box) return;
      const buttons = Array.from(box.querySelectorAll(':scope > .chiri-tabs-bar > .chiri-tab-btn'));
      const idx = buttons.indexOf(btn);
      if (idx < 0) return;
      if (e.key === 'ArrowRight') { e.preventDefault(); selectTab(box, idx + 1, true); }
      else if (e.key === 'ArrowLeft') { e.preventDefault(); selectTab(box, idx - 1, true); }
      else if (e.key === 'Home') { e.preventDefault(); selectTab(box, 0, true); }
      else if (e.key === 'End') { e.preventDefault(); selectTab(box, buttons.length - 1, true); }
    }, { signal: signal });
  }

  window.Chiri.register('post', function (ctx) {
    initBackButton(ctx.cfg, ctx.signal);
    initToc(ctx.cfg, ctx.signal);
    initCopyCode(ctx.cfg, ctx.signal);
    initTabs(ctx.signal);
  });
})();
