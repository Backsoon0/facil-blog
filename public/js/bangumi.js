/* Chiri minimalist Bangumi dynamic anime tracker (zero dependency) */
(function () {
  'use strict';
  if (!window.Chiri) return;
  const el = window.Chiri.el;

  const PAGE_SIZE = 24, FETCH_LIMIT = 50, FETCH_DELAY_MS = 50, MAX_TOTAL = 1000;
  const CACHE_PREFIX = 'chiri-bangumi-cache:', VIEW_KEY = 'chiri-bangumi-view';
  const STATUS_KEYS = { 1: 'wish', 2: 'collect', 3: 'doing', 4: 'on_hold', 5: 'dropped' };
  const NSFW_SET = new Set(['Hentai', 'Ecchi', 'えっち', 'エッチ', 'NSFW', 'R18', 'R-18', '18禁', '黄油', '卖肉', '成人', '成人向け', 'エロ']);
  const memoryCache = new Map();
  let reloadChecked = false;

  const isHardReload = () => {
    if (reloadChecked || typeof performance === 'undefined') return false;
    reloadChecked = true;
    try { return performance.getEntriesByType('navigation')?.[0]?.type === 'reload'; } catch (_) { return false; }
  };

  const readCache = (key) => {
    if (memoryCache.has(key)) return memoryCache.get(key);
    if (isHardReload()) return null;
    try {
      const parsed = JSON.parse(sessionStorage.getItem(CACHE_PREFIX + key) || 'null');
      if (Array.isArray(parsed)) { memoryCache.set(key, parsed); return parsed; }
    } catch (_) {}
    return null;
  };

  const writeCache = (key, items) => {
    memoryCache.set(key, items);
    try { sessionStorage.setItem(CACHE_PREFIX + key, JSON.stringify(items)); } catch (_) {}
  };

  const safeHttpUrl = (u) => (typeof u === 'string' && (u.startsWith('https://') || u.startsWith('http://'))) ? u : '';

  const isItemNsfw = (item) => {
    const subj = item?.subject;
    if (subj?.nsfw === true) return true;
    if (Array.isArray(item?.tags) && item.tags.some((t) => NSFW_SET.has(t))) return true;
    return Boolean(Array.isArray(subj?.tags) && subj.tags.some((t) => t?.name && NSFW_SET.has(t.name)));
  };

  const getLang = () => (document.body.dataset.lang || 'zh') === 'en' ? 'en' : 'zh';

  const getLabels = () => {
    const zh = getLang() === 'zh';
    return {
      all: zh ? '全部' : 'All', collect: zh ? '看过' : 'Watched', doing: zh ? '在看' : 'Watching',
      wish: zh ? '想看' : 'Wish', on_hold: zh ? '搁置' : 'On Hold', dropped: zh ? '抛弃' : 'Dropped',
      refresh: zh ? '刷新' : 'Refresh', retry: zh ? '重试' : 'Retry',
      grid: zh ? '网格' : 'Grid', list: zh ? '列表' : 'List',
      prev: zh ? '上一页' : 'Prev', next: zh ? '下一页' : 'Next',
      empty: zh ? '暂无记录。' : 'No records yet.',
      error: zh ? '加载追番数据失败，请稍后重试。' : 'Failed to load anime list. Please try again later.',
      missing: zh ? '尚未配置 Bangumi 用户 ID。' : 'Bangumi user ID is not configured.',
      epsUnit: zh ? ' 话' : ' ep', loading: zh ? '正在加载…' : 'Loading…'
    };
  };

  const getDisplayTitle = (item) => {
    const s = item?.subject;
    return s ? ((getLang() === 'zh' ? (s.name_cn || s.name) : (s.name || s.name_cn)) || '') : '';
  };

  const formatDate = (iso) => (typeof iso === 'string' ? iso.slice(0, 10).replace(/-/g, '.') : '');

  const formatEps = (item, epsUnit) => {
    const done = typeof item.ep_status === 'number' ? item.ep_status : 0;
    const total = typeof item.subject?.eps === 'number' ? item.subject.eps : 0;
    return total > 0 ? `${done} / ${total}` : (done > 0 ? `${done}${epsUnit}` : '');
  };

  const sleep = (ms, signal) => new Promise((resolve, reject) => {
    if (signal?.aborted) { reject(new DOMException('Aborted', 'AbortError')); return; }
    const timer = setTimeout(resolve, ms);
    signal?.addEventListener('abort', () => { clearTimeout(timer); reject(new DOMException('Aborted', 'AbortError')); }, { once: true });
  });

  async function fetchCollections(apiUrl, userId, signal) {
    const base = String(apiUrl || '').replace(/\/+$/, '');
    const all = [];
    for (let offset = 0; !MAX_TOTAL || all.length < MAX_TOTAL; offset += FETCH_LIMIT) {
      const url = `${base}/v0/users/${encodeURIComponent(userId)}/collections?subject_type=2&limit=${FETCH_LIMIT}&offset=${offset}`;
      const resp = await fetch(url, { headers: { Accept: 'application/json' }, signal });
      if (!resp.ok) throw new Error('HTTP ' + resp.status);
      const json = await resp.json();
      const batch = Array.isArray(json?.data) ? json.data : [];
      if (!batch.length) break;
      all.push(...batch);
      if (batch.length < FETCH_LIMIT) break;
      await sleep(FETCH_DELAY_MS, signal);
    }
    return all;
  }

  function mountBangumi(root, signal) {
    const userId = (root.dataset.user || '').trim();
    const apiUrl = (root.dataset.api || 'https://api.bgm.tv').trim();
    const subjectBase = (root.dataset.subject || 'https://bgm.tv/subject/').trim();
    const nsfwMode = (root.dataset.nsfw || 'hide').trim();
    const labels = getLabels();

    if (!userId) { root.replaceChildren(el('p', 'bangumi-message', labels.missing)); return; }

    let savedView = 'grid';
    try { if (localStorage.getItem(VIEW_KEY) === 'list') savedView = 'list'; } catch (_) {}
    const state = { items: [], filter: 'all', page: 1, view: savedView, loading: false, error: '' };
    const cacheKey = `${userId}:${apiUrl}:${nsfwMode}`;

    const mkBtn = (cls, text, onClick) => {
      const b = el('button', cls, text);
      b.type = 'button';
      b.addEventListener('click', onClick);
      return b;
    };

    const mkLink = (cls, subjectId) => {
      const href = safeHttpUrl(subjectBase + encodeURIComponent(subjectId));
      const node = el(href ? 'a' : 'div', cls);
      if (href) { node.href = href; node.target = '_blank'; node.rel = 'noopener noreferrer'; }
      return node;
    };

    function buildToolbar(counts) {
      const bar = el('div', 'bangumi-toolbar');
      const tabs = el('div', 'bangumi-tabs');
      tabs.setAttribute('role', 'tablist');

      ['all', 'collect', 'doing', 'wish', 'on_hold', 'dropped'].forEach((key) => {
        if (key !== 'all' && !counts[key]) return;
        const active = state.filter === key;
        const btn = mkBtn('bangumi-tab' + (active ? ' active' : ''), null, () => {
          if (state.filter !== key) { state.filter = key; state.page = 1; render(); }
        });
        btn.setAttribute('role', 'tab');
        btn.setAttribute('aria-selected', active ? 'true' : 'false');
        btn.append(el('span', 'bangumi-tab-label', labels[key]), el('span', 'bangumi-tab-count', counts[key]));
        tabs.appendChild(btn);
      });

      const tools = el('div', 'bangumi-tools');
      tools.append(
        mkBtn('bangumi-tool-btn', state.view === 'grid' ? labels.list : labels.grid, () => {
          state.view = state.view === 'grid' ? 'list' : 'grid';
          try { localStorage.setItem(VIEW_KEY, state.view); } catch (_) {}
          render();
        }),
        mkBtn('bangumi-tool-btn', labels.refresh, () => load(true))
      );
      bar.append(tabs, tools);
      return bar;
    }

    function buildSkeleton() {
      const wrap = el('div'), grid = el('div', 'bangumi-grid bangumi-skeleton');
      for (let i = 0; i < 8; i++) {
        const card = el('div', 'bangumi-card');
        card.append(el('div', 'bangumi-cover-skel'), el('div', 'bangumi-line-skel'), el('div', 'bangumi-line-skel short'));
        grid.appendChild(card);
      }
      wrap.append(el('p', 'bangumi-loading-hint', labels.loading), grid);
      return wrap;
    }

    function buildGridCard(item) {
      const subj = item.subject || {}, title = getDisplayTitle(item);
      const card = mkLink('bangumi-card', item.subject_id);
      const coverWrap = el('div', 'bangumi-cover');
      const imgs = subj.images || {};
      const imgSrc = safeHttpUrl(imgs.common || imgs.medium || imgs.large || '');
      if (imgSrc) {
        const img = el('img', nsfwMode === 'blur' && isItemNsfw(item) ? 'is-blurred' : '');
        img.src = imgSrc; img.alt = title; img.loading = 'lazy'; img.decoding = 'async';
        img.setAttribute('referrerpolicy', 'no-referrer');
        coverWrap.appendChild(img);
      } else {
        coverWrap.appendChild(el('span', 'bangumi-cover-empty', '—'));
      }
      const info = el('div', 'bangumi-card-info');
      info.appendChild(el('p', 'bangumi-card-title', title));
      const meta = [formatEps(item, labels.epsUnit), item.rate > 0 ? `★ ${item.rate}` : (subj.score > 0 ? subj.score.toFixed(1) : '')].filter(Boolean);
      if (meta.length) info.appendChild(el('p', 'bangumi-card-meta', meta.join(' · ')));
      card.append(coverWrap, info);
      return card;
    }

    function buildListRow(item) {
      const li = el('li'), row = mkLink('bangumi-row', item.subject_id);
      const statusKey = STATUS_KEYS[item.type];
      const meta = [
        state.filter === 'all' && statusKey ? labels[statusKey] : '',
        formatEps(item, labels.epsUnit),
        item.rate > 0 ? `★ ${item.rate}` : '',
        formatDate(item.updated_at)
      ].filter(Boolean);
      row.append(el('span', 'bangumi-row-title', getDisplayTitle(item)), el('span', 'bangumi-row-divider'), el('span', 'bangumi-row-meta', meta.join(' · ')));
      li.appendChild(row);
      return li;
    }

    function buildPagination(totalPages) {
      if (totalPages <= 1) return null;
      const nav = el('nav', 'bangumi-pagination');
      const go = (delta) => { state.page += delta; render(); window.scrollTo({ top: 0, behavior: 'smooth' }); };
      const prev = mkBtn('bangumi-page-btn', `← ${labels.prev}`, () => { if (state.page > 1) go(-1); });
      const next = mkBtn('bangumi-page-btn', `${labels.next} →`, () => { if (state.page < totalPages) go(1); });
      prev.disabled = state.page <= 1;
      next.disabled = state.page >= totalPages;
      nav.append(prev, el('span', 'bangumi-page-info', `${state.page} / ${totalPages}`), next);
      return nav;
    }

    function render() {
      root.replaceChildren();
      if (state.loading) { root.appendChild(buildSkeleton()); return; }
      if (state.error) {
        const box = el('div', 'bangumi-error');
        box.append(el('p', 'bangumi-message', state.error), mkBtn('bangumi-tool-btn', labels.retry, () => load(true)));
        root.appendChild(box);
        return;
      }
      if (!state.items.length) { root.appendChild(el('p', 'bangumi-message', labels.empty)); return; }

      const counts = { all: state.items.length, collect: 0, doing: 0, wish: 0, on_hold: 0, dropped: 0 };
      state.items.forEach((it) => { const k = STATUS_KEYS[it.type]; if (k) counts[k]++; });
      root.appendChild(buildToolbar(counts));

      const filtered = state.filter === 'all' ? state.items : state.items.filter((it) => STATUS_KEYS[it.type] === state.filter);
      if (!filtered.length) { root.appendChild(el('p', 'bangumi-message', labels.empty)); return; }

      const totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
      state.page = Math.min(state.page, totalPages);
      const slice = filtered.slice((state.page - 1) * PAGE_SIZE, state.page * PAGE_SIZE);
      const box = el(state.view === 'list' ? 'ul' : 'div', state.view === 'list' ? 'bangumi-list' : 'bangumi-grid');
      slice.forEach((it) => box.appendChild(state.view === 'list' ? buildListRow(it) : buildGridCard(it)));
      root.appendChild(box);
      const pager = buildPagination(totalPages);
      if (pager) root.appendChild(pager);
    }

    async function load(bypassCache) {
      if (!bypassCache) {
        const cached = readCache(cacheKey);
        if (cached) { state.items = cached; state.loading = false; state.error = ''; render(); return; }
      }
      state.loading = true; state.error = ''; render();
      try {
        const raw = await fetchCollections(apiUrl, userId, signal);
        if (signal?.aborted) return;
        const items = nsfwMode === 'hide' ? raw.filter((it) => !isItemNsfw(it)) : raw;
        writeCache(cacheKey, items);
        state.items = items; state.loading = false; render();
      } catch (err) {
        if (signal?.aborted || err?.name === 'AbortError') return;
        state.loading = false; state.error = labels.error; render();
      }
    }

    load(false);
  }

  window.Chiri.register('bangumi', (ctx) => {
    const root = document.getElementById('bangumi-root');
    if (root) mountBangumi(root, ctx.signal);
  });
})();
