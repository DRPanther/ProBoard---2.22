#!/usr/bin/env python3
"""A hub: pass-through echoes, AreaFix by network, requests passed to the uplinks.
   run_hub_test.py pbxtoss smoke_news scratch"""
import glob, io, contextlib, os, re, shutil, subprocess, sys, time, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pkt
T, SN, D = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
shutil.rmtree(D, True); os.makedirs(D); B = D + '/pb'
subprocess.check_call([SN, 'setup', B], stdout=subprocess.DEVNULL); os.chdir(B)
U = '[Link %s]\nName = %s\nPacker = None\nUplink = Yes\nAreaFixPassword = %s\n'
P = '[Link %s]\nName = %s\nPacker = None\nAreaFixPassword = %s\n'
open('FTN.INI', 'w').write('[FTN]\nSysopName = Joe Sysop\nBBSName = Hub\nNetmailArea = 1\nBadArea = 1\n[Domains]\nDomain = fidonet 2\nDomain = othernet 21\n[New Areas]\nCreateAreas = Pass-through\n'
    + U % ('2:250/2', 'First', 'UP1') + U % ('1:203/0', 'Second', 'UP2') + U % ('21:1/100', 'Other', 'UP3')
    + P % ('2:250/1.5', 'Point', 'PT') + P % ('21:1/200', 'Othernode', 'ON'))
open('AREAS.BBS', 'w').write('Hub ! Joe\n#2 LOCAL.ECHO 2:250/2\n#0 OTHER.ECHO 21:1/100\n')
os.makedirs('FTN/IN')
bad = 0; n = 0
def check(ok, what):
    global bad
    if not ok: bad += 1; print('FAIL:', what)
def send(frm, *msgs):
    """msgs: ('echo', tag, id, subj) or ('net', from name, to, subj, lines)"""
    global n; n += 1
    o = pkt.addr(frm); me = (21, 1, 1, 0) if o[0] == 21 else (2, 250, 1, 0)
    b = pkt.header(o, (2, 250, 1, 0), '')
    for m in msgs:
        if m[0] == 'echo': b += pkt.message(o, me, 'Sender', 'All', m[3], 'AREA:%s\r\x01MSGID: %s %s\rHi.\r--- t\r * Origin: x (%s)\rSEEN-BY: %d/%d\r\x01PATH: %d/%d\r' % (m[1], frm, m[2], frm, o[1], o[2], o[1], o[2]))
        else: b += pkt.message(o, (2, 250, 1, 0), m[1], m[2], m[3], '\x01INTL 2:250/1 %d:%d/%d\r' % o[:3] + ('\x01FMPT %d\r' % o[3] if o[3] else '') + '\x01MSGID: %s %08d\r' % (frm, n) + '\r'.join(m[4]) + '\r', 1)
    open('FTN/IN/%08d.pkt' % n, 'wb').write(b + b'\0\0')
def toss():
    for f in glob.glob('FTN/OUT/**/*', recursive=True) + glob.glob('FTN/OUT/*'):
        if os.path.isfile(f): os.remove(f)
    r = subprocess.run([T, 'toss'], capture_output=True, text=True); out = r.stdout + r.stderr
    o = {}
    for f in glob.glob('FTN/OUT/**/*', recursive=True):
        if f.endswith('.pkt') or re.search(r'\.[a-z]ut$', f):
            s = io.StringIO()
            with contextlib.redirect_stdout(s): pkt.read(open(f, 'rb').read())
            t = s.getvalue(); to = t.split('-> ')[1].split()[0]; o[to] = o.get(to, '') + t
    return out, o
def areas(): return {l.split()[1]: (l.split()[0], l.split()[2:]) for l in open('AREAS.BBS') if l.startswith('#')}
def area1(): return subprocess.run([SN, 'dump', B, '1'], capture_output=True, text=True).stdout

