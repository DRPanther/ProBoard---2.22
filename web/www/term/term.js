// term.js - PB-X web terminal (xterm.js + zmodem.js + media.js), from Shadowscope
// BBS's ssweb, 11-2026.  Talks to pbxd over a WebSocket.  The board's name and
// telnet address come from the page (WEB\PAGES\term.html, data- of #wrap).
(function () {
  'use strict';

  // iCE colours: xterm.js has no iCE mode, so render the blink bit as a bright
  // background (DOS/BBS convention).  Stateful; holds a split escape for the next chunk.
  var iceBlink = false, iceBg = 0, icePending = '';
  function iceReset() { iceBlink = false; iceBg = 0; icePending = ''; }
  function iceColors(s) {
    s = icePending + s; icePending = '';
    var inc = /\x1b\[?[0-9;?]*$/.exec(s);
    if (inc) { icePending = s.slice(inc.index); s = s.slice(0, inc.index); }
    return s.replace(/\x1b\[([0-9;]*)m/g, function (_, p) {
      var ps = p === '' ? ['0'] : p.split(';'), out = [];
      for (var i = 0; i < ps.length; i++) {
        var n = ps[i], num = +n;
        if (n === '5' || n === '6') { iceBlink = true; if (iceBg) out.push('' + (iceBg + 60)); }
        else if (n === '25') { iceBlink = false; if (iceBg) out.push('' + iceBg); }
        else if (n === '0' || n === '') { iceBlink = false; iceBg = 0; out.push('0'); }
        else if (num >= 40 && num <= 47) { iceBg = num; out.push(iceBlink ? '' + (num + 60) : n); }
        else if (num >= 100 && num <= 107) { iceBg = num - 60; out.push(n); }
        else if (num === 49) { iceBg = 0; out.push(n); }
        else out.push(n);
      }
      return '\x1b[' + out.join(';') + 'm';
    });
  }
  var wrapEl = document.getElementById('wrap');
  var BBS = wrapEl.dataset.bbs || 'the BBS', TELNET = wrapEl.dataset.telnet || '';
  var EMBED = !document.documentElement.classList.contains('terminal');       // on another page (the front page)
  // SyncTERM detection handshake.  Doors (e.g. Gray Haven) probe the terminal
  // before sending recorded sound and only send it to a SyncTERM/CTerm.  Answer
  // the device-attribute and sound-capability queries as CTerm, and strip them
  // so xterm.js doesn't also reply with its own identity.  media.js then plays
  // the sound the door sends.  Only the exact query sequences are touched.
  var hsPend = [];
  function hsReset() { hsPend = []; }
  function hsSend(str) {
    var a = new Uint8Array(str.length);
    for (var i = 0; i < str.length; i++) a[i] = str.charCodeAt(i) & 0xff;
    send(a);
  }
  function handshake(bytes) {
    if (!hsPend.length) {
      var has = false;
      for (var q = 0; q < bytes.length; q++) if (bytes[q] === 0x1b) { has = true; break; }
      if (!has) return bytes;
    }
    var buf = hsPend.length ? hsPend.concat(Array.prototype.slice.call(bytes)) : Array.prototype.slice.call(bytes);
    hsPend = [];
    var out = [], i = 0, n = buf.length;
    while (i < n) {
      if (buf[i] !== 0x1b) { out.push(buf[i]); i++; continue; }
      if (i + 1 >= n) { hsPend = buf.slice(i); break; }
      if (buf[i + 1] !== 0x5b) { out.push(buf[i]); i++; continue; }
      if (i + 2 >= n) { hsPend = buf.slice(i); break; }
      var k = i + 2, f = buf[k];
      if (f === 0x63) { hsSend('\x1b[=67;84;101;114;109;1;0c'); i = k + 1; continue; }   // ESC[c
      if (f === 0x30 || f === 0x3c) {
        if (k + 1 >= n) { hsPend = buf.slice(i); break; }
        if (buf[k + 1] === 0x63) {
          if (f === 0x3c) hsSend('\x1b[=7;100;0;1c');                 // ESC[<c  sound cap
          else hsSend('\x1b[=67;84;101;114;109;1;0c');                // ESC[0c  CTerm id
          i = k + 2; continue;
        }
      }
      out.push(buf[i]); i++;
    }
    return new Uint8Array(out);
  }

  function esc(t) { return String(t).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); }
  var HI = "\u00c7\u00fc\u00e9\u00e2\u00e4\u00e0\u00e5\u00e7\u00ea\u00eb\u00e8\u00ef\u00ee\u00ec\u00c4\u00c5\u00c9\u00e6\u00c6\u00f4\u00f6\u00f2\u00fb\u00f9\u00ff\u00d6\u00dc\u00a2\u00a3\u00a5\u20a7\u0192\u00e1\u00ed\u00f3\u00fa\u00f1\u00d1\u00aa\u00ba\u00bf\u2310\u00ac\u00bd\u00bc\u00a1\u00ab\u00bb\u2591\u2592\u2593\u2502\u2524\u2561\u2562\u2556\u2555\u2563\u2551\u2557\u255d\u255c\u255b\u2510\u2514\u2534\u252c\u251c\u2500\u253c\u255e\u255f\u255a\u2554\u2569\u2566\u2560\u2550\u256c\u2567\u2568\u2564\u2565\u2559\u2558\u2552\u2553\u256b\u256a\u2518\u250c\u2588\u2584\u258c\u2590\u2580\u03b1\u00df\u0393\u03c0\u03a3\u03c3\u00b5\u03c4\u03a6\u0398\u03a9\u03b4\u221e\u03c6\u03b5\u2229\u2261\u00b1\u2265\u2264\u2320\u2321\u00f7\u2248\u00b0\u2219\u00b7\u221a\u207f\u00b2\u25a0\u00a0";                                   // CP437 0x80-0xFF
  var DEC = new Array(256), ENC = {};
  for (var i = 0; i < 128; i++) DEC[i] = String.fromCharCode(i);
  DEC[127] = '⌂';
  for (i = 0; i < 128; i++) DEC[128 + i] = HI[i];
  for (i = 0; i < 256; i++) if (ENC[DEC[i]] === undefined) ENC[DEC[i]] = i;
  ENC['\x7f'] = 127;

  // Old DOS doors clear the caller's screen with a form feed (Ctrl-L).  BBS
  // terminals treat it as clear screen + home; xterm.js treats it as a line feed.
  function formFeed(bytes) {
    var out = null;
    for (var i = 0; i < bytes.length; i++) {
      if (bytes[i] === 12) {
        if (!out) out = Array.prototype.slice.call(bytes, 0, i);
        out.push(27, 91, 50, 74, 27, 91, 72);
      } else if (out) out.push(bytes[i]);
    }
    return out || bytes;
  }

  function decode(bytes) {
    var s = '';
    for (var i = 0; i < bytes.length; i++) s += DEC[bytes[i]];
    return s;
  }
  function encode(str) {
    var out = [];
    for (var i = 0; i < str.length; i++) {
      var c = str[i], code = str.charCodeAt(i);
      if (code === 127) out.push(8);                 // Backspace key -> ^H (what BBSes want)
      else if (code < 128) out.push(code);
      else if (ENC[c] !== undefined) out.push(ENC[c]);
      else out.push(63);
    }
    return new Uint8Array(out);
  }

  var VGA = {
    background: '#000000', foreground: '#aaaaaa', cursor: '#aaaaaa', cursorAccent: '#000000',
    black: '#000000', red: '#aa0000', green: '#00aa00', yellow: '#aa5500',
    blue: '#0000aa', magenta: '#aa00aa', cyan: '#00aaaa', white: '#aaaaaa',
    brightBlack: '#555555', brightRed: '#ff5555', brightGreen: '#55ff55', brightYellow: '#ffff55',
    brightBlue: '#5555ff', brightMagenta: '#ff55ff', brightCyan: '#55ffff', brightWhite: '#ffffff'
  };

  if (window.Zmodem) Zmodem.DEBUG = false;
  var statusEl = document.getElementById('status');
  var overlay = document.getElementById('overlay');
  var term, ws, sentry, zsession = null, connected = false;

  function status(t) { statusEl.textContent = t; }

  // ---------------------------------------------------------------- screen size
  // 80x25 on computers and tablets, 40x24 on phones.  ?cols=40 or ?cols=80
  // in the address overrides it.
  var COLS = 80, ROWS = 25;
  var MOBILE = /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent) ||
               (navigator.maxTouchPoints > 1 && /Macintosh/.test(navigator.userAgent));   // iPadOS
  (function () {
    var m = /[?&]cols=(\d+)/.exec(location.search);
    var phone = MOBILE && Math.min(screen.width, screen.height) < 600;
    if (m) COLS = (+m[1] <= 40) ? 40 : 80;
    else if (phone) COLS = 40;
    if (COLS === 40) ROWS = 24;
    if (MOBILE) document.body.classList.add('mobile');
  })();

  function viewH() {                       // height left over above the phone keyboard
    return window.visualViewport ? window.visualViewport.height : window.innerHeight;
  }
  function fontSize() {
    var keys = document.getElementById('keys');
    var app = document.getElementById('app');
    var kh = ((keys && keys.offsetHeight) || 0) + ((app && app.offsetHeight) || 0);
    var w = window.innerWidth - 8, h = viewH() - 34 - kh;
    var byW = Math.floor(w / COLS / 0.5), byH = Math.floor(h / ROWS);
    if (EMBED) {                                     // the page's width, and 25 lines fit in the window
      w = wrapEl.clientWidth - 8;
      h = Math.max(COLS === 80 ? 400 : 336, window.innerHeight - 110 - kh);
      byW = Math.floor(w / COLS / 0.5); byH = Math.floor(h / ROWS);
    }
    var s = Math.max(8, Math.min(byW, byH));
    // 16, 20, 24 ... keep the font crisp; 14, 18, 22, 26 leave lines between the rows
    return s >= 16 ? Math.floor(s / 4) * 4 : s % 4 === 2 ? s - 1 : s;
  }

  function send(bytes) {
    if (ws && ws.readyState === 1) ws.send(bytes);
  }

  // ---------------------------------------------------------------- overlay
  function showBox(html) { overlay.innerHTML = html; overlay.style.display = 'flex'; }
  function hideBox() { overlay.style.display = 'none'; overlay.innerHTML = ''; term.focus(); }
  function kb(n) {
    if (n < 1024) return n + ' bytes';
    if (n < 1048576) return (n / 1024).toFixed(0) + ' KB';
    return (n / 1048576).toFixed(1) + ' MB';
  }
  var BAR = '<div class="pbar"><div id="zfill"></div></div><p id="zpct"></p>';
  var xferStart = 0;
  function progress(done, total) {               // bar + percent + speed + time left
    var fill = document.getElementById('zfill'), pct = document.getElementById('zpct');
    if (!fill || !pct) return;
    if (!xferStart) xferStart = Date.now();
    var secs = Math.max(0.5, (Date.now() - xferStart) / 1000), rate = done / secs;
    var p = total ? Math.min(100, Math.floor(done * 100 / total)) : 0;
    fill.style.width = p + '%';
    var left = (total && rate > 0) ? Math.max(0, Math.round((total - done) / rate)) : null;
    pct.textContent = (total ? p + '%  \u00b7  ' : '') + kb(done) + (total ? ' of ' + kb(total) : '') +
      '  \u00b7  ' + kb(Math.round(rate)) + '/s' +
      (left !== null && p < 100 ? '  \u00b7  ' + (left >= 60 ? Math.floor(left / 60) + 'm ' : '') + (left % 60) + 's left' : '');
  }

  // ---------------------------------------------------------------- zmodem
  function startZmodem(detection) {
    zsession = detection.confirm();
    zsession.on('session_end', function () { zsession = null; hideBox(); status('Connected'); });
    if (zsession.type === 'receive') {                 // BBS is sending us files
      showBox('<div class="box"><h3>Download</h3><p id="zinfo">Starting...</p>' + BAR +
              '<button id="zcancel">Cancel</button></div>');
      document.getElementById('zcancel').onclick = function () { try { zsession.abort(); } catch (e) {} };
      zsession.on('offer', function (xfer) {
        var d = xfer.get_details(), got = 0, parts = [];
        document.getElementById('zinfo').textContent = d.name;
        xferStart = 0;
        progress(0, d.size || 0);
        xfer.on('input', function (payload) {
          parts.push(new Uint8Array(payload));
          got += payload.length;
          progress(got, d.size || 0);
        });
        xfer.accept().then(function () {
          Zmodem.Browser.save_to_disk(parts, d.name);
        });
      });
      zsession.start();
    } else {                                           // BBS wants files from us
      showBox('<div class="box"><h3>Upload</h3><p>Choose the file(s) to send to ' + esc(BBS) + '.</p>' +
              '<input type="file" id="zfiles" multiple><p id="zinfo"></p>' + BAR +
              '<button id="zsend">Send</button> <button id="zcancel">Cancel</button></div>');
      document.getElementById('zcancel').onclick = function () { try { zsession.abort(); } catch (e) {} };
      document.getElementById('zsend').onclick = function () {
        var files = document.getElementById('zfiles').files;
        if (!files.length) return;
        this.disabled = true;
        document.getElementById('zinfo').textContent = 'Starting - waiting for the BBS...';
        Zmodem.Browser.send_files(zsession, files, {
          on_offer_response: function (obj, xfer) {
            document.getElementById('zinfo').textContent =
              xfer ? 'Sending ' + obj.name : 'The BBS skipped ' + obj.name + ' (already there?)';
            xferStart = 0;
            if (xfer) progress(0, obj.size);
          },
          on_file_complete: function (obj) {
            document.getElementById('zinfo').textContent = obj.name + ' sent.';
            progress(obj.size, obj.size);
          },
          on_progress: function (obj, xfer) {
            progress(xfer.get_offset(), xfer.get_details().size || obj.size);
          }
        }).then(function () { zsession.close(); })
          .catch(function (e) { document.getElementById('zinfo').textContent = 'Failed: ' + e; });
      };
    }
  }

  // ---------------------------------------------------------------- connect
  function connect() {
    hideBox();
    term.reset(); iceReset(); hsReset();
    if (window.SSMedia) { SSMedia.reset(); if (SSMedia.setSend) SSMedia.setSend(send); }
    term.write('\x1b[?25h');
    status('Connecting...');
    ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/bbs?cols=' + COLS + '&rows=' + ROWS, ['binary']);
    ws.binaryType = 'arraybuffer';
    sentry = new Zmodem.Sentry({
      to_terminal: function (octets) {
        var o = window.SSMedia ? SSMedia.filter(octets) : octets;   // sound commands out
        o = handshake(o);                                           // SyncTERM detection replies
        if (o.length) term.write(iceColors(decode(formFeed(o))));
      },
      sender: function (octets) { send(new Uint8Array(octets)); },
      on_retract: function () {},
      on_detect: function (detection) { startZmodem(detection); }
    });
    ws.onopen = function () { connected = true; away(true); status('Connected'); term.focus(); };
    ws.onmessage = function (ev) {
      try { sentry.consume(new Uint8Array(ev.data)); }
      catch (e) {                                       // transfer went wrong - stop it cleanly
        if (zsession) {
          try { zsession.abort(); } catch (e2) {}
          zsession = null;
          showBox('<div class="box"><h3>Transfer failed</h3><p>' + String(e.message || e).slice(0, 120) +
                  '</p><button id="zok">OK</button></div>');
          document.getElementById('zok').onclick = hideBox;
        }
      }
    };
    ws.onclose = function () {
      connected = false; away(false);
      if (zsession) { try { zsession.abort(); } catch (e) {} zsession = null; }
      status('Disconnected');
      showBox('<div class="box"><h3>Disconnected</h3><p>Thanks for calling ' + esc(BBS) + '.</p>' +
              '<button id="again">Connect again</button></div>');
      document.getElementById('again').onclick = connect;
    };
  }

  // Leaving the page hangs up, which doors don't like: the browser asks first,
  // and the links of the page open beside the terminal while a call is on.
  window.addEventListener('beforeunload', function (e) { if (connected) { e.preventDefault(); e.returnValue = ''; } });
  function away(on) {
    if (!EMBED) return;
    document.querySelectorAll('a[href]').forEach(function (a) {
      if (a.getAttribute('href')[0] === '#') return;
      if (on && !a.target) { a.target = '_blank'; a.dataset.beside = '1'; }
      if (!on && a.dataset.beside) { a.removeAttribute('target'); delete a.dataset.beside; }
    });
  }

  function start() {
    term = new Terminal({
      cols: COLS, rows: ROWS, fontFamily: '"IBM VGA", monospace', fontSize: fontSize(),
      lineHeight: 1, letterSpacing: 0, customGlyphs: true, cursorBlink: true,
      scrollback: 0, theme: VGA, allowTransparency: false, drawBoldTextInBrightColors: true
    });
    term.open(document.getElementById('term'));
    if (window.SSMedia) SSMedia.attachImages(term);     // sixel pictures
    if (window.SSKittyTap) SSKittyTap.attach(term, send);   // Kitty pictures, TAP sound
    term.onData(function (d) { input(mods(d)); });
    term.onBinary(function (d) { if (connected && !zsession) send(encode(d)); });
    window.addEventListener('resize', fit);
    if (window.visualViewport) window.visualViewport.addEventListener('resize', fit);
    setupKeys();
    fit();
    splash();
  }

  // ---------------------------------------------------------------- input
  function input(d) {
    if (waiting) { if (d === '\r') wantConnect(); return; }
    if (connected && !zsession) send(encode(d));
  }

  function fit() {
    if (!EMBED && document.body.classList.contains('touch'))      // keep the key bar above the phone keyboard
      document.body.style.height = viewH() + 'px';
    term.options.fontSize = fontSize();
    if (!EMBED) window.scrollTo(0, 0);
  }

  // ---------------------------------------------------------------- touch key bar
  // ESC, CTRL, ALT and arrows for phones/tablets, which have no such keys.
  // CTRL and ALT are "sticky": tap one, then the next key you type gets it.
  var ctrlOn = false, altOn = false;

  function mods(d) {
    if (!ctrlOn && !altOn) return d;
    if (ctrlOn && d.length === 1) {
      var c = d.toUpperCase().charCodeAt(0);
      if (c >= 64 && c <= 95) d = String.fromCharCode(c - 64);      // ^A..^Z, ^[ etc.
      else if (d === ' ') d = '\x00';
    }
    if (altOn) d = '\x1b' + d;
    setMod('ctrl', false); setMod('alt', false);
    return d;
  }
  function setMod(k, on) {
    if (k === 'ctrl') ctrlOn = on; else altOn = on;
    var b = document.querySelector('#keys button[data-k="' + k + '"]');
    if (b) b.classList.toggle('on', on);
  }
  function arrow(ch) {
    var app = term.modes && term.modes.applicationCursorKeysMode;
    return (app ? '\x1bO' : '\x1b[') + ch;
  }
  function setupKeys() {
    var touch = ('ontouchstart' in window) || navigator.maxTouchPoints > 0 ||
                (window.matchMedia && matchMedia('(pointer: coarse)').matches);
    if (!touch) return;
    document.body.classList.add('touch');
    var bar = document.getElementById('keys');
    bar.addEventListener('pointerdown', function (e) {
      var b = e.target.closest('button');
      if (!b) return;
      e.preventDefault();                       // keep the phone keyboard where it is
      var k = b.getAttribute('data-k');
      if (k === 'ctrl') { setMod('ctrl', !ctrlOn); return; }
      if (k === 'alt') { setMod('alt', !altOn); return; }
      if (k === 'kbd') { term.focus(); return; }
      var seq = { esc: '\x1b', up: arrow('A'), down: arrow('B'), right: arrow('C'), left: arrow('D') }[k];
      if (seq) input(altOn ? mods(seq) : (setMod('ctrl', false), seq));
    });
  }

  // ---------------------------------------------------------------- splash
  var waiting = false;
  function splash() {
    var E = '\x1b[';
    function c(text, color) {                       // centred line
      var pad = Math.max(0, Math.floor((COLS - text.length) / 2));
      return ' '.repeat(pad) + E + color + 'm' + text + E + '0m';
    }
    var narrow = COLS < 80, rule = narrow ? 34 : 60;
    var lines = [
      E + '?25l' + E + '2J' + E + 'H' + E + '0m',
      '', '', '', '', '',
      c('▄'.repeat(rule), '1;30'),
      '',
      c('W E L C O M E   T O', '0;31'),
      '',
      c(BBS.length * 3 < (narrow ? 36 : 76) ? BBS.toUpperCase().split('').join('  ') : BBS.length * 2 < (narrow ? 38 : 78) ? BBS.toUpperCase().split('').join(' ') : BBS, '1;31'),
      '', '',
      '',
      c('▀'.repeat(rule), '1;30'),
      '', '',
      c(narrow ? 'Tap here to connect' : EMBED ? 'Click here to connect' : 'Press ENTER to connect', '1;37'),
      '', ''
    ];
    if (narrow) {
      if (TELNET) lines.push(c('telnet: ' + TELNET, '1;30'));
    } else {
      lines.push(c((location.protocol === 'https:' ? 'Secure connection' : '') + (TELNET ? '  ·  telnet: ' + TELNET : ''), '1;30'));
    }
    term.write(lines.join('\r\n'));
    waiting = true;
    status(COLS < 80 ? 'Tap to connect' : EMBED ? 'Click to connect' : 'Press Enter to connect');
    if (!EMBED) term.focus();
  }

  function wantConnect() {
    if (!waiting) return;
    waiting = false;
    connect();
  }
  document.addEventListener('click', function (e) {
    if (waiting && e.target.closest && e.target.closest('#term')) wantConnect();
  });

  if (document.fonts && document.fonts.load) {
    document.fonts.load('16px "IBM VGA"').then(start, start);
  } else start();
})();
