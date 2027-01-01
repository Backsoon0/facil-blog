/* Chiri dev-mode WebSocket live hot-reload (0 bytes in production --no-reload) */
(function () {
  'use strict';
  if (!window.Chiri || typeof WebSocket === 'undefined') return;
  if (document.body.dataset.hmr !== 'true') return;

  let ws = null;
  let retryMs = 1000;
  let retryTimer = 0;
  let closing = false;

  function scheduleReconnect() {
    if (closing) return;
    clearTimeout(retryTimer);
    retryTimer = setTimeout(function () {
      retryMs = Math.min(5000, Math.round(retryMs * 1.6));
      connect();
    }, retryMs);
  }

  function connect() {
    if (closing) return;
    const proto = location.protocol === 'https:' ? 'wss://' : 'ws://';
    try {
      ws = new WebSocket(proto + location.host + '/__hmr');
    } catch (_) {
      scheduleReconnect();
      return;
    }

    ws.addEventListener('open', function () {
      retryMs = 1000;
    });

    ws.addEventListener('message', function (ev) {
      try {
        const msg = JSON.parse(ev.data);
        if (msg && msg.type === 'reload') {
          window.Chiri.clearCaches();
          window.Chiri.navigateTo(location.href, {
            replace: true,
            preserveScroll: true,
            bypassCache: true,
            skipTransition: true
          });
        }
      } catch (_) {}
    });

    ws.addEventListener('close', function () {
      ws = null;
      scheduleReconnect();
    });

    ws.addEventListener('error', function () {
      if (ws) { try { ws.close(); } catch (_) {} }
    });
  }

  window.addEventListener('beforeunload', function () {
    closing = true;
    clearTimeout(retryTimer);
    if (ws) { try { ws.close(); } catch (_) {} }
  });

  connect();
})();
