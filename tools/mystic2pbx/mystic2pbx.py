#!/usr/bin/env python3
"""Mystic BBS 1.12 theme -> PB-X (ProBoard 2.x menus) converter.

Usage: mystic2pbx.py <themes dir> <theme> <output dir> [--default-theme shadowscope]
                     [--pbdir C:\\PB\\]

Reads  <themes>/<theme>/menus/*.mnu, <theme>/text/*.ans|*.asc and theme.ini,
       following the theme's fallback chain (theme.ini [Fallback]) the way
       Mystic does, so the result is complete on its own.
Writes <out>/TXTFILES/*.ANS|*.ASC, <out>/MENUS/*.PBM, <out>/CONVERSION-REPORT.txt
Never modifies the source.

Based on mystic2pb.py (the ProBoard 2.30 converter); PB-X differences:
  - Mystic picks name.c80.ans for an 80-column caller: so does this.
  - door commands keep running natively (DOOR32, DOOR.SYS/DOSBox socket
    doors, stdio doors), with PB-X's command codes; NetFoss/BBSFoss doors
    and DOSXTRN (DX) doors go through PBXNF.BAT / PBXDX.BAT (RGFOSSIL)
  - IT / IR (telnet / rlogin out) -> PB-X functions 77 / 78
  - 8.3 names never contain '~'
"""
import os, re, sys, struct, collections, argparse, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mci import convert, TEMPLATE_RE, visible_len
from mnu import read_mnu
import configparser

# Mystic theme -> PB-X language (NAME.PBL); the theme menus' "GE 14 /theme" picks these
THEME_LANG = {'shadowscope': 'ENGLISH', 'default': 'DEFAULT', 'oz': 'OZ', 'shadowmoon': 'MOON',
              'deutsch': 'DEUTSCH', 'spanish': 'SPANISH', 'psychodelicioux': 'PSYCHO', 'ascii': 'TEXTONLY'}

CFG = dict(bbs_name='Shadowscope BBS', sysop_name='Captain Obvious')
RUMOR = re.compile(r'(?:\|CR\s*)?(?:\x1b\[0;40 D)?(?:\|0\d|\|1\d)?\s*Rumor [Hh]as it[^|]*(?:\|CR\s*)?(?:\|\d\d)?\s*\|&1(?:\x1b\[0;0 D)?(?:\s*\|CR)?')

