// media.js - sixel pictures and SyncTERM sound for the Shadowscope web terminal
// Shadowscope BBS, 11-2026.  Used by term.js; needs xterm.js 5.5 and
// addon-image.js (xterm.js image addon 0.8.0, MIT).
//
// Pictures: doors such as NESDoor draw with sixel graphics sized for
// SyncTERM's 640x400 screen (8x16 pixel characters).  The image addon puts
// one sixel pixel on one browser pixel, which would make pictures the wrong
// size for our scaled font, so here every picture is taken in as if the
// characters were 8x16 and then scaled to the real character size (with
// hard pixel edges), exactly like the text around it.
//
// Sound: SyncTERM's audio commands arrive as APC strings
//   ESC _ SyncTERM:C;S;<name>;<base64 file> ESC \     store a file
//   ESC _ SyncTERM:A;Load;S=<slot>;<name> ESC \       load it into a slot
//   ESC _ SyncTERM:A;Queue;C=<ch>;S=<slot>;V=<vol> ESC \   play after what's queued
//   ESC _ SyncTERM:A;Flush;C=<ch> ESC \               stop the channel
// They are taken out of the data before it reaches xterm.js and played with
// the browser's Web Audio.  WAV (PCM 8/16 bit) files are understood.
//
// Kitty graphics (ESC _ G) and TAP sound (ESC _ A a=...) are passed on to
// kitty-tap.js.
(function () {
  'use strict';

  var NOMINAL = { width: 8, height: 16 };     // SyncTERM character cell

  // ------------------------------------------------------------ pictures
  function attachImages(term) {
    if (!window.ImageAddon || !window.ImageAddon.ImageAddon) return null;
    var addon = new window.ImageAddon.ImageAddon({
      sixelSupport: true, iipSupport: false, sixelScrolling: true,
      storageLimit: 64, showPlaceholder: false
    });
    term.loadAddon(addon);
    try {
      var st = addon._storage, rd = addon._renderer;
      var desc = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(rd), 'cellSize');
      var nominal = false;
      Object.defineProperty(rd, 'cellSize', {
        configurable: true,
        get: function () { return nominal ? NOMINAL : desc.get.call(rd); }
      });
      var addImage = st.addImage;
      st.addImage = function (img) {
        nominal = true;
        try { return addImage.call(st, img); } finally { nominal = false; }
      };
      // scale pictures with hard pixel edges (the addon's own scaling smooths them)
      rd._rescaleImage = function (spec, cw, ch) {
        if (cw === spec.actualCellSize.width && ch === spec.actualCellSize.height) return;
        var ow = spec.origCellSize.width, oh = spec.origCellSize.height;
        if (cw === ow && ch === oh) {
          spec.actual = spec.orig;
          spec.actualCellSize.width = ow; spec.actualCellSize.height = oh;
          return;
        }
        // The addon cuts the picture into ceil(width / cell width) tiles per
        // row; keep that equal to the count it was stored with (a scaled
        // width like 193px over 19.26px cells would otherwise give one more
        // tile per row and scramble every row after the first).
        var cols = Math.ceil(spec.orig.width / ow), rows = Math.ceil(spec.orig.height / oh);
        var w = Math.max(1, Math.min(Math.ceil(spec.orig.width * cw / ow), Math.floor(cols * cw - 0.01)));
        var h = Math.max(1, Math.min(Math.ceil(spec.orig.height * ch / oh), Math.floor(rows * ch - 0.01)));
        var c = document.createElement('canvas');
        c.width = w; c.height = h;
        var ctx = c.getContext('2d');
        if (!ctx) return;
        ctx.imageSmoothingEnabled = false;
        ctx.drawImage(spec.orig, 0, 0, w, h);
        spec.actual = c;
        spec.actualCellSize.width = cw; spec.actualCellSize.height = ch;
      };
    } catch (e) {
      if (window.console) console.warn('media.js: picture scaling not available', e);
    }
    return addon;
  }

  // ------------------------------------------------------------ sound
  var actx = null, files = {}, slots = {}, chans = {};
  var fmd5 = {}, chanVol = {}, reply = null;        // sound caching + upstream replies

  // Terminal -> BBS reply channel (set by term.js), raw bytes
  function setSend(fn) { reply = fn; }
  function sendRaw(str) {
    if (!reply) return;
    var a = new Uint8Array(str.length);
    for (var i = 0; i < str.length; i++) a[i] = str.charCodeAt(i) & 0xff;
    try { reply(a); } catch (e) {}
  }

  // MD5 (bytes -> lowercase hex); doors verify the cached sound files by it.
  function md5(bytes) {
    function rl(n, c) { return (n << c) | (n >>> (32 - c)); }
    function ad(a, b) { return (a + b) & 0xffffffff; }
    function cm(q, a, b, x, s, t) { return ad(rl(ad(ad(a, q), ad(x, t)), s), b); }
    function ff(a, b, c, d, x, s, t) { return cm((b & c) | (~b & d), a, b, x, s, t); }
    function gg(a, b, c, d, x, s, t) { return cm((b & d) | (c & ~d), a, b, x, s, t); }
    function hh(a, b, c, d, x, s, t) { return cm(b ^ c ^ d, a, b, x, s, t); }
    function ii(a, b, c, d, x, s, t) { return cm(c ^ (b | ~d), a, b, x, s, t); }
    var len = bytes.length, nb = (((len + 8) >> 6) + 1), w = new Array(nb * 16);
    for (var z = 0; z < w.length; z++) w[z] = 0;
    for (var i = 0; i < len; i++) w[i >> 2] |= bytes[i] << ((i % 4) * 8);
    w[len >> 2] |= 0x80 << ((len % 4) * 8);
    w[nb * 16 - 2] = len * 8;
    var a = 1732584193, b = -271733879, c = -1732584194, d = 271733878;
    for (i = 0; i < w.length; i += 16) {
      var oa = a, ob = b, oc = c, od = d;
      a=ff(a,b,c,d,w[i],7,-680876936);d=ff(d,a,b,c,w[i+1],12,-389564586);c=ff(c,d,a,b,w[i+2],17,606105819);b=ff(b,c,d,a,w[i+3],22,-1044525330);
      a=ff(a,b,c,d,w[i+4],7,-176418897);d=ff(d,a,b,c,w[i+5],12,1200080426);c=ff(c,d,a,b,w[i+6],17,-1473231341);b=ff(b,c,d,a,w[i+7],22,-45705983);
      a=ff(a,b,c,d,w[i+8],7,1770035416);d=ff(d,a,b,c,w[i+9],12,-1958414417);c=ff(c,d,a,b,w[i+10],17,-42063);b=ff(b,c,d,a,w[i+11],22,-1990404162);
      a=ff(a,b,c,d,w[i+12],7,1804603682);d=ff(d,a,b,c,w[i+13],12,-40341101);c=ff(c,d,a,b,w[i+14],17,-1502002290);b=ff(b,c,d,a,w[i+15],22,1236535329);
      a=gg(a,b,c,d,w[i+1],5,-165796510);d=gg(d,a,b,c,w[i+6],9,-1069501632);c=gg(c,d,a,b,w[i+11],14,643717713);b=gg(b,c,d,a,w[i],20,-373897302);
      a=gg(a,b,c,d,w[i+5],5,-701558691);d=gg(d,a,b,c,w[i+10],9,38016083);c=gg(c,d,a,b,w[i+15],14,-660478335);b=gg(b,c,d,a,w[i+4],20,-405537848);
      a=gg(a,b,c,d,w[i+9],5,568446438);d=gg(d,a,b,c,w[i+14],9,-1019803690);c=gg(c,d,a,b,w[i+3],14,-187363961);b=gg(b,c,d,a,w[i+8],20,1163531501);
      a=gg(a,b,c,d,w[i+13],5,-1444681467);d=gg(d,a,b,c,w[i+2],9,-51403784);c=gg(c,d,a,b,w[i+7],14,1735328473);b=gg(b,c,d,a,w[i+12],20,-1926607734);
      a=hh(a,b,c,d,w[i+5],4,-378558);d=hh(d,a,b,c,w[i+8],11,-2022574463);c=hh(c,d,a,b,w[i+11],16,1839030562);b=hh(b,c,d,a,w[i+14],23,-35309556);
      a=hh(a,b,c,d,w[i+1],4,-1530992060);d=hh(d,a,b,c,w[i+4],11,1272893353);c=hh(c,d,a,b,w[i+7],16,-155497632);b=hh(b,c,d,a,w[i+10],23,-1094730640);
      a=hh(a,b,c,d,w[i+13],4,681279174);d=hh(d,a,b,c,w[i],11,-358537222);c=hh(c,d,a,b,w[i+3],16,-722521979);b=hh(b,c,d,a,w[i+6],23,76029189);
      a=hh(a,b,c,d,w[i+9],4,-640364487);d=hh(d,a,b,c,w[i+12],11,-421815835);c=hh(c,d,a,b,w[i+15],16,530742520);b=hh(b,c,d,a,w[i+2],23,-995338651);
      a=ii(a,b,c,d,w[i],6,-198630844);d=ii(d,a,b,c,w[i+7],10,1126891415);c=ii(c,d,a,b,w[i+14],15,-1416354905);b=ii(b,c,d,a,w[i+5],21,-57434055);
      a=ii(a,b,c,d,w[i+12],6,1700485571);d=ii(d,a,b,c,w[i+3],10,-1894986606);c=ii(c,d,a,b,w[i+10],15,-1051523);b=ii(b,c,d,a,w[i+1],21,-2054922799);
      a=ii(a,b,c,d,w[i+8],6,1873313359);d=ii(d,a,b,c,w[i+15],10,-30611744);c=ii(c,d,a,b,w[i+6],15,-1560198380);b=ii(b,c,d,a,w[i+13],21,1309151649);
      a=ii(a,b,c,d,w[i+4],6,-145523070);d=ii(d,a,b,c,w[i+11],10,-1120210379);c=ii(c,d,a,b,w[i+2],15,718787259);b=ii(b,c,d,a,w[i+9],21,-343485551);
      a=ad(a,oa);b=ad(b,ob);c=ad(c,oc);d=ad(d,od);
    }
    function hx(n){var o='';for(var j=0;j<4;j++)o+=('0'+((n>>(j*8))&0xff).toString(16)).slice(-2);return o;}
    return hx(a)+hx(b)+hx(c)+hx(d);
  }


  function audioContext() {
    if (!actx) {
      var AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return null;
      try { actx = new AC(); } catch (e) { return null; }
    }
    if (actx.state === 'suspended') { try { actx.resume(); } catch (e) {} }
    return actx;
  }
  // browsers only allow sound after the visitor clicks or types
  function unlock() { audioContext(); }
  document.addEventListener('keydown', unlock, true);
  document.addEventListener('mousedown', unlock, true);
  document.addEventListener('touchstart', unlock, true);

  function b64bytes(s) {
    var bin = atob(s.replace(/[^A-Za-z0-9+/=]/g, ''));
    var out = new Uint8Array(bin.length);
    for (var i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
    return out;
  }

  function wavToBuffer(ctx, b) {               // PCM WAV -> AudioBuffer
    function u32(o) { return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24) >>> 0; }
    function u16(o) { return b[o] | (b[o + 1] << 8); }
    if (b.length < 44 || String.fromCharCode(b[0], b[1], b[2], b[3]) !== 'RIFF') return null;
    var p = 12, fmt = null, data = null, dlen = 0;
    while (p + 8 <= b.length) {
      var id = String.fromCharCode(b[p], b[p + 1], b[p + 2], b[p + 3]), len = u32(p + 4);
      if (id === 'fmt ') fmt = p + 8;
      else if (id === 'data') { data = p + 8; dlen = Math.min(len, b.length - data); break; }
      p += 8 + len + (len & 1);
    }
    if (fmt === null || data === null || u16(fmt) !== 1) return null;
    var ch = u16(fmt + 2), rate = u32(fmt + 4), bits = u16(fmt + 14);
    var bytes = bits / 8, frames = Math.floor(dlen / (bytes * ch));
    if (!frames || ch < 1 || (bits !== 8 && bits !== 16) || rate < 3000 || rate > 192000) return null;
    var buf = ctx.createBuffer(ch, frames, rate);
    for (var c = 0; c < ch; c++) {
      var out = buf.getChannelData(c);
      for (var i = 0; i < frames; i++) {
        var o = data + (i * ch + c) * bytes;
        if (bits === 8) out[i] = (b[o] - 128) / 128;
        else { var v = b[o] | (b[o + 1] << 8); if (v & 0x8000) v -= 0x10000; out[i] = v / 32768; }
      }
    }
    return buf;
  }

  function chan(n) {
    if (!chans[n]) chans[n] = { next: 0, playing: [] };
    return chans[n];
  }

  function queue(c, slot, vol) {
    var ctx = audioContext();
    var buf = slots[slot];
    if (!ctx || !buf || ctx.state !== 'running') return;
    var ch = chan(c), now = ctx.currentTime;
    if (ch.next < now + 0.05) ch.next = now + 0.15;   // (re)start with a small cushion
    if (ch.next > now + 2) return;                    // fell far behind - drop, don't lag
    var src = ctx.createBufferSource(), g = ctx.createGain();
    g.gain.value = Math.max(0, Math.min(100, vol)) / 100;
    src.buffer = buf;
    src.connect(g); g.connect(ctx.destination);
    src.start(ch.next);
    ch.next += buf.duration;
    ch.playing.push(src);
    src.onended = function () {
      var i = ch.playing.indexOf(src);
      if (i >= 0) ch.playing.splice(i, 1);
    };
  }

  function flush(c) {
    var ch = chan(c);
    ch.playing.forEach(function (s) { try { s.stop(); } catch (e) {} });
    ch.playing = []; ch.next = 0;
  }

  function args(parts) {                       // ["S=3","V=70"] -> {S:"3",V:"70"}
    var o = {};
    parts.forEach(function (p) { var i = p.indexOf('='); if (i > 0) o[p.slice(0, i)] = p.slice(i + 1); });
    return o;
  }

  function command(s) {                        // one APC string, without ESC _ / ESC \
    if (s.slice(0, 9) !== 'SyncTERM:') return;
    var body = s.slice(9);
    if (body.slice(0, 4) === 'C;S;') {        // store file: C;S;name;base64
      var semi = body.indexOf(';', 4);
      if (semi < 0) return;
      var name = body.slice(4, semi);
      try { files[name] = b64bytes(body.slice(semi + 1)); delete fmd5[name]; } catch (e) {}
      return;
    }
    // Sound-capability query (e.g. Q;libsndfile): answer "yes" so doors that
    // probe before sending recorded sounds will send them to us.
    if (body.slice(0, 2) === 'Q;') { sendRaw('\x1b[=7;100;0;1c'); return; }
    // Cache list (C;L[;pattern]): report the files we hold, with MD5, so the
    // door knows what to upload and that its upload succeeded.
    if (body === 'C;L' || body.slice(0, 4) === 'C;L;') {
      var list = '';
      for (var k in files) { if (fmd5[k] === undefined) fmd5[k] = md5(files[k]); list += k + '\t' + fmd5[k] + '\n'; }
      sendRaw('\x1b_SyncTERM:C;L\n' + list + '\x1b\\');
      return;
    }
    var parts = body.split(';');
    if (parts[0] !== 'A') return;
    var op = parts[1], a = args(parts.slice(2));
    if (op === 'Load') {
      var fname = parts[parts.length - 1], ctx = audioContext();
      if (ctx && files[fname] && a.S !== undefined) {
        var buf = wavToBuffer(ctx, files[fname]);
        if (buf) slots[a.S] = buf;
      }
    } else if (op === 'Copy') {               // duplicate a slot (door keeps an original, queues a copy)
      if (a.S !== undefined && a.D !== undefined && slots[a.S]) slots[a.D] = slots[a.S];
    } else if (op === 'Volume') {             // per-channel volume for later Queues
      if (a.C !== undefined) chanVol[a.C] = +a.V;
    } else if (op === 'Queue') {
      var ch = a.C || '0';
      var vol = a.V !== undefined ? +a.V : (chanVol[ch] === undefined ? 100 : chanVol[ch]);
      queue(ch, a.S, vol);
    } else if (op === 'Flush') {
      flush(a.C || '0');
    }
  }

  // ------------------------------------------------------------ APC filter
  // Takes the raw bytes from the BBS, returns them minus any APC strings
  // (which are handled above).  Works across chunk boundaries.
  var st = 0, apc = [];                        // 0 data, 1 ESC, 2 in APC, 3 APC ESC
  var MAXAPC = 4 * 1024 * 1024;
  function filter(bytes) {
    var n = bytes.length, i;
    if (st === 0) {                            // fast path: nothing that could start an APC
      for (i = 0; i < n; i++) if (bytes[i] === 27) break;
      if (i === n) return bytes;
    }
    var out = [];
    for (i = 0; i < n; i++) {
      var b = bytes[i];
      if (st === 0) {
        if (b === 27) st = 1;
        else out.push(b);
      } else if (st === 1) {
        if (b === 95) { st = 2; apc = []; }                     // ESC _
        else { st = 0; out.push(27); if (b === 27) { st = 1; } else out.push(b); }
      } else if (st === 2) {
        if (b === 27) st = 3;
        else if (apc.length < MAXAPC) apc.push(b);
      } else {                                                  // after ESC inside APC
        if (b === 92) {                                         // ESC \ = end
          st = 0;
          var s = '';
          for (var j = 0; j < apc.length; j += 8192)
            s += String.fromCharCode.apply(null, apc.slice(j, j + 8192));
          apc = [];
          var K = window.SSKittyTap;
          if (K && s.charCodeAt(0) === 71) {                   // "G": Kitty graphics -
            // handed to xterm.js in stream order as OSC 7779 (kitty-tap.js),
            // so the picture lands where the cursor is at that point
            out.push(27, 93, 55, 55, 55, 57, 59);
            for (var q = 1; q < s.length; q++) out.push(s.charCodeAt(q));
            out.push(27, 92);
          } else if (K && s.charCodeAt(0) === 65 && s.charAt(1) !== ';') {   // "A": TAP sound
            try { K.tap(s.slice(1)); } catch (e) {}
          } else {
            try { command(s); } catch (e) {}
          }
        } else { st = 2; apc.push(27); if (b !== 27) apc.push(b); else st = 3; }
      }
    }
    return out;
  }
  // a pending lone ESC at a chunk end is held until the next chunk
  function reset() { st = 0; apc = []; Object.keys(chans).forEach(flush); }


  // ------------------------------------------------------------ ANSI music
  // Old DOS doors play tunes with  ESC [ M <BASIC PLAY string> Ctrl-N  (also
  // ESC [ N and ESC [ | as the start).  The string is taken out of the data and
  // played as a PC-speaker style square wave.  ESC [ M is also "delete line",
  // so it is only treated as music when everything up to the Ctrl-N is valid
  // PLAY text; otherwise the bytes are passed through unchanged.
  var mst = 0, mbuf = [], mnext = 0;
  var MML = /^[A-Ga-gLlOoTtPpRrNnMmBbFfSs0-9#+\-.<> ]$/;
  function playMML(str) {
    var ctx = audioContext();
    if (!ctx || ctx.state !== 'running') return;
    var s = str.toUpperCase(), i = 0, tempo = 120, len = 4, oct = 4, art = 7 / 8;
    var t = Math.max(mnext, ctx.currentTime + 0.05);
    if (t > ctx.currentTime + 30) return;                // way behind - skip
    function num() { var m = /^\d+/.exec(s.slice(i)); if (!m) return null; i += m[0].length; return +m[0]; }
    function dots(d) { var f = 1, add = 0.5; while (s[i] === '.') { f += add; add /= 2; i++; } return d * f; }
    function dur(l) { return (4 / l) * (60 / tempo); }
    function tone(semi, d) {                             // semi: 0 = C in octave 0
      var f = 261.63 * Math.pow(2, (semi - 36) / 12);   // octave 3 starts at middle C
      var on = d * art;
      if (f < 20 || f > 12000) { t += d; return; }
      var o = ctx.createOscillator(), g = ctx.createGain();
      o.type = 'square'; o.frequency.value = f;
      g.gain.setValueAtTime(0.06, t); g.gain.setValueAtTime(0, t + on);
      o.connect(g); g.connect(ctx.destination);
      o.start(t); o.stop(t + on + 0.01);
      t += d;
    }
    var SEMI = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
    while (i < s.length) {
      var c = s[i++], n;
      if (c === ' ') continue;
      if (SEMI[c] !== undefined) {
        var semi = SEMI[c];
        if (s[i] === '#' || s[i] === '+') { semi++; i++; } else if (s[i] === '-') { semi--; i++; }
        n = num();
        tone(oct * 12 + semi, dots(dur(n || len)));
      } else if (c === 'N') {
        n = num() || 0;
        var d = dots(dur(len));
        if (n === 0) t += d; else tone(n - 1, d);
      } else if (c === 'P' || c === 'R') {
        n = num(); t += dots(dur(n || len));
      } else if (c === 'L') { n = num(); if (n) len = Math.min(64, Math.max(1, n)); }
      else if (c === 'O') { n = num(); if (n !== null) oct = Math.min(6, Math.max(0, n)); }
      else if (c === 'T') { n = num(); if (n) tempo = Math.min(255, Math.max(32, n)); }
      else if (c === '<') { if (oct > 0) oct--; }
      else if (c === '>') { if (oct < 6) oct++; }
      else if (c === 'M') {
        var m = s[i++];
        if (m === 'N') art = 7 / 8; else if (m === 'L') art = 1; else if (m === 'S') art = 3 / 4;
      }
    }
    mnext = t;
  }
  function music(bytes) {
    var n = bytes.length, i;
    if (mst === 0) {
      for (i = 0; i < n; i++) if (bytes[i] === 27) break;
      if (i === n) return bytes;
    }
    var out = [];
    function spill() { for (var k = 0; k < mbuf.length; k++) out.push(mbuf[k]); mbuf = []; }
    for (i = 0; i < n; i++) {
      var b = bytes[i];
      if (mst === 0) {
        if (b === 27) { mst = 1; mbuf = [27]; } else out.push(b);
      } else if (mst === 1) {
        if (b === 91) { mst = 2; mbuf.push(b); }
        else { mst = 0; spill(); i--; }
      } else if (mst === 2) {
        if (b === 77 || b === 78 || b === 124) { mst = 3; mbuf.push(b); }
        else { mst = 0; spill(); i--; }
      } else {
        if (b === 14) {                                  // Ctrl-N ends the tune
          var str = String.fromCharCode.apply(null, mbuf.slice(3));
          mbuf = []; mst = 0;
          try { playMML(str); } catch (e) {}
        } else if (mbuf.length < 2048 && MML.test(String.fromCharCode(b))) {
          mbuf.push(b);
        } else { mst = 0; spill(); i--; }
      }
    }
    return out;
  }

  window.SSMedia = { attachImages: attachImages, setSend: setSend, filter: function (b) { return music(filter(b)); }, reset: function () { reset(); mst = 0; mbuf = []; mnext = 0; if (window.SSKittyTap) SSKittyTap.reset(); }, unlock: unlock };
})();
