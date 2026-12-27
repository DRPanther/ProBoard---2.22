#!/usr/bin/env python3
"""No duplicates: neither into the areas nor out to the links.
   run_dupe_test.py pbxtoss smoke_news scratch"""
import contextlib, glob, io, os, re, shutil, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pkt
T, SN, D = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
shutil.rmtree(D, True); os.makedirs(D); B = D + '/pb'
subprocess.check_call([SN, 'setup', B], stdout=subprocess.DEVNULL); os.chdir(B)
L = '[Link %s]\nName = %s\nPacker = None\n'
open('FTN.INI', 'w').write('[FTN]\nSysopName = Joe Sysop\nBBSName = Hub\nNetmailArea = 1\n[Domains]\nDomain = fidonet 2\n' + L % ('2:250/2', 'Up') + 'Uplink = Yes\nRoute = 2:*\n' + L % ('2:250/3', 'Down') + L % ('2:250/1.5', 'Point'))
open('AREAS.BBS', 'w').write('Hub ! Joe\n#2 TEST.ECHO 2:250/2 2:250/3 2:250/1.5\n#0 PASS.ECHO 2:250/2 2:250/3 2:250/1.5\n')
os.makedirs('FTN/IN')
bad = 0; n = 0; NOW = time.time()
def check(ok, what):
    global bad
    if not ok: bad += 1; print('FAIL:', what)
def message(frm, tag, mid, subj, text='Hi.', when=NOW, path='', to='All', dest=(2, 250, 1, 0)):
    o = pkt.addr(frm)
    t = ('AREA:%s\r' % tag if tag else '\x01INTL 2:250/1 %d:%d/%d\r' % o[:3]) + ('\x01MSGID: %s %s\r' % (frm, mid) if mid else '') + text + '\r--- t\r'
    if tag: t += ' * Origin: x (%s)\rSEEN-BY: %d/%d\r\x01PATH: %d/%d%s\r' % (frm, o[1], o[2], o[1], o[2], path)
    m = struct.pack('<HHHHHHH', 2, o[2], dest[2], o[1], dest[1], 0 if tag else 1, 0)
    return m + time.strftime('%d %b %y  %H:%M:%S', time.localtime(when)).encode() + b'\0' + to.encode() + b'\0Alan\0' + subj.encode() + b'\0' + t.encode() + b'\0'
def send(frm, *msgs):
    global n; n += 1
    open('FTN/IN/%08d.pkt' % n, 'wb').write(pkt.header(pkt.addr(frm), (2, 250, 1, 0), '') + b''.join(msgs) + b'\0\0')
def run(what='toss', clean=True):
    """{link: [subjects that went to it]}, log"""
    if clean:
        for f in glob.glob('FTN/OUT/**/*', recursive=True):
            if os.path.isfile(f): os.remove(f)
    r = subprocess.run([T, what], capture_output=True, text=True); out = r.stdout + r.stderr; o = {}
    for f in glob.glob('FTN/OUT/**/*.pkt', recursive=True):
        s = io.StringIO()
        with contextlib.redirect_stdout(s): pkt.read(open(f, 'rb').read())
        t = s.getvalue(); o.setdefault(t.split('-> ')[1].split()[0], []).extend(re.findall(r'subj=\[(.*?)\]', t))
    return o, out
def area(a): return re.findall(r'subj=\[(.*?)\]', subprocess.run([SN, 'dump', B, str(a)], capture_output=True, text=True).stdout)
DB = 'FTN/DUPES.DAT'; P = '2:250/1.5'; UP, DN, PT = '2:250/2.0', '2:250/3.0', '2:250/1.5'
def two(tag, sub): return message(P, tag, 'aa%06d' % sub, 'S%d' % sub)