# an unknown echo from an uplink: pass-through, not in the BBS; from a point: not made
nmsg = os.path.getsize('MESSAGES.PB')
send('2:250/2', ('echo', 'NEW.ECHO', 'a1', 'One')); send('2:250/1.5', ('echo', 'TYPO.ECHO', 'a2', 'Two'))
out, o = toss()
check(areas().get('NEW.ECHO') == ('#0', ['2:250/2']), 'the pass-through echo'); check('TYPO.ECHO' not in areas(), 'a point made an echo')
check(os.path.getsize('MESSAGES.PB') == nmsg, 'no message area made')
# the point: subscribes, sees its own network only, asks for one that isn't here
send('2:250/1.5', ('net', 'Pat Point', 'AreaFix', 'PT', ['+NEW.ECHO', '+OTHER.ECHO', '+*OTHER*', '%LIST', 'WANTED.ECHO', '+NOBODY.*']))
out, o = toss(); a = areas(); r = o.get('2:250/1.5', '')
check(a['NEW.ECHO'][1] == ['2:250/2', '2:250/1.5'], 'subscribed'); check(a['OTHER.ECHO'][1] == ['21:1/100'], 'an echo of another network')
check('OTHER.ECHO: not an echo of your network' in r and '   OTHER.ECHO' not in r and 'LOCAL.ECHO' in r, 'the list')
check('WANTED.ECHO: not here yet, asked 2:250/2' in r and 'NOBODY.*: no such echo' in r, 'the answer'); check(a.get('WANTED.ECHO') == ('#0', ['2:250/2', '2:250/1.5']), 'waiting')
q = o.get('2:250/2.0', ''); check('to=[AreaFix] subj=[UP1]' in q and '  +WANTED.ECHO' in q and 'from=[Joe Sysop]' in q, 'the request')
check('1:203/0.0' not in o and '21:1/100.0' not in o, 'only the first uplink'); check('UP1' not in out, 'a password in the log')
check(os.path.exists('FTNPOST.SEM'), 'pbxd is told')
# a sysop's own mail says nothing; no from the first -> the second (zone 1, same network)
send('2:250/2', ('net', 'Uncle Sysop', 'Joe Sysop', 'Hello', ['WANTED.ECHO not found here?'])); out, o = toss(); check('1:203/0.0' not in o, 'a letter')
send('2:250/2', ('net', 'AreaFix', 'Joe Sysop', 'Reply', ['WANTED.ECHO.TOO...... added', 'WANTED.ECHO........ not found', '', '--- hpt', '+WANTED.ECHO'])); out, o = toss()
q = o.get('1:203/0.0', ''); check('subj=[UP2]' in q and '  +WANTED.ECHO' in q, 'the second uplink'); check(areas()['WANTED.ECHO'][1] == ['1:203/0', '2:250/1.5'], 'linked to the second')
# yes, and its mail reaches the point
send('1:203/0', ('net', 'Area Manager', 'Joe Sysop', 'x', ['WANTED.ECHO'])); send('1:203/0', ('echo', 'WANTED.ECHO', 'b1', 'It works'))
out, o = toss(); check('subj=[It works]' in o.get('2:250/1.5', ''), 'mail'); check('WANTED' not in open('FTN/AREAREQ.DAT').read(), 'request closed')
check('It works' not in area1(), 'not in the BBS')
# nobody has it: no answer from the first, wrong password at the second
send('2:250/1.5', ('net', 'Pat Point', 'AreaFix', 'PT', ['GHOST.ECHO'])); toss()
t = open('FTN/AREAREQ.DAT').read(); open('FTN/AREAREQ.DAT', 'w').write(re.sub(r'(GHOST\S* \S+ \S+ )\d+', lambda m: m[1] + str(int(time.time()) - 3 * 86400), t)); out, o = toss()
check('  -GHOST.ECHO' in o.get('2:250/2.0', '') and '  +GHOST.ECHO' in o.get('1:203/0.0', ''), 'silence'); check("didn't answer" in out, 'log')
send('1:203/0', ('net', 'AreaFix', 'Joe Sysop', 'AreaFix reply', ['Your AreaFix request was refused: the password is wrong or AreaFix is off for your link.'])); out, o = toss()
check('GHOST.ECHO: none of our uplinks' in o.get('2:250/1.5', ''), 'told'); check('GHOST.ECHO' not in areas(), 'gone'); check('look at its AreaFix password' in out, 'log of the refusal')
# how real area managers answer: AreaFix 1.30, SBBSecho, hpt, Mystic (two lines)
def answer(who, *lines):
    send('2:250/1.5', ('net', 'Pat Point', 'AreaFix', 'PT', ['REAL.ECHO'])); toss()
    send('2:250/2', ('net', who, 'Joe Sysop', 'x', list(lines))); out, o = toss()
    r = 'yes' if '2:250/2 said yes' in out else 'no' if '  +REAL.ECHO' in o.get('1:203/0.0', '') else ''
    t = open('AREAS.BBS').read(); open('AREAS.BBS', 'w').write(''.join(l for l in t.splitlines(True) if 'REAL.ECHO' not in l))
    t = open('FTN/AREAREQ.DAT').read(); open('FTN/AREAREQ.DAT', 'w').write(''.join(l for l in t.splitlines(True) if 'REAL.ECHO' not in l))
    return r
