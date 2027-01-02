/* Chiri on-demand image lightbox viewer (zoom, pan, 2-finger pinch, fullscreen) */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el;

  const svg = (paths) => `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${paths}</svg>`;
  const ICON_ZOOM_IN = svg('<circle cx="11" cy="11" r="7"/><line x1="20" y1="20" x2="16.05" y2="16.05"/><line x1="11" y1="8" x2="11" y2="14"/><line x1="8" y1="11" x2="14" y2="11"/>');
  const ICON_ZOOM_OUT = svg('<circle cx="11" cy="11" r="7"/><line x1="20" y1="20" x2="16.05" y2="16.05"/><line x1="8" y1="11" x2="14" y2="11"/>');
  const ICON_FS_ENTER = svg('<polyline points="4 9 4 4 9 4"/><polyline points="15 4 20 4 20 9"/><polyline points="20 15 20 20 15 20"/><polyline points="9 20 4 20 4 15"/>');
  const ICON_FS_EXIT = svg('<polyline points="9 4 9 9 4 9"/><polyline points="20 9 15 9 15 4"/><polyline points="15 20 15 15 20 15"/><polyline points="4 15 9 15 9 20"/>');
  const ICON_CLOSE = svg('<line x1="18" y1="6" x2="6" y2="18"/><line x1="6" y1="6" x2="18" y2="18"/>');

  window.Chiri.register('lightbox', (ctx) => {
    const content = ctx.cfg.imageViewer && document.querySelector('.prose');
    if (!content?.querySelector('img[data-preview="true"]')) return;

    const signal = ctx.signal, isZh = (document.body.dataset.lang || 'zh') === 'zh';
    const L = {
      dialog: isZh ? '图片预览' : 'Image preview', zoomIn: isZh ? '放大' : 'Zoom in', zoomOut: isZh ? '缩小' : 'Zoom out',
      fullscreen: isZh ? '全屏' : 'Fullscreen', exitFullscreen: isZh ? '退出全屏' : 'Exit fullscreen', close: isZh ? '关闭' : 'Close'
    };

    const viewer = el('div', 'image-viewer');
    viewer.id = 'image-viewer'; viewer.hidden = true;
    viewer.setAttribute('role', 'dialog'); viewer.setAttribute('aria-modal', 'true'); viewer.setAttribute('aria-label', L.dialog);

    const mkBtn = (label, icon) => {
      const b = el('button', 'image-viewer-btn');
      b.type = 'button'; b.setAttribute('aria-label', label); b.title = label; b.innerHTML = icon;
      return b;
    };
    const toolbar = el('div', 'image-viewer-toolbar');
    const zoomBtn = mkBtn(L.zoomIn, ICON_ZOOM_IN), fsBtn = mkBtn(L.fullscreen, ICON_FS_ENTER), closeBtn = mkBtn(L.close, ICON_CLOSE);
    const canFs = Boolean(viewer.requestFullscreen || viewer.webkitRequestFullscreen);
    if (!canFs) fsBtn.hidden = true;
    toolbar.append(zoomBtn, fsBtn, closeBtn);

    const stage = el('div', 'image-viewer-stage');
    const viewerImg = el('img', 'image-viewer-img');
    viewerImg.draggable = false; viewerImg.referrerPolicy = 'strict-origin-when-cross-origin';
    stage.appendChild(viewerImg);

    const badge = el('div', 'image-viewer-zoom-badge');
    badge.setAttribute('aria-live', 'polite');
    viewer.append(toolbar, stage, badge);
    document.body.appendChild(viewer);

    const MIN_SCALE = 1, TOGGLE_SCALE = 2.2, pointers = new Map();
    let scale = 1, tx = 0, ty = 0, badgeTimer = 0, lastClickZoomInAt = 0, lastFsExitAt = 0, lastZoomedState = null;
    let dragging = false, dragStartX = 0, dragStartY = 0, dragOriginTx = 0, dragOriginTy = 0;
    let downX = 0, downY = 0, downOnImage = false, moved = false, hadPinch = false;
    let pinchStartDist = 0, pinchStartScale = 1, pinchStartTx = 0, pinchStartTy = 0, pinchStartMidX = 0, pinchStartMidY = 0;

    const getFsEl = () => document.fullscreenElement || document.webkitFullscreenElement || null;
    const getMaxScale = () => (viewerImg.naturalWidth > 0 && viewerImg.offsetWidth > 0)
      ? Math.max(5, Math.min(8, viewerImg.naturalWidth / viewerImg.offsetWidth * 1.5)) : 5;

    function clampState(ns, nx, ny) {
      const s = Math.min(getMaxScale(), Math.max(MIN_SCALE, ns));
      if (s <= 1.005) return { scale: 1, tx: 0, ty: 0 };
      const maxTx = Math.max(0, (viewerImg.offsetWidth * s - (stage.clientWidth || window.innerWidth)) / 2);
      const maxTy = Math.max(0, (viewerImg.offsetHeight * s - (stage.clientHeight || window.innerHeight)) / 2);
      return { scale: s, tx: Math.max(-maxTx, Math.min(maxTx, nx)), ty: Math.max(-maxTy, Math.min(maxTy, ny)) };
    }

    function updateZoomBtn() {
      const zoomed = scale > 1.02;
      if (zoomed === lastZoomedState) return;
      lastZoomedState = zoomed;
      viewer.classList.toggle('is-zoomed', zoomed);
      zoomBtn.innerHTML = zoomed ? ICON_ZOOM_OUT : ICON_ZOOM_IN;
      const lbl = zoomed ? L.zoomOut : L.zoomIn;
      zoomBtn.setAttribute('aria-label', lbl); zoomBtn.title = lbl;
    }

    function updateFsBtn() {
      const isFs = getFsEl() === viewer;
      viewer.classList.toggle('is-fullscreen', isFs);
      fsBtn.innerHTML = isFs ? ICON_FS_EXIT : ICON_FS_ENTER;
      const lbl = isFs ? L.exitFullscreen : L.fullscreen;
      fsBtn.setAttribute('aria-label', lbl); fsBtn.title = lbl; fsBtn.setAttribute('aria-pressed', isFs ? 'true' : 'false');
    }

    function applyTransform(animate) {
      viewer.classList.toggle('is-interacting', !animate);
      viewerImg.style.transform = `translate3d(${tx.toFixed(2)}px, ${ty.toFixed(2)}px, 0) scale(${scale.toFixed(4)})`;
      updateZoomBtn();
    }

    function setTransform(ns, nx, ny, animate, announce) {
      const c = clampState(ns, nx, ny);
      const changed = Math.abs(c.scale - scale) > 0.001 || Math.abs(c.tx - tx) > 0.1 || Math.abs(c.ty - ty) > 0.1;
      scale = c.scale; tx = c.tx; ty = c.ty;
      applyTransform(animate);
      if (announce && changed) {
        badge.textContent = Math.round(scale * 100) + '%';
        badge.classList.add('visible');
        clearTimeout(badgeTimer);
        badgeTimer = setTimeout(() => badge.classList.remove('visible'), 900);
      }
    }

    function zoomAtPoint(ns, cx, cy, animate, announce) {
      const r = stage.getBoundingClientRect();
      const mx = cx - (r.left + r.width / 2), my = cy - (r.top + r.height / 2);
      const cs = Math.min(getMaxScale(), Math.max(MIN_SCALE, ns));
      if (cs <= 1.005) { setTransform(1, 0, 0, animate, announce); return; }
      const ratio = cs / scale;
      setTransform(cs, mx - (mx - tx) * ratio, my - (my - ty) * ratio, animate, announce);
    }

    function toggleZoom(cx, cy) {
      if (scale > 1.02) { setTransform(1, 0, 0, true, true); return; }
      const r = stage.getBoundingClientRect();
      zoomAtPoint(Math.min(TOGGLE_SCALE, getMaxScale()), typeof cx === 'number' ? cx : r.left + r.width / 2, typeof cy === 'number' ? cy : r.top + r.height / 2, true, true);
    }

    function toggleFs() {
      if (!canFs) return;
      const inFs = Boolean(getFsEl());
      const fn = inFs ? (document.exitFullscreen || document.webkitExitFullscreen) : (viewer.requestFullscreen || viewer.webkitRequestFullscreen);
      try { fn?.call(inFs ? document : viewer)?.catch?.(() => {}); } catch (_) {}
    }

    function show(src, alt) {
      viewer.hidden = false;
      scale = 1; tx = ty = 0; dragging = hadPinch = false; pointers.clear(); clearTimeout(badgeTimer);
      badge.classList.remove('visible'); viewer.classList.remove('is-dragging', 'is-zoomed', 'is-interacting');
      updateZoomBtn();
      viewerImg.src = src; viewerImg.alt = alt || '';
      viewerImg.style.transform = 'translate3d(0px, 0px, 0) scale(0.96)';
      void viewer.offsetWidth;
      viewer.classList.add('active'); document.body.classList.add('image-viewer-open');
      viewerImg.style.transform = 'translate3d(0px, 0px, 0) scale(1)';
    }

    function hide() {
      if (!viewer.classList.contains('active')) return;
      if (getFsEl() === viewer) { try { (document.exitFullscreen || document.webkitExitFullscreen)?.call(document)?.catch?.(() => {}); } catch (_) {} }
      viewer.classList.remove('active', 'is-dragging', 'is-interacting');
      document.body.classList.remove('image-viewer-open');
      clearTimeout(badgeTimer); badge.classList.remove('visible'); pointers.clear(); dragging = false;
    }

    viewerImg.addEventListener('load', () => { if (viewer.classList.contains('active') && scale > 1.005) setTransform(scale, tx, ty, false, false); });
    viewerImg.addEventListener('dragstart', (e) => e.preventDefault());
    zoomBtn.addEventListener('click', (e) => { e.stopPropagation(); toggleZoom(); });
    fsBtn.addEventListener('click', (e) => { e.stopPropagation(); toggleFs(); });
    closeBtn.addEventListener('click', (e) => { e.stopPropagation(); hide(); });

    viewer.addEventListener('wheel', (e) => {
      if (!viewer.classList.contains('active')) return;
      e.preventDefault();
      let dy = e.deltaY * (e.deltaMode === 1 ? 32 : (e.deltaMode === 2 ? 400 : 1));
      dy = Math.max(-300, Math.min(300, dy));
      zoomAtPoint(scale * Math.exp(-dy * (e.ctrlKey ? 0.01 : 0.0022)), e.clientX, e.clientY, false, true);
    }, { passive: false });

    stage.addEventListener('pointerdown', (e) => {
      if (!viewer.classList.contains('active') || (e.pointerType === 'mouse' && e.button !== 0)) return;
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      if (pointers.size === 1) {
        downX = e.clientX; downY = e.clientY; downOnImage = e.target === viewerImg; moved = hadPinch = false;
        if (scale > 1.02 && downOnImage) {
          dragging = true; dragStartX = e.clientX; dragStartY = e.clientY; dragOriginTx = tx; dragOriginTy = ty;
          viewer.classList.add('is-dragging', 'is-interacting');
          try { stage.setPointerCapture(e.pointerId); } catch (_) {}
        }
      } else if (pointers.size === 2) {
        dragging = false; hadPinch = moved = true; viewer.classList.remove('is-dragging');
        const [a, b] = Array.from(pointers.values());
        pinchStartDist = Math.hypot(b.x - a.x, b.y - a.y) || 1;
        pinchStartScale = scale; pinchStartTx = tx; pinchStartTy = ty;
        pinchStartMidX = (a.x + b.x) / 2; pinchStartMidY = (a.y + b.y) / 2;
      }
    });

    stage.addEventListener('pointermove', (e) => {
      if (!pointers.has(e.pointerId)) return;
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      if (pointers.size === 2) {
        const [a, b] = Array.from(pointers.values());
        const r = stage.getBoundingClientRect(), cx = r.left + r.width / 2, cy = r.top + r.height / 2;
        const nextScale = Math.min(getMaxScale(), Math.max(MIN_SCALE, pinchStartScale * (Math.hypot(b.x - a.x, b.y - a.y) / pinchStartDist)));
        const ratio = nextScale / pinchStartScale;
        setTransform(nextScale, ((a.x + b.x) / 2 - cx) - ((pinchStartMidX - cx) - pinchStartTx) * ratio, ((a.y + b.y) / 2 - cy) - ((pinchStartMidY - cy) - pinchStartTy) * ratio, false, true);
        return;
      }
      if (Math.hypot(e.clientX - downX, e.clientY - downY) > 4) moved = true;
      if (dragging && pointers.size === 1) setTransform(scale, dragOriginTx + (e.clientX - dragStartX), dragOriginTy + (e.clientY - dragStartY), false, false);
    });

    const onPointerEnd = (e) => {
      if (!pointers.has(e.pointerId)) return;
      pointers.delete(e.pointerId);
      if (dragging) {
        dragging = false; viewer.classList.remove('is-dragging');
        try { if (stage.hasPointerCapture(e.pointerId)) stage.releasePointerCapture(e.pointerId); } catch (_) {}
      }
      if (pointers.size === 1 && scale > 1.02) {
        const rem = pointers.values().next().value;
        dragging = true; dragStartX = rem.x; dragStartY = rem.y; dragOriginTx = tx; dragOriginTy = ty;
        return;
      }
      if (pointers.size === 0 && e.type === 'pointerup' && !moved && !hadPinch) {
        if (downOnImage) { if (scale <= 1.02) { lastClickZoomInAt = Date.now(); toggleZoom(e.clientX, e.clientY); } }
        else hide();
      }
    };
    stage.addEventListener('pointerup', onPointerEnd);
    stage.addEventListener('pointercancel', onPointerEnd);
    viewerImg.addEventListener('dblclick', (e) => { e.preventDefault(); e.stopPropagation(); if (Date.now() - lastClickZoomInAt >= 350) toggleZoom(e.clientX, e.clientY); });

    const onFsChange = () => {
      if (getFsEl() !== viewer) lastFsExitAt = Date.now();
      updateFsBtn();
      if (viewer.classList.contains('active')) requestAnimationFrame(() => setTransform(scale, tx, ty, false, false));
    };
    document.addEventListener('fullscreenchange', onFsChange, { signal });
    document.addEventListener('webkitfullscreenchange', onFsChange, { signal });
    window.addEventListener('resize', () => { if (viewer.classList.contains('active')) setTransform(scale, tx, ty, false, false); }, { passive: true, signal });

    const warmCss = () => {
      const cssSrc = document.body.dataset.cssLightbox;
      return cssSrc && window.Chiri.loadStylePersist ? window.Chiri.loadStylePersist(cssSrc, 'lightbox') : Promise.resolve();
    };
    window.Chiri.onIdle?.(warmCss, signal);
    const warmOnIntent = (e) => {
      if (e.target?.tagName === 'IMG' && e.target.dataset.preview === 'true') warmCss();
    };
    content.addEventListener('pointerenter', warmOnIntent, { capture: true, signal });
    content.addEventListener('touchstart', warmOnIntent, { passive: true, signal });

    content.addEventListener('click', (e) => {
      if (e.target?.tagName !== 'IMG' || e.target.dataset.preview !== 'true') return;
      e.preventDefault();
      const src = e.target.currentSrc || e.target.src, alt = e.target.alt;
      if (!document.body.dataset.cssLightbox || window.Chiri.isStyleReady?.('lightbox')) show(src, alt);
      else warmCss().then(() => show(src, alt));
    }, { signal });

    document.addEventListener('keydown', (e) => {
      if (!viewer.classList.contains('active')) return;
      const r = stage.getBoundingClientRect(), cx = r.left + r.width / 2, cy = r.top + r.height / 2;
      if (e.key === 'Escape') { if (!getFsEl() && Date.now() - lastFsExitAt >= 180) { e.preventDefault(); hide(); } }
      else if (e.key === '+' || e.key === '=') { e.preventDefault(); zoomAtPoint(scale * 1.35, cx, cy, true, true); }
      else if (e.key === '-' || e.key === '_') { e.preventDefault(); zoomAtPoint(scale / 1.35, cx, cy, true, true); }
      else if (e.key === '0') { e.preventDefault(); setTransform(1, 0, 0, true, true); }
      else if ((e.key === 'f' || e.key === 'F') && !e.ctrlKey && !e.metaKey && !e.altKey) { e.preventDefault(); toggleFs(); }
    }, { signal });

    ctx.addCleanup(() => { hide(); viewer.remove(); });
  });
})();
