/* AHC 道しるべ — ページ共通の動き。外部通信なし。保存はこのブラウザの localStorage のみ。 */
(function () {
  'use strict';
  var root = document.body.getAttribute('data-root') || '';
  var pageId = document.body.getAttribute('data-page') || '';

  // ---- storage (失敗しても動くように) -------------------------------------
  var store = {
    get: function (k, d) { try { var v = localStorage.getItem(k); return v === null ? d : JSON.parse(v); } catch (e) { return d; } },
    set: function (k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { /* 保存できない環境 */ } },
    del: function (k) { try { localStorage.removeItem(k); } catch (e) { } }
  };
  function $(s, el) { return (el || document).querySelector(s); }
  function $$(s, el) { return Array.prototype.slice.call((el || document).querySelectorAll(s)); }
  function escHtml(s) { return String(s).replace(/[&<>"']/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]; }); }

  // ---- theme ------------------------------------------------------------
  var themeBtn = $('.theme-btn');
  if (themeBtn) themeBtn.addEventListener('click', function () {
    var cur = document.documentElement.dataset.theme;
    var dark = cur ? cur === 'dark' : window.matchMedia('(prefers-color-scheme: dark)').matches;
    var next = dark ? 'light' : 'dark';
    document.documentElement.dataset.theme = next;
    try { localStorage.setItem('ahcg-theme', next); } catch (e) { }
  });

  // ---- mobile menu ------------------------------------------------------
  var menuBtn = $('.menu-btn'), sidebar = $('#sidebar');
  if (menuBtn && sidebar) {
    menuBtn.addEventListener('click', function () {
      var open = sidebar.classList.toggle('open');
      menuBtn.setAttribute('aria-expanded', open ? 'true' : 'false');
    });
    document.addEventListener('click', function (e) {
      if (sidebar.classList.contains('open') && !sidebar.contains(e.target) && e.target !== menuBtn) {
        sidebar.classList.remove('open'); menuBtn.setAttribute('aria-expanded', 'false');
      }
    });
    var cur = $('a[aria-current="page"]', sidebar);
    if (cur && cur.scrollIntoView) { try { cur.scrollIntoView({ block: 'center' }); } catch (e) { } window.scrollTo(0, 0); }
  }

  // ---- read marks -------------------------------------------------------
  var read = store.get('ahcg-read', {});
  function paintRead() {
    $$('[data-page]').forEach(function (el) {
      if (el === document.body) return;
      el.classList.toggle('is-read', !!read[el.getAttribute('data-page')]);
    });
    $$('.progress-row').forEach(function (row) {
      var ids = (row.getAttribute('data-pages') || '').split(/\s+/).filter(Boolean);
      var n = ids.filter(function (id) { return read[id]; }).length;
      $('.num', row).textContent = n + '/' + ids.length;
      $('.bar i', row).style.width = (ids.length ? 100 * n / ids.length : 0) + '%';
    });
  }
  $$('input[data-read]').forEach(function (cb) {
    var id = cb.getAttribute('data-read');
    cb.checked = !!read[id];
    cb.addEventListener('change', function () {
      read = store.get('ahcg-read', {});
      if (cb.checked) read[id] = 1; else delete read[id];
      store.set('ahcg-read', read); paintRead();
    });
  });
  paintRead();

  // ---- TOC scrollspy ------------------------------------------------------
  var tocLinks = $$('.toc a');
  if (tocLinks.length && 'IntersectionObserver' in window) {
    var map = {};
    tocLinks.forEach(function (a) { map[decodeURIComponent(a.getAttribute('href').slice(1))] = a; });
    var visible = {};
    var obs = new IntersectionObserver(function (ents) {
      ents.forEach(function (en) { visible[en.target.id] = en.isIntersecting; });
      var heads = $$('.content h2[id], .content h3[id]');
      var active = null;
      for (var i = 0; i < heads.length; i++) {
        if (heads[i].getBoundingClientRect().top < window.innerHeight * 0.35) active = heads[i].id; else break;
      }
      tocLinks.forEach(function (a) { a.classList.remove('active'); });
      if (active && map[active]) map[active].classList.add('active');
    }, { rootMargin: '0px 0px -60% 0px' });
    $$('.content h2[id], .content h3[id]').forEach(function (h) { obs.observe(h); });
  }

  // ---- copy buttons -----------------------------------------------------
  function copyText(text, btn) {
    function ok() { btn.textContent = 'コピーしました'; btn.classList.add('done'); setTimeout(function () { btn.textContent = 'コピー'; btn.classList.remove('done'); }, 1600); }
    function fallback() {
      var ta = document.createElement('textarea'); ta.value = text; ta.style.position = 'fixed'; ta.style.opacity = '0';
      document.body.appendChild(ta); ta.select();
      try { document.execCommand('copy'); ok(); } catch (e) { btn.textContent = '選択してコピーしてください'; }
      document.body.removeChild(ta);
    }
    if (navigator.clipboard && window.isSecureContext) navigator.clipboard.writeText(text).then(ok, fallback); else fallback();
  }
  $$('.codeblock').forEach(function (cb) {
    var btn = $('.copy-btn', cb), code = $('pre code', cb);
    if (btn && code) btn.addEventListener('click', function () { copyText(code.textContent, btn); });
  });

  // ---- checklists -------------------------------------------------------
  $$('ul.checklist').forEach(function (ul, listNo) {
    var key = 'ahcg-cl-' + (ul.getAttribute('data-key') || pageId) + '-' + listNo;
    var saved = store.get(key, []);
    var items = $$(':scope > li', ul);
    var tools = document.createElement('div'); tools.className = 'cl-tools';
    var count = document.createElement('span'); var reset = document.createElement('button');
    reset.type = 'button'; reset.textContent = 'チェックを外す';
    tools.appendChild(count); tools.appendChild(reset);
    ul.parentNode.insertBefore(tools, ul);
    function update() {
      var n = 0, s = [];
      items.forEach(function (li, i) { var c = li.firstChild.checked; li.classList.toggle('done', c); if (c) { n++; s.push(i); } });
      count.textContent = n + ' / ' + items.length + ' 完了（このブラウザに保存）';
      store.set(key, s);
    }
    items.forEach(function (li, i) {
      var span = document.createElement('span'); span.className = 'cl-text';
      while (li.firstChild) span.appendChild(li.firstChild);
      var cb = document.createElement('input'); cb.type = 'checkbox'; cb.checked = saved.indexOf(i) >= 0;
      cb.setAttribute('aria-label', '完了');
      li.appendChild(cb); li.appendChild(span);
      cb.addEventListener('change', update);
    });
    reset.addEventListener('click', function () { items.forEach(function (li) { li.firstChild.checked = false; }); update(); });
    update();
  });

  // ---- contest clock ----------------------------------------------------
  $$('.clock').forEach(function (el) {
    var key = 'ahcg-clock-' + (el.getAttribute('data-key') || pageId);
    var unit = el.getAttribute('data-unit') === 'day' ? 'day' : 'min';
    var total = parseFloat(el.getAttribute('data-total') || (unit === 'day' ? '10' : '240'));
    var st = store.get(key, { start: null, pausedAt: null });
    el.innerHTML = '<span class="clk-time">--:--</span><span class="clk-phase">「開始」を押すと、今やるべき段階を強調します。</span>' +
      '<button type="button" data-a="start">開始</button><button type="button" data-a="pause">一時停止</button><button type="button" data-a="reset">リセット</button>' +
      '<label>経過を指定 <input type="number" min="0" step="' + (unit === 'day' ? '0.5' : '5') + '" aria-label="経過"> ' + (unit === 'day' ? '日' : '分') + '</label>';
    var phases = $$('.phase[data-from]');
    var timeEl = $('.clk-time', el), phaseEl = $('.clk-phase', el), input = $('input', el);
    var perUnit = unit === 'day' ? 86400000 : 60000;
    function elapsed() {
      if (st.start === null) return null;
      var end = st.pausedAt !== null ? st.pausedAt : Date.now();
      return (end - st.start) / perUnit;
    }
    function fmt(v) {
      if (unit === 'day') return (Math.floor(v * 10) / 10).toFixed(1) + '日';
      var m = Math.floor(v), h = Math.floor(m / 60), mm = m % 60;
      return h + ':' + (mm < 10 ? '0' : '') + mm;
    }
    function paint() {
      var e = elapsed();
      if (e === null) { timeEl.textContent = unit === 'day' ? '-.-日' : '-:--'; phases.forEach(function (p) { p.classList.remove('now', 'past'); }); return; }
      timeEl.textContent = fmt(e) + (st.pausedAt !== null ? '（停止中）' : '');
      var cur = null;
      phases.forEach(function (p) {
        var a = parseFloat(p.getAttribute('data-from')), b = parseFloat(p.getAttribute('data-to'));
        p.classList.toggle('now', e >= a && e < b); p.classList.toggle('past', e >= b);
        if (e >= a && e < b) cur = p;
      });
      if (cur) {
        var h = $('h2, h3', cur); var t = h ? h.textContent.replace(/^#/, '') : '';
        var b = parseFloat(cur.getAttribute('data-to'));
        phaseEl.innerHTML = '今の段階：<b>' + escHtml(t) + '</b>（あと ' + escHtml(fmt(Math.max(0, b - e))) + '）';
      } else {
        phaseEl.textContent = e >= total ? '終了時刻を過ぎました。お疲れさまでした。' : '';
      }
    }
    el.addEventListener('click', function (ev) {
      var a = ev.target.getAttribute && ev.target.getAttribute('data-a');
      if (!a) return;
      if (a === 'start') {
        if (st.start === null) st = { start: Date.now(), pausedAt: null };
        else if (st.pausedAt !== null) { st.start += Date.now() - st.pausedAt; st.pausedAt = null; }
      } else if (a === 'pause') { if (st.start !== null && st.pausedAt === null) st.pausedAt = Date.now(); }
      else if (a === 'reset') { st = { start: null, pausedAt: null }; }
      store.set(key, st); paint();
    });
    input.addEventListener('change', function () {
      var v = parseFloat(input.value);
      if (isNaN(v) || v < 0) return;
      st = { start: Date.now() - v * perUnit, pausedAt: null }; store.set(key, st); paint();
      var now = $('.phase.now'); if (now) now.scrollIntoView({ behavior: 'smooth', block: 'start' });
    });
    paint();
    setInterval(paint, unit === 'day' ? 60000 : 15000);
  });

  // ---- tooltips (用語・過去問) --------------------------------------------
  var tip = $('#tip'), tipTimer = null;
  function showTip(el) {
    var t = el.getAttribute('data-tip'); if (!t || !tip) return;
    tip.textContent = t; tip.hidden = false;
    var r = el.getBoundingClientRect(), w = tip.offsetWidth, h = tip.offsetHeight;
    var x = Math.min(Math.max(8, r.left), window.innerWidth - w - 8);
    var y = r.bottom + 8; if (y + h > window.innerHeight - 8) y = r.top - h - 8;
    tip.style.left = x + 'px'; tip.style.top = y + 'px';
  }
  function hideTip() { if (tip) tip.hidden = true; }
  document.addEventListener('mouseover', function (e) {
    var el = e.target.closest && e.target.closest('[data-tip]');
    clearTimeout(tipTimer);
    if (el) tipTimer = setTimeout(function () { showTip(el); }, 120); else hideTip();
  });
  document.addEventListener('focusin', function (e) { var el = e.target.closest && e.target.closest('[data-tip]'); if (el) showTip(el); });
  document.addEventListener('focusout', hideTip);
  window.addEventListener('scroll', hideTip, { passive: true });

  // ---- catalog filter ---------------------------------------------------
  var grid = $('.contest-grid');
  if (grid) {
    var cards = $$('.contest-card', grid);
    var q = $('.cat-q'), g = $('.cat-genre'), f = $('.cat-format'), lv = $('.cat-level'), so = $('.cat-sort'), cnt = $('.cat-count');
    var chips = $$('.chip');
    function norm(s) { return (s || '').normalize('NFKC').toLowerCase(); }
    function apply() {
      var words = norm(q.value).split(/\s+/).filter(Boolean);
      var techs = chips.filter(function (c) { return c.getAttribute('aria-pressed') === 'true'; }).map(function (c) { return c.getAttribute('data-tech'); });
      var n = 0;
      cards.forEach(function (c) {
        var text = norm(c.getAttribute('data-text') + ' ' + c.textContent);
        var ok = words.every(function (w) { return text.indexOf(w) >= 0; }) &&
          (!g.value || c.getAttribute('data-genre') === g.value) &&
          (!f.value || c.getAttribute('data-format') === f.value) &&
          (!lv.value || c.getAttribute('data-level') === lv.value) &&
          techs.every(function (t) { return (' ' + c.getAttribute('data-techs') + ' ').indexOf(' ' + t + ' ') >= 0; });
        c.hidden = !ok; if (ok) n++;
      });
      cnt.textContent = n + ' 件 / 全 ' + cards.length + ' 件';
      var sorted = cards.slice().sort(function (a, b) {
        var na = +a.getAttribute('data-num'), nb = +b.getAttribute('data-num');
        if (so.value === 'old') return na - nb;
        if (so.value === 'level') return (+a.getAttribute('data-level') - +b.getAttribute('data-level')) || (na - nb);
        return nb - na;
      });
      sorted.forEach(function (c) { grid.appendChild(c); });
    }
    [q, g, f, lv, so].forEach(function (el) { el.addEventListener('input', apply); el.addEventListener('change', apply); });
    chips.forEach(function (c) { c.addEventListener('click', function () { c.setAttribute('aria-pressed', c.getAttribute('aria-pressed') === 'true' ? 'false' : 'true'); apply(); }); });
    apply();
    // #ahc026 のようなリンクで来たとき（同じページ内の移動も含む）。絞り込みで隠れていれば絞り込みを解除する
    function reveal() {
      if (!location.hash) return;
      var tg = document.getElementById(decodeURIComponent(location.hash.slice(1)));
      if (!tg || !tg.classList.contains('contest-card')) return;
      if (tg.hidden) {
        q.value = ''; g.value = ''; f.value = ''; lv.value = '';
        chips.forEach(function (c) { c.setAttribute('aria-pressed', 'false'); });
        apply();
      }
      tg.scrollIntoView();
      var d = $('details', tg); if (d) d.open = true;
    }
    window.addEventListener('hashchange', reveal);
    reveal();
  }

  // ---- glossary filter --------------------------------------------------
  var gq = $('.gloss-q');
  if (gq) gq.addEventListener('input', function () {
    var w = gq.value.normalize('NFKC').toLowerCase().trim();
    $$('.g-item').forEach(function (it) { it.hidden = !!w && (it.getAttribute('data-text') + it.textContent.toLowerCase()).indexOf(w) < 0; });
  });

  // ---- search -----------------------------------------------------------
  var qInput = $('#q'), results = $('#search-results'), loading = false, sel = -1;
  function loadIndex(cb) {
    if (window.AHCG_INDEX) return cb();
    if (loading) return; loading = true;
    var s = document.createElement('script'); s.src = root + 'assets/search-index.js';
    s.onload = function () { loading = false; cb(); };
    s.onerror = function () { loading = false; results.innerHTML = '<div class="r-none">検索データを読み込めませんでした。</div>'; results.hidden = false; };
    document.head.appendChild(s);
  }
  function normS(s) { return (s || '').normalize('NFKC').toLowerCase(); }
  function snippet(x, w) {
    var nx = normS(x), i = nx.indexOf(w);
    if (i < 0) return escHtml(x.slice(0, 90));
    var a = Math.max(0, i - 36), b = Math.min(x.length, i + w.length + 60);
    var s = x.slice(a, b);
    var j = normS(s).indexOf(w);
    var out = escHtml(s.slice(0, j)) + '<mark>' + escHtml(s.slice(j, j + w.length)) + '</mark>' + escHtml(s.slice(j + w.length));
    return (a > 0 ? '…' : '') + out + (b < x.length ? '…' : '');
  }
  function search() {
    var raw = qInput.value.trim();
    if (!raw) { results.hidden = true; return; }
    loadIndex(function () {
      var words = normS(raw).split(/\s+/).filter(Boolean);
      var hits = [];
      window.AHCG_INDEX.forEach(function (it) {
        var t = normS(it.t), d = normS(it.d), x = normS(it.x), hs = it.h || [];
        var score = 0, ok = true, anchor = '';
        words.forEach(function (w) {
          var s = 0;
          if (t.indexOf(w) >= 0) s += 12;
          if (d.indexOf(w) >= 0) s += 4;
          for (var k = 0; k < hs.length; k++) if (normS(hs[k][1]).indexOf(w) >= 0) { s += 6; if (!anchor) anchor = hs[k][0]; break; }
          var c = 0, p = x.indexOf(w); while (p >= 0 && c < 8) { c++; p = x.indexOf(w, p + w.length); }
          s += c;
          if (!s) ok = false; score += s;
        });
        if (ok) hits.push({ it: it, score: score, anchor: anchor });
      });
      hits.sort(function (a, b) { return b.score - a.score; });
      hits = hits.slice(0, 14);
      sel = -1;
      if (!hits.length) { results.innerHTML = '<div class="r-none">見つかりませんでした。言い換えてみてください（例: 温度 → 焼きなまし）。</div>'; results.hidden = false; return; }
      results.innerHTML = hits.map(function (h) {
        var u = h.it.u + (h.anchor && h.it.u.indexOf('#') < 0 ? '#' + h.anchor : '');
        var src = h.it.d && normS(h.it.d).indexOf(words[0]) >= 0 ? h.it.d : (h.it.x || h.it.d || '');
        return '<a role="option" href="' + escHtml(root + u) + '"><span class="r-t">' + escHtml(h.it.t) + '</span><span class="r-s">' + escHtml(h.it.s) + '</span><span class="r-x">' + snippet(src, words[0]) + '</span></a>';
      }).join('');
      results.hidden = false;
    });
  }
  if (qInput && results) {
    var tmr = null;
    qInput.addEventListener('input', function () { clearTimeout(tmr); tmr = setTimeout(search, 120); });
    qInput.addEventListener('focus', function () { loadIndex(function () { }); if (qInput.value) search(); });
    qInput.addEventListener('keydown', function (e) {
      var links = $$('a', results);
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
        e.preventDefault(); if (!links.length) return;
        sel = (sel + (e.key === 'ArrowDown' ? 1 : -1) + links.length) % links.length;
        links.forEach(function (a, i) { a.classList.toggle('sel', i === sel); });
        links[sel].scrollIntoView({ block: 'nearest' });
      } else if (e.key === 'Enter') { var a = links[sel >= 0 ? sel : 0]; if (a) location.href = a.href; }
      else if (e.key === 'Escape') { results.hidden = true; qInput.blur(); }
    });
    document.addEventListener('click', function (e) { if (!results.contains(e.target) && e.target !== qInput) results.hidden = true; });
    document.addEventListener('keydown', function (e) {
      var tag = (document.activeElement && document.activeElement.tagName) || '';
      if ((e.key === '/' && !/INPUT|TEXTAREA|SELECT/.test(tag)) || ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k')) { e.preventDefault(); qInput.focus(); qInput.select(); }
    });
  }
})();
