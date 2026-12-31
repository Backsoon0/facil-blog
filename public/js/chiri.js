/* Chiri interactive runtime — zero external dependencies */
(function () {
  'use strict';

  function getConfig() {
    const body = document.body;
    const widthStr = body.dataset.contentWidth || '35rem';
    const widthVal = Math.min(Math.max(parseFloat(widthStr) || 35, 25), 50);
    return {
      contentWidth: widthVal,
      centeredLayout: body.dataset.centered !== 'false',
      tocEnabled: body.dataset.toc !== 'false',
      copyCode: body.dataset.copyCode !== 'disabled',
      imageViewer: body.dataset.imageViewer !== 'false'
    };
  }

  /* 1. Theme Toggle binding (ThemeManager is initialized inline in <head> to prevent FOUC) */
  function initThemeToggle() {
    const btn = document.getElementById('theme-toggle');
    if (!btn || !window.ThemeManager || btn.dataset.bound) return;
    btn.dataset.bound = '1';
    btn.addEventListener('click', function (e) {
      e.preventDefault();
      e.stopPropagation();
      window.ThemeManager.toggle();
    });
  }

  /* 2. Gradient Mask on scroll */
  function initGradientMask() {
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
    }, { passive: true });
  }

  /* 2b. Floating Back-to-Top button */
  function initBackToTop() {
    const btn = document.getElementById('back-to-top');
    if (!btn || btn.dataset.bound) return;
    btn.dataset.bound = '1';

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
    }, { passive: true });

    btn.addEventListener('click', function (e) {
      e.preventDefault();
      const prefersReduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
      window.scrollTo({ top: 0, behavior: prefersReduced ? 'auto' : 'smooth' });
      if (e.detail) btn.blur();
    });
  }

  /* 3. BackButton dynamic fixed positioning (exact Chiri math) */
  function initBackButton(cfg) {
    const button = document.querySelector('.back-button');
    if (!button) return;

    function adjust() {
      if (!cfg.centeredLayout) {
        button.classList.remove('fixed-position');
        button.style.left = '';
        return;
      }
      const pageWidth = window.innerWidth;
      const margin = (pageWidth - cfg.contentWidth * 16) / 2;
      const baseMinSpace = 11 * 16;
      const minSpace = cfg.tocEnabled ? baseMinSpace + 52 : baseMinSpace + 12;

      if (margin >= minSpace) {
        button.classList.add('fixed-position');
        const basePosition = margin - baseMinSpace;
        const leftPosition = cfg.tocEnabled ? basePosition - 40 : basePosition;
        button.style.left = leftPosition + 'px';
      } else {
        button.classList.remove('fixed-position');
        button.style.left = '';
      }
    }

    adjust();
    window.addEventListener('resize', adjust);
  }

  /* 4. Table of Contents scrollspy & positioning */
  function initToc(cfg) {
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
      const baseMinSpace = 11 * 16;
      const minSpace = baseMinSpace + 52;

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
      if (!headingList.length) {
        setActive(null);
        return;
      }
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
    });

    adjustPosition();
    refreshActive();
    window.addEventListener('resize', function () {
      requestAnimationFrame(function () {
        adjustPosition();
        refreshActive();
      });
    });
    window.addEventListener('scroll', function () {
      if (scrollFrame) return;
      scrollFrame = requestAnimationFrame(function () {
        scrollFrame = null;
        refreshActive();
      });
    }, { passive: true });
  }

  /* 5. Copy Code buttons */
  function initCopyCode(cfg) {
    if (!cfg.copyCode) return;

    const copyIcon =
      '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor">' +
      '<path d="M0 6.75C0 5.784.784 5 1.75 5h1.5a.75.75 0 0 1 0 1.5h-1.5a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-1.5a.75.75 0 0 1 1.5 0v1.5A1.75 1.75 0 0 1 9.25 16h-7.5A1.75 1.75 0 0 1 0 14.25Z"></path>' +
      '<path d="M5 1.75C5 .784 5.784 0 6.75 0h7.5C15.216 0 16 .784 16 1.75v7.5A1.75 1.75 0 0 1 14.25 11h-7.5A1.75 1.75 0 0 1 5 9.25Zm1.75-.25a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-7.5a.25.25 0 0 0-.25-.25Z"></path>' +
      '</svg>';

    const copiedIcon =
      '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="16" height="16" fill="currentColor">' +
      '<path d="M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z"></path>' +
      '</svg>';

    document.querySelectorAll('.prose pre').forEach(function (pre) {
      if (pre.parentElement && pre.parentElement.classList.contains('copy-code-wrapper')) return;
      const code = pre.querySelector('code');
      if (!code) return;

      const wrapper = document.createElement('div');
      wrapper.className = 'copy-code-wrapper';
      pre.parentNode.insertBefore(wrapper, pre);
      wrapper.appendChild(pre);
      pre.classList.add('copy-code-block');

      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'copy-button';
      const copyLabel = document.body.dataset.copyLabel || 'Copy code';
      btn.setAttribute('aria-label', copyLabel);
      btn.setAttribute('title', copyLabel);
      btn.dataset.copyState = 'idle';
      btn.innerHTML = copyIcon;
      wrapper.appendChild(btn);

      let timer = null;
      btn.addEventListener('click', function () {
        const text = code.textContent || '';
        const done = function () {
          clearTimeout(timer);
          btn.dataset.copyState = 'copied';
          btn.innerHTML = copiedIcon;
          timer = setTimeout(function () {
            btn.dataset.copyState = 'idle';
            btn.innerHTML = copyIcon;
          }, 1500);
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
      });
    });
  }

  /* 6. Lightweight Monochrome Syntax Highlighter (Chiri aesthetic) */
  function initCodeHighlight() {
    const keywords = new Set([
      'auto','break','case','char','const','continue','default','do','double','else','enum','extern',
      'float','for','goto','if','inline','int','long','register','restrict','return','short','signed',
      'sizeof','static','struct','switch','typedef','union','unsigned','void','volatile','while',
      'bool','true','false','NULL','size_t','ssize_t','uint8_t','uint16_t','uint32_t','uint64_t','int64_t',
      'function','let','var','async','await','import','export','from','class','new','try','catch','throw',
      'def','elif','None','True','False','fn','pub','impl','match','use','mod','mut','crate','type','interface'
    ]);

    function esc(s) {
      return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
    }

    const tokenRe = /(\/\*[\s\S]*?\*\/|\/\/[^\n]*|#\s*(?:include|define|ifdef|ifndef|endif|if|else|elif|undef|pragma)[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b0x[0-9a-fA-F]+\b|\b\d+(?:\.\d+)?\b|\b[A-Za-z_][A-Za-z0-9_]*\b)/g;

    document.querySelectorAll('.prose pre > code').forEach(function (codeEl) {
      const cls = codeEl.className || '';
      if (!/language-(c|cpp|h|js|ts|sh|bash|py|python|rust|go|json|css)/i.test(cls)) return;
      const src = codeEl.textContent || '';
      let out = '';
      let last = 0;
      let m;
      tokenRe.lastIndex = 0;
      while ((m = tokenRe.exec(src)) !== null) {
        if (m.index > last) out += esc(src.slice(last, m.index));
        const tok = m[0];
        if (tok.startsWith('//') || tok.startsWith('/*')) {
          out += '<span class="tok-comment">' + esc(tok) + '</span>';
        } else if (tok.startsWith('#')) {
          out += '<span class="tok-keyword">' + esc(tok) + '</span>';
        } else if (tok.startsWith('"') || tok.startsWith("'")) {
          out += '<span class="tok-string">' + esc(tok) + '</span>';
        } else if (/^\d/.test(tok)) {
          out += '<span class="tok-number">' + esc(tok) + '</span>';
        } else if (keywords.has(tok)) {
          out += '<span class="tok-keyword">' + esc(tok) + '</span>';
        } else {
          out += esc(tok);
        }
        last = tokenRe.lastIndex;
      }
      if (last < src.length) out += esc(src.slice(last));
      codeEl.innerHTML = out;
    });
  }

  /* 7. Image Captions & Lightbox Viewer (Zoom, Pan, Fullscreen) */
  function initImageViewer(cfg) {
    const content = document.querySelector('.prose .content');
    if (!content) return;

    const imgs = content.querySelectorAll('img');
    if (!imgs.length) return;

    imgs.forEach(function (img) {
      if (img.closest('a, .link-card, .neodb-card, .gc-container')) return;
      if (!img.hasAttribute('loading')) img.setAttribute('loading', 'lazy');
      if (cfg.imageViewer) img.dataset.preview = 'true';

      /* Wrap standalone <p><img alt="..."></p> into <figure> + <figcaption> */
      const parent = img.parentElement;
      const alt = (img.getAttribute('alt') || '').trim();
      if (alt && parent && parent.tagName === 'P' && parent.childNodes.length === 1) {
        const fig = document.createElement('figure');
        const cap = document.createElement('figcaption');
        cap.textContent = alt;
        parent.parentNode.insertBefore(fig, parent);
        fig.appendChild(img);
        fig.appendChild(cap);
        parent.remove();
      }
    });

    if (!cfg.imageViewer) return;

    const isZh = (document.body.dataset.lang || 'zh') === 'zh';
    const labels = {
      dialog: isZh ? '图片预览' : 'Image preview',
      zoomIn: isZh ? '放大' : 'Zoom in',
      zoomOut: isZh ? '缩小' : 'Zoom out',
      fullscreen: isZh ? '全屏' : 'Fullscreen',
      exitFullscreen: isZh ? '退出全屏' : 'Exit fullscreen',
      close: isZh ? '关闭' : 'Close'
    };

    const ICON_ZOOM_IN =
      '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
      '<circle cx="11" cy="11" r="7"></circle>' +
      '<line x1="20" y1="20" x2="16.05" y2="16.05"></line>' +
      '<line x1="11" y1="8" x2="11" y2="14"></line>' +
      '<line x1="8" y1="11" x2="14" y2="11"></line>' +
      '</svg>';

    const ICON_ZOOM_OUT =
      '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
      '<circle cx="11" cy="11" r="7"></circle>' +
      '<line x1="20" y1="20" x2="16.05" y2="16.05"></line>' +
      '<line x1="8" y1="11" x2="14" y2="11"></line>' +
      '</svg>';

    const ICON_FS_ENTER =
      '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
      '<polyline points="4 9 4 4 9 4"></polyline>' +
      '<polyline points="15 4 20 4 20 9"></polyline>' +
      '<polyline points="20 15 20 20 15 20"></polyline>' +
      '<polyline points="9 20 4 20 4 15"></polyline>' +
      '</svg>';

    const ICON_FS_EXIT =
      '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
      '<polyline points="9 4 9 9 4 9"></polyline>' +
      '<polyline points="20 9 15 9 15 4"></polyline>' +
      '<polyline points="15 20 15 15 20 15"></polyline>' +
      '<polyline points="4 15 9 15 9 20"></polyline>' +
      '</svg>';

    const ICON_CLOSE =
      '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
      '<line x1="18" y1="6" x2="6" y2="18"></line>' +
      '<line x1="6" y1="6" x2="18" y2="18"></line>' +
      '</svg>';

    const viewer = document.createElement('div');
    viewer.className = 'image-viewer';
    viewer.id = 'image-viewer';
    viewer.setAttribute('role', 'dialog');
    viewer.setAttribute('aria-modal', 'true');
    viewer.setAttribute('aria-label', labels.dialog);

    const toolbar = document.createElement('div');
    toolbar.className = 'image-viewer-toolbar';

    function makeBtn(label, svg) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'image-viewer-btn';
      btn.setAttribute('aria-label', label);
      btn.title = label;
      btn.innerHTML = svg;
      return btn;
    }

    const zoomBtn = makeBtn(labels.zoomIn, ICON_ZOOM_IN);
    const fsBtn = makeBtn(labels.fullscreen, ICON_FS_ENTER);
    const closeBtn = makeBtn(labels.close, ICON_CLOSE);

    const canFullscreen = !!(viewer.requestFullscreen || viewer.webkitRequestFullscreen);
    if (!canFullscreen) fsBtn.hidden = true;

    toolbar.appendChild(zoomBtn);
    toolbar.appendChild(fsBtn);
    toolbar.appendChild(closeBtn);

    const stage = document.createElement('div');
    stage.className = 'image-viewer-stage';

    const viewerImg = document.createElement('img');
    viewerImg.className = 'image-viewer-img';
    viewerImg.draggable = false;

    const badge = document.createElement('div');
    badge.className = 'image-viewer-zoom-badge';
    badge.setAttribute('aria-live', 'polite');

    stage.appendChild(viewerImg);
    viewer.appendChild(toolbar);
    viewer.appendChild(stage);
    viewer.appendChild(badge);
    document.body.appendChild(viewer);

    const MIN_SCALE = 1;
    const TOGGLE_SCALE = 2.2;
    let scale = 1;
    let tx = 0;
    let ty = 0;
    let badgeTimer = 0;
    let lastClickZoomInAt = 0;
    let lastFsExitAt = 0;
    let lastZoomedState = null;

    /* Active pointers for mouse/touch drag and 2-finger pinch */
    const pointers = new Map();
    let dragging = false;
    let dragStartX = 0;
    let dragStartY = 0;
    let dragOriginTx = 0;
    let dragOriginTy = 0;
    let downX = 0;
    let downY = 0;
    let downOnImage = false;
    let moved = false;
    let hadPinch = false;
    let pinchStartDist = 0;
    let pinchStartScale = 1;
    let pinchStartTx = 0;
    let pinchStartTy = 0;
    let pinchStartMidX = 0;
    let pinchStartMidY = 0;

    function getFullscreenEl() {
      return document.fullscreenElement || document.webkitFullscreenElement || null;
    }

    function getMaxScale() {
      const natW = viewerImg.naturalWidth || 0;
      const dispW = viewerImg.offsetWidth || 0;
      if (natW > 0 && dispW > 0) {
        return Math.max(5, Math.min(8, natW / dispW * 1.5));
      }
      return 5;
    }

    function clampState(nextScale, nextTx, nextTy) {
      const maxS = getMaxScale();
      const s = Math.min(maxS, Math.max(MIN_SCALE, nextScale));
      if (s <= 1.005) {
        return { scale: 1, tx: 0, ty: 0 };
      }
      const baseW = viewerImg.offsetWidth || 0;
      const baseH = viewerImg.offsetHeight || 0;
      const viewW = stage.clientWidth || window.innerWidth;
      const viewH = stage.clientHeight || window.innerHeight;
      const maxTx = Math.max(0, (baseW * s - viewW) / 2);
      const maxTy = Math.max(0, (baseH * s - viewH) / 2);
      return {
        scale: s,
        tx: Math.max(-maxTx, Math.min(maxTx, nextTx)),
        ty: Math.max(-maxTy, Math.min(maxTy, nextTy))
      };
    }

    function updateZoomButton() {
      const zoomed = scale > 1.02;
      if (zoomed === lastZoomedState) return;
      lastZoomedState = zoomed;
      viewer.classList.toggle('is-zoomed', zoomed);
      zoomBtn.innerHTML = zoomed ? ICON_ZOOM_OUT : ICON_ZOOM_IN;
      const lbl = zoomed ? labels.zoomOut : labels.zoomIn;
      zoomBtn.setAttribute('aria-label', lbl);
      zoomBtn.title = lbl;
    }

    function updateFullscreenButton() {
      const isFs = getFullscreenEl() === viewer;
      viewer.classList.toggle('is-fullscreen', isFs);
      fsBtn.innerHTML = isFs ? ICON_FS_EXIT : ICON_FS_ENTER;
      const lbl = isFs ? labels.exitFullscreen : labels.fullscreen;
      fsBtn.setAttribute('aria-label', lbl);
      fsBtn.title = lbl;
      fsBtn.setAttribute('aria-pressed', isFs ? 'true' : 'false');
    }

    function showZoomBadge() {
      badge.textContent = Math.round(scale * 100) + '%';
      badge.classList.add('visible');
      clearTimeout(badgeTimer);
      badgeTimer = setTimeout(function () {
        badge.classList.remove('visible');
      }, 900);
    }

    function applyTransform(animate) {
      viewer.classList.toggle('is-interacting', !animate);
      viewerImg.style.transform =
        'translate3d(' + tx.toFixed(2) + 'px, ' + ty.toFixed(2) + 'px, 0) scale(' + scale.toFixed(4) + ')';
      updateZoomButton();
    }

    function setTransform(nextScale, nextTx, nextTy, animate, announce) {
      const clamped = clampState(nextScale, nextTx, nextTy);
      const changed = Math.abs(clamped.scale - scale) > 0.001 ||
        Math.abs(clamped.tx - tx) > 0.1 ||
        Math.abs(clamped.ty - ty) > 0.1;
      scale = clamped.scale;
      tx = clamped.tx;
      ty = clamped.ty;
      applyTransform(animate);
      if (announce && changed) showZoomBadge();
    }

    function zoomAtPoint(nextScale, clientX, clientY, animate, announce) {
      const rect = stage.getBoundingClientRect();
      const cx = rect.left + rect.width / 2;
      const cy = rect.top + rect.height / 2;
      const mx = clientX - cx;
      const my = clientY - cy;
      const clampedS = Math.min(getMaxScale(), Math.max(MIN_SCALE, nextScale));
      if (clampedS <= 1.005) {
        setTransform(1, 0, 0, animate, announce);
        return;
      }
      const ratio = clampedS / scale;
      const nextTx = mx - (mx - tx) * ratio;
      const nextTy = my - (my - ty) * ratio;
      setTransform(clampedS, nextTx, nextTy, animate, announce);
    }

    function toggleZoom(clientX, clientY) {
      if (scale > 1.02) {
        setTransform(1, 0, 0, true, true);
      } else {
        const rect = stage.getBoundingClientRect();
        const x = typeof clientX === 'number' ? clientX : rect.left + rect.width / 2;
        const y = typeof clientY === 'number' ? clientY : rect.top + rect.height / 2;
        const target = Math.min(TOGGLE_SCALE, getMaxScale());
        zoomAtPoint(target, x, y, true, true);
      }
    }

    function toggleFullscreen() {
      if (!canFullscreen) return;
      if (getFullscreenEl()) {
        const exit = document.exitFullscreen || document.webkitExitFullscreen;
        if (exit) {
          try {
            const p = exit.call(document);
            if (p && typeof p.catch === 'function') p.catch(function () {});
          } catch (_) {}
        }
      } else {
        const req = viewer.requestFullscreen || viewer.webkitRequestFullscreen;
        if (req) {
          try {
            const p = req.call(viewer);
            if (p && typeof p.catch === 'function') p.catch(function () {});
          } catch (_) {}
        }
      }
    }

    function resetState() {
      scale = 1;
      tx = 0;
      ty = 0;
      dragging = false;
      hadPinch = false;
      pointers.clear();
      clearTimeout(badgeTimer);
      badge.classList.remove('visible');
      viewer.classList.remove('is-dragging', 'is-zoomed', 'is-interacting');
      viewerImg.style.transform = 'translate3d(0px, 0px, 0) scale(1)';
      updateZoomButton();
    }

    function show(src, alt) {
      resetState();
      viewerImg.src = src;
      viewerImg.alt = alt || '';
      viewerImg.style.transform = 'translate3d(0px, 0px, 0) scale(0.96)';
      void viewer.offsetWidth;
      viewer.classList.add('active');
      document.body.classList.add('image-viewer-open');
      viewerImg.style.transform = 'translate3d(0px, 0px, 0) scale(1)';
    }

    function hide() {
      if (!viewer.classList.contains('active')) return;
      if (getFullscreenEl() === viewer) {
        const exit = document.exitFullscreen || document.webkitExitFullscreen;
        if (exit) {
          try {
            const p = exit.call(document);
            if (p && typeof p.catch === 'function') p.catch(function () {});
          } catch (_) {}
        }
      }
      viewer.classList.remove('active', 'is-dragging', 'is-interacting');
      document.body.classList.remove('image-viewer-open');
      clearTimeout(badgeTimer);
      badge.classList.remove('visible');
      pointers.clear();
      dragging = false;
    }

    viewerImg.addEventListener('load', function () {
      if (viewer.classList.contains('active') && scale > 1.005) {
        setTransform(scale, tx, ty, false, false);
      }
    });

    viewerImg.addEventListener('dragstart', function (e) {
      e.preventDefault();
    });

    /* Toolbar buttons */
    zoomBtn.addEventListener('click', function (e) {
      e.stopPropagation();
      toggleZoom();
    });

    fsBtn.addEventListener('click', function (e) {
      e.stopPropagation();
      toggleFullscreen();
    });

    closeBtn.addEventListener('click', function (e) {
      e.stopPropagation();
      hide();
    });

    /* Wheel zoom anchored at cursor */
    viewer.addEventListener('wheel', function (e) {
      if (!viewer.classList.contains('active')) return;
      e.preventDefault();
      let dy = e.deltaY;
      if (e.deltaMode === 1) dy *= 32;
      else if (e.deltaMode === 2) dy *= 400;
      const clampedDy = Math.max(-300, Math.min(300, dy));
      const sensitivity = e.ctrlKey ? 0.01 : 0.0022;
      const factor = Math.exp(-clampedDy * sensitivity);
      zoomAtPoint(scale * factor, e.clientX, e.clientY, false, true);
    }, { passive: false });

    /* Pointer drag & 2-finger pinch */
    stage.addEventListener('pointerdown', function (e) {
      if (!viewer.classList.contains('active')) return;
      if (e.pointerType === 'mouse' && e.button !== 0) return;

      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });

      if (pointers.size === 1) {
        downX = e.clientX;
        downY = e.clientY;
        downOnImage = (e.target === viewerImg);
        moved = false;
        hadPinch = false;

        if (scale > 1.02 && downOnImage) {
          dragging = true;
          dragStartX = e.clientX;
          dragStartY = e.clientY;
          dragOriginTx = tx;
          dragOriginTy = ty;
          viewer.classList.add('is-dragging', 'is-interacting');
          try { stage.setPointerCapture(e.pointerId); } catch (_) {}
        }
      } else if (pointers.size === 2) {
        dragging = false;
        hadPinch = true;
        moved = true;
        viewer.classList.remove('is-dragging');
        const pts = Array.from(pointers.values());
        pinchStartDist = Math.hypot(pts[1].x - pts[0].x, pts[1].y - pts[0].y) || 1;
        pinchStartScale = scale;
        pinchStartTx = tx;
        pinchStartTy = ty;
        pinchStartMidX = (pts[0].x + pts[1].x) / 2;
        pinchStartMidY = (pts[0].y + pts[1].y) / 2;
      }
    });

    stage.addEventListener('pointermove', function (e) {
      if (!pointers.has(e.pointerId)) return;
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });

      if (pointers.size === 2) {
        const pts = Array.from(pointers.values());
        const dist = Math.hypot(pts[1].x - pts[0].x, pts[1].y - pts[0].y);
        const midX = (pts[0].x + pts[1].x) / 2;
        const midY = (pts[0].y + pts[1].y) / 2;
        const rect = stage.getBoundingClientRect();
        const cx = rect.left + rect.width / 2;
        const cy = rect.top + rect.height / 2;
        const nextScale = Math.min(getMaxScale(), Math.max(MIN_SCALE, pinchStartScale * (dist / pinchStartDist)));
        const ratio = nextScale / pinchStartScale;
        const startRelX = pinchStartMidX - cx;
        const startRelY = pinchStartMidY - cy;
        const curRelX = midX - cx;
        const curRelY = midY - cy;
        const nextTx = curRelX - (startRelX - pinchStartTx) * ratio;
        const nextTy = curRelY - (startRelY - pinchStartTy) * ratio;
        setTransform(nextScale, nextTx, nextTy, false, true);
        return;
      }

      if (Math.hypot(e.clientX - downX, e.clientY - downY) > 4) {
        moved = true;
      }

      if (dragging && pointers.size === 1) {
        const nextTx = dragOriginTx + (e.clientX - dragStartX);
        const nextTy = dragOriginTy + (e.clientY - dragStartY);
        setTransform(scale, nextTx, nextTy, false, false);
      }
    });

    function onPointerEnd(e) {
      if (!pointers.has(e.pointerId)) return;
      pointers.delete(e.pointerId);

      if (dragging) {
        dragging = false;
        viewer.classList.remove('is-dragging');
        try {
          if (stage.hasPointerCapture(e.pointerId)) stage.releasePointerCapture(e.pointerId);
        } catch (_) {}
      }

      /* If one finger remains after pinch, seamlessly resume panning */
      if (pointers.size === 1 && scale > 1.02) {
        const rem = Array.from(pointers.values())[0];
        dragging = true;
        dragStartX = rem.x;
        dragStartY = rem.y;
        dragOriginTx = tx;
        dragOriginTy = ty;
        return;
      }

      if (pointers.size === 0 && e.type === 'pointerup' && !moved && !hadPinch) {
        if (downOnImage) {
          if (scale <= 1.02) {
            lastClickZoomInAt = Date.now();
            toggleZoom(e.clientX, e.clientY);
          }
        } else {
          hide();
        }
      }
    }

    stage.addEventListener('pointerup', onPointerEnd);
    stage.addEventListener('pointercancel', onPointerEnd);

    viewerImg.addEventListener('dblclick', function (e) {
      e.preventDefault();
      e.stopPropagation();
      if (Date.now() - lastClickZoomInAt < 350) return;
      toggleZoom(e.clientX, e.clientY);
    });

    /* Fullscreen & resize sync */
    function onFsChange() {
      if (getFullscreenEl() !== viewer) {
        lastFsExitAt = Date.now();
      }
      updateFullscreenButton();
      if (viewer.classList.contains('active')) {
        requestAnimationFrame(function () {
          setTransform(scale, tx, ty, false, false);
        });
      }
    }

    document.addEventListener('fullscreenchange', onFsChange);
    document.addEventListener('webkitfullscreenchange', onFsChange);

    window.addEventListener('resize', function () {
      if (viewer.classList.contains('active')) {
        setTransform(scale, tx, ty, false, false);
      }
    }, { passive: true });

    /* Open from article images */
    content.addEventListener('click', function (e) {
      if (e.target && e.target.tagName === 'IMG' && e.target.dataset.preview === 'true') {
        e.preventDefault();
        show(e.target.src, e.target.alt);
      }
    });

    /* Keyboard shortcuts */
    document.addEventListener('keydown', function (e) {
      if (!viewer.classList.contains('active')) return;
      if (e.key === 'Escape') {
        if (getFullscreenEl() || Date.now() - lastFsExitAt < 180) return;
        e.preventDefault();
        hide();
      } else if (e.key === '+' || e.key === '=') {
        e.preventDefault();
        const rect = stage.getBoundingClientRect();
        zoomAtPoint(scale * 1.35, rect.left + rect.width / 2, rect.top + rect.height / 2, true, true);
      } else if (e.key === '-' || e.key === '_') {
        e.preventDefault();
        const rect = stage.getBoundingClientRect();
        zoomAtPoint(scale / 1.35, rect.left + rect.width / 2, rect.top + rect.height / 2, true, true);
      } else if (e.key === '0') {
        e.preventDefault();
        setTransform(1, 0, 0, true, true);
      } else if ((e.key === 'f' || e.key === 'F') && !e.ctrlKey && !e.metaKey && !e.altKey) {
        e.preventDefault();
        toggleFullscreen();
      }
    });
  }

  /* 8. Lazy Embed Hydration: GitHub Cards, X Posts, NeoDB Cards */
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

  function observeOnce(elements, onEnter) {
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
  }

  function initGitHubCards() {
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
      if (cached) {
        applyData(card, cached);
        return;
      }
      fetch('https://api.github.com/repos/' + repo, { headers: { Accept: 'application/vnd.github+json' } })
        .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
        .then(function (data) {
          writeCache(cacheKey, data);
          applyData(card, data);
        })
        .catch(function () {});
    });
  }

  function initXCards() {
    const tweets = document.querySelectorAll('.twitter-tweet');
    if (!tweets.length) return;
    const theme = (window.ThemeManager && window.ThemeManager.getEffective)
      ? window.ThemeManager.getEffective()
      : (document.documentElement.classList.contains('dark') ? 'dark' : 'light');
    tweets.forEach(function (el) {
      el.setAttribute('data-theme', theme);
    });
    if (document.querySelector('script[src*="platform.twitter.com/widgets.js"]')) return;
    const loadScript = function () {
      const s = document.createElement('script');
      s.src = 'https://platform.twitter.com/widgets.js';
      s.async = true;
      document.head.appendChild(s);
    };
    if ('requestIdleCallback' in window) requestIdleCallback(loadScript, { timeout: 2000 });
    else setTimeout(loadScript, 150);
  }

  function initNeoDBCards() {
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

      const defs = fieldDefs[cat] || [];
      defs.forEach(function (pair) {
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
      if (!m) {
        renderFallback(container, url);
        return;
      }
      const apiUrl = 'https://neodb.social/api/' + m[1] + '/' + m[2];
      const cacheKey = 'chiri-neodb-' + m[1] + '-' + m[2];
      const cached = readCache(cacheKey, ttl);
      if (cached) {
        renderCard(container, cached, url);
        return;
      }
      fetch(apiUrl, { mode: 'cors', headers: { Accept: 'application/json' } })
        .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
        .then(function (json) {
          const data = (json && json.data && typeof json.data === 'object') ? json.data : json;
          if (!data || typeof data !== 'object') throw new Error('Bad JSON');
          writeCache(cacheKey, data);
          renderCard(container, data, url);
        })
        .catch(function () {
          renderFallback(container, url);
        });
    });
  }

  /* 9. KaTeX Math Rendering (<x-equation> emitted by md4c MD_FLAG_LATEXMATHSPANS) */
  function initKaTeX() {
    const eqs = document.querySelectorAll('x-equation');
    if (!eqs.length || typeof window.katex === 'undefined') return;
    eqs.forEach(function (el) {
      if (el.dataset.katexDone) return;
      el.dataset.katexDone = '1';
      const displayMode = el.getAttribute('type') === 'display';
      const tex = (el.textContent || '').trim();
      try {
        window.katex.render(tex, el, {
          displayMode: displayMode,
          throwOnError: false,
          strict: false
        });
      } catch (_) {}
    });
  }

  /* 10. Chiri Interactive Web Components (zero-build MDX alternative) */
  function registerChiriComponents() {
    if (!('customElements' in window)) return;

    if (!customElements.get('chiri-callout')) {
      customElements.define('chiri-callout', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const icon = this.getAttribute('icon') || '✦';
          const title = this.getAttribute('title') || '';
          const framed = this.hasAttribute('framed');

          const box = document.createElement('div');
          box.className = 'chiri-callout';

          const iconEl = document.createElement('span');
          iconEl.className = 'chiri-callout-icon';
          iconEl.setAttribute('aria-hidden', 'true');
          iconEl.textContent = icon;
          box.appendChild(iconEl);

          const body = document.createElement('div');
          body.className = 'chiri-callout-body';
          if (title) {
            const t = document.createElement('div');
            t.className = 'chiri-callout-title';
            t.textContent = title;
            body.appendChild(t);
          }
          const content = document.createElement('div');
          while (this.firstChild) {
            content.appendChild(this.firstChild);
          }
          body.appendChild(content);
          box.appendChild(body);

          if (framed) {
            const frame = document.createElement('div');
            frame.className = 'chiri-frame';
            frame.appendChild(box);
            this.appendChild(frame);
          } else {
            this.appendChild(box);
          }
        }
      });
    }

    if (!customElements.get('chiri-counter')) {
      customElements.define('chiri-counter', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const label = this.getAttribute('label') || (isZh ? '点击计数' : 'Click me');
          let count = parseInt(this.getAttribute('initial') || '0', 10) || 0;

          const frame = document.createElement('div');
          frame.className = 'chiri-frame';

          const btn = document.createElement('button');
          btn.type = 'button';
          btn.className = 'chiri-counter-btn';
          const update = function () { btn.textContent = label + ' (' + count + ')'; };
          update();
          btn.addEventListener('click', function () {
            count++;
            update();
          });

          frame.appendChild(btn);
          this.textContent = '';
          this.appendChild(frame);
        }
      });
    }

    if (!customElements.get('chiri-tag')) {
      customElements.define('chiri-tag', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const placeholder = this.getAttribute('placeholder') || (isZh ? '输入标签名' : 'Tag Name');
          const initial = (this.getAttribute('initial') || '').split(',').map(function (s) { return s.trim(); }).filter(Boolean);

          const frame = document.createElement('div');
          frame.className = 'chiri-frame';
          const stage = document.createElement('div');
          stage.className = 'chiri-tag-stage';

          const addBtn = document.createElement('button');
          addBtn.type = 'button';
          addBtn.className = 'chiri-tag-add';
          addBtn.setAttribute('aria-label', isZh ? '添加标签' : 'Add tag');
          addBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="15" height="15" fill="currentColor"><path d="M7.75 2a.75.75 0 0 1 .75.75V7h4.25a.75.75 0 0 1 0 1.5H8.5v4.25a.75.75 0 0 1-1.5 0V8.5H2.75a.75.75 0 0 1 0-1.5H7V2.75A.75.75 0 0 1 7.75 2Z"></path></svg>';

          const inputWrap = document.createElement('div');
          inputWrap.className = 'chiri-tag-input-wrap';
          const input = document.createElement('input');
          input.type = 'text';
          input.className = 'chiri-tag-input';
          input.placeholder = placeholder;

          const confirmBtn = document.createElement('button');
          confirmBtn.type = 'button';
          confirmBtn.className = 'chiri-tag-icon-btn';
          confirmBtn.setAttribute('aria-label', isZh ? '确认' : 'Confirm');
          confirmBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor"><path d="M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z"></path></svg>';

          const cancelBtn = document.createElement('button');
          cancelBtn.type = 'button';
          cancelBtn.className = 'chiri-tag-icon-btn';
          cancelBtn.setAttribute('aria-label', isZh ? '取消' : 'Cancel');
          cancelBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor"><path d="M3.72 3.72a.75.75 0 0 1 1.06 0L8 6.94l3.22-3.22a.749.749 0 0 1 1.275.326.749.749 0 0 1-.215.734L9.06 8l3.22 3.22a.749.749 0 0 1-.326 1.275.749.749 0 0 1-.734-.215L8 9.06l-3.22 3.22a.751.751 0 0 1-1.042-.018.751.751 0 0 1-.018-1.042L6.94 8 3.72 4.78a.75.75 0 0 1 0-1.06Z"></path></svg>';

          inputWrap.appendChild(input);
          inputWrap.appendChild(confirmBtn);
          inputWrap.appendChild(cancelBtn);

          function addPill(text) {
            const val = text.trim();
            if (!val) return;
            const pill = document.createElement('span');
            pill.className = 'chiri-tag-pill';
            const labelEl = document.createElement('span');
            labelEl.textContent = val;
            const delBtn = document.createElement('button');
            delBtn.type = 'button';
            delBtn.className = 'chiri-tag-icon-btn';
            delBtn.setAttribute('aria-label', (isZh ? '移除 ' : 'Remove ') + val);
            delBtn.innerHTML = cancelBtn.innerHTML;
            delBtn.addEventListener('click', function () { pill.remove(); });
            pill.appendChild(labelEl);
            pill.appendChild(delBtn);
            stage.insertBefore(pill, addBtn);
          }

          function closeInput() {
            input.value = '';
            inputWrap.classList.remove('active');
            addBtn.style.display = '';
          }

          function commitInput() {
            if (input.value.trim()) addPill(input.value);
            closeInput();
          }

          addBtn.addEventListener('click', function () {
            addBtn.style.display = 'none';
            inputWrap.classList.add('active');
            input.focus();
          });
          confirmBtn.addEventListener('click', commitInput);
          cancelBtn.addEventListener('click', closeInput);
          input.addEventListener('keydown', function (e) {
            if (e.key === 'Enter') { e.preventDefault(); commitInput(); }
            if (e.key === 'Escape') { e.preventDefault(); closeInput(); }
          });

          stage.appendChild(addBtn);
          stage.appendChild(inputWrap);
          initial.forEach(addPill);

          frame.appendChild(stage);
          this.textContent = '';
          this.appendChild(frame);
        }
      });
    }
  }

  document.addEventListener('DOMContentLoaded', function () {
    const cfg = getConfig();
    registerChiriComponents();
    initThemeToggle();
    initGradientMask();
    initBackToTop();
    initBackButton(cfg);
    initToc(cfg);
    initCodeHighlight();
    initCopyCode(cfg);
    initImageViewer(cfg);
    initGitHubCards();
    initXCards();
    initNeoDBCards();
    initKaTeX();
  });
})();