# the point's mailer sends the same packet again and again
a, b = two('TEST.ECHO', 1), two('PASS.ECHO', 2)
send(P, a, b); o, out = run(); check(o == {UP: ['S1', 'S2'], DN: ['S1', 'S2']}, 'first time: %r' % o)
for i in range(3): send(P, a, b); o, out = run(); check(o == {} and '2 dupe(s)' in out, 'again: %r' % o)
send(P, a, a, b, b); o, out = run(); check(o == {} and '4 dupe(s)' in out, 'twice in one packet')
send('2:250/2', a); o, out = run(); check(o == {}, 'over another link')
check(area(2).count('S1') == 1, 'once in the area')
# the list is lost: the area itself knows
os.remove(DB); send(P, a); o, out = run(); check(o == {} and '1 dupe(s)' in out, 'the list is lost: %r' % o)
# a record of the list is cut off: the others and the new ones still count
send(P, two('PASS.ECHO', 3)); run(); open(DB, 'ab').write(b'12345'); send(P, two('PASS.ECHO', 4)); run()
send(P, two('PASS.ECHO', 3), two('PASS.ECHO', 4)); o, out = run(); check(o == {} and os.path.getsize(DB) % 12 == 0, 'a damaged list: %r' % o)
# another MSGID, or none, for the same message; and what isn't the same
send(P, message(P, 'PASS.ECHO', 'bb000001', 'S5')); run()
send(P, message(P, 'PASS.ECHO', 'bb000002', 'S5'), message(P, 'PASS.ECHO', '', 'S5', 'Hi.  \r')); o, out = run(); check(o == {}, 'another MSGID: %r' % o)
send(P, message(P, 'PASS.ECHO', 'bb000003', 'S5', when=NOW + 2), message(P, 'PASS.ECHO', 'bb000004', 'S5', 'Hello.'), message(P, 'PASS.ECHO', '', 'S6'), message(P, 'PASS.ECHO', '', 'S6', 'Part 2'))
o, out = run(); check(o.get(DN) == ['S5', 'S5', 'S6', 'S6'], 'different ones: %r' % o)
# netmail
x = message(P, '', '', 'N1', 'Part 1', to='Joe'); y = message(P, '', '', 'N1', 'Part 2', to='Joe'); z = message(P, '', 'cc000001', 'N2', to='Joe')
send(P, x, y, z); run(); send(P, x, y, z); o, out = run(); check(area(1).count('N1') == 2 and area(1).count('N2') == 1 and '3 dupe(s)' in out, 'netmail: %r' % area(1))
w = message(P, '', 'cc000002', 'N3', to='Al', dest=(2, 250, 77, 0)).replace(b'INTL 2:250/1 ', b'INTL 2:250/77 ')
send(P, w); o, _ = run(); send(P, w); o2, _ = run(); check(o == {UP: ['N3']} and o2 == {}, 'routed netmail: %r %r' % (o, o2))
# it went through us before; older than the list: into the area, not out
send('2:250/2', message('2:250/2', 'TEST.ECHO', 'dd000001', 'S7', path=' 1 3')); o, out = run(); check(o == {} and 'S7' in area(2) and 'went through us before' in out, 'PATH: %r' % o)
send('2:250/2', message('2:250/2', 'TEST.ECHO', 'dd000002', 'S8', when=NOW - 400 * 86400)); o, out = run(); check(o == {} and 'S8' in area(2) and 'older than' in out, 'old mail: %r' % o)
# our own message: once to each link, also when the scan has to do it again, and not back in
subprocess.check_call([SN, 'post', B, '2', 'Joe Sysop', 'S9', 'Mine'], stdout=subprocess.DEVNULL)
o, out = run('scan'); check(o == {UP: ['S9'], DN: ['S9'], PT: ['S9']}, 'our own: %r' % o)
raw = open(glob.glob('FTN/OUT/**/*.pkt', recursive=True)[0], 'rb').read(); mid = re.search(rb'MSGID: ([^\r]*)', raw)[1].decode()
j = glob.glob('JAM/ECHO.[Jj][Hh][Rr]')[0]; h = bytearray(open(j, 'rb').read()); q = [m.start() for m in re.finditer(b'JAM\0', h)][-1]
at = struct.unpack_from('<I', h, q + 52)[0]; struct.pack_into('<I', h, q + 52, at & ~0x10); open(j, 'wb').write(h)     # as if it had stopped before "sent" was noted
o, out = run('scan'); check(o == {}, 'scanned again: %r' % o)
os.remove(DB); h = bytearray(open(j, 'rb').read()); struct.pack_into('<I', h, q + 52, at & ~0x10); open(j, 'wb').write(h)
run('scan'); f = glob.glob('FTN/OUT/**/*.pkt', recursive=True); check(f and mid.encode() in open(f[0], 'rb').read(), 'the same MSGID again')
m = raw[58:-2]; send('2:250/3', m); o, out = run(); check(o == {} and area(2).count('S9') == 1, 'our own comes back: %r' % o)
# cut off in the middle: what was tossed is not tossed again, and still goes to the links
send(P, two('PASS.ECHO', 10)); run(); k = glob.glob('FTN/OUT/**/*.pkt', recursive=True)
d = [os.path.dirname(p) for p in glob.glob('FTN/TEMP/**/', recursive=True) if '250' in p]; data = open(k[0], 'rb').read()
check(bool(d), 'the temp folder'); 
if d: open(d[0] + '/0000abcd.tmp', 'wb').write(data[:-2] + data[58:90]); o, out = run(); check(sum(o.values(), []) == ['S10'] and 'cut off' in out, 'recovered: %r' % o)
# the list can't be written: nothing moves
os.remove(DB); os.mkdir(DB); send(P, two('PASS.ECHO', 11)); o, out = run(); check(o == {} and len(glob.glob('FTN/IN/*.pkt')) == 1 and 'nothing is tossed' in out, 'no list, no mail')
os.rmdir(DB); o, out = run(); check(o.get(UP) == ['S11'], 'and then it goes: %r' % o)
print('dupes: %s' % ('%d FAILED' % bad if bad else 'ok')); sys.exit(1 if bad else 0)
