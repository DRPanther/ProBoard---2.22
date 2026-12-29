#!/usr/bin/env python3
"""massupld - mass upload: files that were copied into the folders of PB-X's
file areas go into the file lists.

    massupld.py [-D<dir>] [-M<dir>=<folder>] [-n] [-f] [-a<area>] [-p]

    -D<dir>           PB-X's folder (default: the folder above this script's)
    -M<dir>=<folder>  as pbxd's -M; pbxd's own ones are used when it starts this
    -n                only say what would be added
    -f                look in every folder, also those that didn't change
    -a<number>        one area
    -p                wait for a key at the end (for a menu)

For each new file: a virus scan (PBX.INI [Uploads] VirusScan, ClamAV), the
description from the archive (FILE_ID.DIZ, else DESC.SDI, an .NFO or README),
a line in the area's list and one in the index (FILESIDX.PB / FILESIDX.PBX).
Lists are only added to.  The files themselves are never changed, moved or
deleted; an infected file is reported and stays out of the lists.
See docs/UPLOADS.md.  Part of PB-X, GPL 3.
"""
import datetime, fnmatch, json, os, re, socket, struct, subprocess, sys, time, zipfile

AREA = 266
WAIT = 60                       # seconds a file must be unchanged: it may still be being copied
IGNORE = ['files.bbs', 'files.pvt', 'descript.ion', 'thumbs.db', 'desktop.ini', '*.$$$', '*.tmp', '*.part',
          '*.crdownload', '*.pre-*', '*.bak']


# PB-X opens files by the bytes in the lists, so names are kept in Windows' own character set (elsewhere: DOS)
NAMES = 'mbcs' if os.name == 'nt' else 'cp437'


def cstr(b):
    return b.split(b'\0')[0].decode('cp437').strip()


class Ini:
    """PBX.INI: the first value of a key counts, names in any case"""
    def __init__(self, path):
        self.v = {}
        sec = ''
        try:
            text = open(path, 'rb').read().decode('cp437')
        except OSError:
            return
        for l in text.splitlines():
            l = l.strip()
            if not l or l[0] in ';#':
                continue
            if l[0] == '[':
                sec = l[1:].split(']')[0].strip().lower()
            elif '=' in l:
                k, x = l.split('=', 1)
                self.v.setdefault((sec, k.strip().lower()), re.split(r'\s;', x)[0].strip())

    def get(self, s, k, d=''):
        return self.v.get((s.lower(), k.lower())) or d


# ------------------------------------------------------------ description
RGB = [0, 4, 2, 6, 1, 5, 3, 7]


def pipe_at(t, i):
    m = re.match(r'\|([0-2]\d)', t[i:i + 3])
    return int(m[1]) if m and int(m[1]) < 24 else -1


def plain(t):
    return re.sub(r'\|(?:[01]\d|2[0-3])', '', t)


