/* Chiri lazy-loaded instant search modal (<chiri-search>, native <dialog>) */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el || ((tag, cls, text) => {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text !== undefined && text !== null) n.textContent = String(text);
    return n;
  });

  const searchCache = { zh: null, en: null };
  const searchInflight = { zh: null, en: null };
  window.Chiri.onClearCache(() => {
    searchCache.zh = searchCache.en = searchInflight.zh = searchInflight.en = null;
  });

  const getLang = () => (document.body.dataset.lang || 'zh') === 'en' ? 'en' : 'zh';

  function fetchPosts(lang) {
    if (Array.isArray(searchCache[lang])) return Promise.resolve(searchCache[lang]);
    if (searchInflight[lang]) return searchInflight[lang];
    const req = fetch(lang === 'en' ? '/en/api/posts.json' : '/api/posts.json', { headers: { Accept: 'application/json' } })
      .then((r) => { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
      .then((data) => {
        const arr = Array.isArray(data) ? data : [];
        searchCache[lang] = arr;
        return arr;
      })
      .finally(() => { if (searchInflight[lang] === req) searchInflight[lang] = null; });
    searchInflight[lang] = req;
    return req;
  }

  if ('customElements' in window && !customElements.get('chiri-search')) {
    customElements.define('chiri-search', class extends HTMLElement {
      connectedCallback() {
        if (this.dataset.init) return;
        this.dataset.init = '1';

        const self = this;
        const dialog = el('dialog', 'chiri-search-dialog');
        dialog.style.display = 'none';

        const header = el('div', 'chiri-search-header');
        const iconWrap = el('span', 'chiri-search-icon');
        iconWrap.setAttribute('aria-hidden', 'true');
        iconWrap.innerHTML =
          '<svg width="16" height="16" viewBox="0 0 16 16" fill="none" xmlns="http://www.w3.org/2000/svg">' +
          '<circle cx="7" cy="7" r="4.75" stroke="currentColor" stroke-width="1.35"></circle>' +
          '<path d="M10.75 10.75L14 14" stroke="currentColor" stroke-width="1.35" stroke-linecap="round"></path></svg>';

        const input = el('input', 'chiri-search-input');
        input.type = 'search'; input.autocomplete = 'off'; input.spellcheck = false;

        const escBtn = el('button', 'chiri-search-esc', 'ESC');
        escBtn.type = 'button';
        header.append(iconWrap, input, escBtn);

        const list = el('ul', 'chiri-search-results');
        list.setAttribute('role', 'listbox');

        const footer = el('div', 'chiri-search-footer');
        const hints = el('div', 'chiri-search-hints');
        const countEl = el('span');
        footer.append(hints, countEl);
        dialog.append(header, list, footer);
        this.appendChild(dialog);

        let items = [], activeIdx = 0;

        const getStrings = () => {
          const zh = getLang() === 'zh';
          return {
            dialog: zh ? '站内搜索' : 'Search posts',
            placeholder: zh ? '搜索文章标题或摘要…' : 'Search posts by title or summary…',
            loading: zh ? '加载索引中…' : 'Loading index…',
            empty: zh ? '未找到匹配文章' : 'No matching posts found',
            error: zh ? '索引加载失败' : 'Failed to load search index',
            hintNav: zh ? '选择' : 'Navigate', hintOpen: zh ? '打开' : 'Open', hintClose: zh ? '关闭' : 'Close',
            countFmt: (n) => zh ? `${n} 篇` : `${n} ${n === 1 ? 'post' : 'posts'}`
          };
        };

        const syncLabels = () => {
          const s = getStrings();
          dialog.setAttribute('aria-label', s.dialog);
          input.placeholder = s.placeholder;
          input.setAttribute('aria-label', s.placeholder);
          hints.innerHTML =
            `<span><kbd>&uarr;&darr;</kbd>${s.hintNav}</span>` +
            `<span><kbd>&crarr;</kbd>${s.hintOpen}</span>` +
            `<span><kbd>ESC</kbd>${s.hintClose}</span>`;
        };

        function appendHighlighted(parent, text, terms) {
          const raw = String(text || '');
          if (!terms.length || !raw) { parent.textContent = raw; return; }
          const lower = raw.toLowerCase(), ranges = [];
          terms.forEach((term) => {
            for (let pos = 0; (pos = lower.indexOf(term, pos)) !== -1; pos += term.length) {
              ranges.push([pos, pos + term.length]);
            }
          });
          if (!ranges.length) { parent.textContent = raw; return; }
          ranges.sort((a, b) => a[0] - b[0]);
          const merged = [ranges[0]];
          for (let i = 1; i < ranges.length; i++) {
            const prev = merged[merged.length - 1];
            if (ranges[i][0] <= prev[1]) prev[1] = Math.max(prev[1], ranges[i][1]);
            else merged.push(ranges[i]);
          }
          let cur = 0;
          merged.forEach(([s, e]) => {
            if (s > cur) parent.appendChild(document.createTextNode(raw.slice(cur, s)));
            parent.appendChild(el('mark', null, raw.slice(s, e)));
            cur = e;
          });
          if (cur < raw.length) parent.appendChild(document.createTextNode(raw.slice(cur)));
        }

        function updateActive(nextIdx, scroll) {
          const nodes = list.querySelectorAll('.chiri-search-item');
          if (!nodes.length) { activeIdx = -1; return; }
          activeIdx = ((nextIdx % nodes.length) + nodes.length) % nodes.length;
          nodes.forEach((node, i) => {
            const on = i === activeIdx;
            node.classList.toggle('active', on);
            node.setAttribute('aria-selected', on ? 'true' : 'false');
            if (on && scroll) node.scrollIntoView({ block: 'nearest' });
          });
        }

        function renderResults(posts) {
          const s = getStrings();
          const terms = (input.value || '').trim().toLowerCase().split(/\s+/).filter(Boolean);
          let matched;
          if (!terms.length) {
            matched = posts.slice(0, 12);
          } else {
            const scored = [];
            posts.forEach((p) => {
              const title = String(p.title || '').toLowerCase();
              const desc = String(p.description || '').toLowerCase();
              const slug = String(p.slug || '').toLowerCase();
              const date = String(p.pubDate || '').toLowerCase();
              let score = 0;
              for (const t of terms) {
                const st = (title.includes(t) ? (title.startsWith(t) ? 12 : 8) : 0) +
                  (slug.includes(t) ? 4 : 0) + (desc.includes(t) ? 3 : 0) + (date.includes(t) ? 2 : 0);
                if (!st) return;
                score += st;
              }
              scored.push({ post: p, score });
            });
            scored.sort((a, b) => b.score - a.score);
            matched = scored.map((x) => x.post);
          }

          items = matched;
          countEl.textContent = s.countFmt(matched.length);
          list.replaceChildren();
          if (!matched.length) { list.appendChild(el('li', 'chiri-search-empty', s.empty)); activeIdx = -1; return; }

          matched.forEach((post, idx) => {
            const li = el('li');
            li.setAttribute('role', 'presentation');
            const a = el('a', 'chiri-search-item');
            a.href = post.url || '/';
            a.setAttribute('role', 'option');

            const top = el('div', 'chiri-search-item-top');
            const titleEl = el('span', 'chiri-search-item-title');
            appendHighlighted(titleEl, post.title || post.slug, terms);
            top.append(titleEl, el('span', 'chiri-search-item-date', post.pubDate || ''));
            a.appendChild(top);

            if (post.description) {
              const descEl = el('p', 'chiri-search-item-desc');
              appendHighlighted(descEl, post.description, terms);
              a.appendChild(descEl);
            }

            a.addEventListener('pointerenter', () => updateActive(idx, false));
            a.addEventListener('click', (e) => {
              if (e.metaKey || e.ctrlKey || e.shiftKey || e.altKey || e.button !== 0) { self.close(); return; }
              e.preventDefault();
              self.close();
              window.Chiri.navigateTo(a.href, { push: true });
            });
            li.appendChild(a);
            list.appendChild(li);
          });
          updateActive(0, false);
        }

        function loadPosts() {
          const lang = getLang();
          if (Array.isArray(searchCache[lang])) { renderResults(searchCache[lang]); return; }
          list.replaceChildren(el('li', 'chiri-search-empty', getStrings().loading));
          countEl.textContent = '';
          fetchPosts(lang)
            .then((arr) => { if (dialog.open && getLang() === lang) renderResults(arr); })
            .catch(() => { if (dialog.open) list.replaceChildren(el('li', 'chiri-search-empty', getStrings().error)); });
        }

        const ensureSearchCss = () => {
          if (document.head.querySelector('link[href*="/css/search.css"]')) return;
          const href = document.body.dataset.cssSearch || '/css/search.css';
          if (window.Chiri.loadStylePersist) { window.Chiri.loadStylePersist(href, 'search'); return; }
          const l = document.createElement('link');
          l.rel = 'stylesheet'; l.href = href; l.setAttribute('data-chiri-persist', 'search');
          document.head.appendChild(l);
        };

        this.open = () => {
          if (dialog.open) return;
          ensureSearchCss();
          syncLabels();
          input.value = '';
          dialog.style.display = '';
          dialog.showModal();
          loadPosts();
          input.focus();
        };
        this.close = () => { if (dialog.open) dialog.close(); dialog.style.display = 'none'; };
        this.isOpen = () => dialog.open;

        dialog.addEventListener('close', () => { dialog.style.display = 'none'; });
        input.addEventListener('input', () => { const c = searchCache[getLang()]; if (Array.isArray(c)) renderResults(c); });
        input.addEventListener('keydown', (e) => {
          if (e.key === 'ArrowDown') { e.preventDefault(); updateActive(activeIdx + 1, true); }
          else if (e.key === 'ArrowUp') { e.preventDefault(); updateActive(activeIdx - 1, true); }
          else if (e.key === 'Enter' && activeIdx >= 0 && items[activeIdx]) {
            e.preventDefault();
            const targetUrl = items[activeIdx].url || '/';
            self.close();
            window.Chiri.navigateTo(new URL(targetUrl, location.origin).href, { push: true });
          }
        });
        escBtn.addEventListener('click', () => self.close());
        dialog.addEventListener('click', (e) => { if (e.target === dialog) self.close(); });
      }
    });
  }

  let modalEl = null;
  const ensureModal = () => {
    if (!modalEl || !document.contains(modalEl)) {
      modalEl = document.createElement('chiri-search');
      document.body.appendChild(modalEl);
    }
    return modalEl;
  };

  const prefetch = () => { fetchPosts(getLang()).catch(() => {}); };

  window.Chiri.setSearchController({
    open: () => ensureModal().open(),
    close: () => modalEl?.close(),
    isOpen: () => Boolean(modalEl?.isOpen()),
    prefetch
  });
  prefetch();
})();