LIST = ['                  Active areas on 2:250/2', '  AFTERSHOCK', '* REAL.ECHO', 'Total active: 22', '--- Areafix v1.30']
for who, want, lines in [
    ('(Reply from) AreaFix', 'yes', ['+REAL.ECHO ..................  Added area.'] + LIST),
    ('(Reply from) AreaFix', 'yes', ['REAL.ECHO ...................  Already active.'] + LIST),
    ('(Reply from) AreaFix', 'no',  ['+REAL.ECHO ..................  Area not found.'] + LIST),
    ('(Reply from) AreaFix', '',    ['-REAL.ECHO ..................  Unlinked.'] + LIST),
    ('(Reply from) AreaFix', '',    ['-REAL.ECHO ..................  Area not active.'] + LIST),
    ('SBBSecho', 'yes', ['REAL.ECHO added.', '--- SBBSecho 3.11-Linux']),
    ('SBBSecho', 'yes', ['REAL.ECHO already connected.']),
    ('SBBSecho', 'no',  ['REAL.ECHO not found.']),
    ('SBBSecho', '',    ['REAL.ECHO removed.']),
    ('Areafix', 'yes', [' REAL.ECHO ........................................  added', 'Following is the original message text', '+REAL.ECHO']),
    ('Areafix', '',    [' REAL.ECHO ........................................  unlinked']),
    ('AREAFIX', 'yes', ['Your AREAFIX request has been processed', 'Command: +TQW_BOT', ' Result: Echo not found', 'Command: +REAL.ECHO', ' Result: Echo will now be exported']),
    ('AREAFIX', 'no',  ['Command: +TQW_BOT', ' Result: Echo will now be exported', 'Command: +REAL.ECHO', ' Result: Echo not found']),
    ('AREAFIX', '',    ['Command: -REAL.ECHO', ' Result: Echo will NOT be exported']),
]:
    got = answer(who, *lines); check(got == want, '%s: %s: "%s", not "%s"' % (who, lines[0], got, want))
