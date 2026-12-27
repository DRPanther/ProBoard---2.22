# PB-X and FidoNet Technology Networks (FTN)

Plan for PB-X's FidoNet side: message bases, the kludges the BBS writes,
the tosser/scanner, the mailer, nodelists and file echoes.  FTN software
is unforgiving: other systems reject or mangle anything that is slightly
off the standard.  So every part below is built against the FTSC
documents and tested against the reference programs before it goes near
a real network.

## Reference documents

* **FTSC standards and proposals**: github.com/zoomosis/ftsc (mirror of
  ftsc.org, 2025), also at defsol.com/f_ftsc.  FTA-1004 is FTSC's own list
  of which documents are current.
* **JAM**: defsol.com/f_fdd, `jamapi.zip` (JAM.DOC, C and Pascal API).
  Terms: free for any use, the spec must be followed exactly, and every
  program that supports JAM must show this notice in its documentation and
  credits:  `JAM(mbp) - Copyright 1993 Joaquim Homrighausen, Andrew
  Milner, Mats Birch, Mats Wallin. ALL RIGHTS RESERVED.`
* **FrontDoor developer kit and EMSI/HYDRA documents**: defsol.com/f_fdd
  (fddev230.zip, fsc-0056.zip, hydrakit.zip, fsc-0046.zip, fsc-0053.zip).

## Standards PB-X follows

