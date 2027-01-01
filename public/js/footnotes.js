/* Chiri on-demand footnotes hover popover & jump highlight */
(function () {
  'use strict';
  if (!window.Chiri) return;

  window.Chiri.register('footnotes', function (ctx) {
    const signal = ctx.signal;
    const refs = Array.from(document.querySelectorAll('.prose a[data-footnote-ref]'));
    const backs = Array.from(document.querySelectorAll('.prose a[data-footnote-backref]'));
    if (!refs.length && !backs.length) return;

    function pulseHighlight(el) {
      if (!el) return;
      el.classList.remove('footnote-highlight');
      void el.offsetWidth;
      el.classList.add('footnote-highlight');
    }

    function jumpToId(id) {
      const target = document.getElementById(id);
      if (!target) return;
      const prefersReduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
      const top = target.getBoundingClientRect().top + window.scrollY - 96;
      window.scrollTo({ top: Math.max(0, top), behavior: prefersReduced ? 'auto' : 'smooth' });
      pulseHighlight(target);
      history.replaceState(history.state, '', '#' + id);
    }

    let popover = null;
    let hideTimer = 0;

    function ensurePopover() {
      if (popover) return popover;
      popover = document.createElement('div');
      popover.className = 'chiri-footnote-popover';
      popover.setAttribute('role', 'tooltip');
      popover.addEventListener('pointerenter', function () { clearTimeout(hideTimer); }, { signal: signal });
      popover.addEventListener('pointerleave', scheduleHide, { signal: signal });
      document.body.appendChild(popover);
      ctx.addCleanup(function () {
        clearTimeout(hideTimer);
        if (popover) { popover.remove(); popover = null; }
      });
      return popover;
    }

    function scheduleHide() {
      clearTimeout(hideTimer);
      hideTimer = setTimeout(function () {
        if (popover) popover.classList.remove('visible');
      }, 140);
    }

    function showPopover(anchor, fnNum) {
      const li = document.getElementById('fn-' + fnNum);
      if (!li) return;
      clearTimeout(hideTimer);
      const pop = ensurePopover();
      const clone = li.cloneNode(true);
      clone.querySelectorAll('.footnote-backref').forEach(function (b) { b.remove(); });
      pop.replaceChildren();
      while (clone.firstChild) pop.appendChild(clone.firstChild);
      pop.style.left = '-9999px';
      pop.style.top = '0px';
      pop.classList.add('visible');

      const rect = anchor.getBoundingClientRect();
      const popRect = pop.getBoundingClientRect();
      const pad = 12;
      let left = rect.left + rect.width / 2 - popRect.width / 2;
      left = Math.max(pad, Math.min(window.innerWidth - popRect.width - pad, left));
      let top = rect.top - popRect.height - 10;
      if (top < pad) top = rect.bottom + 10;
      pop.style.left = Math.round(left) + 'px';
      pop.style.top = Math.round(top) + 'px';
    }

    refs.forEach(function (a) {
      const fnNum = a.getAttribute('data-footnote-ref');
      a.addEventListener('pointerenter', function (e) {
        if (e.pointerType === 'touch') return;
        showPopover(a, fnNum);
      }, { signal: signal });
      a.addEventListener('pointerleave', scheduleHide, { signal: signal });
      a.addEventListener('focus', function () { showPopover(a, fnNum); }, { signal: signal });
      a.addEventListener('blur', scheduleHide, { signal: signal });
      a.addEventListener('click', function (e) {
        e.preventDefault();
        if (popover) popover.classList.remove('visible');
        jumpToId('fn-' + fnNum);
      }, { signal: signal });
    });

    backs.forEach(function (a) {
      a.addEventListener('click', function (e) {
        const href = a.getAttribute('href') || '';
        if (href.startsWith('#')) {
          e.preventDefault();
          jumpToId(href.slice(1));
        }
      }, { signal: signal });
    });

    window.addEventListener('scroll', function () {
      if (popover && popover.classList.contains('visible')) {
        popover.classList.remove('visible');
      }
    }, { passive: true, signal: signal });
  });
})();