def desc_lines(raw, most, width=60):
    """a FILE_ID.DIZ as drawn -> lines with | colour codes (as pbx_desc_lines in pbx_desc.hpp)"""
    W, H = 160, 400
    wrap = W
    sa = raw.rfind(b'SAUCE00')
    if sa >= 0 and sa + 98 <= len(raw):
        n = raw[sa + 96] + 256 * raw[sa + 97]
        if raw[sa + 94] == 1 and 20 <= n < W:
            wrap = n
        raw = raw[:sa]
    t = raw.decode('cp437')
    scr = {}
    fg, bg, x, y, sx, sy, i = 7, 0, 0, 0, 0, 0, 0
    while i < len(t):
        c = t[i]
        o = raw[i]
        if o in (26, 0):
            break
        if o == 27:
            m = re.compile(r'\x1b\[([ -?]*)(.?)', re.S).match(t, i)
            if not m:
                i += 1
                continue
            i = m.end()
            num = [int(re.sub(r'\D.*', '', v) or 0) for v in m[1].split(';')]
            a = min(num[0], 999)
            b = min(num[1], 999) if len(num) > 1 else 0
            n = a or 1
            f = m[2]
            if f == 'm':
                for v in num:
                    if v == 0: fg, bg = 7, 0
                    elif v == 1: fg |= 8
                    elif v == 22: fg &= 7
                    elif v == 7: fg, bg = bg, fg & 7
                    elif 30 <= v <= 37: fg = (fg & 8) | RGB[v - 30]
                    elif 40 <= v <= 47: bg = RGB[v - 40]
                    elif 90 <= v <= 97: fg = 8 | RGB[v - 90]
            elif f == 'C': x += n
            elif f == 'D': x = max(0, x - n)
            elif f == 'A': y = max(0, y - n)
            elif f == 'B': y += n
            elif f in 'Hf' and f: y, x = n - 1, (b - 1 if b else 0)
            elif f == 'J' and a == 2: scr, x, y = {}, 0, 0
            elif f == 's': sx, sy = x, y
            elif f == 'u': x, y = sx, sy
            continue
        p = pipe_at(t, i)
        if p >= 0:
            if p < 16: fg = p
            else: bg = p - 16
            i += 3
            continue
        m = re.match(r'@[Xx]([0-9A-Fa-f])([0-9A-Fa-f])', t[i:i + 4])
        if m:
            bg, fg = int(m[1], 16) & 7, int(m[2], 16)
            i += 4
            continue
        i += 1
        if o == 10: y += 1; x = 0
        elif o == 13: x = 0
        elif o == 9 or (o >= 32 and o != 127):
            if x >= wrap: x = 0; y += 1
            if x < W and y < H:
                scr.setdefault(y, {})[x] = (' ' if o == 9 else c, fg, bg)
            x += 1
    empty = (' ', 7, 0)
    rows = []
    for r in range(max(scr) + 1 if scr else 0):
        row = scr.get(r, {})
        row = [row.get(k, empty) for k in range(max(row) + 1 if row else 0)]
        while row and row[-1][0] == ' ' and not row[-1][2]:
            row.pop()
        rows.append(row)
    if max(map(len, rows), default=0) > width:
        left = min(next(k for k, e in enumerate(r) if e[0] != ' ' or e[2]) for r in rows if r)
        rows = [r[left:] for r in rows]
    v = []
    for row in rows:
        row = row[:width]
        while row and row[-1][0] == ' ' and not row[-1][2]:
            row.pop()
        if not row:
            if v and v[-1] and len(v) < most: v.append('')
            continue
        if len(v) >= most:
            break
        s = '|07' if row[0][0] == ' ' else ''
        cf, cb = 7, 0
        for c, f, b in row:
            if b != cb: s += '|%02d' % (16 + b); cb = b
            if c != ' ' and f != cf: s += '|%02d' % f; cf = f
            s += c
        v.append(plain(s) if len(s) > 440 else s)
    while v and not v[-1]:
        v.pop()
    return v


def description(path, ini):
    if ini.get('Uploads', 'Description', 'Yes').lower() == 'no':
        return []
    try: most = max(1, int(ini.get('Uploads', 'DescriptionLines', '12')))
    except ValueError: most = 12
    raw = b''
    ext = os.path.splitext(path)[1].lower()
    if zipfile.is_zipfile(path):
        try:
            with zipfile.ZipFile(path) as z:
                best = None
                for e in z.infolist()[:20000]:
                    if e.is_dir() or e.file_size > 200000:
                        continue
                    n = e.filename.lower().replace('\\', '/')
                    sub = '/' in n
                    n = n.rsplit('/', 1)[-1]
                    r = 0 if n == 'file_id.diz' else 1 if n == 'desc.sdi' else 2 if n.endswith('.nfo') and len(n) > 4 \
                        else 3 if n.startswith(('readme', 'read.me')) else 99
                    if r < 99 and (best is None or r + 10 * sub < best[0]):
                        best = (r + 10 * sub, e)
                if best:
                    raw = z.read(best[1])
        except Exception:                       # damaged, encrypted or an unknown packing method
            raw = b''
    elif ext in ('.7z', '.rar', '.arj', '.lha', '.lzh', '.tar', '.tgz', '.gz') and '%s' in ini.get('Uploads', 'Unpack'):
        try:
            raw = subprocess.run(ini.get('Uploads', 'Unpack').replace('%s', '"' + path + '"', 1), stdin=subprocess.DEVNULL,
                                 stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=60).stdout[:200000]
        except (OSError, subprocess.SubprocessError):
            raw = b''
    return desc_lines(raw, most)


# -------------------------------------------------------------- virus scan
class Clam:
    def __init__(self, ini):
        self.on = ini.get('Uploads', 'VirusScan', 'ClamAV').lower() == 'clamav'
        self.must = ini.get('Uploads', 'WithoutScanner', 'Keep').lower() == 'reject'
        h, _, p = ini.get('Uploads', 'ClamAV', '127.0.0.1:3310').rpartition(':')
        self.at = (h or '127.0.0.1', int(p) if p.isdigit() else 3310)
        self.why = '' if self.on else 'it is off in PBX.INI'
        if self.on:
            try: socket.create_connection(self.at, 3).close()
            except OSError: self.on = False; self.why = "ClamAV at %s:%d doesn't answer" % self.at

    def scan(self, path):
        """'' clean, 'name' infected, None not scanned"""
        if not self.on:
            return None
        try:
            with socket.create_connection(self.at, 10) as s, open(path, 'rb') as f:
                s.settimeout(120)
                s.sendall(b'zINSTREAM\0')
                while b := f.read(65536):
                    s.sendall(struct.pack('>I', len(b)) + b)
                s.sendall(b'\0\0\0\0')
                a = b''
                while b'\0' not in a and (b := s.recv(1000)):
                    a += b
        except OSError:
            return None
        a = a.split(b'\0')[0].decode('latin-1')
        if a.endswith(' FOUND'):
            return a.split(': ', 1)[-1][:-6]
        return '' if a.endswith('OK') else None


