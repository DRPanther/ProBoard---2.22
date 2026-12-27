# PB-X NewsLink (pbxnews) - Usenet <-> message areas

`pbxnews` gates Usenet newsgroups (NNTP) with ProBoard message areas.  It
follows Synchronet's NewsLink (`exec/newslink.js` + `exec/load/newsutil.js`)
and keeps its area flag letters.  It is its own program, not part of the
node or the server: run it from an event or every so many minutes.

## How Synchronet does it (what PB-X copies)

* A newsgroup is an ordinary message area (sub-board).  NewsLink links an
  area to a newsgroup; each run it first **exports** the area's new
  messages (POST), then **imports** the group's new articles.
* Imported articles are marked as coming from the Internet, so they are
  never posted back (plus Message-ID / Path / X-Gateway loop checks).
* The same sub-board can also be a FidoNet echo.  Synchronet's sub-board
  setting **"Gate Between Net Types"** (SUB_GATE) decides whether messages
  that came from one network go out to another: without it sbbsecho does
  not export Usenet articles to FTN links ("GATEWAY VIOLATION"), and
  NewsLink does not post FTN messages to Usenet.  Messages written on the
  BBS always go out to every network the area is on.
* PB-X: the gate setting is the area flag **g**.

## Settings: PBX.INI [News] and [News Server N] (pbxcfg Shift-F5 "News")

General settings, for every server:

```
[News]
Hostname     = shadowscope.com     ; for Message-IDs and From addresses
Organization = Shadowscope BBS     ; default: CONFIG.PRO BBS name
Tagline      =  * Shadowscope BBS - telnet://shadowscope.com
Flags        =                     ; flags for every link
FirstImport  = 100                 ; articles taken the first time a group is linked
MaxNewsgroups = 5                  ; more than this many groups = spam, skipped (0 = any)
Timeout      = 60
Disabled     = No                  ; Yes = pbxnews does nothing
HideBinaryGroups = No              ; Yes = group lists in pbxcfg leave out *.binaries.* / *.binary.*
IgnoreBinaries = No                ; Yes = a post with a file in it (uuencode, yEnc, MIME attachment) is never imported
```

One section per news server, numbered from 1:

```
[News Server 1]
Name         = Newshosting         ; shown in pbxcfg and the log
Server       = news.newshosting.com
Port         = 0                   ; 0 = 119, or 563 with TLS
TLS          = Yes
User         = name                ; AUTHINFO (empty = no login)
Password     = secret
ReaderMode   = Yes                 ; send MODE READER
VerifyCert   = No                  ; Yes + CAFile = check the server's certificate
CAFile       =
Disabled     = No                  ; Yes = skip this server
Area = 12 alt.bbs.synchronet       ; <area number> <newsgroup> [flags] [attachment dir]
Area = 13 comp.os.cpm g
Area = 13 alt.binaries.retro b     ; a 2nd link for an area only imports
```

The old layout (Server, Port ... and Area lines straight in `[News]`) is
still read as server 1; pbxcfg rewrites it in the new layout.  Article
pointers belong to a server: server 1 keeps the old keys.

