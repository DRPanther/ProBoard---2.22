#!/bin/sh
# pbxmail test (Linux):  run_mail_test.sh <pbxmail> <smoke_news> <scratch dir>
set -e
MAIL=$1; SN=$2; D=$3
HERE=$(cd "$(dirname "$0")" && pwd)
fail() { echo "FAIL: $*"; [ -f "$D/pb/MAIL/PBXMAIL.LOG" ] && cat "$D/pb/MAIL/PBXMAIL.LOG"; cat "$D/server.txt" 2>/dev/null; exit 1; }
rm -rf "$D"; mkdir -p "$D/relay"
"$SN" setup "$D/pb"
"$SN" adduser "$D/pb" "Joe Sysop" secret 100
"$SN" adduser "$D/pb" "Captain Obvious" pw2 30
"$SN" adduser "$D/pb" "Low Level" pw3 5
SP=$((22000 + $$ % 3000)); PP=$((SP + 1)); RP=$((SP + 2)); SUB=$((SP + 4)); SMTPS=$((SP + 5)); POP3S=$((SP + 6))
IMAPP=$((SP + 7)); IMAPS=$((SP + 8)); SPAMD=$((SP + 9)); CLAMD=$((SP + 10)); RSPAMD=$((SP + 11)); JMAPS=$((SP + 12)); JMAPP=$((SP + 13))
export MAIL_CA="$D/cert.pem" MAIL_PORTS="$SUB $SMTPS $POP3S" MAIL_IMAP="$IMAPP $IMAPS"
cd "$D"
openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem -days 2 -subj "/CN=test.bbs" > /dev/null 2>&1
cat > pb/PBX.INI <<INI
[Email]
Domain = test.bbs
MailArea = 1
MinLevel = 25
SmtpPort = $SP
Pop3Port = $PP
SubmissionPort = $SUB
SmtpsPort = $SMTPS
Pop3sPort = $POP3S
ImapServerPort = $IMAPP
ImapsPort = $IMAPS
JmapsPort = $JMAPS
JmapPort = $JMAPP
Listen = 127.0.0.1
CertFile = $D/cert.pem
KeyFile = $D/key.pem
Relay = 127.0.0.1:$RP
RelayTLS = No
RelayUser = relay
RelayPassword = rp
RetryMinutes = 1
SpamFilter = SpamAssassin
SpamHost = 127.0.0.1:$SPAMD
SpamRejectScore = 25
VirusFilter = ClamAV
VirusHost = 127.0.0.1:$CLAMD
INI
python3 "$HERE/mock_filters.py" $SPAMD $CLAMD $RSPAMD & FILT=$!
python3 "$HERE/mock_relay.py" $RP "$D/relay" & RELAY=$!
"$MAIL" -D"$D/pb" server > "$D/server.txt" 2>&1 & SRV=$!
trap 'kill $RELAY $SRV $FILT 2>/dev/null || true' EXIT
sleep 1
C="python3 $HERE/mail_client.py"
$C inbound $SP $PP || fail inbound
"$SN" dump "$D/pb" 1 > area.txt; cat area.txt
grep -q "from=\[Ann Example\] to=\[Captain Obvious\] subj=\[Hello Captain\]" area.txt || fail "delivered to the area"
grep -q "caf. time" area.txt || fail "text"
grep -aq "REPLYADDR: ann@example.com" pb/JAM/LOCAL.JHR || fail "REPLYADDR kludge"
$C pop $SP $PP || fail pop
$C submit $SP $PP || fail submit
sleep 2
ls relay
grep -q "X-Env-From: <captain.obvious@test.bbs>" relay/relay-1.eml || fail "relayed envelope"
grep -q "X-Env-To: <friend@example.com>" relay/relay-1.eml || fail "relayed to"
grep -q "^Subject: Out we go" relay/relay-1.eml || fail "relayed subject"
grep -q "Sent from a mail program" relay/relay-1.eml || fail "relayed body"
"$SN" dump "$D/pb" 1 > area2.txt
grep -q "to=\[Joe Sysop\] subj=\[Local one\]" area2.txt || fail "local submission"
# a reply written on the BBS to an Internet message goes back to its REPLYADDR
$C inbound $SP $PP > /dev/null || fail inbound2
N=$("$SN" dump "$D/pb" 1 | grep "subj=\[Hello Captain\]" | tail -1 | sed 's/^#\([0-9]*\).*/\1/')
"$SN" reply "$D/pb" 1 $N "Captain Obvious" "Thanks Ann!"
"$MAIL" -D"$D/pb" send > send.txt 2>&1 || { cat send.txt; fail "send"; }
cat send.txt
R=$(ls relay | sort | tail -1)
grep -q "X-Env-To: <ann@example.com>" relay/$R || fail "reply to REPLYADDR"
grep -q "^In-Reply-To: <t-Hello-Captain@example.com>" relay/$R || fail "In-Reply-To"
grep -q "Thanks Ann" relay/$R || fail "reply text"
# a permanent failure bounces back to the writer
"$SN" netmail "$D/pb" 1 "bounce@example.com" 0:0/0 "Will bounce" "x" > /dev/null
"$MAIL" -D"$D/pb" send > send2.txt 2>&1 || true
"$SN" dump "$D/pb" 1 | grep -q "from=\[Mail system\] to=\[Joe Sysop\] subj=\[Not delivered: Will bounce\]" || { cat send2.txt; fail "bounce"; }
$C tls $SP $PP "$D/cert.pem" || fail tls
$C ports $SP $PP || fail ports
$C filter $SP $PP || fail filter
"$SN" dump "$D/pb" 1 > area4.txt
grep -q "to=\[Joe Sysop\] subj=\[\[SPAM\] Cheap pills\]" area4.txt || fail "spam tagged"
grep -q "to=\[Joe Sysop\] subj=\[Clean one\]" area4.txt || fail "clean mail"
grep -q "virus Eicar-Test-Signature" pb/MAIL/PBXMAIL.LOG || fail "virus logged"
echo "pbxmail test (email 1) passed"
# ---- Email 2: the catch-all mailbox (IMAP), attachments, forwarding ----
IP=$((SP + 3))
mkdir -p imap/INBOX
python3 "$HERE/make_inbox.py" imap/INBOX
python3 "$HERE/mock_imap.py" $IP "$D/imap" & IMAP=$!
trap 'kill $RELAY $SRV $IMAP $FILT 2>/dev/null || true' EXIT
cat >> pb/PBX.INI <<INI
Imap = 127.0.0.1:$IP
ImapTLS = No
ImapUser = catch@test.bbs
ImapPassword = imappw
INI
sleep 1
"$MAIL" -D"$D/pb" fetch > fetch.txt 2>&1 || { cat fetch.txt; fail "fetch"; }
cat fetch.txt
"$SN" dump "$D/pb" 1 > area3.txt
grep -q "from=\[Ann Example\] to=\[Captain Obvious\] subj=\[With a file\]" area3.txt || fail "fetched to the Delivered-To user"
grep "subj=\[With a file\]" area3.txt | grep -q "Joe Sysop" && fail "delivered to a To: address that wasn't the envelope"
grep -q "\[Attachment: stuff.zip (18 bytes)" area3.txt || fail "attachment note"
grep -q "to=\[Joe Sysop\] subj=\[HTML only\]" area3.txt || fail "HTML mail"
grep -q "Hello Joe & friends" area3.txt || fail "HTML made text"
ls imap/BBS-Delivered/1.eml imap/BBS-Delivered/2.eml imap/BBS-Rejected/3.eml > /dev/null || fail "IMAP folders"
python3 - "$D/pb" <<'PY' || fail "PVTFILES.PB"
import sys, struct
d = open(sys.argv[1] + '/PVTFILES.PB', 'rb').read()
recs = [d[i:i+300] for i in range(0, len(d), 300)]
r = [x for x in recs if b'stuff.zip' in x][0]
name = r[3:83].split(b'\0')[0].decode(); to = r[83:119].split(b'\0')[0].decode()
assert to == 'Captain Obvious', to
assert name.upper().startswith('C:\\PB\\MAILATT\\1_'), name
print('pvt file:', name)
PY
python3 -c "import glob,sys; sys.exit(open(glob.glob('pb/MAILATT/1_*/stuff.zip')[0],'rb').read() != b'PK\x03\x04 fake zip data')" || fail "attachment bytes"
# forwarding: the first run only remembers where it is; new mail after that goes out
printf 'Captain Obvious = cap@home.example\n' > pb/MAIL/FORWARD.TXT
"$MAIL" -D"$D/pb" forward > fw1.txt 2>&1
grep -q "0 message(s) forwarded" fw1.txt || fail "old mail forwarded"
python3 "$HERE/mail_client.py" fwdmail $SP $PP
"$MAIL" -D"$D/pb" forward > fw2.txt 2>&1; cat fw2.txt
grep -q "1 message(s) forwarded" fw2.txt || fail "forward"
F=$(grep -l "X-Env-To: <cap@home.example>" relay/*.eml | tail -1)
[ -n "$F" ] || fail "forwarded copy"
TOK=$(sed -n 's/^X-Env-From: <reply-\([0-9a-f]*\)@test.bbs>/\1/p' "$F")
[ -n "$TOK" ] || fail "reply token"
grep -q "attachment; filename=\"note.txt\"" "$F" || fail "attachment forwarded"
# other message numbers (a base made anew): nothing goes twice, and the answer still finds its message
renumber() { python3 - "$1" <<'PY'
import glob, struct, sys
s = int(sys.argv[1])
for p in glob.glob('pb/**/*.[Jj][Hh][Rr]', recursive=True):
    h = bytearray(open(p, 'rb').read()); q = 1024
    b = struct.unpack_from('<I', h, 20)[0]; struct.pack_into('<I', h, 20, b + s)
    while q + 76 <= len(h):
        assert h[q:q+4] == b'JAM\0'
        n = struct.unpack_from('<I', h, q + 48)[0]; struct.pack_into('<I', h, q + 48, n + s)
        q += 76 + struct.unpack_from('<I', h, q + 8)[0]
    open(p, 'wb').write(h)
PY
}
cp pb/MAIL/FORWARD.PTR ptr.keep; renumber 40
"$MAIL" -D"$D/pb" forward > fw3.txt 2>&1; cat fw3.txt pb/MAIL/FORWARD.PTR
grep -q "0 message(s) forwarded" fw3.txt || fail "forwarded twice after a renumbering"
# the user's answer comes back through the catch-all and goes on to Ann
python3 "$HERE/make_inbox.py" imap/INBOX reply $TOK cap@home.example 10
python3 "$HERE/make_inbox.py" imap/INBOX reply $TOK intruder@evil.example 11
N0=$(ls relay | wc -l)
"$MAIL" -D"$D/pb" fetch > fetch2.txt 2>&1; cat fetch2.txt
grep -q "refused: not Captain Obvious's own address" fetch2.txt || fail "reply from a stranger refused"
R=$(ls -t relay/*.eml | head -1)
[ $(ls relay | wc -l) -eq $((N0 + 1)) ] || fail "reply not sent on (or sent twice)"
grep -q "X-Env-From: <captain.obvious@test.bbs>" $R && grep -q "X-Env-To: <ann@example.com>" $R || fail "reply envelope"
python3 - $R <<'PY' || fail "reply text"
import sys, email
m = email.message_from_bytes(open(sys.argv[1], 'rb').read().split(b'\n', 2)[2])
t = m.get_payload(decode=True).decode()
assert 'My answer from home.' in t and 'original text' not in t, t
assert m['In-Reply-To'] == '<fwd2@example.com>', m['In-Reply-To']
PY
renumber -40; cp ptr.keep pb/MAIL/FORWARD.PTR
$C imap $SP $PP || fail imap
python3 "$HERE/jmap_client.py" $JMAPS $JMAPP || fail jmap
sleep 2
JR=$(grep -l "Subject: Sent by JMAP" relay/*.eml | head -1)
[ -n "$JR" ] || fail "JMAP mail relayed"
grep -q "X-Env-To: <jfriend@example.com>" $JR || fail "JMAP envelope"
grep -q "^Bcc:" $JR && fail "JMAP Bcc sent"
grep -q 'filename="note.txt"' $JR || fail "JMAP attachment"
# Rspamd (for the catch-all fetch): reject -> BBS-Rejected, spam -> tagged
sed -i "s/^SpamFilter = SpamAssassin/SpamFilter = Rspamd/; s/^SpamHost = .*/SpamHost = 127.0.0.1:$RSPAMD/" pb/PBX.INI
python3 - imap/INBOX <<'PY'
import sys
open(sys.argv[1] + '/20.eml', 'w').write('From: a@example.com\r\nTo: joe.sysop@test.bbs\r\nSubject: rs reject\r\n\r\nRSPAMD-REJECT\r\n')
open(sys.argv[1] + '/21.eml', 'w').write('From: a@example.com\r\nTo: joe.sysop@test.bbs\r\nSubject: rs spam\r\n\r\nRSPAMD-SPAM\r\n')
PY
"$MAIL" -D"$D/pb" fetch > fetch3.txt 2>&1; cat fetch3.txt
[ -f imap/BBS-Rejected/20.eml ] || fail "rspamd reject"
"$SN" dump "$D/pb" 1 | grep -q "subj=\[\[SPAM\] rs spam\]" || fail "rspamd tag"
# old attachments are removed
python3 - "$D/pb" <<'PY'
import sys
p = sys.argv[1] + '/PVTFILES.PB'; d = bytearray(open(p, 'rb').read())
for i in range(0, len(d), 300): d[i:i+3] = bytes([1, 1, 90])     # 1 Jan 1990
open(p, 'wb').write(d)
PY
"$MAIL" -D"$D/pb" purge > purge.txt 2>&1; cat purge.txt
grep -q "old attachment(s) removed" purge.txt || fail "purge"
[ ! -e pb/MAILATT/1_*/stuff.zip ] || fail "old attachment file kept"
echo "pbxmail email 2 test passed"
