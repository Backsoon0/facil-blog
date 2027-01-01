/* Chiri on-demand interactive Web Components (<chiri-counter>, <chiri-tag>)
 * (<chiri-callout> and <chiri-tabs> are pre-rendered in C) */
(function () {
  'use strict';
  if (!window.Chiri || !('customElements' in window)) return;

  function defineWidgets() {
    if (!customElements.get('chiri-counter')) {
      customElements.define('chiri-counter', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const label = this.getAttribute('label') || (isZh ? '点击计数' : 'Click me');
          let count = parseInt(this.getAttribute('initial') || '0', 10) || 0;

          const frame = document.createElement('div');
          frame.className = 'chiri-frame';

          const btn = document.createElement('button');
          btn.type = 'button';
          btn.className = 'chiri-counter-btn';
          const update = function () { btn.textContent = label + ' (' + count + ')'; };
          update();
          btn.addEventListener('click', function () { count++; update(); });

          frame.appendChild(btn);
          this.textContent = '';
          this.appendChild(frame);
        }
      });
    }

    if (!customElements.get('chiri-tag')) {
      customElements.define('chiri-tag', class extends HTMLElement {
        connectedCallback() {
          if (this.dataset.init) return;
          this.dataset.init = '1';
          const isZh = (document.body.dataset.lang || 'zh') === 'zh';
          const placeholder = this.getAttribute('placeholder') || (isZh ? '输入标签名' : 'Tag Name');
          const initial = (this.getAttribute('initial') || '').split(',').map(function (s) { return s.trim(); }).filter(Boolean);

          const frame = document.createElement('div');
          frame.className = 'chiri-frame';
          const stage = document.createElement('div');
          stage.className = 'chiri-tag-stage';

          const addBtn = document.createElement('button');
          addBtn.type = 'button';
          addBtn.className = 'chiri-tag-add';
          addBtn.setAttribute('aria-label', isZh ? '添加标签' : 'Add tag');
          addBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="15" height="15" fill="currentColor"><path d="M7.75 2a.75.75 0 0 1 .75.75V7h4.25a.75.75 0 0 1 0 1.5H8.5v4.25a.75.75 0 0 1-1.5 0V8.5H2.75a.75.75 0 0 1 0-1.5H7V2.75A.75.75 0 0 1 7.75 2Z"></path></svg>';

          const inputWrap = document.createElement('div');
          inputWrap.className = 'chiri-tag-input-wrap';
          const input = document.createElement('input');
          input.type = 'text';
          input.className = 'chiri-tag-input';
          input.placeholder = placeholder;

          const confirmBtn = document.createElement('button');
          confirmBtn.type = 'button';
          confirmBtn.className = 'chiri-tag-icon-btn';
          confirmBtn.setAttribute('aria-label', isZh ? '确认' : 'Confirm');
          confirmBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor"><path d="M13.78 4.22a.75.75 0 0 1 0 1.06l-7.25 7.25a.75.75 0 0 1-1.06 0L2.22 9.28a.751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018L6 10.94l6.72-6.72a.75.75 0 0 1 1.06 0Z"></path></svg>';

          const cancelBtn = document.createElement('button');
          cancelBtn.type = 'button';
          cancelBtn.className = 'chiri-tag-icon-btn';
          cancelBtn.setAttribute('aria-label', isZh ? '取消' : 'Cancel');
          cancelBtn.innerHTML = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="14" height="14" fill="currentColor"><path d="M3.72 3.72a.75.75 0 0 1 1.06 0L8 6.94l3.22-3.22a.749.749 0 0 1 1.275.326.749.749 0 0 1-.215.734L9.06 8l3.22 3.22a.749.749 0 0 1-.326 1.275.749.749 0 0 1-.734-.215L8 9.06l-3.22 3.22a.751.751 0 0 1-1.042-.018.751.751 0 0 1-.018-1.042L6.94 8 3.72 4.78a.75.75 0 0 1 0-1.06Z"></path></svg>';

          inputWrap.appendChild(input);
          inputWrap.appendChild(confirmBtn);
          inputWrap.appendChild(cancelBtn);

          function addPill(text) {
            const val = text.trim();
            if (!val) return;
            const pill = document.createElement('span');
            pill.className = 'chiri-tag-pill';
            const labelEl = document.createElement('span');
            labelEl.textContent = val;
            const delBtn = document.createElement('button');
            delBtn.type = 'button';
            delBtn.className = 'chiri-tag-icon-btn';
            delBtn.setAttribute('aria-label', (isZh ? '移除 ' : 'Remove ') + val);
            delBtn.innerHTML = cancelBtn.innerHTML;
            delBtn.addEventListener('click', function () { pill.remove(); });
            pill.appendChild(labelEl);
            pill.appendChild(delBtn);
            stage.insertBefore(pill, addBtn);
          }

          function closeInput() {
            input.value = '';
            inputWrap.classList.remove('active');
            addBtn.style.display = '';
          }

          function commitInput() {
            if (input.value.trim()) addPill(input.value);
            closeInput();
          }

          addBtn.addEventListener('click', function () {
            addBtn.style.display = 'none';
            inputWrap.classList.add('active');
            input.focus();
          });
          confirmBtn.addEventListener('click', commitInput);
          cancelBtn.addEventListener('click', closeInput);
          input.addEventListener('keydown', function (e) {
            if (e.key === 'Enter') { e.preventDefault(); commitInput(); }
            if (e.key === 'Escape') { e.preventDefault(); closeInput(); }
          });

          stage.appendChild(addBtn);
          stage.appendChild(inputWrap);
          initial.forEach(addPill);

          frame.appendChild(stage);
          this.textContent = '';
          this.appendChild(frame);
        }
      });
    }
  }

  defineWidgets();
  window.Chiri.register('widgets', defineWidgets);
})();