Area flags (Synchronet's letters, plus g):

| | |
|-|-|
| x | no tear/tag line on exported messages |
| n | no "From Newsgroup:" line on imported messages |
| t | no tear line on imported messages (echomail areas always get one) |
| a | extended characters -> ASCII on import |
| r | don't keep the Newsgroups: header (kludge) on import |
| o | always this newsgroup in Newsgroups: on export (PB-X always does) |
| b | binaries: single-part uuencode / yEnc are saved as files (default `DATA\NEWS\ATTACH\A<area>\`, duplicates skipped by CRC); those articles are not imported as text |
| i | the first run imports every article the server has |
| s | no subject filter (PB-X has none yet) |
| g | gate between net types (see above) |

An area is posted to Usenet through ONE newsgroup: its first `Area` line (on any server).

## Picking groups in pbxcfg

On a server's page, **Check for newsgroups** lists every group the server
has (`pbxnews -s N list` writes `DATA\NEWS\GROUPS<N>.TXT`; **R** gets it
again).  **F** filters: words are looked for in the name and description,
a word with `*` or `?` is a wildcard for the name (`comp.os.*`), and a
group shows when any word matches.  Groups with a `\xFE` are linked.

**Space** on an untagged group asks:

* **Create a new message base** - a new area number, name = the
  group, kind **Newsgroup**, format = PB-X Settings "Default msg format"
  (PBX.INI `[Messages] DefaultFormat`, Hudson / Squish / MSG / JAM, default
  JAM), path = the message path + the group name, read and write level 10.
  The full area editor opens so anything can be changed; Esc then Save
  writes it.  Cancel makes nothing.
* **Link to an existing message base** - pick an area from the list.

Then an `Area = <area> <group>` line is added to the server's section.

**Space** on a tagged group, or on a group in the server's **Subscribed
groups** list, asks "Unsubscribe from <group>?".  No changes nothing.  Yes
removes the `Area` line, then asks each time "Delete message area #n and
its files?": Yes deletes the area's message files (JAM .jhr/.jdt/.jdx/.jlr,
Squish .sqd/.sqi/.sql, *.MSG files and their folder; a Hudson area's
messages stay in the shared Hudson files) and empties the area record.

Message areas have two new kinds: **QWK** (4) and **Newsgroup** (5).  The
EchoMail Tag field is now called **Data name** (the echo tag or the
newsgroup name).  It holds 60 characters; for a longer newsgroup name the
rest is kept in the record's spare bytes (`extra[0..1]` = `DN`, then the
rest of the name).  pbxnews always uses the full name from PBX.INI.

## Echomail areas (exporting Usenet to FTN downlinks)

Link an **echomail** area (ProBoard area type Echomail, with its tag and
AKA) with flag **g**.  Imported articles are then written as local,
unsent echomail (JAM: Local + TypeEcho, not Sent) with a tear line, an
Origin line with the area's AKA, FTN kludges (MSGID from the Message-ID,
REPLY from References, PID, CHRS, REPLYADDR, RFCID) and the area tag is
added to `ECHOTOSS.LOG` - exactly what a tosser scans for, so the next
tosser run sends them to the area's downlinks.  Their foreign "--- " /
" * Origin:" / "SEEN-BY:" lines are defused.  Echomail tossed in from FTN
is posted to the newsgroup (with X-FTN-AREA).  Without g, Usenet articles
in an echomail area are written as already sent, and FTN messages stay out
of Usenet.  (PB-X has no tosser of its own yet; it is on the roadmap.)

## Running it

```
pbxnews                 export + import every linked area
pbxnews list [wildmat]  the server's groups -> DATA\NEWS\GROUPS<n>.TXT (-s n: server n, default 1)
pbxnews test            log in to the server (-s n) and say TEST OK / TEST FAILED
pbxnews -s n            run only server n
pbxnews -d              show the NNTP conversation (password hidden)
pbxnews -ri / -ui       reset / update import pointers (all / none)
pbxnews -re / -ue       reset / update export pointers
pbxnews -ix N           import only the last N articles this time
pbxnews -a 12           only area 12
```

Scheduling (pbxd): either a ProBoard event of type **Command** in pbxcfg
(Shift-F1 Events) - pbxd runs Command events at their time - or

```
[Schedule]
Every = 30 pbxnews.exe
```

Files (DATA\NEWS\): `PBXNEWS.PTR` (pointers per link), `A<area>.IDS`
(message number <-> Message-ID: dupe/loop checks, References),
`PBXNEWS.LOG`, `GROUPS.TXT`; create `PBXNEWS.STOP` to stop a run.

## Notes

* Imported text is converted to CP437 (UTF-8, ISO-8859-1, Windows-1252
  read; MIME encoded words, quoted-printable, base64, the first text/plain
  part of multipart articles).  Exports are UTF-8 (US-ASCII when plain),
  long lines wrapped at 79.
* ProBoard keeps From/To 35 and Subject 65 characters.
* JAM: kludge lines in MSGTMP now go to JAM subfields (MSGID, REPLYID,
  PID, FLAGS, TZUTC, FTSKLUDGE) - a PB-X change to ProBoard's JAM writer.
* TLS: Mbed TLS 3.6.2 (src/ext/mbedtls).  The certificate is not checked
  unless VerifyCert = Yes with a CAFile (Synchronet doesn't check either).
* Test: ctest `smoke_pbxnews` (tests/news: mock NNTP server, articles in
  UTF-8 / QP / base64 / multipart / yEnc / uuencode, spam, loops,
  control messages, export, replies, echomail gating).
