/* Chiri on-demand footnotes hover popover & jump highlight */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el;

  window.Chiri.register('footnotes', (ctx) => {
    const signal = ctx.signal;
    const refs = Array.from(document.querySelectorAll('.prose a[data-footnote-ref]'));
    const backs = Array.from(document.querySelectorAll('.prose a[data-footnote-backref]'));
    if (!refs.length && !backs.length) return;

    function jumpToId(id) {
      const target = document.getElementById(id);
      if (!target) return;
      const reduced = window.matchMedia?.('(prefers-reduced-motion: reduce)').matches;
      window.scrollTo({ top: Math.max(0, target.getBoundingClientRect().top + window.scrollY - 96), behavior: reduced ? 'auto' : 'smooth' });
      target.classList.remove('footnote-highlight');
      void target.offsetWidth;
      target.classList.add('footnote-highlight');
      history.replaceState(history.state, '', '#' + id);
    }

    let popover = null, hideTimer = 0;
    const scheduleHide = () => {
      clearTimeout(hideTimer);
      hideTimer = setTimeout(() => popover?.classList.remove('visible'), 140);
    };

    function ensurePopover() {
      if (popover) return popover;
      popover = el('div', 'chiri-footnote-popover');
      popover.setAttribute('role', 'tooltip');
      popover.addEventListener('pointerenter', () => clearTimeout(hideTimer), { signal });
      popover.addEventListener('pointerleave', scheduleHide, { signal });
      document.body.appendChild(popover);
      ctx.addCleanup(() => { clearTimeout(hideTimer); popover?.remove(); popover = null; });
      return popover;
    }

    function showPopover(anchor, fnNum) {
      const li = document.getElementById('fn-' + fnNum);
      if (!li) return;
      clearTimeout(hideTimer);
      const pop = ensurePopover(), clone = li.cloneNode(true);
      clone.querySelectorAll('.footnote-backref').forEach((b) => b.remove());
      pop.replaceChildren(...clone.childNodes);
      pop.style.left = '-9999px'; pop.style.top = '0px';
      pop.classList.add('visible');

      const rect = anchor.getBoundingClientRect(), popRect = pop.getBoundingClientRect(), pad = 12;
      const left = Math.max(pad, Math.min(window.innerWidth - popRect.width - pad, rect.left + rect.width / 2 - popRect.width / 2));
      const top = (rect.top - popRect.height - 10) < pad ? rect.bottom + 10 : rect.top - popRect.height - 10;
      pop.style.left = Math.round(left) + 'px';
      pop.style.top = Math.round(top) + 'px';
    }

    refs.forEach((a) => {
      const fnNum = a.getAttribute('data-footnote-ref');
      a.addEventListener('pointerenter', (e) => { if (e.pointerType !== 'touch') showPopover(a, fnNum); }, { signal });
      a.addEventListener('pointerleave', scheduleHide, { signal });
      a.addEventListener('focus', () => showPopover(a, fnNum), { signal });
      a.addEventListener('blur', scheduleHide, { signal });
      a.addEventListener('click', (e) => { e.preventDefault(); popover?.classList.remove('visible'); jumpToId('fn-' + fnNum); }, { signal });
    });

    backs.forEach((a) => a.addEventListener('click', (e) => {
      const href = a.getAttribute('href') || '';
      if (href.startsWith('#')) { e.preventDefault(); jumpToId(href.slice(1)); }
    }, { signal }));

    window.addEventListener('scroll', () => popover?.classList.remove('visible'), { passive: true, signal });
  });
})();
