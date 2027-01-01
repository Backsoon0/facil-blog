/* Chiri on-demand image lightbox viewer (zoom, pan, 2-finger pinch, fullscreen)
 * (<figure><figcaption>, loading="lazy", and data-preview are pre-rendered in C) */
(function () {
  'use strict';
  if (!window.Chiri) return;

  const ICON_ZOOM_IN =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<circle cx="11" cy="11" r="7"></circle><line x1="20" y1="20" x2="16.05" y2="16.05"></line>' +
    '<line x1="11" y1="8" x2="11" y2="14"></line><line x1="8" y1="11" x2="14" y2="11"></line></svg>';

  const ICON_ZOOM_OUT =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<circle cx="11" cy="11" r="7"></circle><line x1="20" y1="20" x2="16.05" y2="16.05"></line>' +
    '<line x1="8" y1="11" x2="14" y2="11"></line></svg>';

  const ICON_FS_ENTER =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<polyline points="4 9 4 4 9 4"></polyline><polyline points="15 4 20 4 20 9"></polyline>' +
    '<polyline points="20 15 20 20 15 20"></polyline><polyline points="9 20 4 20 4 15"></polyline></svg>';

  const ICON_FS_EXIT =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<polyline points="9 4 9 9 4 9"></polyline><polyline points="20 9 15 9 15 4"></polyline>' +
    '<polyline points="15 20 15 15 20 15"></polyline><polyline points="4 15 9 15 9 20"></polyline></svg>';

  const ICON_CLOSE =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<line x1="18" y1="6" x2="6" y2="18"></line><line x1="6" y1="6" x2="18" y2="18"></line></svg>';

  window.Chiri.register('lightbox', function (ctx) {
    if (!ctx.cfg.imageViewer) return;
    const content = document.querySelector('.prose');
    if (!content || !content.querySelector('img[data-preview="true"]')) return;

    const signal = ctx.signal;
    const isZh = (document.body.dataset.lang || 'zh') === 'zh';
    const labels = {
      dialog: isZh ? '图片预览' : 'Image preview',
      zoomIn: isZh ? '放大' : 'Zoom in',
      zoomOut: isZh ? '缩小' : 'Zoom out',
      fullscreen: isZh ? '全屏' : 'Fullscreen',
      exitFullscreen: isZh ? '退出全屏' : 'Exit fullscreen',
      close: isZh ? '关闭' : 'Close'
    };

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
    viewerImg.referrerPolicy = 'strict-origin-when-cross-origin';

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
      return (natW > 0 && dispW > 0) ? Math.max(5, Math.min(8, natW / dispW * 1.5)) : 5;
    }

    function clampState(nextScale, nextTx, nextTy) {
      const s = Math.min(getMaxScale(), Math.max(MIN_SCALE, nextScale));
      if (s <= 1.005) return { scale: 1, tx: 0, ty: 0 };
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
      badgeTimer = setTimeout(function () { badge.classList.remove('visible'); }, 900);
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
        Math.abs(clamped.tx - tx) > 0.1 || Math.abs(clamped.ty - ty) > 0.1;
      scale = clamped.scale;
      tx = clamped.tx;
      ty = clamped.ty;
      applyTransform(animate);
      if (announce && changed) showZoomBadge();
    }

    function zoomAtPoint(nextScale, clientX, clientY, animate, announce) {
      const rect = stage.getBoundingClientRect();
      const mx = clientX - (rect.left + rect.width / 2);
      const my = clientY - (rect.top + rect.height / 2);
      const clampedS = Math.min(getMaxScale(), Math.max(MIN_SCALE, nextScale));
      if (clampedS <= 1.005) {
        setTransform(1, 0, 0, animate, announce);
        return;
      }
      const ratio = clampedS / scale;
      setTransform(clampedS, mx - (mx - tx) * ratio, my - (my - ty) * ratio, animate, announce);
    }

    function toggleZoom(clientX, clientY) {
      if (scale > 1.02) {
        setTransform(1, 0, 0, true, true);
      } else {
        const rect = stage.getBoundingClientRect();
        const x = typeof clientX === 'number' ? clientX : rect.left + rect.width / 2;
        const y = typeof clientY === 'number' ? clientY : rect.top + rect.height / 2;
        zoomAtPoint(Math.min(TOGGLE_SCALE, getMaxScale()), x, y, true, true);
      }
    }

    function toggleFullscreen() {
      if (!canFullscreen) return;
      const fn = getFullscreenEl()
        ? (document.exitFullscreen || document.webkitExitFullscreen)
        : (viewer.requestFullscreen || viewer.webkitRequestFullscreen);
      const target = getFullscreenEl() ? document : viewer;
      if (fn) {
        try {
          const p = fn.call(target);
          if (p && typeof p.catch === 'function') p.catch(function () {});
        } catch (_) {}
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
    viewerImg.addEventListener('dragstart', function (e) { e.preventDefault(); });

    zoomBtn.addEventListener('click', function (e) { e.stopPropagation(); toggleZoom(); });
    fsBtn.addEventListener('click', function (e) { e.stopPropagation(); toggleFullscreen(); });
    closeBtn.addEventListener('click', function (e) { e.stopPropagation(); hide(); });

    viewer.addEventListener('wheel', function (e) {
      if (!viewer.classList.contains('active')) return;
      e.preventDefault();
      let dy = e.deltaY;
      if (e.deltaMode === 1) dy *= 32;
      else if (e.deltaMode === 2) dy *= 400;
      const clampedDy = Math.max(-300, Math.min(300, dy));
      zoomAtPoint(scale * Math.exp(-clampedDy * (e.ctrlKey ? 0.01 : 0.0022)), e.clientX, e.clientY, false, true);
    }, { passive: false });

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
        setTransform(
          nextScale,
          (midX - cx) - ((pinchStartMidX - cx) - pinchStartTx) * ratio,
          (midY - cy) - ((pinchStartMidY - cy) - pinchStartTy) * ratio,
          false,
          true
        );
        return;
      }

      if (Math.hypot(e.clientX - downX, e.clientY - downY) > 4) moved = true;
      if (dragging && pointers.size === 1) {
        setTransform(scale, dragOriginTx + (e.clientX - dragStartX), dragOriginTy + (e.clientY - dragStartY), false, false);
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

    function onFsChange() {
      if (getFullscreenEl() !== viewer) lastFsExitAt = Date.now();
      updateFullscreenButton();
      if (viewer.classList.contains('active')) {
        requestAnimationFrame(function () { setTransform(scale, tx, ty, false, false); });
      }
    }

    document.addEventListener('fullscreenchange', onFsChange, { signal: signal });
    document.addEventListener('webkitfullscreenchange', onFsChange, { signal: signal });

    window.addEventListener('resize', function () {
      if (viewer.classList.contains('active')) setTransform(scale, tx, ty, false, false);
    }, { passive: true, signal: signal });

    content.addEventListener('click', function (e) {
      if (e.target && e.target.tagName === 'IMG' && e.target.dataset.preview === 'true') {
        e.preventDefault();
        show(e.target.src, e.target.alt);
      }
    }, { signal: signal });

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
    }, { signal: signal });

    ctx.addCleanup(function () {
      hide();
      viewer.remove();
    });
  });
})();