# ------------------------------------------------------------------- areas
def is83(n):
    b, d, e = n.partition('.')
    return 0 < len(b) <= 8 and len(e) <= 3 and '.' not in e and not any(c <= ' ' or c == '"' for c in n)


def listed(path):
    """the names in a file list (upper case), and whether its last line is complete"""
    try: d = open(path, 'rb').read()
    except FileNotFoundError: return set(), True
    s = set()
    for l in d.split(b'\n'):
        if l[:1] == b'"': s.add(l[1:].split(b'"')[0].decode(NAMES, 'replace').upper())
        elif l and l[0] > 32 and l[:1] not in b'-+|!;*': s.add(l.split()[0].decode(NAMES, 'replace').upper())
    return s, not d or d.endswith(b'\n')


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(sys.argv[0])))
    maps, dry, full, only, pause = [], False, False, 0, False
    for m in filter(None, os.environ.get('PBX_MAP', '').split('|')):
        maps.append(m)
    for a in sys.argv[1:]:
        if a[:2] == '-D' and len(a) > 2: root = a[2:]
        elif a[:2] == '-M' and '=' in a: maps.append(a[2:])
        elif a == '-n': dry = True
        elif a == '-f': full = True
        elif a == '-p': pause = True
        elif a[:2] == '-a' and a[2:].isdigit(): only = int(a[2:])
        else: print(__doc__); return 2
    maps = sorted((tuple(m.split('=', 1)) for m in maps if '=' in m), key=lambda m: -len(m[0]))
    root = root.rstrip('\\/')
    data = os.path.join(root, 'DATA') if os.path.isfile(os.path.join(root, 'DATA', 'FILECFG.PRO')) else root

    def host(p):
        for a, b in maps:
            a = a.rstrip('\\')
            if len(a) == 1: a += ':'
            if p.lower().startswith(a.lower()) and p[len(a):len(a) + 1] in ('', '\\'):
                return b.rstrip('\\/') + p[len(a):]
        return p

    logdir = os.path.join(root, 'LOGS') if os.path.isdir(os.path.join(root, 'LOGS')) else root
    log = open(os.path.join(logdir, 'MASSUPLD.LOG'), 'a', encoding='cp437', errors='replace')

    def say(s):
        log.write(datetime.datetime.now().strftime('%d-%b-%y %H:%M:%S ') + s + '\n')
        log.flush()
        sys.stdout.write(plain(s)[:400] + '\r\n')
        sys.stdout.flush()

    def end(rc):
        if pause:
            sys.stdout.write('\r\nPress a key... ')
            sys.stdout.flush()
            try: sys.stdin.buffer.raw.read(1)
            except (OSError, ValueError, AttributeError): pass
        return rc

    try: cfg = open(os.path.join(data, 'FILECFG.PRO'), 'rb').read()
    except OSError: say("no file areas: can't read " + os.path.join(data, 'FILECFG.PRO')); return end(1)
    lock = open(os.path.join(data, 'MASSUPLD.LCK'), 'a+b')
    try:
        if os.name == 'nt':
            import msvcrt
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        say('a mass upload is running already')
        return end(1)
    ini = Ini(os.path.join(data, 'PBX.INI'))
    ignore = IGNORE + [m.lower() for m in ini.get('Uploads', 'MassIgnore').split()]
    seenfile = os.path.join(data, 'MASSUPLD.DAT')
    try: seen = json.load(open(seenfile))
    except (OSError, ValueError): seen = {}
    infected = seen.setdefault('infected', {})
    say('mass upload' + (' (-n: nothing is changed)' if dry else ''))
    clam = Clam(ini)
    if clam.why: say('no virus scan: ' + clam.why)
    now, today = time.time(), datetime.date.today().strftime('%m-%d-%Y')
    areas = added = looked = failed = unscanned = waiting = 0
    count = len(cfg) // AREA
    for a in range(1, count + 1):
        if only and a != only:
            continue
        r = cfg[(a - 1) * AREA:a * AREA]
        name, lst, path = cstr(r[:80]), cstr(r[80:160]), cstr(r[160:240])
        if not name or not path or r[246]:              # r[246]: CD-ROM
            continue
        areas += 1
        folder = host(path.rstrip('\\') if len(path) > 3 else path)
        lst = host(lst or path.rstrip('\\') + '\\FILES.BBS')
        if areas % 100 == 0:
            sys.stdout.write('  area %d of %d...\r\n' % (a, count)); sys.stdout.flush()
        try:
            stamp = [os.stat(folder).st_mtime_ns, folder]
            if not full and not only and seen.get(str(a)) == stamp:
                continue
            here = [e for e in os.scandir(folder) if e.is_file()]
            have, whole = listed(lst)
        except FileNotFoundError:
            say("area %d %s: there is no folder %s" % (a, name, folder)); continue
        except OSError as e:
            say("area %d %s: can't be read (%s)" % (a, name, e.strerror)); failed += 1; continue
        looked += 1
        again = False
        new = []
        for e in here:
            n = e.name
            if any(fnmatch.fnmatchcase(n.lower(), m) for m in ignore) \
               or n.encode(NAMES, 'replace').decode(NAMES, 'replace').upper() in have:
                continue
            st = e.stat()
            if getattr(st, 'st_file_attributes', 0) & 6:          # hidden, system
                continue
            if now - max(st.st_mtime, getattr(st, 'st_birthtime', st.st_ctime)) < WAIT:
                waiting += 1; again = True
                say('area %d %s: %s was only just copied, next time' % (a, name, n)); continue
            if not st.st_size:
                continue
            try:
                if n.encode(NAMES).decode(NAMES) != n: raise UnicodeEncodeError(NAMES, n, 0, 1, 'other letters')
            except UnicodeEncodeError:
                say("area %d %s: %s has letters the lists can't hold: rename it" % (a, name, ascii(n))); failed += 1; again = True; continue
            new.append((n, st.st_size))
        text, idx, lidx = b'', b'', b''
        done = 0
        for n, size in sorted(new, key=lambda f: f[0].lower()):
            p = os.path.join(folder, n)
            try:
                with open(p, 'rb') as f: f.read(1)
            except OSError:
                waiting += 1; again = True
                say("area %d %s: %s is in use, next time" % (a, name, n)); continue
            bad = clam.scan(p) if not dry else None
            key = '%d/%s' % (a, n.upper())
            if bad is None and not dry and infected.get(key, [0])[0] == size: bad = infected[key][1]     # found before; no scanner now
            elif bad == '': infected.pop(key, None)
            if bad:
                infected[key] = [size, bad]
                failed += 1; again = True
                say('area %d %s: %s is INFECTED (%s): not listed' % (a, name, n, bad)); continue
            if bad is None:
                unscanned += 1
                if clam.must and not dry:
                    failed += 1; again = True
                    say("area %d %s: %s couldn't be scanned: not listed" % (a, name, n)); continue
            d = description(p, ini)
            first = d[0].strip() if d and plain(d[0]).strip() else 'No description'
            shown = n if is83(n) and n[0] not in '-+|!;*' else '"' + n + '"'
            text += shown.encode(NAMES) + ('  %s  %d [0] %s\r\n' % (today, size, first)).encode('cp437', 'replace')
            for l in d[1:]:
                text += (' ' * 31 + '| ' + l.rstrip() + '\r\n').encode('cp437', 'replace')
            if is83(n): idx += n.upper().encode(NAMES)[:12].ljust(13, b'\0') + struct.pack('<H', a)
            else: lidx += ('%d\t%s\r\n' % (a, n)).encode(NAMES)
            done += 1
            say('area %d %s: %s  %s' % (a, name, n, first))
        if text and not dry:
            try:
                with open(lst, 'ab') as f: f.write((b'' if whole else b'\r\n') + text)
                for q, b in (('FILESIDX.PB', idx), ('FILESIDX.PBX', lidx)):
                    if b:
                        with open(os.path.join(data, q), 'ab') as f: f.write(b)
            except OSError as e:
                say("area %d %s: can't write the list or the index (%s)" % (a, name, e.strerror)); failed += 1; continue
        added += done
        if not again and not dry: seen[str(a)] = stamp
    if not dry:
        with open(seenfile + '.$$$', 'w') as f: json.dump(seen, f)
        os.replace(seenfile + '.$$$', seenfile)
    say('%d file%s %s; %d areas, %d looked in%s%s%s' % (added, '' if added == 1 else 's', 'to add' if dry else 'added', areas, looked,
        ', %d waiting' % waiting if waiting else '', ', %d with a problem' % failed if failed else '',
        ', %d not virus-scanned' % unscanned if unscanned and not dry else ''))
    return end(1 if failed else 0)


if __name__ == '__main__':
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(encoding='cp437', errors='replace', newline='')
    sys.exit(main())
