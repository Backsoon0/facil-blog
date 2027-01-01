/* Chiri minimalist Bangumi dynamic anime tracker (zero dependency) */
(function () {
  'use strict';
  if (!window.Chiri) return;

  var PAGE_SIZE = 24;
  var FETCH_LIMIT = 50;
  var FETCH_DELAY_MS = 50;
  var MAX_TOTAL = 1000;
  var CACHE_PREFIX = 'chiri-bangumi-cache:';
  var VIEW_KEY = 'chiri-bangumi-view';
  var STATUS_KEYS = {
    1: 'wish',
    2: 'collect',
    3: 'doing',
    4: 'on_hold',
    5: 'dropped'
  };
  var NSFW_KEYWORDS = [
    'Hentai', 'Ecchi', 'えっち', 'エッチ', 'NSFW',
    'R18', 'R-18', '18禁', '黄油', '卖肉', '成人', '成人向け', 'エロ'
  ];
  var memoryCache = new Map();
  var reloadChecked = false;

  function isHardReload() {
    if (reloadChecked || typeof performance === 'undefined') return false;
    reloadChecked = true;
    try {
      var entries = performance.getEntriesByType('navigation');
      return Boolean(entries && entries[0] && entries[0].type === 'reload');
    } catch (_) {
      return false;
    }
  }

  function readCache(key) {
    if (memoryCache.has(key)) return memoryCache.get(key);
    if (isHardReload()) return null;
    try {
      var raw = sessionStorage.getItem(CACHE_PREFIX + key);
      if (!raw) return null;
      var parsed = JSON.parse(raw);
      if (Array.isArray(parsed)) {
        memoryCache.set(key, parsed);
        return parsed;
      }
    } catch (_) {}
    return null;
  }

  function writeCache(key, items) {
    memoryCache.set(key, items);
    try {
      sessionStorage.setItem(CACHE_PREFIX + key, JSON.stringify(items));
    } catch (_) {}
  }

  function safeHttpUrl(url) {
    if (!url || typeof url !== 'string') return '';
    if (url.startsWith('https://') || url.startsWith('http://')) return url;
    return '';
  }

  function isItemNsfw(item) {
    var subj = item && item.subject;
    if (subj && subj.nsfw === true) return true;
    var tags = [];
    if (item && Array.isArray(item.tags)) {
      for (var i = 0; i < item.tags.length; i++) tags.push(item.tags[i]);
    }
    if (subj && Array.isArray(subj.tags)) {
      for (var j = 0; j < subj.tags.length; j++) {
        if (subj.tags[j] && subj.tags[j].name) tags.push(subj.tags[j].name);
      }
    }
    for (var k = 0; k < tags.length; k++) {
      if (NSFW_KEYWORDS.indexOf(tags[k]) !== -1) return true;
    }
    return false;
  }

  function getLang() {
    return (document.body.dataset.lang || 'zh') === 'en' ? 'en' : 'zh';
  }

  function getLabels() {
    var zh = getLang() === 'zh';
    return {
      all: zh ? '全部' : 'All',
      collect: zh ? '看过' : 'Watched',
      doing: zh ? '在看' : 'Watching',
      wish: zh ? '想看' : 'Wish',
      on_hold: zh ? '搁置' : 'On Hold',
      dropped: zh ? '抛弃' : 'Dropped',
      refresh: zh ? '刷新' : 'Refresh',
      retry: zh ? '重试' : 'Retry',
      grid: zh ? '网格' : 'Grid',
      list: zh ? '列表' : 'List',
      prev: zh ? '上一页' : 'Prev',
      next: zh ? '下一页' : 'Next',
      empty: zh ? '暂无记录。' : 'No records yet.',
      error: zh ? '加载追番数据失败，请稍后重试。' : 'Failed to load anime list. Please try again later.',
      missing: zh ? '尚未配置 Bangumi 用户 ID。' : 'Bangumi user ID is not configured.',
      epsUnit: zh ? ' 话' : ' ep',
      loading: zh ? '正在加载…' : 'Loading…',
      totalFmt: function (n) { return zh ? ('共 ' + n + ' 部') : (n + (n === 1 ? ' title' : ' titles')); }
    };
  }

  function getDisplayTitle(item) {
    var s = item && item.subject;
    if (!s) return '';
    return (getLang() === 'zh' ? (s.name_cn || s.name) : (s.name || s.name_cn)) || '';
  }

  function formatDate(iso) {
    if (!iso || typeof iso !== 'string') return '';
    return iso.slice(0, 10).replace(/-/g, '.');
  }

  function formatEps(item) {
    var done = typeof item.ep_status === 'number' ? item.ep_status : 0;
    var total = item.subject && typeof item.subject.eps === 'number' ? item.subject.eps : 0;
    if (total > 0) return done + ' / ' + total;
    if (done > 0) return done + getLabels().epsUnit;
    return '';
  }

  function sleep(ms, signal) {
    return new Promise(function (resolve, reject) {
      if (signal && signal.aborted) {
        reject(new DOMException('Aborted', 'AbortError'));
        return;
      }
      var timer = setTimeout(resolve, ms);
      if (signal) {
        signal.addEventListener('abort', function () {
          clearTimeout(timer);
          reject(new DOMException('Aborted', 'AbortError'));
        }, { once: true });
      }
    });
  }

  async function fetchCollections(apiUrl, userId, signal) {
    var base = String(apiUrl || '').replace(/\/+$/, '');
    var offset = 0;
    var all = [];
    while (true) {
      if (MAX_TOTAL > 0 && all.length >= MAX_TOTAL) break;
      var url = base + '/v0/users/' + encodeURIComponent(userId) +
                '/collections?subject_type=2&limit=' + FETCH_LIMIT + '&offset=' + offset;
      var resp = await fetch(url, {
        headers: { Accept: 'application/json' },
        signal: signal
      });
      if (!resp.ok) throw new Error('HTTP ' + resp.status);
      var json = await resp.json();
      var batch = Array.isArray(json && json.data) ? json.data : [];
      if (batch.length > 0) {
        for (var i = 0; i < batch.length; i++) all.push(batch[i]);
        offset += FETCH_LIMIT;
        if (batch.length < FETCH_LIMIT) break;
        await sleep(FETCH_DELAY_MS, signal);
      } else {
        break;
      }
    }
    return all;
  }

  function el(tag, className, text) {
    var node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function getSavedView() {
    try {
      return localStorage.getItem(VIEW_KEY) === 'list' ? 'list' : 'grid';
    } catch (_) {
      return 'grid';
    }
  }

  function saveView(mode) {
    try {
      localStorage.setItem(VIEW_KEY, mode);
    } catch (_) {}
  }

  function mountBangumi(root, signal) {
    var userId = (root.dataset.user || '').trim();
    var apiUrl = (root.dataset.api || 'https://api.bgm.tv').trim();
    var subjectBase = (root.dataset.subject || 'https://bgm.tv/subject/').trim();
    var nsfwMode = (root.dataset.nsfw || 'hide').trim();
    var labels = getLabels();

    if (!userId) {
      root.innerHTML = '';
      root.appendChild(el('p', 'bangumi-message', labels.missing));
      return;
    }

    var state = {
      items: [],
      filter: 'all',
      page: 1,
      view: getSavedView(),
      loading: false,
      error: ''
    };

    var cacheKey = userId + ':' + apiUrl + ':' + nsfwMode;

    function getCounts(list) {
      var counts = { all: list.length, collect: 0, doing: 0, wish: 0, on_hold: 0, dropped: 0 };
      for (var i = 0; i < list.length; i++) {
        var key = STATUS_KEYS[list[i].type];
        if (key) counts[key]++;
      }
      return counts;
    }

    function getFiltered() {
      if (state.filter === 'all') return state.items;
      return state.items.filter(function (item) {
        return STATUS_KEYS[item.type] === state.filter;
      });
    }

    function buildToolbar(counts) {
      var bar = el('div', 'bangumi-toolbar');
      var tabs = el('div', 'bangumi-tabs');
      tabs.setAttribute('role', 'tablist');

      var defs = ['all', 'collect', 'doing', 'wish', 'on_hold', 'dropped'];
      defs.forEach(function (key) {
        if (key !== 'all' && !counts[key]) return;
        var btn = el('button', 'bangumi-tab' + (state.filter === key ? ' active' : ''));
        btn.type = 'button';
        btn.setAttribute('role', 'tab');
        btn.setAttribute('aria-selected', state.filter === key ? 'true' : 'false');
        btn.appendChild(el('span', 'bangumi-tab-label', labels[key]));
        btn.appendChild(el('span', 'bangumi-tab-count', String(counts[key])));
        btn.addEventListener('click', function () {
          if (state.filter === key) return;
          state.filter = key;
          state.page = 1;
          render();
        });
        tabs.appendChild(btn);
      });

      var tools = el('div', 'bangumi-tools');

      var viewBtn = el('button', 'bangumi-tool-btn', state.view === 'grid' ? labels.list : labels.grid);
      viewBtn.type = 'button';
      viewBtn.addEventListener('click', function () {
        state.view = state.view === 'grid' ? 'list' : 'grid';
        saveView(state.view);
        render();
      });

      var refreshBtn = el('button', 'bangumi-tool-btn', labels.refresh);
      refreshBtn.type = 'button';
      refreshBtn.addEventListener('click', function () {
        load(true);
      });

      tools.appendChild(viewBtn);
      tools.appendChild(refreshBtn);

      bar.appendChild(tabs);
      bar.appendChild(tools);
      return bar;
    }

    function buildSkeleton() {
      var grid = el('div', 'bangumi-grid bangumi-skeleton');
      for (var i = 0; i < 8; i++) {
        var card = el('div', 'bangumi-card');
        card.appendChild(el('div', 'bangumi-cover-skel'));
        card.appendChild(el('div', 'bangumi-line-skel'));
        card.appendChild(el('div', 'bangumi-line-skel short'));
        grid.appendChild(card);
      }
      var wrap = el('div', '');
      var hint = el('p', 'bangumi-loading-hint', labels.loading);
      wrap.appendChild(hint);
      wrap.appendChild(grid);
      return wrap;
    }

    function buildGridCard(item) {
      var subj = item.subject || {};
      var title = getDisplayTitle(item);
      var href = safeHttpUrl(subjectBase + encodeURIComponent(item.subject_id));
      var card = el(href ? 'a' : 'div', 'bangumi-card');
      if (href) {
        card.href = href;
        card.target = '_blank';
        card.rel = 'noopener noreferrer';
      }

      var coverWrap = el('div', 'bangumi-cover');
      var imgs = subj.images || {};
      var imgSrc = safeHttpUrl(imgs.common || imgs.medium || imgs.large || '');
      if (imgSrc) {
        var img = document.createElement('img');
        img.src = imgSrc;
        img.alt = title;
        img.loading = 'lazy';
        img.decoding = 'async';
        img.setAttribute('referrerpolicy', 'no-referrer');
        if (nsfwMode === 'blur' && isItemNsfw(item)) {
          img.className = 'is-blurred';
        }
        coverWrap.appendChild(img);
      } else {
        coverWrap.appendChild(el('span', 'bangumi-cover-empty', '—'));
      }
      card.appendChild(coverWrap);

      var info = el('div', 'bangumi-card-info');
      info.appendChild(el('p', 'bangumi-card-title', title));

      var metaParts = [];
      var eps = formatEps(item);
      if (eps) metaParts.push(eps);
      if (item.rate > 0) metaParts.push('★ ' + item.rate);
      else if (subj.score > 0) metaParts.push(String(subj.score.toFixed(1)));
      if (metaParts.length) {
        info.appendChild(el('p', 'bangumi-card-meta', metaParts.join(' · ')));
      }
      card.appendChild(info);
      return card;
    }

    function buildListRow(item) {
      var subj = item.subject || {};
      var title = getDisplayTitle(item);
      var href = safeHttpUrl(subjectBase + encodeURIComponent(item.subject_id));
      var li = el('li', '');
      var row = el(href ? 'a' : 'div', 'bangumi-row');
      if (href) {
        row.href = href;
        row.target = '_blank';
        row.rel = 'noopener noreferrer';
      }
      row.appendChild(el('span', 'bangumi-row-title', title));
      row.appendChild(el('span', 'bangumi-row-divider'));

      var meta = [];
      var statusKey = STATUS_KEYS[item.type];
      if (state.filter === 'all' && statusKey) meta.push(labels[statusKey]);
      var eps = formatEps(item);
      if (eps) meta.push(eps);
      if (item.rate > 0) meta.push('★ ' + item.rate);
      var date = formatDate(item.updated_at);
      if (date) meta.push(date);
      row.appendChild(el('span', 'bangumi-row-meta', meta.join(' · ')));

      li.appendChild(row);
      return li;
    }

    function buildPagination(totalPages) {
      if (totalPages <= 1) return null;
      var nav = el('nav', 'bangumi-pagination');
      var prev = el('button', 'bangumi-page-btn', '← ' + labels.prev);
      prev.type = 'button';
      prev.disabled = state.page <= 1;
      prev.addEventListener('click', function () {
        if (state.page > 1) {
          state.page--;
          render();
          window.scrollTo({ top: 0, behavior: 'smooth' });
        }
      });

      var info = el('span', 'bangumi-page-info', state.page + ' / ' + totalPages);

      var next = el('button', 'bangumi-page-btn', labels.next + ' →');
      next.type = 'button';
      next.disabled = state.page >= totalPages;
      next.addEventListener('click', function () {
        if (state.page < totalPages) {
          state.page++;
          render();
          window.scrollTo({ top: 0, behavior: 'smooth' });
        }
      });

      nav.appendChild(prev);
      nav.appendChild(info);
      nav.appendChild(next);
      return nav;
    }

    function render() {
      root.innerHTML = '';

      if (state.loading) {
        root.appendChild(buildSkeleton());
        return;
      }

      if (state.error) {
        var errBox = el('div', 'bangumi-error');
        errBox.appendChild(el('p', 'bangumi-message', state.error));
        var retryBtn = el('button', 'bangumi-tool-btn', labels.retry);
        retryBtn.type = 'button';
        retryBtn.addEventListener('click', function () { load(true); });
        errBox.appendChild(retryBtn);
        root.appendChild(errBox);
        return;
      }

      if (!state.items.length) {
        root.appendChild(el('p', 'bangumi-message', labels.empty));
        return;
      }

      var counts = getCounts(state.items);
      root.appendChild(buildToolbar(counts));

      var filtered = getFiltered();
      if (!filtered.length) {
        root.appendChild(el('p', 'bangumi-message', labels.empty));
        return;
      }

      var totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
      if (state.page > totalPages) state.page = totalPages;
      var start = (state.page - 1) * PAGE_SIZE;
      var slice = filtered.slice(start, start + PAGE_SIZE);

      if (state.view === 'list') {
        var ul = el('ul', 'bangumi-list');
        slice.forEach(function (item) { ul.appendChild(buildListRow(item)); });
        root.appendChild(ul);
      } else {
        var grid = el('div', 'bangumi-grid');
        slice.forEach(function (item) { grid.appendChild(buildGridCard(item)); });
        root.appendChild(grid);
      }

      var pager = buildPagination(totalPages);
      if (pager) root.appendChild(pager);
    }

    async function load(bypassCache) {
      if (!bypassCache) {
        var cached = readCache(cacheKey);
        if (cached) {
          state.items = cached;
          state.loading = false;
          state.error = '';
          render();
          return;
        }
      }

      state.loading = true;
      state.error = '';
      render();

      try {
        var raw = await fetchCollections(apiUrl, userId, signal);
        if (signal && signal.aborted) return;
        var items = nsfwMode === 'hide'
          ? raw.filter(function (item) { return !isItemNsfw(item); })
          : raw;
        writeCache(cacheKey, items);
        state.items = items;
        state.loading = false;
        render();
      } catch (err) {
        if ((signal && signal.aborted) || (err && err.name === 'AbortError')) return;
        state.loading = false;
        state.error = labels.error;
        render();
      }
    }

    load(false);
  }

  function initBackButton(cfg, signal) {
    var button = document.querySelector('.bangumi-page .back-button');
    if (!button) return;

    function adjust() {
      if (!cfg || !cfg.centeredLayout) {
        button.classList.remove('fixed-position');
        button.style.left = '';
        return;
      }
      var margin = (window.innerWidth - cfg.contentWidth * 16) / 2;
      var baseMinSpace = 11 * 16;
      if (margin >= baseMinSpace + 12) {
        button.classList.add('fixed-position');
        button.style.left = (margin - baseMinSpace) + 'px';
      } else {
        button.classList.remove('fixed-position');
        button.style.left = '';
      }
    }

    adjust();
    window.addEventListener('resize', adjust, { passive: true, signal: signal });
  }

  window.Chiri.register('bangumi', function (ctx) {
    initBackButton(ctx.cfg, ctx.signal);
    var root = document.getElementById('bangumi-root');
    if (!root) return;
    mountBangumi(root, ctx.signal);
  });
})();
