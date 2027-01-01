/* Chiri lazy-loaded instant search modal (<chiri-search>)
 * Loaded only on first search button click or Ctrl+K / '/' shortcut (0 B initial load) */
(function () {
  'use strict';
  if (!window.Chiri) return;

  const searchCache = { zh: null, en: null };
  window.Chiri.onClearCache(function () {
    searchCache.zh = null;
    searchCache.en = null;
  });

  if ('customElements' in window && !customElements.get('chiri-search')) {
    customElements.define('chiri-search', class extends HTMLElement {
      connectedCallback() {
        if (this.dataset.init) return;
        this.dataset.init = '1';

        const self = this;
        const backdrop = document.createElement('div');
        backdrop.className = 'chiri-search-backdrop';
        backdrop.setAttribute('aria-hidden', 'true');

        const dialog = document.createElement('div');
        dialog.className = 'chiri-search-dialog';
        dialog.setAttribute('role', 'dialog');
        dialog.setAttribute('aria-modal', 'true');

        const header = document.createElement('div');
        header.className = 'chiri-search-header';

        const iconWrap = document.createElement('span');
        iconWrap.className = 'chiri-search-icon';
        iconWrap.setAttribute('aria-hidden', 'true');
        iconWrap.innerHTML =
          '<svg width="16" height="16" viewBox="0 0 16 16" fill="none" xmlns="http://www.w3.org/2000/svg">' +
          '<circle cx="7" cy="7" r="4.75" stroke="currentColor" stroke-width="1.35"></circle>' +
          '<path d="M10.75 10.75L14 14" stroke="currentColor" stroke-width="1.35" stroke-linecap="round"></path></svg>';

        const input = document.createElement('input');
        input.type = 'search';
        input.className = 'chiri-search-input';
        input.autocomplete = 'off';
        input.spellcheck = false;

        const escBtn = document.createElement('button');
        escBtn.type = 'button';
        escBtn.className = 'chiri-search-esc';
        escBtn.textContent = 'ESC';

        header.appendChild(iconWrap);
        header.appendChild(input);
        header.appendChild(escBtn);

        const list = document.createElement('ul');
        list.className = 'chiri-search-results';
        list.setAttribute('role', 'listbox');

        const footer = document.createElement('div');
        footer.className = 'chiri-search-footer';
        const hints = document.createElement('div');
        hints.className = 'chiri-search-hints';
        const countEl = document.createElement('span');
        footer.appendChild(hints);
        footer.appendChild(countEl);

        dialog.appendChild(header);
        dialog.appendChild(list);
        dialog.appendChild(footer);
        backdrop.appendChild(dialog);
        this.appendChild(backdrop);

        let items = [];
        let activeIdx = 0;
        let isOpen = false;
        let lastFocus = null;

        function getLang() {
          return (document.body.dataset.lang || 'zh') === 'en' ? 'en' : 'zh';
        }

        function getStrings() {
          const isZh = getLang() === 'zh';
          return {
            dialog: isZh ? '站内搜索' : 'Search posts',
            placeholder: isZh ? '搜索文章标题或摘要…' : 'Search posts by title or summary…',
            loading: isZh ? '加载索引中…' : 'Loading index…',
            empty: isZh ? '未找到匹配文章' : 'No matching posts found',
            error: isZh ? '索引加载失败' : 'Failed to load search index',
            hintNav: isZh ? '选择' : 'Navigate',
            hintOpen: isZh ? '打开' : 'Open',
            hintClose: isZh ? '关闭' : 'Close',
            countFmt: function (n) { return isZh ? (n + ' 篇') : (n + (n === 1 ? ' post' : ' posts')); }
          };
        }

        function syncLabels() {
          const s = getStrings();
          dialog.setAttribute('aria-label', s.dialog);
          input.placeholder = s.placeholder;
          input.setAttribute('aria-label', s.placeholder);
          hints.innerHTML =
            '<span><kbd>&uarr;&darr;</kbd>' + s.hintNav + '</span>' +
            '<span><kbd>&crarr;</kbd>' + s.hintOpen + '</span>' +
            '<span><kbd>ESC</kbd>' + s.hintClose + '</span>';
        }

        function appendHighlighted(parent, text, terms) {
          const raw = String(text || '');
          if (!terms.length || !raw) { parent.textContent = raw; return; }
          const lower = raw.toLowerCase();
          const ranges = [];
          terms.forEach(function (term) {
            let pos = 0;
            while ((pos = lower.indexOf(term, pos)) !== -1) {
              ranges.push([pos, pos + term.length]);
              pos += term.length;
            }
          });
          if (!ranges.length) { parent.textContent = raw; return; }
          ranges.sort(function (a, b) { return a[0] - b[0]; });
          const merged = [ranges[0]];
          for (let i = 1; i < ranges.length; i++) {
            const prev = merged[merged.length - 1];
            if (ranges[i][0] <= prev[1]) prev[1] = Math.max(prev[1], ranges[i][1]);
            else merged.push(ranges[i]);
          }
          let cur = 0;
          merged.forEach(function (r) {
            if (r[0] > cur) parent.appendChild(document.createTextNode(raw.slice(cur, r[0])));
            const m = document.createElement('mark');
            m.textContent = raw.slice(r[0], r[1]);
            parent.appendChild(m);
            cur = r[1];
          });
          if (cur < raw.length) parent.appendChild(document.createTextNode(raw.slice(cur)));
        }

        function updateActive(nextIdx, scroll) {
          const nodes = list.querySelectorAll('.chiri-search-item');
          if (!nodes.length) { activeIdx = -1; return; }
          activeIdx = ((nextIdx % nodes.length) + nodes.length) % nodes.length;
          nodes.forEach(function (node, i) {
            const on = (i === activeIdx);
            node.classList.toggle('active', on);
            node.setAttribute('aria-selected', on ? 'true' : 'false');
            if (on && scroll) node.scrollIntoView({ block: 'nearest' });
          });
        }

        function renderResults(posts) {
          const s = getStrings();
          const q = (input.value || '').trim().toLowerCase();
          const terms = q ? q.split(/\s+/).filter(Boolean) : [];

          let matched;
          if (!terms.length) {
            matched = posts.slice(0, 12);
          } else {
            matched = [];
            posts.forEach(function (p) {
              const title = String(p.title || '').toLowerCase();
              const desc = String(p.description || '').toLowerCase();
              const slug = String(p.slug || '').toLowerCase();
              const date = String(p.pubDate || '').toLowerCase();
              let score = 0;
              for (let i = 0; i < terms.length; i++) {
                const t = terms[i];
                let sTerm = 0;
                if (title.indexOf(t) !== -1) sTerm += (title.startsWith(t) ? 12 : 8);
                if (slug.indexOf(t) !== -1) sTerm += 4;
                if (desc.indexOf(t) !== -1) sTerm += 3;
                if (date.indexOf(t) !== -1) sTerm += 2;
                if (sTerm === 0) return;
                score += sTerm;
              }
              matched.push({ post: p, score: score });
            });
            matched.sort(function (a, b) { return b.score - a.score; });
            matched = matched.map(function (x) { return x.post; });
          }

          items = matched;
          countEl.textContent = s.countFmt(matched.length);
          list.replaceChildren();

          if (!matched.length) {
            const empty = document.createElement('li');
            empty.className = 'chiri-search-empty';
            empty.textContent = s.empty;
            list.appendChild(empty);
            activeIdx = -1;
            return;
          }

          matched.forEach(function (post, idx) {
            const li = document.createElement('li');
            li.setAttribute('role', 'presentation');
            const a = document.createElement('a');
            a.className = 'chiri-search-item';
            a.href = post.url || '/';
            a.setAttribute('role', 'option');

            const top = document.createElement('div');
            top.className = 'chiri-search-item-top';
            const titleEl = document.createElement('span');
            titleEl.className = 'chiri-search-item-title';
            appendHighlighted(titleEl, post.title || post.slug, terms);
            const dateEl = document.createElement('span');
            dateEl.className = 'chiri-search-item-date';
            dateEl.textContent = post.pubDate || '';
            top.appendChild(titleEl);
            top.appendChild(dateEl);
            a.appendChild(top);

            if (post.description) {
              const descEl = document.createElement('p');
              descEl.className = 'chiri-search-item-desc';
              appendHighlighted(descEl, post.description, terms);
              a.appendChild(descEl);
            }

            a.addEventListener('pointerenter', function () { updateActive(idx, false); });
            a.addEventListener('click', function (e) {
              if (e.metaKey || e.ctrlKey || e.shiftKey || e.altKey || e.button !== 0) {
                self.close(false);
                return;
              }
              e.preventDefault();
              self.close(false);
              window.Chiri.navigateTo(a.href, { push: true });
            });

            li.appendChild(a);
            list.appendChild(li);
          });

          updateActive(0, false);
        }

        function loadPosts() {
          const lang = getLang();
          if (Array.isArray(searchCache[lang])) {
            renderResults(searchCache[lang]);
            return;
          }
          const s = getStrings();
          list.replaceChildren();
          const loading = document.createElement('li');
          loading.className = 'chiri-search-empty';
          loading.textContent = s.loading;
          list.appendChild(loading);
          countEl.textContent = '';

          const endpoint = (lang === 'en') ? '/en/api/posts.json' : '/api/posts.json';
          fetch(endpoint, { headers: { Accept: 'application/json' } })
            .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
            .then(function (data) {
              const arr = Array.isArray(data) ? data : [];
              searchCache[lang] = arr;
              if (isOpen && getLang() === lang) renderResults(arr);
            })
            .catch(function () {
              if (!isOpen) return;
              list.replaceChildren();
              const err = document.createElement('li');
              err.className = 'chiri-search-empty';
              err.textContent = getStrings().error;
              list.appendChild(err);
            });
        }

        this.open = function () {
          if (isOpen) return;
          isOpen = true;
          lastFocus = document.activeElement;
          syncLabels();
          input.value = '';
          backdrop.classList.add('open');
          backdrop.setAttribute('aria-hidden', 'false');
          document.body.classList.add('search-open');
          loadPosts();
          requestAnimationFrame(function () { input.focus(); });
        };

        this.close = function (restoreFocus) {
          if (!isOpen) return;
          isOpen = false;
          backdrop.classList.remove('open');
          backdrop.setAttribute('aria-hidden', 'true');
          document.body.classList.remove('search-open');
          if (restoreFocus !== false && lastFocus && typeof lastFocus.focus === 'function' && document.contains(lastFocus)) {
            lastFocus.focus();
          }
          lastFocus = null;
        };

        this.isOpen = function () { return isOpen; };

        input.addEventListener('input', function () {
          const lang = getLang();
          if (Array.isArray(searchCache[lang])) renderResults(searchCache[lang]);
        });

        input.addEventListener('keydown', function (e) {
          if (e.key === 'ArrowDown') {
            e.preventDefault();
            updateActive(activeIdx + 1, true);
          } else if (e.key === 'ArrowUp') {
            e.preventDefault();
            updateActive(activeIdx - 1, true);
          } else if (e.key === 'Enter') {
            if (activeIdx >= 0 && items[activeIdx]) {
              e.preventDefault();
              const targetUrl = items[activeIdx].url || '/';
              self.close(false);
              window.Chiri.navigateTo(new URL(targetUrl, location.origin).href, { push: true });
            }
          } else if (e.key === 'Escape') {
            e.preventDefault();
            self.close();
          }
        });

        escBtn.addEventListener('click', function () { self.close(); });
        backdrop.addEventListener('click', function (e) {
          if (e.target === backdrop) self.close();
        });
      }
    });
  }

  let modalEl = null;
  function ensureModal() {
    if (!modalEl || !document.contains(modalEl)) {
      modalEl = document.createElement('chiri-search');
      document.body.appendChild(modalEl);
    }
    return modalEl;
  }

  window.Chiri.setSearchController({
    open: function () { ensureModal().open(); },
    close: function (restoreFocus) { if (modalEl) modalEl.close(restoreFocus); },
    isOpen: function () { return Boolean(modalEl && modalEl.isOpen()); }
  });
})();