| Area | Document | What it covers |
|------|----------|----------------|
| Packets, stored messages | FTS-0001.016 | Type 2 packet, packed message, *.MSG header, `DateTime` (2-digit year, see below) |
| Packets | FSC-0039.004, FSC-0048.002 | Type 2+ packet header (zone/point in the header); read both, write 2+ |
| Echomail | FTS-0004.001 | AREA line, tear line, Origin, SEEN-BY, ^aPATH |
| Echomail | FSC-0093.002 | Reduced SEEN-BY lines |
| Message IDs | FTS-0009.001 | ^aMSGID / ^aREPLY (needed for dupe checking and threads) |
| Kludges | FTS-4000.001, FTS-4001.001 | Control paragraphs; INTL, FMPT, TOPT |
| Time zone | FTS-4008.002 | ^aTZUTC |
| Netmail tracking | FTS-4009.001 | ^aVia lines |
| Character set | FTS-5003.001 | ^aCHRS (CP437 2 for PB-X's own text; UTF-8 4 later) |
| Product ID | FSC-0046.005 | ^aPID |
| Flags | FSC-0053.002 | ^aFLAGS |
| Area manager | FSC-0057.003 | AreaFix/FileFix requests |
| Nodelist | FTS-5000.005, FTS-5001.006, FTS-5002.002, FTS-5004.001 | Distribution nodelist, flags and userflags (IBN, INA, ...), pointlists, DNS nodelist |
| Outbound | FTS-5005.003 | BinkleyTerm-style outbound (BSO) flow files and control |
| Mailer | FTS-1026.001 ... FTS-1030.001 | binkp/1.0, CRAM-MD5, NR mode, compression, CRC |
| Mailer (dial-up/legacy) | FTS-0006.002, FSC-0056.001, FSC-0088.001 | YooHoo, EMSI/IEMSI (EMSI only if a modem/telnet-EMSI link is ever wanted) |
| File echoes | FTS-5006.001, FSC-0087.001 | TIC files, file forwarding |

## Pieces and where they come from

| Piece | Source | Licence |
|-------|--------|---------|
| Hudson, JAM message bases | ProBoard 2.22's own code (`src/bbs/hudson.cpp`, `jam.cpp`) | GPLv3 (ProBoard) |
| Squish, *.MSG | Husky SMAPI, vendored in `src/lib/smapi` (also has JAM, used for cross-checking ProBoard's JAM code) | LGPL-2.1 |
| Tosser/scanner reference | Husky **hpt** (github.com/huskyproject/hpt) | GPLv2 or later |
| Mailer reference | **binkd** (github.com/pgul/binkd), the reference binkp implementation | GPLv2 or later (27 of 35 .c files carry "or later"; check each file before reusing code) |
| Config reference | Husky fidoconf | LGPL-2 |
| Other references | Synchronet SBBSecho / BinkIt, ENiGMA½ ftn modules | GPLv2-or-later / BSD-2 |

All of these can be used in GPLv3 PB-X.  Copied code keeps its copyright
notices, and each file's header is checked before copying.

## Order of work (Phase 5 of the roadmap)

1. **BBS side first.**  What ProBoard writes into a message must already
   be right, whoever tosses it.  2.22 writes ^aPID, FMPT/TOPT, tear line
   and Origin, and ECHOTOSS.LOG.  It does **not** write ^aMSGID/^aREPLY
   (FTS-0009), ^aTZUTC (FTS-4008) or ^aCHRS (FTS-5003); hpt and most
   modern tossers expect MSGIDs.  Add them, plus INTL for netmail, and
   check every message base type writes the same thing.
2. **External tosser and mailer, configured by PB-X.**  Run hpt and binkd
   beside PB-X (both run on Windows and Linux), with PB-X writing their
   config from its own areas and AKAs.  This gets Shadowscope on a network
   quickly with software that is already trusted.
3. **Built-in tosser/scanner** on SMAPI and ProBoard's Hudson/JAM code:
   unpack and toss packets, scan and pack, SEEN-BY/PATH, dupe checking
   (see Duplicates), netmail routing, AreaFix.  Tested against hpt (step 5).
4. **Built-in binkp mailer**: binkp/1.0 with CRAM-MD5, NR mode and CRC,
   BSO outbound, nodelist lookup (IBN flags), polling and answering.
   Tested against binkd.
5. **Interoperability testing before going live** (for every step):
   * A private test network on one machine: PB-X as one node, binkd + hpt
     as another (later also Mystic, Synchronet BinkIt).  Mail both ways,
     echomail and netmail, files with TIC.
   * Golden files: packets and *.MSG/Squish/JAM bases made by hpt and
     by PB-X are compared byte for byte where the standard fixes the
     bytes, and field by field where it doesn't.
   * Real nodelists (FidoNet NODELIST, fsxNet) parse without errors.
   * Only then a real link (fsxNet first: it is used to new nodes and
     testing).

## Dates

FTS-0001's `DateTime` has a **2-digit year** ("01 Jan 86"), and that is
still the standard.  PB-X writes it as the standard says and reads it with
a pivot (00-79 = 2000-2079, 80-99 = 1980-1999).  The real date also goes
into ^aTZUTC and, for JAM and Squish, into their binary date fields.
This is part of the Phase 0 date audit.

## Mystic, Synchronet and others

Their message formats only matter for import (Mystic JAM bases are
standard JAM; Synchronet's SMB is its own format, LGPL smblib).  On the
network side the standards above are what every one of them speaks.

## Settings (built-in tosser and mailer)

pbxcfg: Shift-F5 Internet & FidoNet > FidoNet edits FTN.INI (general,
domains, links, mailer, file requests); comments and other lines are kept.

Three files in the system's DATA folder:

* **AKA.PRO** - ProBoard's own address list (pbxcfg Options > AKAs).  The
  first one is the main address; a message area's "AKA" is an index into it.
* **FTN.INI** - everything else.  It holds the link passwords, so it is
  private: never commit it or post it.

```
[FTN]
SysopName   = Richard Miles
BBSName     = Shadowscope BBS
Inbound     = FTN\IN                ; relative paths are under the system folder
Unsecure    = FTN\IN\UNSECURE       ; sessions without a password
Outbound    = FTN\OUT               ; BSO (FTS-5005): <Outbound>\<domain>\...
FileBoxes   = FTN\FILEBOX           ; Mystic-style: <domain>_z<z>n<n>n<f>[p<p>]
Temp        = FTN\TEMP
Log         = FTN\PBXFTN.LOG
NetmailArea = 3                     ; message area numbers
BadArea     =
DupeArea    =
DupeDays    = 365
RequestDays = 2                     ; AreaFix: silent uplink -> the next one
Packer      = ZIP                   ; default for links: ZIP or None

[Domains]
Domain = sstest 7777                ; <domain> <zones...>  (5D addresses)

[Link 7777:1/0@sstest]
Name            = SSTest Hub (Synchronet)
Active          = Yes
Aka             =                   ; our address to this link (default: same zone/domain)
Host            = 192.0.2.10:24556   ; binkp host[:port]; empty = we never call it
SessionPassword = ...
PacketPassword  = ...               ; max 8 characters (FTS-0001)
AreaFixPassword = ...
TicPassword     = ...
CramMD5         = Yes               ; Yes / No / Required (FTS-1027)
Packer          = None              ; ZIP / None (bare .PKT)
FileBox         = Hold              ; No / Hold / Crash (as Mystic's echomail node)
FileBoxDir      =                   ; default FileBoxes\<domain>_z<z>n<n>n<f>
Route           = 7777:*            ; netmail for these addresses goes via this link
Uplink          = Yes
MaxPktKB        = 512
MaxArcKB        = 2048
IP              = Any               ; Any / 4 / 6
Flavour         = Normal            ; Normal / Crash / Hold / Direct
; Mystic's other echomail node options
Session         = Binkp             ; Binkp / FTP / Directory (how mail moves)
HideAkas        = No                ; binkp: show the link only our address for it
Timeout         = 0                 ; seconds, when we call it (0 = [Mailer] Timeout)
BlockSize       = 0                 ; bytes, 128-32767, when we call it (0 = 4096)
Escape          = Auto              ; Auto / Legacy / Modern (see below)
UploadLimitKB   = 0                 ; KB/s sending to it (0 = no limit)
DownloadLimitKB = 0                 ; KB/s receiving from it
CrashLimitKB    = 0                 ; our calls skip files bigger than this
FtpHost         =                   ; Session = FTP: host[:port], login, remote folders
FtpUser         =
FtpPassword     =
FtpInDir        =                   ; their mail for us
FtpOutDir       =                   ; our mail for them
FtpPassive      = Yes
DirIn           =                   ; Session = Directory: their mail for us
DirOut          =                   ; our mail for them
```

### Answering binkp calls: pbxd (like Mystic's MIS)

```
[Mailer]
AnswerCalls = Yes                   ; pbxd answers binkp (pbxcfg: FidoNet > Mailer)
Port        = 24554 24556           ; one port or several: links may call on any
MaxServers  = 4                     ; calls at the same time
AfterReceive = pbxtoss toss         ; run after mail comes in (empty = nothing)
SendMail    = Immediately           ; posted netmail/echomail: Immediately, AtLogoff, ByEvent
SendEvery   = 0                     ; ByEvent: every N minutes (0 = only pbxcfg Events)
SendCommand = pbxtoss scan & pbxbink poll   ; what "sending" runs (default: these, full paths)
```

**Sending:** when a caller posts netmail or echomail, the node leaves
`DATA\FTNPOST.SEM` (and `FTNLOGOFF.SEM` when that caller leaves).  pbxd then
runs `SendCommand` at once (`Immediately`), when the caller logs off or hangs
up (`AtLogoff`), or only on schedule (`ByEvent`: every `SendEvery` minutes,
and/or a Command event in pbxcfg Events).  The caller never waits for it.
pbxcfg: FidoNet > Mailer.

**Tossing:** after a binkp call that ended well, and after a scheduled or
event program with `pbxbink` in it (a poll) ends well, pbxd runs
`AfterReceive` (default `pbxtoss toss`).  Calls that end while it runs make
it run once more afterwards.  Programs at times of day: pbxcfg Events
(Shift-F1, type Command); every N minutes: PBX.INI [Schedule] Every =
`<minutes> <command>` (pbxcfg PB-X Settings > V), e.g. `60 pbxbink poll`.
**Nothing is thrown away:** a message that can't be placed goes to BadArea;
if there is no BadArea (or it can't be written), the whole packet is kept in
`<Inbound>\BAD\` (logged).  To toss it again after fixing FTN.INI, move it
back to the inbound folder (messages from it that were already stored may
are caught as dupes).

### Duplicates

A mailer whose call breaks off sends the same packet again, and links in a
loop bring mail back.  pbxtoss keeps that out of the areas and, above all,
off the network.  Nothing goes by message or area number, so packing,
renumbering or moving areas makes no difference.

* **Echomail** is a dupe when its MSGID was seen in that echo, or the same
  text (from, to, subject, date, body) under another MSGID or none, or when
  its MSGID is in the message area itself.  The last one still works when
  the list is lost or `DupeDays` is short.  (Pass-through echoes have only
  the list.)  Dupes go to DupeArea if there is one, and to nobody else.
* **Netmail**: an exact repeat is dropped and logged, for local mail, AreaFix
  requests and mail we route.
* The list is `<WorkDir>\DUPES.DAT`, `DupeDays` (365) long.  Each message is
  written to it at once, before it goes to any link.  If it can't be
  written, nothing is tossed or sent and the mail waits; a damaged end is
  repaired.
* **Stored but not sent on** (logged): echomail with our own address in its
  PATH (it went through us before; our own points' mail excepted), and
  echomail written longer ago than `DupeDays`.
* **Our own mail** goes to each link once, also when a scan was interrupted
  or could not write to all links; if it does have to go again it has the
  same MSGID.  When it comes back over another link, it is a dupe.

Every program pbxd runs shows in its log when it starts and when it ends
(exit code, seconds, and the last 15 lines it printed).

Ports for calling a link are per link (`Host = host:port` in its [Link]
section).  With `AnswerCalls = Yes`, pbxd listens on the binkp port(s) itself, next to
telnet, SSH and the rest, so one program owns all the ports (as Mystic's MIS
and Synchronet do; no two programs fight over a port).  Each call runs
`pbxbink answer <ip>`, which runs binkd on that caller's socket (binkd's
inetd mode); pbxd's allow/deny lists and country blocks apply to binkp
callers too.  pbxd writes `DATA\BINKD.CFG` when it starts, so restart pbxd
after changing FTN.INI.  Tossing stays separate: run `pbxtoss toss` from an
event as now.  `pbxbink server` refuses to start while AnswerCalls = Yes.
pbxd listens on all addresses (`Listen` is only used by `pbxbink server`).
With `AnswerCalls = No` (the default) nothing changes: run `pbxbink server`
from PBX.INI [Services] if you want binkp answered.

The link's node number and domain are the `[Link 7777:1/0@sstest]` line;
`Address =` and `Domain =` in the section say the same and win if both are
there (the importer writes both).  binkd sends all our addresses with their
domains (5D) when a session starts, unless HideAkas is on.

* **Session = FTP / Directory** (`pbxbink poll`): everything queued for the
  link (BSO netmail packets, flow files of every flavour, its file box) is
  uploaded to FtpOutDir / copied to DirOut; files in FtpInDir / DirIn come
  into the secure inbound (and are removed there).  Passive FTP only (EPSV,
  then PASV); FtpPassive = No is logged and passive is used.  binkd never
  calls such a link.
* **Timeout / BlockSize**: binkd has these for the whole program, so a link
  with its own gets a binkd run of its own when pbxbink calls it
  (DATA\BINKDONE.CFG).  Calls from the link use [Mailer] Timeout.
* **CrashLimitKB**: before calling, files bigger than this move from the
  link's crash/normal/direct flow files to its hold flow file, so they go
  when the link calls us (Mystic: FileBoxHold, "Crash Limiter").
* **Upload/DownloadLimitKB**: binkd's `-bw` per node.
* **Escape**: binkd reads both the modern `\x##` and legacy `\##` file
  name escapes and always sends `\x##` (what Auto picks for binkd, Mystic,
  Radius and BinkIT).  FTN mail names never need escaping, so Legacy only
  matters for odd file names sent to Argus or Internet Rex; it is kept for
  the record but not applied.

* **AREAS.BBS** - the echoes and who gets them:

```
Shadowscope BBS ! Richard Miles
#12   SSTEST      7777:1/0 7777:1/3
```

  `#12` is the PB-X message area (`#0` = passthru, no local area), then
  the echo tag, then the links (short forms as in SEEN-BY: `1/3` and `3`
  follow the address before them).

Netmail routing: a direct link first, then the `Route` patterns, then (as
Mystic does) the boss of a point, a link in the same net, then in the same zone.

`pbxtoss config` checks all three files and lists the links (passwords
shown only as "set").

### Bringing settings over from Mystic

`tools/mystic2pbx/ftn2pbx.py <mystic> <pb-x> [--areas] [--network sstest]
[--address 7777:1/2] [--host 192.0.2.10:24556]` reads Mystic's
mystic.dat, echonode.dat, mbases.dat and msgs\*.lnk (never writes them)
and writes AKA.PRO, FTN.INI and AREAS.BBS (old copies kept as
`.pre-ftnimport`).  `--areas` adds an empty PB-X JAM area per networked
base.  `--network` brings over one network only; `--address` gives PB-X
its own node number there (Mystic's passwords are then left out, they
belong to Mystic's node).

## Nodelists

Copy the nodelists as they are (NODELIST.359, FSXNET.359 ...) into the nodelist
folder (pbxcfg, Options, Paths) or the folder of `[FTN] Nodelists`; both are
read. **They don't have to be compiled.** Of each name the newest file counts;
packed ones (.Z59) are not read as they are. PB-X uses them when a caller writes netmail:
to look an address up, and for the lists behind `?`, `1:?` and `1:3634/?`.
An address that isn't in a nodelist is accepted when it is a link in FTN.INI,
or when there is no nodelist for its zone and a link takes mail for that zone.

`pbxtoss nodelists` keeps that folder up to date: it looks for new nodelists,
plain or zipped (.Z59), in the file areas of the file echoes, in the inbound
and in the folders of `[FTN] NodelistFrom` (`;` between them; pbxcfg "New
nodelists also from"), copies the newest one of each name into the nodelist
folder and removes the older ones of that name there. A NODEDIFF isn't used.
pbxtoss does this by itself after file echoes came in; make an event for it
(for example once a day, `C:\PB\pbxtoss.exe nodelists`) when the lists reach
those folders another way.

## Our addresses, and which one comes first

A link sees every address of AKA.PRO, or only its own one with `HideAkas =
Yes`. Some systems look only at the first. `[FTN] PrimaryAka = 1:3634/24.1`
(pbxcfg: FidoNet, Domains, Primary address) is always first. Without it PB-X
puts the address for the link it calls first, and answers calls with the first
one of AKA.PRO.

## A hub: pass-through echoes and AreaFix

pbxcfg, FidoNet, **Echoes** (and **File echoes**) shows every echo of AREAS.BBS
(FILEECHO.BBS): its area in the BBS, or pass-through, and which links get it.
A pass-through echo comes in, is checked for dupes and goes on to its links;
nothing of it is kept in the BBS. To read one in the BBS, make an Echomail area
(F3) and choose it there. To carry a whole network, set `CreateAreas =
Pass-through` and subscribe to everything at the uplink: each echo goes in the
list when its first message comes.

**AreaFix** (a link needs an `AreaFixPassword`):

* A link sees and gets only echoes of its own network: the domain of its
  address. FidoNet is zones 1 to 6. An echo's network is that of its uplink.
* **Echoes for sysops only.** A point can't see or take them, and they aren't asked for
  at an uplink for it. Which ones: `[FTN] SysopEchoes = *SYSOP*` (the default; tags with
  `*` and `?`, `-TAG` = this one not), or "Sysops only" at an echo in pbxcfg. A link's
  `Sysop = Yes` lets a point have them after all, `No` keeps a node out (`Auto`: nodes
  yes, points no). What you link by hand in pbxcfg always counts.
* An echo that isn't here is asked for at our uplinks: links with `Uplink = Yes`
  and an AreaFix password, in the same network, in the order of the link list
  (Alt-U / Alt-D in pbxcfg). First one only; when its area manager says no, or says
  nothing for `[FTN] RequestDays` days (2), the next. The link is told when
  nobody has it. Open requests are in `<WorkDir>\AREAREQ.DAT`.
* The request is one line, `+TAG` or `-TAG`, with only the password as subject: every
  area manager takes that (`%LIST` and switches like `-L` differ from one to the other).
  The answers of AreaFix 1.30, SBBSecho, hpt and Mystic are understood.
* The area manager's answers also go in the netmail area, as they always did.
* Requests with `*` or `?`, and requests of an uplink, are never passed on.
* **FileFix** does the same for file echoes, with the same password: a netmail to
  FileFix, `+TAG`, `-TAG`, `%LIST` ... An echo we have to ask an uplink for comes in
  as pass-through; choose a file area for it in pbxcfg to see it in the BBS too.
* Points and nodes use both in the same way.

## New areas from a link

pbxtoss can make the message or file area itself when mail or a file comes in
for an echo PB-X doesn't have.  `[New Areas]` has the settings for every link;
a `[Link ...]` section can have the same keys for that link.  In pbxcfg:
FidoNet, New areas from links, and in each link New areas.

| Key | Default | |
|---|---|---|
| `CreateAreas` | No | `Yes`: make echomail areas. `Pass-through`: a new echo of an uplink goes in the list without an area: only for the links, not in the BBS. `No`: its mail waits in the bad area |
| `MsgGroup` | the domain's name | message group; made when it isn't there |
| `ReadLevel` `WriteLevel` `SysopLevel` | 25 25 255 | the read level also decides who sees the area in lists |
| `Names` | Auto | the writer's name: `Real name`, `Handle` (always; a caller without one gets the real name), `Handle or real name` (the caller is asked), `Free` (any name). `Auto` = real names in FidoNet (zones 1 to 6), handles in every other network. Can be changed for each area afterwards (F3) |
| `MaxMsgs` `KillDays` | 0 0 | 0 = keep everything |
| `MsgFolder` | the message folder | |
| `Origin` | BBSName | |
| `CreateFileAreas` | No | make file areas (TIC) |
| `FileGroup` `FileLevel` | the domain's name, 25 | |
| `FileFolder` | `FILES` | each area gets its own folder in it |

The new echo goes in AREAS.BBS (FILEECHO.BBS) with the link that sent it.
Mail that waits in the bad area because its echo was unknown, or not linked,
is tossed again at the next toss as soon as the echo is there.
