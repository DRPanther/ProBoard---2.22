# PB-X add-ons

Packages for PB-X, ready to install.  Each zip has the programs (32-bit in
`WIN32`, 64-bit in `WIN64`), its settings and screens, the source in `SRC`, and a
`.DOC` file with every setting.

**Install one:** in pbxcfg press **Shift-F6** (Add-ons), choose
**Get add-ons from GitHub**, `rmiles7721/PB-X`, then the package.  pbxcfg shows
what it will install and asks.  Then "Load it" for a DLL, and restart pbxd (R in
its window).  This needs a PB-X of 24 December 2026 or later; with an older one,
download the zip here and follow the INSTALL part of its `.DOC` file.

Your own settings and screens are never overwritten.  Menu items are yours to
make; the last screen of the install says which.

| Name | Package | Kind | What it does | Needs |
|---|---|---|---|---|
| ANTIBOT | [SSBTPB11.ZIP](SSBTPB11.ZIP) | PEX | Bot check before login | `BotCheck = ANTIBOT` under `[Login]` in PBX.INI |
| BBSGUIDE | [SSTBBG10.ZIP](SSTBBG10.ZIP) | DLL | Telnet BBS Guide browser | a list, `DATA\TBG.BBI` (Mystic format; not included) |
| BBSLINK | [SSBLNK10.ZIP](SSBLNK10.ZIP) | DLL | BBSLink door network (menu function 86) | An account at bbslink.net |
| DIALUP | [SSDIAL10.ZIP](SSDIAL10.ZIP) | DLL | Callers with a modem or a serial cable | The modem's port |
| DOORLIST | [SSDLST10.ZIP](SSDLST10.ZIP) | PEX | Lightbar door list |  |
| DOORPARTY | [SSDPTY10.ZIP](SSDPTY10.ZIP) | DLL | DoorParty door network (menu function 87) | An account from DoorParty |
| DOORSTAT | [SSDCNT10.ZIP](SSDCNT10.ZIP) | DLL | Door play counter |  |
| ELSIEKB | [SSELKB10.ZIP](SSELKB10.ZIP) | Python | AI chat door that knows your board | an AI service; see its .DOC |
| FONTVIEW | [SSFONT10.ZIP](SSFONT10.ZIP) | DLL | TheDraw font gallery |  |
| FSCAN | [SSFSCN10.ZIP](SSFSCN10.ZIP) | PEX | New file scan settings |  |
| GATEKEEP | [SSGATE11.ZIP](SSGATE11.ZIP) | PEX | Bot check with random letters | `BotCheck = GATEKEEP` under `[Login]` in PBX.INI |
| ILC | [SSILC10.ZIP](SSILC10.ZIP) | JavaScript | InterBBS last callers | an InterBBS last callers echo |
| LASTCALL | [SSLCPB13.ZIP](SSLCPB13.ZIP) | PEX | Last callers |  |
| LOGINMSG | [SSLOGM10.ZIP](SSLOGM10.ZIP) | DLL | Tells who logged on, not for invisible callers |  |
| MAGIC8 | [SS8BAL10.ZIP](SS8BAL10.ZIP) | DLL | Magic 8 Ball |  |
| NEWFANN | [SSNFAN20.ZIP](SSNFAN20.ZIP) | Python | New files announcer |  |
| NEWS | [SSNWPB14.ZIP](SSNWPB14.ZIP) | PEX | News board |  |
| NEWUSERS | [SSNEWU12.ZIP](SSNEWU12.ZIP) | DLL | New users list |  |
| NODELIST | [SSNDLS10.ZIP](SSNDLS10.ZIP) | DLL | Node list browser | node lists in the NODELIST folder |
| NODES | [SSNDPB11.ZIP](SSNDPB11.ZIP) | PEX | Who's online |  |
| ONELINER | [SSLIPB12.ZIP](SSLIPB12.ZIP) | PEX | One-liner wall |  |
| PBXZ | [SSZMPB10.ZIP](SSZMPB10.ZIP) | door | Z-machine games, with Zork I | `PBXZ.EXE`, which comes with PB-X |
| QWKMENU | [SSQWKM10.ZIP](SSQWKM10.ZIP) | DLL | QWK mail packets for callers (menu function 98) |  |
| RCSAFK | [SSAFK11.ZIP](SSAFK11.ZIP) | DLL | Idle timer with away screens |  |
| RNDPRMPT | [SSRPPB10.ZIP](SSRPPB10.ZIP) | DLL | Random menu prompts |  |
| SATTRACK | [SSSATT10.ZIP](SSSATT10.ZIP) | DLL + Python | Satellite tracker | Python with `ephem` and `pillow` |
| SSJSONDB | [SSJSDB10.ZIP](SSJSDB10.ZIP) | Python | Score database for Synchronet JavaScript doors |  |
| SYSTOOLS | [SSSYST10.ZIP](SSSYST10.ZIP) | Python | Sysop shell, file editor, bridge control | level 255 menu items |
| TDIH | [SSTDIH12.ZIP](SSTDIH12.ZIP) | DLL | This day in history |  |
| TGRELAY | [SSTGPB10.ZIP](SSTGPB10.ZIP) | DLL | Telegram relay and logon posts | a Telegram bot |
| TIMEBANK | [SSTBNK10.ZIP](SSTBNK10.ZIP) | DLL | Time bank: save minutes for another day |  |
| TIMEZONE | [SSTZON10.ZIP](SSTZON10.ZIP) | DLL | World times |  |
| TOPCALL | [SSTOPC12.ZIP](SSTOPC12.ZIP) | DLL | Top users screen |  |
| TOPFILES | [SSTOPF10.ZIP](SSTOPF10.ZIP) | DLL | Top downloads |  |
| VOTE | [SSVOTE10.ZIP](SSVOTE10.ZIP) | DLL | Voting booth |  |
| WEATHER | [SSWEPB11.ZIP](SSWEPB11.ZIP) | DLL | Weather bar and forecast |  |

The DLLs are for Windows.  PEX and JavaScript packages work on Linux too.

How the installer works, and how to make your own package:
[docs/ADDONS.md](../docs/ADDONS.md).