def squeeze(p):
    """shorten an ANSI prompt without changing what it shows."""
    p = re.sub(r'\x1b\[[0-9;]*m(?=\x1b\[0[;m])', '', p)                 # colour immediately overridden by a reset
    st = {'b': 0, 'k': 0, 'f': 37, 'g': 40}                                  # rewrite every SGR as the minimal change
    def sgr(m):
        new = dict(st)
        for c in (m.group(1) or '0').split(';'):
            c = int(c or 0)
            if c == 0: new = {'b': 0, 'k': 0, 'f': 37, 'g': 40}
            elif c == 1: new['b'] = 1
            elif c == 5: new['k'] = 1
            elif 30 <= c <= 37: new['f'] = c
            elif 40 <= c <= 47: new['g'] = c
        out = []
        if (st['b'] and not new['b']) or (st['k'] and not new['k']):
            out = ['0']; base = {'b': 0, 'k': 0, 'f': 37, 'g': 40}
        else: base = st
        if new['b'] and not base['b']: out.append('1')
        if new['k'] and not base['k']: out.append('5')
        if new['f'] != base['f']: out.append(str(new['f']))
        if new['g'] != base['g']: out.append(str(new['g']))
        st.clear(); st.update(new)
        return '\x1b[' + ';'.join(out) + 'm' if out else ''
    p = re.sub(r'\x1b\[([0-9;]*)m', sgr, p)
    p = re.sub(r'(?:\x1b\[C){2,}', lambda m: '\x1b[%dC' % (len(m.group(0)) // 3), p)
    return p

# ---------------------------------------------------------------- 8.3 names
class Names:
    def __init__(s): s.map = {}; s.used = set()

    def get(s, stem, fixed=None):
        key = stem.lower()
        if key in s.map: return s.map[key]
        if fixed: s.map[key] = fixed; s.used.add(fixed); return fixed
        base = re.sub(r'[^A-Za-z0-9_\-]', '', stem).upper()[:8] or 'FILE'
        name = base; n = 1
        while name in s.used:
            suf = str(n); name = base[:8 - len(suf)] + suf; n += 1
        s.map[key] = name; s.used.add(name); return name

# ---------------------------------------------------------------- report
class Report:
    def __init__(s): s.sec = collections.OrderedDict()
    def add(s, section, line): s.sec.setdefault(section, []).append(line)
    def text(s):
        out = []
        for k, v in s.sec.items():
            out += ['', '=' * 78, k, '=' * 78] + v
        return '\r\n'.join(out) + '\r\n'

# ---------------------------------------------------------------- PBM writer
TF = b'\xff' * 42

def access_record(minlevel=0, maxlevel=0, flags=0, flagsnot=0):
    r = struct.pack('<HHIIBBBHH', minlevel, maxlevel, flags, flagsnot, 0, 0, 0, 0, 0)
    r += TF + b'\xff' + struct.pack('<II', 0, 0) + b'\0' * 50
    assert len(r) == 120
    return r

def cfix(s, n, what, warn):
    b = s.encode('cp437', 'replace')
    if len(b) > n - 1:
        warn(f'{what} truncated to {n-1} bytes (was {len(b)})'); b = b[:n - 1]
    return b + b'\0' * (n - len(b))

def write_pbm(path, prompt, items, warn, color=7, highlight=15):
    d = struct.pack('<I', 0) + cfix(prompt, 200, 'menu prompt', warn) + bytes([color, highlight]) + b'\0' * 9 + b'\0' * 100
    assert len(d) == 315
    for it in items:
        r = struct.pack('<I', 0) + cfix(it['text'], 160, 'menu text', warn) + cfix(it['data'], 160, 'menu data', warn)
        r += bytes([it.get('color', 7), it['hotkey']]) + struct.pack('<H', it['func']) + b'\0' * 16
        r += access_record(*it['acc']) + bytes([it.get('ok', 0)]) + b'\0' * 49   # extra[0]: PB-X ok=yes/no
        assert len(r) == 514
        d += r
    open(path, 'wb').write(d)

# ---------------------------------------------------------------- ACS
# Mystic security level -> ProBoard level (as set up in PROCFG)
LEVELS = {10: 10, 20: 35, 25: 45, 255: 100}
def map_level(v):
    if v <= 0: return 0
    for m in sorted(LEVELS):
        if v <= m: return LEVELS[m]
    return LEVELS[max(LEVELS)]

def parse_acs(acs, warn):
    """Return (minlevel, maxlevel, flags, flagsnot, ok, okcond) ; ok=False if condition can't be honoured.
    okcond: 0, or 1/2 = only after a Yes/No to the last yes/no question (Mystic OK / !OK -> PB-X ok=yes/no)."""
    mn = mx = fl = fn = 0; ok = True; okc = 0; unknown = False
    if not acs: return (0, 0, 0, 0, True, 0, False)
    if re.search(r'[|()]', acs):
        warn(f'complex access "{acs}" simplified'); ok = None; unknown = True
    for neg, kind, val in re.findall(r'(!?)(\^|%|[a-zA-Z])((?<=[a-zA-Z])(?:[0-9]+|[A-Za-z])|)', acs.replace('&', '')):
        if kind == 's' and val.isdigit():
            v = map_level(int(val))
            if neg: mx = v - 1 if not mx else min(mx, v - 1)
            else: mn = max(mn, v)
        elif kind in 'fd' and len(val) == 1 and val.isalpha():   # Mystic flag sets 1 (F) and 2 (D) -> ProBoard's flags
                                                                 # (the user's menus use only set-2 D, set 1 not at all)
            bit = 1 << (31 - (ord(val.upper()) - 65))
            if neg: fn |= bit
            else: fl |= bit
        elif kind == '^': pass
        elif kind in 'xX' and val.isdigit():           # screen width: PB-X callers get the 80-column version
            if neg and int(val) <= 80: ok = 'narrow'
        elif kind in 'yY' and val.isdigit(): pass      # screen height
        elif kind in 'Oo' and val.upper() == 'K':
            okc = 2 if neg else 1   # PB-X: the answer to the last yes/no question (function 79)
        else:
            warn(f'access condition "{neg}{kind}{val}" (in "{acs}") has no ProBoard equivalent; ignored')
            unknown = True
    return (mn, mx, fl, fn, ok, okc, unknown)

def merge_acc(a, b):
    mn = max(a[0], b[0]); mx = min(x for x in (a[1], b[1]) if x) if (a[1] or b[1]) else 0
    return (mn, mx, a[2] | b[2], a[3] | b[3])

# ---------------------------------------------------------------- theme fallback
def theme_ini(root, t):
    cp = configparser.ConfigParser(strict=False, interpolation=None)
    try: cp.read_string(open(os.path.join(root, t, 'theme.ini'), encoding='cp437').read())
    except Exception: pass
    return cp

def theme_chain(root, theme, kind, default_theme):
    """theme, its fallback, that one's fallback ... then the system default theme."""
    out = []; t = theme
    while t and t not in out and os.path.isdir(os.path.join(root, t)):
        out.append(t)
        fb = theme_ini(root, t)
        t = fb.get('Fallback', kind, fallback='').strip()
    if default_theme and default_theme not in out:
        if theme_ini(root, theme).get('Fallback', 'Def_' + kind, fallback='true').strip().lower() == 'true':
            out.append(default_theme)
    return out

# ---------------------------------------------------------------- main
class Converter:
    def __init__(s, root, theme_name, out, default_theme):
        s.root = root
        s.chain = {k: theme_chain(root, theme_name, k, default_theme) for k in ('Text', 'Menu', 'Prompt')}
        theme = os.path.join(root, theme_name)
        fallbacks = [os.path.join(root, t, 'text') for t in s.chain['Text'][1:]]
        s.theme, s.out, s.fallbacks = theme, out, fallbacks
        s.names = Names(); s.menunames = Names(); s.rep = Report()
        s.textdir = os.path.join(out, 'TXTFILES'); s.menudir = os.path.join(out, 'MENUS')
        s.mysticonly = os.path.join(out, 'MYSTIC-ONLY')
        for d in (s.textdir, s.menudir, s.mysticonly): os.makedirs(d, exist_ok=True)
        s.files = {}        # stem.lower() -> {ext: path}
        s.converted = {}    # stem.lower() -> 8.3 name
        s.referenced = set()
        s.gtcache = {}; s.gtn = 0
        # the theme's pause prompt (Mystic prompt 022) - shown wherever |PA was used in a display file
        pz = None
        for d in [os.path.join(root, t) for t in s.chain['Prompt']]:
            pf = os.path.join(d, 'prompts.txt')
            if os.path.exists(pf):
                for l in open(pf, encoding='cp437'):
                    if l.startswith('022 '): pz = l[4:].rstrip('\r\n'); break
            if pz is not None: break
        CFG['pause_pex'] = None
        m = re.match(r'!\s*(\S*rcspause)\s*(\S*)', pz or '', re.I)
        if m:                                              # RCS animated pause MPL -> PAUSE.PEX
            CFG['pause_pex'] = None   # animated pause PEX: shows at the top of the screen under PB 2.30 - static prompt for now
        s.pausefiles = set()
        if not pz or pz.startswith('!'):
            pz = '|07[ |04PRESS ENTER|07 ]'                # theme uses an MPL pause: plain version
        CFG['pause'] = '\x1b[0;37m' + convert(pz, 'ans', {}, lambda w: None) + '\x1b[0m'
        CFG['pause_asc'] = re.sub(r'\x1b\[[0-9;?]*[ ]?[@-~]', '', convert(pz, 'asc', {}, lambda w: None))
        s.stats = collections.Counter()
        s.unsupported = collections.defaultdict(list)
        s.notport = False
        # Mystic shows name.c80.ans to an 80-column caller, else name.ans; a theme's
        # own file comes before its fallback theme's.  Other sizes (c40, c132) are
        # left for PB-X's per-size screens (later).
        s.variants = collections.Counter()
        for d in [os.path.join(theme, 'text')] + fallbacks:
            if not os.path.isdir(d): continue
            here = {}
            for f in sorted(os.listdir(d)):
                p = os.path.join(d, f)
                if not os.path.isfile(p): continue
                stem, ext = os.path.splitext(f)
                if ext.lower() not in ('.ans', '.asc'): continue
                m = re.match(r'(?i)(.*)\.(c\d+(?:x\d+)?|\d+)$', stem)
                prio = 1
                if m:
                    if m.group(2).lower() != 'c80': s.variants[m.group(2).lower()] += 1; continue
                    stem, prio = m.group(1), 0
                k = (stem.lower(), ext.lower())
                if k not in here or prio < here[k][0]: here[k] = (prio, p)
            for (stem, ext), (_, p) in here.items():
                s.files.setdefault(stem, {}).setdefault(ext, p)
        s.menus = {}
        for t in s.chain['Menu']:
            md = os.path.join(root, t, 'menus')
            if not os.path.isdir(md): continue
            for f in sorted(os.listdir(md)):
                if f.lower().endswith('.mnu'): s.menus.setdefault(f[:-4].lower(), os.path.join(md, f))
        s.activity = {}
        # reserved menu names
        s.menunames.get('prelogin', 'TOP'); s.menunames.get('main', 'MAIN'); s.menunames.get('global', 'GLOBAL')

    # ---------------- text files
    def read(s, p):
        d = open(p, 'rb').read()
        sauce = b''
        k = d.rfind(b'\x1aSAUCE00')
        if k >= 0: d, sauce = d[:k], d[k:]
        elif d.endswith(b'\x1a'): d = d[:-1]
        return d.decode('cp437'), sauce

    def include(s, name, mode, warn):
        stem = os.path.splitext(name)[0].lower()
        f = s.files.get(stem)
        if not f: warn(f'|DF{name}| file not found; dropped'); return ''
        if CFG.get('pbx'):                              # PB-X shows the file itself (ANS/ASC, speed, size)
            pb = s.convert_textfile(stem)
            if pb: return f'|DF{pb}|'
        p = f.get('.ans') or f.get('.asc')
        t, _ = s.read(p)
        return convert(t, 'asc' if mode == 'asc' else 'ans', CFG, warn).rstrip('\r\n') + '\r\n'

    def convert_textfile(s, stem):
        if stem in s.converted: return s.converted[stem]
        f = s.files.get(stem)
        if not f: return None
        pb = s.names.get(stem)
        for ext, p in f.items():
            t, sauce = s.read(p)
            ws = []
            def warn(m, ws=ws): ws.append(m)
            src = os.path.relpath(p, os.path.dirname(s.theme))
            if TEMPLATE_RE.search(t):
                dst = os.path.join(s.mysticonly, os.path.basename(p))
                open(dst, 'wb').write(open(p, 'rb').read())
                s.rep.add('MYSTIC-ONLY TEMPLATES (copied unchanged to MYSTIC-ONLY, not used by ProBoard)',
                          f'  {os.path.basename(p)}  - layout template for a built-in Mystic screen (lightbar/prompt codes)')
                s.stats['templates'] += 1
                continue
            mode = 'asc' if ext == '.asc' else 'ans'
            o = convert(t, mode, CFG, warn, s.include)
            if mode == 'asc' and re.search(r'\x1b\[[0-9;]*[HfABCD]', o):   # cursor-drawn art saved as .asc: render it
                import render_ans
                scr = render_ans.render(o.encode('cp437', 'replace'))
                if not any(e == '.ans' for e in f):
                    open(os.path.join(s.textdir, pb + '.ANS'), 'wb').write(render_ans.to_ans(scr))
                o = render_ans.to_asc(scr).decode('cp437')
            elif mode == 'asc': o = re.sub(r'\x1b\[[0-9;?]*[ ]?[@-~]', '', o)
            o = s.fix_pause(o, mode, pb)
            data = o.encode('cp437', 'replace')
            if sauce and mode == 'ans': data += sauce
            open(os.path.join(s.textdir, pb + ext.upper()), 'wb').write(data)
            s.stats['textfiles'] += 1
            had_codes = (t != o)
            if os.path.basename(p).upper() != pb + ext.upper():
                s.rep.add('RENAMED FILES (8.3 names)', f'  {os.path.basename(p):45} -> {pb}{ext.upper()}')
            for w in sorted(set(ws)):
                s.rep.add('DISPLAY FILE NOTES', f'  {pb}{ext.upper()} ({os.path.basename(p)}): {w}')
        s.converted[stem] = pb
        return pb

    def textref(s, name, warn):
        """Map a Mystic display file reference to a ProBoard 8.3 stem."""
        n = name.strip().replace('/', '\\')
        if '\\' in n or ':' in n:
            warn(f'display file "{name}" uses a path; ProBoard only displays files from its text directory')
            n = n.split('\\')[-1]
        stem = os.path.splitext(n)[0] if os.path.splitext(n)[1].lower() in ('.ans', '.asc') else n
        pb = s.convert_textfile(stem.lower())
        s.referenced.add(stem.lower())
        if not pb:
            warn(f'display file "{name}" not found in theme (copy it from Mystic\'s default theme)')
            return s.names.get(stem.lower())
        return pb

    def fix_pause(s, o, mode, pb):
        """Pause marker at the very end -> removed (menu runs PAUSE.PEX after the file); elsewhere -> text pause."""
        if '\x00PZ\x00' not in o: return o
        m = re.search(r'\x00PZ\x00((?:\s|\x1b\[[0-9;]*m)*)$', o)
        if m:
            o = o[:m.start()] + m.group(1)
            if mode == 'ans': s.pausefiles.add(pb)
        txt = CFG.get('pause_asc' if mode == 'asc' else 'pause', '') + '\x01'
        return o.replace('\x00PZ\x00', txt)

    def disp(s, name, func=5):
        out = [(func, name)]
        if name in s.pausefiles and CFG.get('pause_pex'): out.append((60, CFG['pause_pex']))
        return out

    def gt_file(s, text):
        """Mystic GT (display text) -> small generated .ANS/.ASC + func 5."""
        if text in s.gtcache: return s.gtcache[text]
        import hashlib                         # name from the text: stays the same between conversions
        name = 'T_' + hashlib.md5(text.encode('cp437', 'replace')).hexdigest()[:6].upper()
        s.names.get(name.lower(), name)
        ws = []
        a = s.fix_pause(convert(text, 'ans', CFG, ws.append, s.include), 'ans', name)
        c = s.fix_pause(re.sub(r'\x1b\[[0-9;?]*[ ]?[@-~]', '', convert(text, 'asc', CFG, ws.append, s.include)), 'asc', name)
        for ext, body in (('.ANS', a), ('.ASC', c)):
            open(os.path.join(s.textdir, name + ext), 'wb').write(body.encode('cp437', 'replace'))
        s.rep.add('GENERATED FILES', f'  {name}.ANS/.ASC  text from a Mystic GT command: {text[:60]!r}')
        s.gtcache[text] = name
        return name

    def notport_file(s):
        if not s.notport:
            s.notport = True; s.names.get('notport', 'NOTPORT')
            msg = '\r\n\x1b[1;31m  Sorry - this feature has not been set up on ProBoard yet.\x1b[0m\r\n\r\n'
            open(os.path.join(s.textdir, 'NOTPORT.ANS'), 'wb').write(msg.encode())
            open(os.path.join(s.textdir, 'NOTPORT.ASC'), 'wb').write(b'\r\n  Sorry - this feature has not been set up on ProBoard yet.\r\n\r\n')
            s.rep.add('GENERATED FILES', '  NOTPORT.ANS/.ASC  shown by menu items whose Mystic command has no ProBoard equivalent')
        return 'NOTPORT'

    # ---------------- commands
    def map_cmd(s, code, data, warn, menu):
        """Return list of (func, data) or None (unsupported) or [] (dropped silently)."""
        u = data.strip(); U = u.upper()
        def mref(n): return s.menunames.get(n.strip().lower())
        if code in ('GO', 'GS') and u.lower() == 'personalscan': return [(1, mref('main'))]   # mail check already done
        if code == 'GO': return [(1, mref(u))]
        # PB-X: Mystic's yes/no questions and flag setting
        if code == '-Y': return [(79, data.rstrip())]
        if code == '-N': return [(79, '/N ' + data.rstrip())]
        if code in ('-D', '-F'):
            out = []
            for op, f in re.findall(r'([+!-])([A-Za-z])', u):
                if op == '!': warn(f'{code} {u}: toggling a flag has no ProBoard equivalent; left out'); continue
                out.append(f.upper() + op)
            return [(46, ' '.join(out))] if out else []
        if code == 'GS': return [(2, mref(u))]
        if code == 'GR': return [(3, '')]
        if code == 'GD':
            if '\\' in u or ':' in u or '/' in u:
                warn(f'GD "{u}" is a file outside the theme (written by a door/tool) -> function 39 with the same path; fix the path for the ProBoard machine')
                return [(39, u)]
            stem = os.path.splitext(u)[0].lower()
            if stem == 'qotd':
                return [(60, 'QOTD')]                      # screen + random quote + pause (QOTD.PEX)
            if menu == 'prelogin' and stem == 'fastlog':
                warn('GD fastlog removed (its "Fast Login?" prompt can\'t be done in a ProBoard menu)'); return []
            return s.disp(s.textref(u, warn))
        if menu == 'personalscan' and code in ('GT', 'MQ'): return []   # login mail check is done once (MC in prelogin)
        if menu == 'prelogin' and code == 'MC':        # clear screen, check personal mail, pause
            return [(5, s.gt_file('|07|CL')), (22, '/M')]     # ProBoard 2.30's mail check ends with its own Press Enter
        if code == 'GT' and '|QO' in data.upper(): return []       # quote + pause: done by QOTD.PEX
        if code == 'GT': return s.disp(s.gt_file(data)) if data.strip() or '|' in data else []
        if code == 'GH': return [(9, '')]
        if code == 'GP': return [(11, '')]
        if code == 'GU': return [(13, '')]
        if code == 'GL': return [(51, '10')]
        if code == 'GE':
            ge = {'1': 71, '2': 16, '3': 71, '4': 57, '5': 58, '8': 70, '9': 21, '10': 18, '11': 17,
                  '13': 59, '14': 69, '15': 41, '19': 42}
            u1 = u.split()[0] if u else u
            if u1 == '3': warn('GE 3 (zip code): ProBoard has no zip field; mapped to function 71 (change mailing address)')
            if u1 in ge: return [(ge[u1], '')]
            return None
        if code == 'MR': return [(23, '*')]
        if code == 'MN': return [(23, '0')]
        if code == 'MQ': return [(25, '0')]
        if code == 'MP': return [(27, '*')]
        if code == 'MC': return [(22, '/M')]
        if code == 'MA': return [(49, u if u in ('+', '-') or u.isdigit() else '')]
        if code == 'MG': return [(75, '')]
        if code == 'MZ': return [(28, '')]
        if code == 'MW':
            warn('MW (send e-mail): set the data field to your private/e-mail message area number')
            return [(27, '* /T=""')]
        if code == 'FA': return [(54, u if u in ('+', '-') or u.isdigit() else '*')]   # no area selection = no areas in the list
        if code == 'FG': return [(76, '')]
        if code == 'FL': return [(31, 'X')]
        if code == 'FD': return [(32, '*')]
        if code == 'FU': return [(33, '')]
        if code == 'FS': return [(35, '')]
        if code == 'FV': return [(34, '')]
        if code == 'FN': return [(37, 'X' if U == 'C' else '*')]
        if code in ('QL', 'QD', 'QC'): return [(68, '')]
        if code in ('OD', 'OU', 'OS', 'OC'):
            warn(f'{code} (QWK) mapped to the QWK.PEX that ships with ProBoard 2.30; check its docs for parameters')
            return [(60, 'QWK')]
        if code == 'NW': return [(50, '')]
        if code in ('NC', 'NP'): return [(53, '')]
        if code == '*U': return [(52, '')]
        if code == 'NA': s.stats['dropped NA'] += 1; return []
        if code == 'GX' and U.split()[:1] == ['DOORLIST']:
            warn('GX doorlist (the lightbar door browser MPL) is not converted yet; the key goes straight to the classic door menus')
            return []
        if code == 'GX' and re.search(r'(?i)\\vbase\\vbaseloop', u):   # vbase file browser MPL
            warn('GX vbaseloop (file browser) -> select file area (54) + list files (31)')
            return [(54, '*'), (31, 'X')]
        if code in ('DD', 'D3', 'DS', 'DX') and 'MSGREAD.BAT' in U:   # Mystic's "who's reading" ping (does nothing on PB-X)
            s.stats['dropped msgread.bat'] += 1; return []
        if code == 'GX' and U.split()[:1] == ['OZAREA']:   # Oz themes' area picker MPL
            if U.split()[1:2] == ['MG']: return [(75, '')]   # select message area group
            return [(49, '')]                                # select message area
        if code == 'IT' and u: return [(77, u)]        # PB-X: telnet out
        if code == 'IR' and u: return [(78, u)]        # PB-X: rlogin out
        if code == 'GX' and U.startswith('XQ-ABOARD'):          # Shadowscope news board -> NEWS.PEX
            if menu == 'sysop': return [(60, 'NEWS EDIT')]
            if menu == 'prelogin': return [(60, 'NEWS LOGIN'), (60, 'ONELINER')]   # BIRTHDAY.PEX: ProBoard runs it by itself
            return [(60, 'NEWS SHOW')]
        if code == 'GX' and U.startswith('RUMORS'):
            if 'ADD' in U: return [(60, 'RUMORS ADD')]
            return []                                   # SHOW: RUMORS.PEX is called from the menu prompt
        # --- added from the ProBoard 2.30 menu function list
        if code == 'FF':
            return [(37, '*')] if '/NEW' in U or U == 'NEW' else [(31, 'X')]
        if code == 'GA':
            warn(f'GA (art gallery) "{u}" -> function 38 (view a file in that directory); fix the path for the ProBoard machine')
            return [(38, u)]
        if code == 'MI': return [(24, '0')]
        if code == 'MS': return [(23, '*' if U == 'C' else '0')]
        if code == 'NS' and u:                       # NS with text = broadcast to other nodes (e.g. at login): no PB equivalent
            warn(f'NS broadcast "{u[:40]}" dropped (ProBoard has no node broadcast)'); return []
        if code == 'NS':
            warn('NS (send node message) -> function 53 (internode chat); ProBoard has no one-line node messages')
            return [(53, '')]
        if code == 'QA': return [(68, '')]
        if code == 'G1': return [(10, '')]
        if code == '*4': return [(39, 'C:\\PB\\PROBOARD.LOG')]
        if code == '*D': return [(7, '*C')]
        if code in ('*A', '*E', '*F', '*G', '*L', '*M', '*P', '*R', '*S', '*V', '*#', '*T'):
            warn(f'{code} (Mystic config editor) -> runs PBXCFG.EXE; this only works at the local console, not for remote callers')
            return [(7, '*SPBXCFG.EXE')]
        if code in ('DD', 'D3', 'DX', 'DG', 'DS') and re.search(r'(?i)\\doorlog\.exe\b', data):
            s.stats['doorlog removed'] += 1
            return []                                   # Mystic door-stats screens (doorlog.exe): Mystic side
        if code in ('D3', 'DD', 'DG', 'DC', 'D-', 'DS') and re.search(r'(?i)newsupd|mrclog|twit+(off)?\.bat|mqttlog', data):
            warn(f'{code} "{u[:50]}" removed (Mystic-side script; to be redone for ProBoard later)'); return []
        if code in ('D3', 'DD', 'DG', 'DC', 'D-') and 'gliners' in data.lower():
            return [(60, 'ONELINER')]                   # g/liners oneliners -> ONELINER.PEX
        if code in ('DD', 'DG', 'DC', 'D-', 'DX', 'DS', 'D3'):
            return [(7, s.door(code, data, warn))]
        if code == 'GY':
            return None                                 # Mystic Python script (uses Mystic's API)
        return None

    def door(s, code, data, warn):
        """Mystic door command -> PB-X function 7 data.

        Mystic codes: %0 socket handle (*K), %1 1, %2 38400, %3/%N node (*#),
        %4/%5 caller's IP / host name (*&), %# user's record number (*R),
        %T minutes left (*T), %P node's drop file directory (*U), %U handle
        with '_' for spaces (*$), %H socket (*K, NetFoss style).
        D3 = DOOR32 door (*J: the caller's socket, DOOR32.SYS); DD/DG = DOOR.SYS
        door that gets the socket on its command line (DOSBox -socket, NetFoss);
        DS = standard I/O door; DX = DOS door on a virtual UART (DOSXTRN).
        """
        cmd = data.strip()
        nf = re.match(r'(?i)(\S*\\)?(nf|bf|rgfossil)\.bat\s+((?:/\S+\s+)*)', cmd)
        if nf:                                            # NetFoss / BBSFoss wrapper -> RGFOSSIL
            cmd = cmd[nf.end():]
        def codes(c):
            c = re.sub(r'%[pP]\\', '*U', c)              # "%P\door32.sys": *U ends in '\'
            for a, b in (('%0', '*K'), ('%H', '*K'), ('%h', '*K'), ('%1', '1'), ('%2', '38400'),
                         ('%3', '*#'), ('%N', '*#'), ('%n', '*#'), ('%4', '*&'), ('%5', '*&'),
                         ('%#', '*R'), ('%T', '*T'), ('%t', '*T'), ('%P', '*U'), ('%p', '*U'),
                         ('%U', '*$'), ('%u', '*$')):
                c = c.replace(a, b)
            left = sorted(set(re.findall(r'%[0-9A-Za-z#]', c)))
            if left:
                warn(f'door command still contains Mystic parameter(s) {left}: removed')
                c = re.sub(r'%[0-9A-Za-z#]', '', c)
            return c.strip()
        cmd = codes(cmd)
        if code == 'DX':
            s.stats['DOSXTRN doors -> PBXDX.BAT'] += 1
            return s.pbdir + 'PBXDX.BAT *# *K ' + cmd
        if nf:
            s.stats['NetFoss doors -> PBXNF.BAT'] += 1
            return s.pbdir + 'PBXNF.BAT *# *K ' + cmd
        if code == 'D3':
            s.stats['DOOR32 doors'] += 1
            return '*J ' + cmd
        if code == 'DS':
            s.stats['stdio doors'] += 1
            return cmd                                    # PB-X default: stdio bridged to the caller
        if '*K' not in cmd:                               # DOOR.SYS program that doesn't talk to the caller
            s.stats['DOOR.SYS programs without socket (*=)'] += 1
            return '*= ' + cmd
        s.stats['socket doors (DOSBox etc.)'] += 1
        return cmd

    # ---------------- menus
    def in_global(s, g):
        k = g['hotkey'].upper()
        if k == '/*': k = '/'
        elif len(k) == 2 and k[0] == '/': k = k[1]
        return k not in getattr(s, 'allkeys', set()) and k != '/*'

    def hotkey(s, hk, used, warn):
        H = hk.upper()
        special = {'FIRSTCMD': 1, 'EVERY': 1, 'AFTER': 1, 'LINEFEED': 13, 'ENTER': 13, 'ESCAPE': 27, 'TAB': 9}
        if H == 'LINEFEED' and 'ENTER' in used: return 10   # menu has its own ENTER item: that one wins
        if H in special: return special[H]
        if len(hk) == 1: return ord(H)
        if hk == '/*' and '/' not in used:
            warn('multi-key hotkey "/*" changed to single key "/"'); return ord('/')
        if len(hk) == 2 and hk[0] == '/':
            k = hk[1].upper()
            if k not in used:
                warn(f'multi-key hotkey "{hk}" changed to single key "{k}"'); return ord(k)
            warn(f'multi-key hotkey "{hk}" dropped: "{k}" already used in this menu'); return None
        warn(f'hotkey "{hk}" not supported by ProBoard; item dropped'); return None

    def menu_screen(s, name, h, items):
        """Render a Mystic auto-generated (no display file) menu into an ANSI screen."""
        ws = []
        cols = int(h['flags'][3]) if h['flags'][3] in '123456789' else 1
        width = 79 // cols
        hdr = convert(h['f7'], 'ans', CFG, ws.append, s.include) if h['f7'] else ''
        rows = []; row = []
        for it in items:
            if len(it['flags']) > 2 and it['flags'][2] == '2': continue
            if it['hotkey'].upper() in ('FIRSTCMD', 'EVERY', 'AFTER'): continue
            t = it['text']
            if not t.strip(): continue                # Mystic doesn't list options with no display text
            if len(it['hotkey']) == 2 and it['hotkey'][0] == '/': t = t.replace(it['hotkey'], it['hotkey'][1])
            cell = convert(t, 'ans', CFG, ws.append, s.include)
            vis = visible_len(t)
            if cols > 1 and vis > width:            # wide text line: give it its own row
                if row: rows.append(''.join(row).rstrip(' ')); row = []
                rows.append(cell); continue
            row.append(cell + ' ' * max(0, width - vis) if cols > 1 else cell)
            if len(row) == cols: rows.append(''.join(row).rstrip(' ')); row = []
        if row: rows.append(''.join(row).rstrip(' '))
        while rows and not visible_len(rows[-1]).__bool__(): rows.pop()
        if not rows and not hdr: return None
        body = '\x0c' + hdr.lstrip('\x0c').rstrip('\r\n') + ('\r\n' if hdr else '') + '\r\n'.join(rows) + '\x1b[0m\r\n'
        fname = s.names.get('mnu_' + name.lower())
        open(os.path.join(s.textdir, fname + '.ANS'), 'wb').write(body.encode('cp437', 'replace'))
        asc = re.sub(r'\x1b\[[0-9;?]*[ ]?[@-~]', '', body)
        open(os.path.join(s.textdir, fname + '.ASC'), 'wb').write(asc.encode('cp437', 'replace'))
        s.rep.add('GENERATED FILES', f'  {fname}.ANS/.ASC  menu screen built from the item list of {name}.mnu ({cols} column(s))')
        for w in sorted(set(ws)): s.rep.add('DISPLAY FILE NOTES', f'  {fname}.ANS (generated for {name}.mnu): {w}')
        return fname

    def convert_menu(s, name):
        path = s.menus[name]
        h, items = read_mnu(path)
        pbname = s.menunames.get(name)
        if h.get('header', '').strip(): s.activity[pbname] = re.sub(r'\|\d\d|\|[A-Z]{2}', '', h['header']).strip()[:60]
        notes = []
        def warn(m): notes.append(m)
        pbitems = []
        acc_menu = parse_acs(h['access'], warn)
        if h['access']:
            warn(f'menu access "{h["access"]}" - ProBoard checks access per item; the menu-level level was added to every item')
        # display file / generated screen
        disp = None
        if h['dispfile'].strip() and os.path.splitext(h['dispfile'].strip())[0].lower() in s.files:
            disp = s.textref(h['dispfile'], warn)
            if h['f7'].strip(): warn('menu header text ignored because the menu uses a display file (same as Mystic)')
        elif name != 'global':
            if h['dispfile'].strip():
                warn(f'display file "{h["dispfile"]}" does not exist in the theme; built a screen from the menu items instead (Mystic does the same)')
            disp = s.menu_screen(name, h, items)
        used = set()
        for it in items:
            if len(it['hotkey']) == 1: used.add(it['hotkey'].upper())
            if it['hotkey'].upper() in ('ESCAPE', 'LINEFEED', 'ENTER', 'TAB'): used.add(it['hotkey'].upper())
        # Mystic global menu: merged into each menu that uses it, only for keys the menu doesn't define
        gl = []
        if name != 'global' and h['flags'][4] == '1' and 'global' in s.menus:
            _, gitems = read_mnu(s.menus['global'])
            for g in gitems:
                if s.in_global(g): continue
                k = g['hotkey'].upper()
                k1 = k[1:] if len(k) == 2 and k[0] == '/' else k
                if k1 in used or k in used: continue
                if any(it['hotkey'].upper() == '/' + k1 for it in items): continue   # menu's own /X item becomes X
                gl.append(g)
        if name == 'global':
            items = [g for g in items if s.in_global(g)]
            used = set()
        pre, mid, post = [], [], []
        for it in items + gl:
            hk = it['hotkey']
            iacc = parse_acs(it['access'], warn)
            if not it['cmds']: continue
            key = s.hotkey(hk, used, warn)
            if key is None:
                s.stats['items dropped'] += 1; continue
            target = pre if hk.upper() in ('FIRSTCMD', 'EVERY') else post if hk.upper() == 'AFTER' else mid
            got, missing = [], []
            ask_dropped = False     # a yes/no question left out: what depends on its answer goes too
            for c in it['cmds']:
                cacc = parse_acs(c['access'], warn)
                okc = cacc[5] or iacc[5]
                if c['code'] in ('-Y', '-N'):
                    if cacc[6] or iacc[6]:
                        warn(f'[{hk}] {c["code"]} {c["data"][:40]!r} left out: it only shows under a Mystic condition PB-X can\'t check (it would be asked every time)')
                        s.stats['conditional skipped'] += 1; ask_dropped = True; continue
                    ask_dropped = False
                if okc and ask_dropped:
                    warn(f'[{hk}] {c["code"]} {c["data"][:40]!r} left out: depends on a yes/no question that was left out')
                    s.stats['conditional skipped'] += 1; continue
                ge = re.match(r'14\s+/(\S+)', c['data'].strip()) if c['code'] == 'GE' else None
                if ge:                                     # theme menu: switch to that theme's language
                    lang = THEME_LANG.get(ge.group(1).lower())
                    if lang:
                        acc = merge_acc(merge_acc(acc_menu[:4], iacc[:4]), cacc[:4])
                        got.append((69, '/' + lang, acc, okc)); continue
                doorlist = any(x['code'] == 'GX' and x['data'].strip().lower().startswith('doorlist') for x in it['cmds'])
                if 'narrow' in (cacc[4], iacc[4]) and not doorlist:   # (doorlist MPL not converted: its 40-column
                                                                     #  fallback, the classic door menus, stays)
                    s.stats['40-column commands left out'] += 1; continue
                if cacc[4] is False or iacc[4] is False:
                    warn(f'[{hk}] {c["code"]} {c["data"][:40]!r} skipped: depends on the answer to a Mystic yes/no prompt (ProBoard menus have no conditions)')
                    s.stats['conditional skipped'] += 1; continue
                r = s.map_cmd(c['code'], c['data'], warn, name)
                acc = merge_acc(merge_acc(acc_menu[:4], iacc[:4]), cacc[:4])
                if r is None:
                    s.unsupported[c['code']].append(f'{name}.mnu [{hk}] {c["data"][:60]}')
                    missing.append((c, acc)); continue
                got += [(f, d, acc, okc) for f, d in r]
            for c, acc in missing:
                if got or key == 1:
                    warn(f'[{hk}] Mystic command {c["code"]} {c["data"][:50]!r} has no ProBoard equivalent; removed')
                    s.stats['unsupported cmds removed'] += 1
            if missing and not got and key != 1:
                got = [(5, s.notport_file(), missing[0][1], 0)]
                warn(f'[{hk}] {", ".join(c["code"] for c, a in missing)} have no ProBoard equivalent -> key now shows NOTPORT screen')
                s.stats['keys -> NOTPORT'] += 1
            for func, data, acc, okc in got:
                d = dict(text=';', data=data, hotkey=key, func=func, acc=acc, ok=okc)
                if d not in target or (func == 60 and data.startswith(('PAUSE', 'ENTERZ'))):
                    target.append(d); s.stats['items'] += 1
        if disp:
            pre.append(dict(text=';', data=disp, hotkey=1, func=40, acc=acc_menu[:4]))
        if name == 'goodbye' and not any(d['hotkey'] == 13 for d in mid):   # Enter = [Y]es, log off
            mid += [dict(d, hotkey=13) for d in mid if d['hotkey'] == ord('Y')]
        allitems = pre + mid + post
        # prompt
        pws = []
        ptxt = h['prompt']
        has_rumor = any(c['code'] == 'GX' and c['data'].strip().lower().startswith('rumors show')
                        for it in items for c in it['cmds']) or bool(RUMOR.search(ptxt))
        if has_rumor and '|&1' in ptxt:
            ptxt = ptxt.replace('|&1', 'QQRUMORQQ', 1)               # |&1 = the rumor: RUMORS.PEX prints it here
            notes.append('prompt: rumor (|&1) is printed by RUMORS.PEX, called from inside the prompt')
        elif has_rumor:
            ptxt = RUMOR.sub('', ptxt)
        def pinc(name, mode, w):                                    # |DF inside a prompt: inline the file
            f = s.files.get(os.path.splitext(name)[0].lower())
            if not f: w(f'|DF{name}| file not found; dropped'); return ''
            t, _ = s.read(f.get('.ans') or f.get('.asc'))
            return convert(t, 'prompt', CFG, w).rstrip('\r\n')
        prompt = convert(ptxt, 'prompt', CFG, pws.append, pinc)
        if len(prompt.encode('cp437', 'replace')) > 199:
            prompt = re.sub(r'\x1b\[[0-9;]* D', '', prompt)
        if len(prompt.encode('cp437', 'replace')) > 199:
            prompt = squeeze(prompt)
        RUM = '\x18' + chr(len('RUMORS SHOW')) + 'RUMORS SHOW'     # ProBoard: char 24 + len + name = run PEX
        def blen(p): return len(p.replace('QQRUMORQQ', RUM).encode('cp437', 'replace'))
        if blen(prompt) > 199:            # still too long: put it in display file(s)
            # (menu prompts don't understand @a..@; ProBoard's output routine does: char 25 + len + name)
            parts = prompt.split('QQRUMORQQ')
            out = []
            for n, part in enumerate(parts):
                if n: out.append(RUM)
                if not part: continue
                pf = (('P_', 'Q_')[min(n, 1)] + pbname)[:8]
                open(os.path.join(s.textdir, pf + '.ANS'), 'wb').write(part.encode('cp437', 'replace'))
                out.append('\x19' + chr(len(pf)) + pf)
                pws.append(f'prompt longer than 200 bytes; part moved to {pf}.ANS and shown from the prompt')
            prompt = ''.join(out)
        prompt = prompt.replace('QQRUMORQQ', RUM)
        for w in sorted(set(pws)): warn('prompt: ' + w)
        write_pbm(os.path.join(s.menudir, pbname + '.PBM'), prompt, allitems, warn)
        s.stats['menus'] += 1
        s.rep.add('MENUS', f'  {name+".mnu":20} -> {pbname}.PBM  ({len(allitems)} items' + (f', screen {disp}' if disp else '') + ')')
        for n in dict.fromkeys(notes): s.rep.add('MENU NOTES', f'  {pbname}.PBM ({name}.mnu): {n}')

    def run(s):
        for name in s.menus: s.menunames.get(name)
        # keys used by any menu: a global item whose key no menu uses goes into GLOBAL.PBM
        # (ProBoard appends it to every menu); the others are merged into the menus that lack the key
        s.allkeys = set()
        for name in s.menus:
            if name == 'global': continue
            for it in read_mnu(s.menus[name])[1]:
                k = it['hotkey'].upper()
                s.allkeys.add(k)
                if len(k) == 2 and k[0] == '/': s.allkeys.add(k[1])
        for name in s.menus:
            s.convert_menu(name)
            if name == 'global':
                gk = [g['hotkey'] for g in read_mnu(s.menus['global'])[1] if s.in_global(g)]
                s.rep.add('MENUS', f'  Global.mnu           -> GLOBAL.PBM  (keys {" ".join(gk)}; the other global keys are also used by some menus, so they were merged only into the menus that lack them)')
        # convert everything else too
        for stem in sorted(s.files): s.convert_textfile(stem)
        unref = sorted(s.names.map[k] for k in s.converted if k not in s.referenced and s.converted[k])
        s.rep.add('DISPLAY FILES NOT USED BY ANY MENU (converted anyway; may be used by doors/scripts or PB special names)',
                  '  ' + ' '.join(unref))
        for code, where in sorted(s.unsupported.items()):
            s.rep.add('MYSTIC COMMANDS WITH NO PROBOARD EQUIVALENT', f'  {code}  x{len(where)}')
            for w in where[:12]: s.rep.add('MYSTIC COMMANDS WITH NO PROBOARD EQUIVALENT', f'      {w}')
            if len(where) > 12: s.rep.add('MYSTIC COMMANDS WITH NO PROBOARD EQUIVALENT', f'      ... and {len(where)-12} more')
        if s.variants:
            s.rep.add('OTHER SCREEN SIZES (not converted yet: PB-X shows the 80-column screens)',
                      '  ' + ', '.join(f'{k}: {v} files' for k, v in sorted(s.variants.items())))
        hdr = ['Mystic -> PB-X conversion report', f'Source theme: {s.theme}',
               'Theme fallback (text): ' + ' -> '.join(s.chain['Text']),
               'Theme fallback (menus): ' + ' -> '.join(s.chain['Menu']), '',
               'Summary: ' + ', '.join(f'{k}={v}' for k, v in sorted(s.stats.items()))]
        # Mystic never stops a menu screen or a full-screen (cursor-positioned) ANSI with a
        # "More?" prompt; ProBoard does unless the file starts with ^E (more off)
        menuscreens = set()
        for p in glob.glob(os.path.join(s.menudir, '*.PBM')):
            d = open(p, 'rb').read()
            for i in range(315, len(d), 514):
                if struct.unpack('<H', d[i + 326:i + 328])[0] == 40:
                    menuscreens.add(d[i + 164:i + 324].split(b'\0')[0].decode('cp437').upper())
        for p in glob.glob(os.path.join(s.textdir, '*.AN[SS]')) + glob.glob(os.path.join(s.textdir, '*.ASC')):
            stem = os.path.splitext(os.path.basename(p))[0].upper()
            d = open(p, 'rb').read()
            if d.startswith(b'\x05'): continue
            if stem in menuscreens or re.search(rb'\x1b\[\d+;\d+[Hf]', d):
                open(p, 'wb').write(b'\x05' + d); s.stats['screens with More off (^E)'] += 1
        import add_doing                                           # DOES.PEX activities + NODES.PEX
        for k, v in s.activity.items(): add_doing.ACTIVITY.setdefault(k, v)
        for p in sorted(glob.glob(os.path.join(s.menudir, '*.PBM'))): add_doing.patch(p)
        open(os.path.join(s.out, 'CONVERSION-REPORT.txt'), 'wb').write(
            ('\r\n'.join(hdr) + s.rep.text()).encode('cp437', 'replace'))
        return s.stats


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('themes'); ap.add_argument('theme'); ap.add_argument('out')
    ap.add_argument('--default-theme', default='shadowscope')
    ap.add_argument('--pbdir', default='C:\\PB\\', help="ProBoard's directory as the doors see it (for PBXNF/PBXDX.BAT)")
    ap.add_argument('--bbs-name'); ap.add_argument('--sysop-name')
    ap.add_argument('--pbx', action='store_true', help='target PB-X: keep |DFfile| (and |DI speed) as display file links instead of copying the file in')
    a = ap.parse_args()
    if a.bbs_name: CFG['bbs_name'] = a.bbs_name
    if a.pbx: CFG['pbx'] = True
    if a.sysop_name: CFG['sysop_name'] = a.sysop_name
    c = Converter(a.themes, a.theme, a.out, a.default_theme)
    c.pbdir = a.pbdir
    print(c.run())
