/* Minimalist Chiri music runtime — hydrates C pre-rendered /partials/music.html */
(function () {
  'use strict';

  if (window.ChiriMusic && window.ChiriMusic.__initialized) return;

  var panel = document.getElementById('music-panel');
  if (!panel) return;

  var fab = document.getElementById('music-fab');
  var flEl = document.getElementById('floating-lyrics');
  var flViewport = flEl ? flEl.querySelector('.floating-lyrics-viewport') : null;
  var flTrack = flEl ? flEl.querySelector('.floating-lyrics-track') : null;
  var flCloseBtn = flEl ? flEl.querySelector('.floating-lyrics-close') : null;

  var config = {};
  try { config = JSON.parse(document.body.dataset.musicConfig || '{}') || {}; } catch (_) {}

  var STORE_VOL = 'chiri-music-volume';
  var STORE_MODE = 'chiri-music-mode';
  var STORE_SRC = 'chiri-music-source';
  var reduceMotion = !!(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches);

  function t(k) {
    var en = document.body.dataset.lang === 'en';
    var map = {
      loading: en ? 'Loading…' : '加载中…',
      loadError: en ? 'Failed to load playlist' : '歌单加载失败',
      playError: en ? 'Playback failed, skipping…' : '播放失败，正在跳过…',
      noLyrics: en ? 'No lyrics' : '暂无歌词',
      loadingLyrics: en ? 'Loading lyrics…' : '加载歌词…',
      failedLyrics: en ? 'Failed to load lyrics' : '歌词加载失败',
      noSongs: en ? 'Playlist is empty' : '歌单为空',
      emptyFilter: en ? 'No matching tracks' : '没有匹配的歌曲',
      modeList: en ? 'Repeat all' : '列表循环',
      modeOne: en ? 'Repeat one' : '单曲循环',
      modeRandom: en ? 'Shuffle' : '随机播放',
      play: en ? 'Play' : '播放',
      pause: en ? 'Pause' : '暂停',
      noPlaying: en ? 'Not playing' : '未在播放'
    };
    return map[k] || k;
  }

  function safeUrl(u) {
    if (!u || typeof u !== 'string') return '';
    u = u.trim();
    return (/^https?:\/\//i.test(u) || (u.startsWith('/') && !u.startsWith('//'))) ? u : '';
  }

  function fmt(sec) {
    if (!sec || isNaN(sec) || !isFinite(sec)) return '0:00';
    var m = Math.floor(sec / 60), s = Math.floor(sec % 60);
    return m + ':' + (s < 10 ? '0' : '') + s;
  }

  function readLS(k) { try { return localStorage.getItem(k); } catch (_) { return null; } }
  function writeLS(k, v) { try { localStorage.setItem(k, v); } catch (_) {} }

  function parseLRC(text) {
    if (!text) return [];
    var out = [], reg = /\[(\d{2}):(\d{2})\.(\d{2,3})\]/g;
    text.split('\n').forEach(function (line) {
      var ms = Array.from(line.matchAll(reg));
      if (!ms.length) return;
      var body = line.replace(reg, '').trim();
      if (!body) return;
      ms.forEach(function (m) {
        var frac = m[3];
        out.push({
          time: parseInt(m[1], 10) * 60 + parseInt(m[2], 10) + parseInt(frac, 10) / (frac.length === 3 ? 1000 : 100),
          text: body
        });
      });
    });
    return out.sort(function (a, b) { return a.time - b.time; });
  }

  function stripTranslation(text) {
    var m = text.match(/\s*[(（]([^()（）]+)[)）]\s*$/);
    if (!m) return text;
    var main = text.slice(0, m.index).trim();
    return (main && /[\u4e00-\u9fff]/.test(m[1]) && /[\u3040-\u30ffA-Za-z]/.test(main)) ? main : text;
  }

  /* Bind DOM nodes created by C partial */
  var coverWrap = panel.querySelector('.music-cover');
  var coverImg = panel.querySelector('.music-cover-img');
  var titleEl = panel.querySelector('.music-title');
  var artistEl = panel.querySelector('.music-artist');
  var progSlider = panel.querySelector('[data-music-el="prog"]');
  var progFill = panel.querySelector('[data-music-el="prog-fill"]');
  var timeEl = panel.querySelector('[data-music-el="time"]');
  var volSlider = panel.querySelector('[data-music-el="vol"]');
  var volFill = panel.querySelector('[data-music-el="vol-fill"]');
  var statusEl = panel.querySelector('[data-music-el="status"]');
  var lrcDrawer = panel.querySelector('[data-music-el="lrc-drawer"]');
  var lrcViewport = panel.querySelector('[data-music-el="lrc-viewport"]');
  var listDrawer = panel.querySelector('[data-music-el="list-drawer"]');
  var filterInput = panel.querySelector('[data-music-el="filter"]');
  var playlistEl = panel.querySelector('[data-music-el="playlist"]');
  var lrcBtn = panel.querySelector('[data-music-act="lrc"]');
  var modeBtn = panel.querySelector('[data-music-act="mode"]');
  var prevBtn = panel.querySelector('[data-music-act="prev"]');
  var playBtn = panel.querySelector('[data-music-act="play"]');
  var nextBtn = panel.querySelector('[data-music-act="next"]');
  var listBtn = panel.querySelector('[data-music-act="list"]');
  var muteBtn = panel.querySelector('[data-music-act="mute"]');
  var srcBtns = panel.querySelectorAll('[data-music-src]');

  var localHtml = playlistEl.innerHTML;
  var localTracks = Array.from(playlistEl.querySelectorAll('.music-track-item')).map(function (el) {
    var nameEl = el.querySelector('.music-track-name');
    var artEl = el.querySelector('.music-track-artist');
    return {
      name: nameEl ? nameEl.textContent : 'Unknown',
      artist: artEl ? artEl.textContent : '',
      url: safeUrl(el.dataset.url || ''),
      pic: safeUrl(el.dataset.cover || ''),
      lrc: el.dataset.lrc || ''
    };
  }).filter(function (x) { return !!x.url; });

  var hasLocal = config.localEnabled !== false;
  var hasMeting = !!(config.metingEnabled && config.meting && config.meting.api && config.meting.id);
  var savedSrc = readLS(STORE_SRC);
  var initSrc = 'local';
  if (hasLocal && hasMeting) {
    initSrc = savedSrc === 'meting' ? 'meting' : (savedSrc === 'local' ? 'local' : (config.mode === 'meting' ? 'meting' : 'local'));
  } else if (hasMeting) {
    initSrc = 'meting';
  } else if (hasLocal) {
    initSrc = 'local';
  }
  var savedMode = readLS(STORE_MODE);
  var initMode = savedMode !== null ? Math.max(0, Math.min(2, parseInt(savedMode, 10) || 0)) : (config.playMode === 'random' ? 2 : (config.playMode === 'one' ? 1 : 0));
  var savedVol = readLS(STORE_VOL);
  var initVol = savedVol !== null ? Math.max(0, Math.min(1, parseFloat(savedVol))) : (typeof config.volume === 'number' ? config.volume : 0.7);
  if (isNaN(initVol)) initVol = 0.7;

  var audio = document.createElement('audio');
  audio.crossOrigin = 'anonymous';
  audio.preload = 'none';
  audio.style.display = 'none';
  audio.volume = initVol;
  document.body.appendChild(audio);

  var state = {
    source: initSrc,
    cache: { local: localTracks, meting: null },
    playlist: initSrc === 'local' ? localTracks : [],
    index: -1,
    playing: false,
    mode: initMode,
    volume: initVol,
    muted: false,
    lyrics: [],
    lrcStatus: 'none',
    lrcIdx: -1,
    open: false,
    lrcOpen: false,
    listOpen: false,
    ver: 0,
    sver: 0,
    urls: [],
    urlIdx: 0,
    skipTimer: null,
    flArmed: false,
    flVisible: false,
    flWasPlaying: false
  };

  /* ── Sync Helpers ──────────────────────────────────────── */
  function setStatus(s) { statusEl.textContent = s || ''; }

  function syncModeUI() {
    var keys = ['list', 'one', 'random'];
    keys.forEach(function (k, i) {
      var ico = modeBtn.querySelector('.ico-mode-' + k);
      if (ico) ico.style.display = i === state.mode ? '' : 'none';
    });
    var lbl = state.mode === 1 ? t('modeOne') : (state.mode === 2 ? t('modeRandom') : t('modeList'));
    modeBtn.title = lbl;
    modeBtn.setAttribute('aria-label', lbl);
  }

  function syncPlayUI() {
    var p = state.playing;
    var ip = playBtn.querySelector('.ico-play'), ia = playBtn.querySelector('.ico-pause');
    if (ip) ip.style.display = p ? 'none' : '';
    if (ia) ia.style.display = p ? '' : 'none';
    playBtn.title = p ? t('pause') : t('play');
    playBtn.setAttribute('aria-label', playBtn.title);
    coverImg.classList.toggle('is-spinning', p);
    if (fab) fab.classList.toggle('is-playing', p);
    var hdr = document.getElementById('music-toggle');
    if (hdr) {
      hdr.classList.toggle('is-playing', p);
      hdr.classList.toggle('is-open', state.open);
      hdr.setAttribute('aria-expanded', state.open ? 'true' : 'false');
    }
  }

  function syncVolUI() {
    var pct = state.muted ? 0 : Math.round(state.volume * 100);
    volFill.style.width = pct + '%';
    volSlider.setAttribute('aria-valuenow', String(pct));
    var wave = muteBtn.querySelector('.vol-wave'), mute = muteBtn.querySelector('.vol-mute');
    var off = state.muted || state.volume === 0;
    if (wave) wave.style.display = off ? 'none' : '';
    if (mute) mute.style.display = off ? '' : 'none';
  }

  function syncSrcUI() {
    srcBtns.forEach(function (b) {
      b.classList.toggle('is-active', b.dataset.musicSrc === state.source);
    });
  }

  function syncTrackUI() {
    var tr = state.playlist[state.index];
    if (!tr) {
      titleEl.textContent = t('noPlaying');
      artistEl.textContent = '';
      coverWrap.classList.remove('has-img');
      coverImg.removeAttribute('src');
      return;
    }
    titleEl.textContent = tr.name || 'Unknown';
    artistEl.textContent = tr.artist || '';
    if (tr.pic) {
      coverImg.referrerPolicy = state.source === 'meting' ? 'no-referrer' : 'strict-origin-when-cross-origin';
      if (coverImg.getAttribute('src') !== tr.pic) coverImg.src = tr.pic;
    } else {
      coverWrap.classList.remove('has-img');
      coverImg.removeAttribute('src');
    }
  }

  function syncPos() {
    var hdr = document.getElementById('music-toggle');
    if (!hdr) {
      panel.classList.add('is-fab-anchor');
      panel.style.top = '';
      panel.style.right = '';
      if (fab) fab.classList.add('is-visible');
      return;
    }
    if (fab) fab.classList.remove('is-visible');
    panel.classList.remove('is-fab-anchor');
    if (window.innerWidth <= 768) {
      panel.style.top = '';
      panel.style.right = '';
      return;
    }
    var r = hdr.getBoundingClientRect();
    panel.style.top = Math.max(12, Math.round(r.bottom + 10)) + 'px';
    panel.style.right = Math.max(16, Math.round(window.innerWidth - r.right)) + 'px';
  }

  coverImg.addEventListener('error', function () { coverWrap.classList.remove('has-img'); });
  coverImg.addEventListener('load', function () { if (coverImg.getAttribute('src')) coverWrap.classList.add('has-img'); });

  /* ── Lyrics & Floating Lyrics ──────────────────────────── */
  function syncFlOffset() {
    if (flEl && state.flVisible) document.body.style.setProperty('--floating-lyrics-height', flEl.offsetHeight + 'px');
  }

  function scrollFl(idx, immediate) {
    if (!flEl || !flViewport || !flTrack) return;
    var el = flTrack.querySelector('.floating-lyrics-line[data-index="' + idx + '"]');
    if (!el || !flViewport.clientHeight) return;
    var top = Math.max(0, el.offsetTop - (flViewport.clientHeight - el.offsetHeight) / 2);
    if (immediate || reduceMotion) flViewport.scrollTop = top;
    else flViewport.scrollTo({ top: top, behavior: 'smooth' });
  }

  function syncFlVisible() {
    if (!flEl) return;
    var next = !!(state.flArmed && state.lyrics.length > 0);
    if (next === state.flVisible) return;
    state.flVisible = next;
    flEl.classList.toggle('is-visible', next);
    document.body.classList.toggle('floating-lyrics-visible', next);
    if (next) {
      syncFlOffset();
      if (state.lrcIdx >= 0) scrollFl(state.lrcIdx, true);
    } else {
      document.body.style.removeProperty('--floating-lyrics-height');
    }
  }

  function renderLyrics() {
    if (lrcViewport) lrcViewport.textContent = '';
    if (flTrack) flTrack.textContent = '';
    if (!state.lyrics.length) {
      if (lrcViewport) {
        var em = document.createElement('div');
        em.className = 'music-lyrics-empty';
        em.textContent = state.lrcStatus === 'loading' ? t('loadingLyrics') : (state.lrcStatus === 'failed' ? t('failedLyrics') : t('noLyrics'));
        lrcViewport.appendChild(em);
      }
      syncFlVisible();
      return;
    }
    var df = lrcViewport ? document.createDocumentFragment() : null;
    var ff = flTrack ? document.createDocumentFragment() : null;
    state.lyrics.forEach(function (line, i) {
      if (df) {
        var d = document.createElement('div');
        d.className = 'music-lyrics-line';
        d.dataset.index = String(i);
        d.textContent = line.text;
        d.addEventListener('click', function () { seekTime(line.time); if (audio.paused) togglePlay(); });
        df.appendChild(d);
      }
      if (ff) {
        var f = document.createElement('div');
        f.className = 'floating-lyrics-line';
        f.dataset.index = String(i);
        f.textContent = stripTranslation(line.text);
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
    if (lrcViewport) {
      var prev = lrcViewport.querySelector('.music-lyrics-line.is-active');
      if (prev) prev.classList.remove('is-active');
      var cur = idx >= 0 ? lrcViewport.querySelector('.music-lyrics-line[data-index="' + idx + '"]') : null;
      if (cur) {
        cur.classList.add('is-active');
        if (state.lrcOpen) {
          var top = Math.max(0, cur.offsetTop - (lrcViewport.clientHeight - cur.offsetHeight) / 2);
          if (immediate || reduceMotion) lrcViewport.scrollTop = top;
          else lrcViewport.scrollTo({ top: top, behavior: 'smooth' });
        }
      }
    }
    if (flTrack) {
      var pf = flTrack.querySelector('.floating-lyrics-line.is-active');
      if (pf) pf.classList.remove('is-active');
      var cf = idx >= 0 ? flTrack.querySelector('.floating-lyrics-line[data-index="' + idx + '"]') : null;
      if (cf) cf.classList.add('is-active');
      if (idx >= 0 && state.flVisible) scrollFl(idx, immediate);
    }
  }

  /* ── Playlist (Event Delegation + DOM Filter) ──────────── */
  function highlightTrack() {
    var prev = playlistEl.querySelector('.music-track-item.is-active');
    if (prev) { prev.classList.remove('is-active'); prev.setAttribute('aria-selected', 'false'); }
    var cur = playlistEl.querySelector('.music-track-item[data-index="' + state.index + '"]');
    if (cur) {
      cur.classList.add('is-active');
      cur.setAttribute('aria-selected', 'true');
      if (state.listOpen) cur.scrollIntoView({ block: 'nearest' });
    }
  }

  function applyFilter() {
    var q = (filterInput.value || '').trim().toLowerCase();
    var items = playlistEl.querySelectorAll('.music-track-item');
    var shown = 0;
    items.forEach(function (el) {
      var hit = !q || el.textContent.toLowerCase().indexOf(q) !== -1;
      el.hidden = !hit;
      if (hit) shown++;
    });
    var empty = playlistEl.querySelector('.music-filter-empty');
    if (items.length && !shown) {
      if (!empty) {
        empty = document.createElement('div');
        empty.className = 'music-lyrics-empty music-filter-empty';
        playlistEl.appendChild(empty);
      }
      empty.textContent = t('emptyFilter');
    } else if (empty) {
      empty.remove();
    }
  }

  function renderMetingList(list) {
    playlistEl.textContent = '';
    var frag = document.createDocumentFragment();
    list.forEach(function (tr, i) {
      var b = document.createElement('button');
      b.type = 'button';
      b.className = 'music-track-item';
      b.dataset.index = String(i);
      b.setAttribute('role', 'option');
      b.setAttribute('aria-selected', 'false');
      var n = document.createElement('span');
      n.className = 'music-track-name';
      n.textContent = tr.name;
      var a = document.createElement('span');
      a.className = 'music-track-artist';
      a.textContent = tr.artist;
      b.appendChild(n);
      b.appendChild(a);
      frag.appendChild(b);
    });
    playlistEl.appendChild(frag);
    applyFilter();
  }

  playlistEl.addEventListener('click', function (e) {
    var btn = e.target.closest ? e.target.closest('.music-track-item') : null;
    if (!btn) return;
    var idx = parseInt(btn.dataset.index, 10);
    if (isNaN(idx)) return;
    if (idx === state.index && !audio.paused) togglePlay();
    else loadTrack(idx, true);
  });

  /* ── Meting Source Fetching ────────────────────────────── */
  function fetchMeting() {
    if (!hasMeting) return Promise.reject(new Error('No Meting'));
    var m = config.meting;
    var apis = [m.api].concat(Array.isArray(m.fallbackApis) ? m.fallbackApis : []);
    function step(i) {
      if (i >= apis.length) return Promise.reject(new Error('All APIs failed'));
      var u = String(apis[i] || '')
        .replace(':server', encodeURIComponent(m.server || 'tencent'))
        .replace(':type', encodeURIComponent(m.type || 'playlist'))
        .replace(':id', encodeURIComponent(m.id || ''))
        .replace(':r', String(Math.random()));
      if (m.auth) u += '&auth=' + encodeURIComponent(m.auth);
      if (!safeUrl(u)) return step(i + 1);
      return fetch(u).then(function (r) {
        if (!r.ok) throw new Error('HTTP ' + r.status);
        return r.json();
      }).then(function (data) {
        if (!Array.isArray(data) || !data.length) throw new Error('Empty');
        return data.map(function (it) {
          return {
            name: it.title || it.name || 'Unknown',
            artist: it.author || it.artist || '',
            url: safeUrl(it.url),
            pic: safeUrl(it.pic || it.cover),
            lrc: it.lrc || ''
          };
        }).filter(function (x) { return !!x.url; });
      }).catch(function () { return step(i + 1); });
    }
    return step(0);
  }

  function switchSource(src, autoPlay) {
    if (!hasLocal && !hasMeting) {
      state.playlist = [];
      setStatus(t('noSongs'));
      syncTrackUI();
      return;
    }
    state.source = (src === 'meting' && hasMeting) ? 'meting' : (hasLocal ? 'local' : 'meting');
    if (hasLocal && hasMeting) writeLS(STORE_SRC, state.source);
    syncSrcUI();
    var sv = ++state.sver;

    if (state.source === 'local') {
      state.playlist = localTracks;
      playlistEl.innerHTML = localHtml;
      applyFilter();
      setStatus(localTracks.length ? '' : t('noSongs'));
      if (localTracks.length) loadTrack(state.mode === 2 ? Math.floor(Math.random() * localTracks.length) : 0, autoPlay);
      else syncTrackUI();
      return;
    }

    if (state.cache.meting && state.cache.meting.length) {
      state.playlist = state.cache.meting;
      renderMetingList(state.playlist);
      setStatus('');
      loadTrack(state.mode === 2 ? Math.floor(Math.random() * state.playlist.length) : 0, autoPlay);
      return;
    }

    setStatus(t('loading'));
    fetchMeting().then(function (list) {
      if (sv !== state.sver) return;
      state.cache.meting = list;
      state.playlist = list;
      renderMetingList(list);
      setStatus(list.length ? '' : t('noSongs'));
      if (list.length) loadTrack(state.mode === 2 ? Math.floor(Math.random() * list.length) : 0, autoPlay);
    }).catch(function () {
      if (sv !== state.sver) return;
      setStatus(t('loadError'));
    });
  }

  /* ── Audio Engine ──────────────────────────────────────── */
  function buildUrls(tr) {
    var urls = [tr.url];
    if (hasMeting && Array.isArray(config.meting.fallbackApis)) {
      var mid = tr.url.match(/[?&]id=([^&]+)/), msv = tr.url.match(/[?&]server=([^&]+)/);
      if (mid && msv) {
        config.meting.fallbackApis.forEach(function (fb) {
          var u = safeUrl(String(fb).replace(':server', msv[1]).replace(':type', 'url').replace(':id', mid[1]));
          if (u && urls.indexOf(u) === -1) urls.push(u);
        });
      }
    }
    return urls;
  }

  function loadLyrics(tr, ver) {
    state.lyrics = [];
    state.lrcIdx = -1;
    if (!lrcViewport && !flTrack) return;
    if (!tr || !tr.lrc) { state.lrcStatus = 'none'; renderLyrics(); return; }
    var isUrl = /^(https?:)?\/\//i.test(tr.lrc) || tr.lrc.startsWith('/') || /\.(lrc|txt)(\?|#|$)/i.test(tr.lrc);
    if (!isUrl) {
      state.lyrics = parseLRC(tr.lrc);
      state.lrcStatus = state.lyrics.length ? 'loaded' : 'none';
      renderLyrics();
      return;
    }
    var u = safeUrl(tr.lrc);
    if (!u) { state.lrcStatus = 'none'; renderLyrics(); return; }
    state.lrcStatus = 'loading';
    renderLyrics();
    fetch(u).then(function (r) { if (!r.ok) throw 0; return r.text(); }).then(function (txt) {
      if (ver !== state.ver) return;
      state.lyrics = parseLRC(txt);
      state.lrcStatus = state.lyrics.length ? 'loaded' : 'none';
      renderLyrics();
    }).catch(function () {
      if (ver !== state.ver) return;
      state.lyrics = [];
      state.lrcStatus = 'failed';
      renderLyrics();
    });
  }

  function tryUrl(autoPlay, ver) {
    if (ver !== state.ver) return;
    var u = state.urls[state.urlIdx];
    if (!u) return;
    audio.src = u;
    if (autoPlay) {
      audio.play().then(function () {
        if (ver === state.ver) { setStatus(''); emitPlay(true); }
      }).catch(function (e) {
        if (ver === state.ver && (!e || e.name !== 'AbortError')) emitPlay(false);
      });
    } else {
      emitPlay(false);
    }
  }

  function loadTrack(idx, autoPlay) {
    if (!state.playlist.length || idx < 0 || idx >= state.playlist.length) return;
    state.index = idx;
    var tr = state.playlist[idx];
    var ver = ++state.ver;
    if (state.skipTimer) { clearTimeout(state.skipTimer); state.skipTimer = null; }
    setStatus('');
    progFill.style.width = '0%';
    progSlider.setAttribute('aria-valuenow', '0');
    timeEl.textContent = '0:00 / 0:00';
    state.urls = buildUrls(tr);
    state.urlIdx = 0;
    syncTrackUI();
    highlightTrack();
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
    if ('mediaSession' in navigator) {
      try { navigator.mediaSession.playbackState = playing ? 'playing' : 'paused'; } catch (_) {}
    }
    syncPlayUI();
    syncFlVisible();
  }

  function togglePlay() {
    if (!state.playlist.length) { switchSource(state.source, true); return; }
    if (audio.paused) {
      if (!audio.src && state.urls.length) { tryUrl(true, state.ver); return; }
      audio.play().then(function () { setStatus(''); emitPlay(true); }).catch(function (e) {
        if (!e || e.name !== 'AbortError') setStatus(t('playError'));
      });
    } else {
      audio.pause();
      emitPlay(false);
    }
  }

  function nextTrack(auto) {
    if (!state.playlist.length) return;
    if (state.mode === 1 && auto) { audio.currentTime = 0; audio.play().catch(function () {}); return; }
    var n = (state.mode === 2 && state.playlist.length > 1)
      ? (function () { var x; do { x = Math.floor(Math.random() * state.playlist.length); } while (x === state.index); return x; })()
      : (state.index + 1) % state.playlist.length;
    loadTrack(n, true);
  }

  function prevTrack() {
    if (!state.playlist.length) return;
    var p = (state.mode === 2 && state.playlist.length > 1)
      ? (function () { var x; do { x = Math.floor(Math.random() * state.playlist.length); } while (x === state.index); return x; })()
      : (state.index - 1 + state.playlist.length) % state.playlist.length;
    loadTrack(p, true);
  }

  function seekTime(s) {
    if (audio.duration && !isNaN(audio.duration)) audio.currentTime = Math.max(0, Math.min(s, audio.duration));
  }

  function bindSlider(el, cb) {
    var drag = false;
    function calc(ev) { var r = el.getBoundingClientRect(); return r.width ? Math.max(0, Math.min(1, (ev.clientX - r.left) / r.width)) : 0; }
    el.addEventListener('pointerdown', function (ev) { drag = true; try { el.setPointerCapture(ev.pointerId); } catch (_) {} cb(calc(ev)); });
    el.addEventListener('pointermove', function (ev) { if (drag) cb(calc(ev)); });
    el.addEventListener('pointerup', function () { drag = false; });
    el.addEventListener('pointercancel', function () { drag = false; });
  }

  bindSlider(progSlider, function (p) { if (audio.duration && !isNaN(audio.duration)) audio.currentTime = p * audio.duration; });
  bindSlider(volSlider, function (v) {
    state.volume = v; state.muted = false; audio.volume = v; audio.muted = false;
    writeLS(STORE_VOL, String(v)); syncVolUI();
  });

  audio.addEventListener('play', function () { emitPlay(true); });
  audio.addEventListener('pause', function () { emitPlay(false); });
  audio.addEventListener('loadedmetadata', function () { timeEl.textContent = fmt(audio.currentTime) + ' / ' + fmt(audio.duration); });
  audio.addEventListener('timeupdate', function () {
    if (!audio.duration || isNaN(audio.duration)) return;
    var ct = audio.currentTime, dur = audio.duration, pct = Math.min(100, Math.max(0, ct / dur * 100));
    progFill.style.width = pct + '%';
    progSlider.setAttribute('aria-valuenow', String(Math.round(pct)));
    timeEl.textContent = fmt(ct) + ' / ' + fmt(dur);
    if (state.lyrics.length) {
      var idx = -1;
      for (var i = 0; i < state.lyrics.length; i++) { if (ct >= state.lyrics[i].time) idx = i; else break; }
      if (idx !== state.lrcIdx) setLrcIdx(idx, false);
    }
  });
  audio.addEventListener('ended', function () { nextTrack(true); });
  audio.addEventListener('error', function () {
    if (!audio.getAttribute('src')) return;
    emitPlay(false);
    if (state.urlIdx < state.urls.length - 1) { state.urlIdx++; tryUrl(true, state.ver); return; }
    setStatus(t('playError'));
    var ver = state.ver;
    if (state.skipTimer) clearTimeout(state.skipTimer);
    state.skipTimer = setTimeout(function () { if (ver === state.ver && state.playlist.length > 1) nextTrack(true); }, 2000);
  });

  if ('mediaSession' in navigator) {
    [['play', togglePlay], ['pause', togglePlay], ['previoustrack', prevTrack], ['nexttrack', function () { nextTrack(false); }]].forEach(function (pair) {
      try { navigator.mediaSession.setActionHandler(pair[0], pair[1]); } catch (_) {}
    });
  }

  /* ── Controls ──────────────────────────────────────────── */
  playBtn.addEventListener('click', togglePlay);
  prevBtn.addEventListener('click', prevTrack);
  nextBtn.addEventListener('click', function () { nextTrack(false); });
  modeBtn.addEventListener('click', function () { state.mode = (state.mode + 1) % 3; writeLS(STORE_MODE, String(state.mode)); syncModeUI(); });
  muteBtn.addEventListener('click', function () { state.muted = !state.muted; audio.muted = state.muted; syncVolUI(); });
  if (lrcBtn && lrcDrawer) {
    lrcBtn.addEventListener('click', function () {
      state.lrcOpen = !state.lrcOpen;
      lrcDrawer.classList.toggle('is-open', state.lrcOpen);
      lrcBtn.classList.toggle('is-active', state.lrcOpen);
      if (state.lrcOpen && state.lrcIdx >= 0) setLrcIdx(state.lrcIdx, true);
    });
  }
  listBtn.addEventListener('click', function () {
    state.listOpen = !state.listOpen;
    listDrawer.classList.toggle('is-open', state.listOpen);
    listBtn.classList.toggle('is-active', state.listOpen);
    if (state.listOpen) highlightTrack();
  });
  filterInput.addEventListener('input', applyFilter);
  srcBtns.forEach(function (b) {
    b.addEventListener('click', function () {
      if (b.dataset.musicSrc !== state.source) switchSource(b.dataset.musicSrc, state.playing);
    });
  });
  if (fab) fab.addEventListener('click', function (e) { e.stopPropagation(); togglePanel(); });
  if (flCloseBtn) flCloseBtn.addEventListener('click', function () { state.flArmed = false; syncFlVisible(); flCloseBtn.blur(); });

  function openPanel() {
    state.open = true;
    syncPos();
    panel.classList.add('is-open');
    syncPlayUI();
    if (state.index < 0) switchSource(state.source, false);
  }

  function closePanel() {
    if (!state.open) return;
    state.open = false;
    panel.classList.remove('is-open');
    syncPlayUI();
  }

  function togglePanel() { if (state.open) closePanel(); else openPanel(); }

  document.addEventListener('click', function (e) {
    if (!state.open) return;
    var tgt = e.target, hdr = document.getElementById('music-toggle');
    if (panel.contains(tgt) || (fab && fab.contains(tgt)) || (hdr && hdr.contains(tgt))) return;
    closePanel();
  });
  document.addEventListener('keydown', function (e) { if (e.key === 'Escape' && state.open) closePanel(); });
  window.addEventListener('resize', function () {
    syncPos();
    syncFlOffset();
    if (state.flVisible && state.lrcIdx >= 0) scrollFl(state.lrcIdx, true);
  });

  function syncPage() { syncModeUI(); syncVolUI(); syncSrcUI(); syncPlayUI(); syncPos(); }
  syncPage();

  window.ChiriMusic = {
    __initialized: true,
    togglePanel: togglePanel,
    openPanel: openPanel,
    closePanel: closePanel,
    togglePlay: togglePlay,
    syncPage: syncPage
  };
})();
