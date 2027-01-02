/* Minimalist Chiri music runtime — hydrates C pre-rendered /partials/music.html */
(function () {
  'use strict';

  function initMusic() {
  if (window.ChiriMusic?.__initialized) return;

  const panel = document.getElementById('music-panel');
  if (!panel) return;
  const el = window.Chiri?.el || ((tag, cls, text) => {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text !== undefined && text !== null) n.textContent = String(text);
    return n;
  });

  const fab = document.getElementById('music-fab');
  const flEl = document.getElementById('floating-lyrics');
  const flViewport = flEl?.querySelector('.floating-lyrics-viewport');
  const flTrack = flEl?.querySelector('.floating-lyrics-track');
  const flCloseBtn = flEl?.querySelector('.floating-lyrics-close');

  let config = {};
  try { config = JSON.parse(document.body.dataset.musicConfig || '{}') || {}; } catch (_) {}

  const STORE_VOL = 'chiri-music-volume', STORE_MODE = 'chiri-music-mode', STORE_SRC = 'chiri-music-source';
  const reduceMotion = Boolean(window.matchMedia?.('(prefers-reduced-motion: reduce)').matches);

  const I18N = {
    loading: ['加载中…', 'Loading…'], loadError: ['歌单加载失败', 'Failed to load playlist'],
    playError: ['播放失败，正在跳过…', 'Playback failed, skipping…'], noLyrics: ['暂无歌词', 'No lyrics'],
    loadingLyrics: ['加载歌词…', 'Loading lyrics…'], failedLyrics: ['歌词加载失败', 'Failed to load lyrics'],
    noSongs: ['歌单为空', 'Playlist is empty'], emptyFilter: ['没有匹配的歌曲', 'No matching tracks'],
    modeList: ['列表循环', 'Repeat all'], modeOne: ['单曲循环', 'Repeat one'], modeRandom: ['随机播放', 'Shuffle'],
    play: ['播放', 'Play'], pause: ['暂停', 'Pause'], noPlaying: ['未在播放', 'Not playing']
  };
  const t = (k) => (I18N[k] ? I18N[k][document.body.dataset.lang === 'en' ? 1 : 0] : k);
  const safeUrl = (u) => (typeof u === 'string' && (/^https?:\/\//i.test(u.trim()) || (u.trim().startsWith('/') && !u.trim().startsWith('//')))) ? u.trim() : '';
  const fmt = (sec) => (!sec || !Number.isFinite(sec)) ? '0:00' : `${Math.floor(sec / 60)}:${String(Math.floor(sec % 60)).padStart(2, '0')}`;
  const readLS = (k) => { try { return localStorage.getItem(k); } catch (_) { return null; } };
  const writeLS = (k, v) => { try { localStorage.setItem(k, v); } catch (_) {} };

  function parseLRC(text) {
    if (!text) return [];
    const out = [], reg = /\[(\d{2}):(\d{2})\.(\d{2,3})\]/g;
    text.split('\n').forEach((line) => {
      const ms = Array.from(line.matchAll(reg));
      const body = ms.length ? line.replace(reg, '').trim() : '';
      if (!body) return;
      ms.forEach((m) => out.push({
        time: parseInt(m[1], 10) * 60 + parseInt(m[2], 10) + parseInt(m[3], 10) / (m[3].length === 3 ? 1000 : 100),
        text: body
      }));
    });
    return out.sort((a, b) => a.time - b.time);
  }

  function stripTranslation(text) {
    const m = text.match(/\s*[(（]([^()（）]+)[)）]\s*$/);
    if (!m) return text;
    const main = text.slice(0, m.index).trim();
    return (main && /[\u4e00-\u9fff]/.test(m[1]) && /[\u3040-\u30ffA-Za-z]/.test(main)) ? main : text;
  }

  /* Bind DOM nodes from C partial */
  const q = (s) => panel.querySelector(s);
  const coverWrap = q('.music-cover'), coverImg = q('.music-cover-img');
  const titleEl = q('.music-title'), artistEl = q('.music-artist');
  const progSlider = q('[data-music-el="prog"]'), progFill = q('[data-music-el="prog-fill"]'), timeEl = q('[data-music-el="time"]');
  const volSlider = q('[data-music-el="vol"]'), volFill = q('[data-music-el="vol-fill"]'), statusEl = q('[data-music-el="status"]');
  const lrcDrawer = q('[data-music-el="lrc-drawer"]'), lrcViewport = q('[data-music-el="lrc-viewport"]');
  const listDrawer = q('[data-music-el="list-drawer"]'), filterInput = q('[data-music-el="filter"]'), playlistEl = q('[data-music-el="playlist"]');
  const lrcBtn = q('[data-music-act="lrc"]'), modeBtn = q('[data-music-act="mode"]'), prevBtn = q('[data-music-act="prev"]');
  const playBtn = q('[data-music-act="play"]'), nextBtn = q('[data-music-act="next"]'), listBtn = q('[data-music-act="list"]'), muteBtn = q('[data-music-act="mute"]');
  const srcBtns = panel.querySelectorAll('[data-music-src]');

  const localHtml = playlistEl.innerHTML;
  const localTracks = Array.from(playlistEl.querySelectorAll('.music-track-item')).map((node) => ({
    name: node.querySelector('.music-track-name')?.textContent || 'Unknown',
    artist: node.querySelector('.music-track-artist')?.textContent || '',
    url: safeUrl(node.dataset.url || ''),
    pic: safeUrl(node.dataset.cover || ''),
    lrc: node.dataset.lrc || ''
  })).filter((x) => Boolean(x.url));

  const hasLocal = config.localEnabled !== false;
  const hasMeting = Boolean(config.metingEnabled && config.meting?.api && config.meting?.id);
  const savedSrc = readLS(STORE_SRC);
  const initSrc = (hasLocal && hasMeting)
    ? (savedSrc === 'meting' ? 'meting' : (savedSrc === 'local' ? 'local' : (config.mode === 'meting' ? 'meting' : 'local')))
    : (hasMeting ? 'meting' : 'local');
  const savedMode = readLS(STORE_MODE);
  const initMode = savedMode !== null
    ? Math.max(0, Math.min(2, parseInt(savedMode, 10) || 0))
    : (config.playMode === 'random' ? 2 : (config.playMode === 'one' ? 1 : 0));
  const savedVol = readLS(STORE_VOL);
  let initVol = savedVol !== null ? Math.max(0, Math.min(1, parseFloat(savedVol))) : (typeof config.volume === 'number' ? config.volume : 0.7);
  if (Number.isNaN(initVol)) initVol = 0.7;

  const audio = el('audio');
  audio.crossOrigin = 'anonymous'; audio.preload = 'none'; audio.style.display = 'none'; audio.volume = initVol;
  document.body.appendChild(audio);

  const state = {
    source: initSrc, listSrc: 'local', cache: { local: localTracks, meting: null }, playlist: initSrc === 'local' ? localTracks : [],
    index: -1, playing: false, mode: initMode, volume: initVol, muted: false,
    lyrics: [], lrcStatus: 'none', lrcIdx: -1,
    open: false, activated: false, lrcOpen: false, listOpen: false,
    ver: 0, sver: 0, urls: [], urlIdx: 0, skipTimer: null,
    flArmed: false, flVisible: false, flWasPlaying: false
  };

  /* Sync Helpers */
  const setStatus = (s) => { statusEl.textContent = s || ''; };

  function syncModeUI() {
    ['list', 'one', 'random'].forEach((k, i) => {
      const ico = modeBtn.querySelector('.ico-mode-' + k);
      if (ico) ico.style.display = i === state.mode ? '' : 'none';
    });
    const lbl = t(['modeList', 'modeOne', 'modeRandom'][state.mode]);
    modeBtn.title = lbl; modeBtn.setAttribute('aria-label', lbl);
  }

  function syncPlayUI() {
    const p = state.playing;
    const ip = playBtn.querySelector('.ico-play'), ia = playBtn.querySelector('.ico-pause');
    if (ip) ip.style.display = p ? 'none' : '';
    if (ia) ia.style.display = p ? '' : 'none';
    playBtn.title = t(p ? 'pause' : 'play');
    playBtn.setAttribute('aria-label', playBtn.title);
    coverImg.classList.toggle('is-spinning', p);
    fab?.classList.toggle('is-playing', p);
    const hdr = document.getElementById('music-toggle');
    if (hdr) {
      hdr.classList.toggle('is-playing', p);
      hdr.classList.toggle('is-open', state.open);
      hdr.setAttribute('aria-expanded', state.open ? 'true' : 'false');
    }
  }

  function syncVolUI() {
    const pct = state.muted ? 0 : Math.round(state.volume * 100);
    volFill.style.width = pct + '%';
    volSlider.setAttribute('aria-valuenow', String(pct));
    const off = state.muted || state.volume === 0;
    const wave = muteBtn.querySelector('.vol-wave'), mute = muteBtn.querySelector('.vol-mute');
    if (wave) wave.style.display = off ? 'none' : '';
    if (mute) mute.style.display = off ? '' : 'none';
  }

  const syncSrcUI = () => srcBtns.forEach((b) => b.classList.toggle('is-active', b.dataset.musicSrc === state.source));

  function syncTrackUI() {
    const tr = state.playlist[state.index];
    if (!tr) {
      titleEl.textContent = t('noPlaying'); artistEl.textContent = '';
      coverWrap.classList.remove('has-img'); coverImg.removeAttribute('src');
      return;
    }
    titleEl.textContent = tr.name || 'Unknown';
    artistEl.textContent = tr.artist || '';
    if (tr.pic) {
      coverImg.referrerPolicy = state.source === 'meting' ? 'no-referrer' : 'strict-origin-when-cross-origin';
      if (coverImg.getAttribute('src') !== tr.pic) coverImg.src = tr.pic;
    } else {
      coverWrap.classList.remove('has-img'); coverImg.removeAttribute('src');
    }
  }

  function syncPos() {
    const hdr = document.getElementById('music-toggle');
    if (!hdr) {
      panel.classList.add('is-fab-anchor'); panel.style.top = panel.style.right = '';
      fab?.classList.toggle('is-visible', state.activated);
      return;
    }
    fab?.classList.remove('is-visible');
    panel.classList.remove('is-fab-anchor');
    if (window.innerWidth <= 768) { panel.style.top = panel.style.right = ''; return; }
    const r = hdr.getBoundingClientRect();
    panel.style.top = Math.max(12, Math.round(r.bottom + 10)) + 'px';
    panel.style.right = Math.max(16, Math.round(window.innerWidth - r.right)) + 'px';
  }

  coverImg.addEventListener('error', () => coverWrap.classList.remove('has-img'));
  coverImg.addEventListener('load', () => { if (coverImg.getAttribute('src')) coverWrap.classList.add('has-img'); });

  /* Lyrics & Floating Lyrics */
  const syncFlOffset = () => { if (flEl && state.flVisible) document.body.style.setProperty('--floating-lyrics-height', flEl.offsetHeight + 'px'); };

  function scrollCenter(viewport, item, immediate) {
    if (!viewport || !item || !viewport.clientHeight) return;
    const top = Math.max(0, item.offsetTop - (viewport.clientHeight - item.offsetHeight) / 2);
    if (immediate || reduceMotion) viewport.scrollTop = top;
    else viewport.scrollTo({ top, behavior: 'smooth' });
  }

  function syncFlVisible() {
    if (!flEl) return;
    const next = Boolean(state.flArmed && state.lyrics.length > 0);
    if (next === state.flVisible) return;
    state.flVisible = next;
    flEl.classList.toggle('is-visible', next);
    document.body.classList.toggle('floating-lyrics-visible', next);
    if (next) {
      syncFlOffset();
      if (state.lrcIdx >= 0) scrollCenter(flViewport, flTrack?.querySelector(`.floating-lyrics-line[data-index="${state.lrcIdx}"]`), true);
    } else {
      document.body.style.removeProperty('--floating-lyrics-height');
    }
  }

  function renderLyrics() {
    if (lrcViewport) lrcViewport.textContent = '';
    if (flTrack) flTrack.textContent = '';
    if (!state.lyrics.length) {
      if (lrcViewport) {
        const msg = state.lrcStatus === 'loading' ? t('loadingLyrics') : (state.lrcStatus === 'failed' ? t('failedLyrics') : t('noLyrics'));
        lrcViewport.appendChild(el('div', 'music-lyrics-empty', msg));
      }
      syncFlVisible();
      return;
    }
    const df = lrcViewport ? document.createDocumentFragment() : null;
    const ff = flTrack ? document.createDocumentFragment() : null;
    state.lyrics.forEach((line, i) => {
      if (df) {
        const d = el('div', 'music-lyrics-line', line.text);
        d.dataset.index = String(i);
        d.addEventListener('click', () => { seekTime(line.time); if (audio.paused) togglePlay(); });
        df.appendChild(d);
      }
      if (ff) {
        const f = el('div', 'floating-lyrics-line', stripTranslation(line.text));
        f.dataset.index = String(i);
        ff.appendChild(f);
      }
    });
    if (df) lrcViewport.appendChild(df);
    if (ff) flTrack.appendChild(ff);
    if (state.lrcIdx >= 0) setLrcIdx(state.lrcIdx, true);
    syncFlVisible();
  }

  function setLrcIdx(idx, immediate) {
    state.lrcIdx = idx;
    const syncList = (root, cls, viewport, shouldScroll) => {
      if (!root) return;
      root.querySelector(`.${cls}.is-active`)?.classList.remove('is-active');
      const cur = idx >= 0 ? root.querySelector(`.${cls}[data-index="${idx}"]`) : null;
      if (cur) { cur.classList.add('is-active'); if (shouldScroll) scrollCenter(viewport, cur, immediate); }
    };
    syncList(lrcViewport, 'music-lyrics-line', lrcViewport, state.lrcOpen);
    syncList(flTrack, 'floating-lyrics-line', flViewport, state.flVisible);
  }

  /* Playlist & Filter */
  function highlightTrack() {
    const prev = playlistEl.querySelector('.music-track-item.is-active');
    if (prev) { prev.classList.remove('is-active'); prev.setAttribute('aria-selected', 'false'); }
    const cur = playlistEl.querySelector(`.music-track-item[data-index="${state.index}"]`);
    if (cur) {
      cur.classList.add('is-active'); cur.setAttribute('aria-selected', 'true');
      if (state.listOpen) cur.scrollIntoView({ block: 'nearest' });
    }
  }

  function applyFilter() {
    const qStr = (filterInput.value || '').trim().toLowerCase();
    const items = playlistEl.querySelectorAll('.music-track-item');
    let shown = 0;
    items.forEach((node) => { const hit = !qStr || node.textContent.toLowerCase().includes(qStr); node.hidden = !hit; if (hit) shown++; });
    let empty = playlistEl.querySelector('.music-filter-empty');
    if (items.length && !shown) {
      if (!empty) { empty = el('div', 'music-lyrics-empty music-filter-empty'); playlistEl.appendChild(empty); }
      empty.textContent = t('emptyFilter');
    } else empty?.remove();
  }

  function renderMetingList(list) {
    const frag = document.createDocumentFragment();
    list.forEach((tr, i) => {
      const b = el('button', 'music-track-item');
      b.type = 'button'; b.dataset.index = String(i);
      b.setAttribute('role', 'option'); b.setAttribute('aria-selected', 'false');
      b.append(el('span', 'music-track-name', tr.name), el('span', 'music-track-artist', tr.artist));
      frag.appendChild(b);
    });
    playlistEl.replaceChildren(frag);
    state.listSrc = 'meting';
    applyFilter();
  }

  playlistEl.addEventListener('click', (e) => {
    const btn = e.target?.closest?.('.music-track-item');
    if (!btn) return;
    const idx = parseInt(btn.dataset.index, 10);
    if (!Number.isNaN(idx)) (idx === state.index && !audio.paused) ? togglePlay() : loadTrack(idx, true);
  });

  /* Meting Fetching */
  async function fetchMeting() {
    if (!hasMeting) throw new Error('No Meting');
    const m = config.meting;
    const apis = [m.api, ...(Array.isArray(m.fallbackApis) ? m.fallbackApis : [])];
    for (const tpl of apis) {
      let u = String(tpl || '')
        .replace(':server', encodeURIComponent(m.server || 'tencent'))
        .replace(':type', encodeURIComponent(m.type || 'playlist'))
        .replace(':id', encodeURIComponent(m.id || ''))
        .replace(':r', String(Math.random()));
      if (m.auth) u += '&auth=' + encodeURIComponent(m.auth);
      if (!safeUrl(u)) continue;
      try {
        const r = await fetch(u);
        if (!r.ok) continue;
        const data = await r.json();
        if (!Array.isArray(data) || !data.length) continue;
        return data.map((it) => ({
          name: it.title || it.name || 'Unknown',
          artist: it.author || it.artist || '',
          url: safeUrl(it.url),
          pic: safeUrl(it.pic || it.cover),
          lrc: it.lrc || ''
        })).filter((x) => Boolean(x.url));
      } catch (_) {}
    }
    throw new Error('All APIs failed');
  }

  function switchSource(src, autoPlay) {
    if (!hasLocal && !hasMeting) { state.playlist = []; setStatus(t('noSongs')); syncTrackUI(); return; }
    state.source = (src === 'meting' && hasMeting) ? 'meting' : (hasLocal ? 'local' : 'meting');
    if (hasLocal && hasMeting) writeLS(STORE_SRC, state.source);
    syncSrcUI();
    const sv = ++state.sver;
    const pickFirst = (len) => state.mode === 2 ? Math.floor(Math.random() * len) : 0;

    if (state.source === 'local') {
      state.playlist = localTracks;
      if (state.listSrc !== 'local') { playlistEl.innerHTML = localHtml; state.listSrc = 'local'; }
      applyFilter();
      setStatus(localTracks.length ? '' : t('noSongs'));
      localTracks.length ? loadTrack(pickFirst(localTracks.length), autoPlay) : syncTrackUI();
      return;
    }
    if (state.cache.meting?.length) {
      state.playlist = state.cache.meting; renderMetingList(state.playlist); setStatus('');
      loadTrack(pickFirst(state.playlist.length), autoPlay);
      return;
    }
    setStatus(t('loading'));
    fetchMeting().then((list) => {
      if (sv !== state.sver) return;
      state.cache.meting = state.playlist = list;
      renderMetingList(list);
      setStatus(list.length ? '' : t('noSongs'));
      if (list.length) loadTrack(pickFirst(list.length), autoPlay);
    }).catch(() => { if (sv === state.sver) setStatus(t('loadError')); });
  }

  /* Audio Engine */
  function buildUrls(tr) {
    const urls = [tr.url];
    if (hasMeting && Array.isArray(config.meting.fallbackApis)) {
      const mid = tr.url.match(/[?&]id=([^&]+)/), msv = tr.url.match(/[?&]server=([^&]+)/);
      if (mid && msv) {
        config.meting.fallbackApis.forEach((fb) => {
          const u = safeUrl(String(fb).replace(':server', msv[1]).replace(':type', 'url').replace(':id', mid[1]));
          if (u && !urls.includes(u)) urls.push(u);
        });
      }
    }
    return urls;
  }

  function loadLyrics(tr, ver) {
    state.lyrics = []; state.lrcIdx = -1;
    if (!lrcViewport && !flTrack) return;
    if (!tr?.lrc) { state.lrcStatus = 'none'; renderLyrics(); return; }
    const isUrl = /^(https?:)?\/\//i.test(tr.lrc) || tr.lrc.startsWith('/') || /\.(lrc|txt)(\?|#|$)/i.test(tr.lrc);
    if (!isUrl) { state.lyrics = parseLRC(tr.lrc); state.lrcStatus = state.lyrics.length ? 'loaded' : 'none'; renderLyrics(); return; }
    const u = safeUrl(tr.lrc);
    if (!u) { state.lrcStatus = 'none'; renderLyrics(); return; }
    state.lrcStatus = 'loading'; renderLyrics();
    fetch(u).then((r) => { if (!r.ok) throw 0; return r.text(); }).then((txt) => {
      if (ver !== state.ver) return;
      state.lyrics = parseLRC(txt); state.lrcStatus = state.lyrics.length ? 'loaded' : 'none'; renderLyrics();
    }).catch(() => {
      if (ver !== state.ver) return;
      state.lyrics = []; state.lrcStatus = 'failed'; renderLyrics();
    });
  }

  function tryUrl(autoPlay, ver) {
    const u = ver === state.ver ? state.urls[state.urlIdx] : null;
    if (!u) return;
    audio.src = u;
    if (!autoPlay) { emitPlay(false); return; }
    audio.play().then(() => { if (ver === state.ver) { setStatus(''); emitPlay(true); } })
      .catch((e) => { if (ver === state.ver && e?.name !== 'AbortError') emitPlay(false); });
  }

  function loadTrack(idx, autoPlay) {
    if (!state.playlist.length || idx < 0 || idx >= state.playlist.length) return;
    state.index = idx;
    const tr = state.playlist[idx], ver = ++state.ver;
    if (state.skipTimer) { clearTimeout(state.skipTimer); state.skipTimer = null; }
    setStatus(''); progFill.style.width = '0%'; progSlider.setAttribute('aria-valuenow', '0'); timeEl.textContent = '0:00 / 0:00';
    state.urls = buildUrls(tr); state.urlIdx = 0;
    syncTrackUI(); highlightTrack();
    if ('mediaSession' in navigator && window.MediaMetadata) {
      try {
        navigator.mediaSession.metadata = new MediaMetadata({
          title: tr.name || '', artist: tr.artist || '',
          artwork: tr.pic ? [{ src: new URL(tr.pic, location.href).href, sizes: '256x256' }] : []
        });
      } catch (_) {}
    }
    loadLyrics(tr, ver);
    tryUrl(autoPlay, ver);
  }

  function emitPlay(playing) {
    state.playing = playing;
    if (playing && !state.flWasPlaying) state.flArmed = true;
    state.flWasPlaying = playing;
    if ('mediaSession' in navigator) { try { navigator.mediaSession.playbackState = playing ? 'playing' : 'paused'; } catch (_) {} }
    syncPlayUI(); syncFlVisible();
  }

  function togglePlay() {
    state.activated = true;
    if (!state.playlist.length) { switchSource(state.source, true); return; }
    if (audio.paused) {
      if (!audio.src && state.urls.length) { tryUrl(true, state.ver); return; }
      audio.play().then(() => { setStatus(''); emitPlay(true); }).catch((e) => { if (e?.name !== 'AbortError') setStatus(t('playError')); });
    } else { audio.pause(); emitPlay(false); }
  }

  const pickTrack = (delta) => {
    const len = state.playlist.length;
    if (state.mode === 2 && len > 1) {
      let x; do { x = Math.floor(Math.random() * len); } while (x === state.index);
      return x;
    }
    return (state.index + delta + len) % len;
  };
  const nextTrack = (auto) => {
    if (!state.playlist.length) return;
    if (state.mode === 1 && auto) { audio.currentTime = 0; audio.play().catch(() => {}); return; }
    loadTrack(pickTrack(1), true);
  };
  const prevTrack = () => { if (state.playlist.length) loadTrack(pickTrack(-1), true); };
  const seekTime = (s) => { if (audio.duration && !Number.isNaN(audio.duration)) audio.currentTime = Math.max(0, Math.min(s, audio.duration)); };

  function bindSlider(node, cb) {
    let drag = false;
    const calc = (ev) => { const r = node.getBoundingClientRect(); return r.width ? Math.max(0, Math.min(1, (ev.clientX - r.left) / r.width)) : 0; };
    node.addEventListener('pointerdown', (ev) => { drag = true; try { node.setPointerCapture(ev.pointerId); } catch (_) {} cb(calc(ev)); });
    node.addEventListener('pointermove', (ev) => { if (drag) cb(calc(ev)); });
    node.addEventListener('pointerup', () => { drag = false; });
    node.addEventListener('pointercancel', () => { drag = false; });
  }

  bindSlider(progSlider, (p) => { if (audio.duration && !Number.isNaN(audio.duration)) audio.currentTime = p * audio.duration; });
  bindSlider(volSlider, (v) => { state.volume = v; state.muted = false; audio.volume = v; audio.muted = false; writeLS(STORE_VOL, String(v)); syncVolUI(); });

  audio.addEventListener('play', () => emitPlay(true));
  audio.addEventListener('pause', () => emitPlay(false));
  audio.addEventListener('loadedmetadata', () => { timeEl.textContent = `${fmt(audio.currentTime)} / ${fmt(audio.duration)}`; });
  audio.addEventListener('timeupdate', () => {
    if (!audio.duration || Number.isNaN(audio.duration)) return;
    const ct = audio.currentTime, dur = audio.duration, pct = Math.min(100, Math.max(0, ct / dur * 100));
    progFill.style.width = pct + '%';
    progSlider.setAttribute('aria-valuenow', String(Math.round(pct)));
    timeEl.textContent = `${fmt(ct)} / ${fmt(dur)}`;
    if (state.lyrics.length) {
      let idx = -1;
      for (let i = 0; i < state.lyrics.length && ct >= state.lyrics[i].time; i++) idx = i;
      if (idx !== state.lrcIdx) setLrcIdx(idx, false);
    }
  });
  audio.addEventListener('ended', () => nextTrack(true));
  audio.addEventListener('error', () => {
    if (!audio.getAttribute('src')) return;
    emitPlay(false);
    if (state.urlIdx < state.urls.length - 1) { state.urlIdx++; tryUrl(true, state.ver); return; }
    setStatus(t('playError'));
    const ver = state.ver;
    clearTimeout(state.skipTimer);
    state.skipTimer = setTimeout(() => { if (ver === state.ver && state.playlist.length > 1) nextTrack(true); }, 2000);
  });

  if ('mediaSession' in navigator) {
    [['play', togglePlay], ['pause', togglePlay], ['previoustrack', prevTrack], ['nexttrack', () => nextTrack(false)]].forEach(([a, fn]) => {
      try { navigator.mediaSession.setActionHandler(a, fn); } catch (_) {}
    });
  }

  /* Controls & Panel Lifecycle */
  playBtn.addEventListener('click', togglePlay);
  prevBtn.addEventListener('click', prevTrack);
  nextBtn.addEventListener('click', () => nextTrack(false));
  modeBtn.addEventListener('click', () => { state.mode = (state.mode + 1) % 3; writeLS(STORE_MODE, String(state.mode)); syncModeUI(); });
  muteBtn.addEventListener('click', () => { state.muted = !state.muted; audio.muted = state.muted; syncVolUI(); });
  if (lrcBtn && lrcDrawer) {
    lrcBtn.addEventListener('click', () => {
      state.lrcOpen = !state.lrcOpen;
      lrcDrawer.classList.toggle('is-open', state.lrcOpen);
      lrcBtn.classList.toggle('is-active', state.lrcOpen);
      if (state.lrcOpen && state.lrcIdx >= 0) setLrcIdx(state.lrcIdx, true);
    });
  }
  listBtn.addEventListener('click', () => {
    state.listOpen = !state.listOpen;
    listDrawer.classList.toggle('is-open', state.listOpen);
    listBtn.classList.toggle('is-active', state.listOpen);
    if (state.listOpen) highlightTrack();
  });
  filterInput.addEventListener('input', applyFilter);
  srcBtns.forEach((b) => b.addEventListener('click', () => { if (b.dataset.musicSrc !== state.source) switchSource(b.dataset.musicSrc, state.playing); }));
  fab?.addEventListener('click', (e) => { e.stopPropagation(); togglePanel(); });
  flCloseBtn?.addEventListener('click', () => { state.flArmed = false; syncFlVisible(); flCloseBtn.blur(); });

  const openPanel = () => {
    state.activated = true; state.open = true; syncPos(); void panel.offsetWidth;
    panel.classList.add('is-open'); syncPlayUI();
    if (state.index < 0) switchSource(state.source, false);
  };
  const closePanel = () => { if (!state.open) return; state.open = false; panel.classList.remove('is-open'); syncPlayUI(); };
  const togglePanel = () => state.open ? closePanel() : openPanel();

  document.addEventListener('click', (e) => {
    if (!state.open) return;
    const hdr = document.getElementById('music-toggle');
    if (panel.contains(e.target) || fab?.contains(e.target) || hdr?.contains(e.target)) return;
    closePanel();
  });
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape' && state.open) closePanel(); });
  window.addEventListener('resize', () => {
    syncPos(); syncFlOffset();
    if (state.flVisible && state.lrcIdx >= 0) scrollCenter(flViewport, flTrack?.querySelector(`.floating-lyrics-line[data-index="${state.lrcIdx}"]`), true);
  });

  const syncPage = () => { syncModeUI(); syncVolUI(); syncSrcUI(); syncPlayUI(); syncPos(); };
  syncPage();
  window.ChiriMusic = { __initialized: true, togglePanel, openPanel, closePanel, togglePlay, syncPage };
  }

  window.ChiriMusicInit = initMusic;
  initMusic();
})();
