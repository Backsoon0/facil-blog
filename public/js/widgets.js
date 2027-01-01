/* Chiri on-demand interactive Web Components (<chiri-counter>, <chiri-tag>) */
(function () {
  'use strict';
  if (!window.Chiri || !('customElements' in window)) return;
  const el = window.Chiri.el;

  const iconSvg = (w, d) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="${w}" height="${w}" fill="currentColor"><path d="${d}"></path></svg>`;
  const ICO_PLUS = iconSvg(15, 'M7.75 2a.75.75 0 0 1 .75.75V7h4.25a.75.75 0 0 1 0 1.5H8.5v4.25a.75.75 0 0 1-1.5 0V8.5H2.75a.75.75 0 0 1 0-1.5H7V2.75A.75.75 0 0 1 7.75 2Z');
  const ICO_OK = iconSvg(14, 'M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z');
  const ICO_X = iconSvg(14, 'M3.72 3.72a.75.75 0 0 1 1.06 0L8 6.94l3.22-3.22a.749.749 0 0 1 1.275.326.749.749 0 0 1-.215.734L9.06 8l3.22 3.22a.749.749 0 0 1-.326 1.275.749.749 0 0 1-.734-.215L8 9.06l-3.22 3.22a.751.751 0 0 1-1.042-.018.751.751 0 0 1-.018-1.042L6.94 8 3.72 4.78a.75.75 0 0 1 0-1.06Z');

  const mkIconBtn = (cls, label, html) => {
    const b = el('button', cls);
    b.type = 'button'; b.setAttribute('aria-label', label); b.innerHTML = html;
    return b;
  };

  function defineWidgets() {
    if (!customElements.get('chiri-counter')) {
      customElements.define('chiri-counter', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const label = this.getAttribute('label') || (isZh ? '点击计数' : 'Click me');
          let count = parseInt(this.getAttribute('initial') || '0', 10) || 0;
          const frame = el('div', 'chiri-frame');
          const btn = el('button', 'chiri-counter-btn', `${label} (${count})`);
          btn.type = 'button';
          btn.addEventListener('click', () => { btn.textContent = `${label} (${++count})`; });
          frame.appendChild(btn);
          this.replaceChildren(frame);
        }
      });
    }

    if (!customElements.get('chiri-tag')) {
      customElements.define('chiri-tag', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const initial = (this.getAttribute('initial') || '').split(',').map((s) => s.trim()).filter(Boolean);
          const frame = el('div', 'chiri-frame'), stage = el('div', 'chiri-tag-stage');
          const addBtn = mkIconBtn('chiri-tag-add', isZh ? '添加标签' : 'Add tag', ICO_PLUS);
          const inputWrap = el('div', 'chiri-tag-input-wrap');
          const input = el('input', 'chiri-tag-input');
          input.type = 'text'; input.placeholder = this.getAttribute('placeholder') || (isZh ? '输入标签名' : 'Tag Name');
          const confirmBtn = mkIconBtn('chiri-tag-icon-btn', isZh ? '确认' : 'Confirm', ICO_OK);
          const cancelBtn = mkIconBtn('chiri-tag-icon-btn', isZh ? '取消' : 'Cancel', ICO_X);
          inputWrap.append(input, confirmBtn, cancelBtn);

          const addPill = (text) => {
            const val = text.trim();
            if (!val) return;
            const pill = el('span', 'chiri-tag-pill');
            const delBtn = mkIconBtn('chiri-tag-icon-btn', (isZh ? '移除 ' : 'Remove ') + val, ICO_X);
            delBtn.addEventListener('click', () => pill.remove());
            pill.append(el('span', null, val), delBtn);
            stage.insertBefore(pill, addBtn);
          };
          const closeInput = () => { input.value = ''; inputWrap.classList.remove('active'); addBtn.style.display = ''; };
          const commitInput = () => { if (input.value.trim()) addPill(input.value); closeInput(); };

          addBtn.addEventListener('click', () => { addBtn.style.display = 'none'; inputWrap.classList.add('active'); input.focus(); });
          confirmBtn.addEventListener('click', commitInput);
          cancelBtn.addEventListener('click', closeInput);
          input.addEventListener('keydown', (e) => {
            if (e.key === 'Enter') { e.preventDefault(); commitInput(); }
            if (e.key === 'Escape') { e.preventDefault(); closeInput(); }
          });

          stage.append(addBtn, inputWrap);
          initial.forEach(addPill);
          frame.appendChild(stage);
          this.replaceChildren(frame);
        }
      });
    }
  }

  defineWidgets();
  window.Chiri.register('widgets', defineWidgets);
})();