# the other network: its own uplink
send('21:1/200', ('net', 'Al', 'AreaFix', 'ON', ['OTHER.ECHO', 'NEW.ECHO', 'OTHER.NEW'])); out, o = toss(); a = areas()
check(a['OTHER.ECHO'][1] == ['21:1/100', '21:1/200'] and a['NEW.ECHO'][1] == ['2:250/2', '2:250/1.5'] and a['OTHER.NEW'][1][0] == '21:1/100', 'othernet'); check('2:250/2.0' not in o, 'asked in the wrong network')
check('TYPO.ECHO' not in areas(), 'a point made an echo in the end')
# a pass-through file echo: each link gets its copy, no file area
open('FILEECHO.BBS', 'w').write('Hub ! Joe\n#0 PASS.FILES 2:250/2 1:203/0 2:250/1.5\n')
open('FTN/IN/HI.TXT', 'w').write('hi\n'); open('FTN/IN/a.tic', 'w').write('Area PASS.FILES\nFrom 2:250/2\nFile HI.TXT\nDesc Hi\nSeenby 2:250/2\n')
out, o = toss(); flo = {f: open(f).read() for f in glob.glob('FTN/OUT/**/*.flo', recursive=True)}
check('1 TIC file(s), 0 bad' in out and len([f for f in flo.values() if 'HI.TXT' in f]) == 2 and all(os.path.exists(l.lstrip('^')) for f in flo.values() for l in f.split() if 'HI.TXT' in l), 'pass-through file: ' + str(flo)); check(not os.path.exists('FTN/IN/HI.TXT'), 'left in the inbound')
# FileFix: a point subscribes to file echoes itself, and asks for one that isn't here
def files(): return {l.split()[1]: (l.split()[0], l.split()[2:]) for l in open('FILEECHO.BBS') if l.startswith('#')}
open('FILEECHO.BBS', 'w').write('Hub ! Joe\n#0 PASS.FILES 2:250/2\n#0 OTHER.FILES 21:1/100\n'); before = areas()
send('2:250/1.5', ('net', 'Pat Point', 'FileFix', 'PT', ['PASS.FILES', 'OTHER.FILES', '%LIST', 'WISH.FILES'])); out, o = toss(); r = o.get('2:250/1.5', '')
check(files()['PASS.FILES'][1] == ['2:250/2', '2:250/1.5'] and files()['OTHER.FILES'][1] == ['21:1/100'] and areas() == before, 'filefix')
check('from=[FileFix]' in r and 'PASS.FILES: subscribed' in r and 'OTHER.FILES: not an echo of your network' in r, 'filefix answer'); q = o.get('2:250/2.0', ''); check('to=[FileFix] subj=[UP1]' in q and '  +WISH.FILES' in q, 'filefix request')
send('2:250/2', ('net', 'AreaFix', 'Joe Sysop', 'x', ['WISH.FILES not found'])); out, o = toss(); check('1:203/0.0' not in o, 'the other robot')
send('2:250/2', ('net', 'FileFix', 'Joe Sysop', 'x', ['WISH.FILES not found'])); out, o = toss(); check('to=[FileFix]' in o.get('1:203/0.0', ''), 'filefix second uplink')
open('FTN/IN/W.TXT', 'w').write('w\n'); open('FTN/IN/b.tic', 'w').write('Area WISH.FILES\nFrom 1:203/0\nFile W.TXT\nDesc W\nSeenby 1:203/0\n')
out, o = toss(); check('1 TIC file(s), 0 bad' in out and any('W.TXT' in open(f).read() for f in glob.glob('FTN/OUT/**/00000005.flo', recursive=True)) and 'WISH' not in open('FTN/AREAREQ.DAT').read(), 'the wished file reaches the point')
send('2:250/1.5', ('net', 'Pat Point', 'FileFix', 'PT', ['-PASS.FILES'])); toss(); check(files()['PASS.FILES'][1] == ['2:250/2'], 'filefix unsubscribe')
# sysop echoes: not for a point, unless its link says so
t = open('AREAS.BBS').read(); open('AREAS.BBS', 'w').write(t + '#0 FN_SYSOP 2:250/2\n#0 AGN_SYS 2:250/2\n#0 SYSOP.CHAT 2:250/2\n')
i = open('FTN.INI').read(); open('FTN.INI', 'w').write(i.replace('[FTN]\n', '[FTN]\nSysopEchoes = *SYSOP* AGN_SYS -SYSOP.CHAT\n'))
ask = ('net', 'Pat Point', 'AreaFix', 'PT', ['FN_SYSOP', 'AGN_SYS', 'SYSOP.CHAT', 'NEW_SYSOP', '%LIST'])
send('2:250/1.5', ask); out, o = toss(); a = areas(); r = o.get('2:250/1.5', '')
check(a['FN_SYSOP'][1] == ['2:250/2'] and a['AGN_SYS'][1] == ['2:250/2'] and a['SYSOP.CHAT'][1] == ['2:250/2', '2:250/1.5'], 'sysop echoes'); check('NEW_SYSOP' not in a and '2:250/2.0' not in o and 'NEW_SYSOP: only for sysops' in r, 'asked for a sysop echo')
check('   FN_SYSOP' not in r and ' * SYSOP.CHAT' in r, 'sysop echoes in the list')
i = open('FTN.INI').read(); open('FTN.INI', 'w').write(i.replace('Name = Point\n', 'Name = Point\nSysop = Yes\n')); send('2:250/1.5', ask); toss(); check(areas()['FN_SYSOP'][1] == ['2:250/2', '2:250/1.5'], 'a point that may')
print('hub:', 'FAILED' if bad else 'PASSED'); sys.exit(bad != 0)
