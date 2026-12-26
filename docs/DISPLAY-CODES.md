# PB-X display codes

PB-X reads every ProBoard / RemoteAccess control code (^F, ^K, Avatar, ANSI,
RIP) as before.  It also reads the Mystic / Renegade pipe codes below in
display files (ANS, ASC, AVT).  A `|` that isn't followed by one of these
codes is shown as it is.

## Colours

| Code | Meaning |
|------|---------|
| `|00`-`|15` | text colour (0 black ... 7 grey, 8 dark grey ... 15 white) |
| `|16`-`|23` | background colour |

## Cursor

| Code | |
|------|-|
| `|[A##` `|[B##` `|[C##` `|[D##` | cursor up / down / right / left ## |
| `|[X##` `|[Y##` | cursor to column / row ## |
| `|[K` | clear to the end of the line |
| `|[0` `|[1` | hide / show the cursor |
| `|$D##C` | the character C, ## times |
| `|$X##C` | the character C up to column ## |

These send nothing to a caller without ANSI.

## Speed

`|DI##` sends the rest of the file at a set baud rate (as in Mystic):
00 = full speed, 01-09 = 300, 10-19 = 1200, 20-29 = 2400, 30-39 = 4800,
40-49 = 9600, 50-59 = 19200, 60-69 = 28800, 70-79 = 38400, 80-89 = 57600,
90-99 = 115200.  Each file starts at full speed.

## Information codes (Mystic |XX)

| | | | |
|-|-|-|-|
| `|AG` age | `|AS` auto signature (Off) | `|AV` chat available | `|BD` TELNET / LOCAL |
| `|BI` birth date | `|BL` BBS location | `|BN` BBS name | `|CM` full-screen chat (Off) |
| `|CS` calls | `|CT` calls today (1) | `|DA` date | `|DK` / `|DL` KB / files downloaded |
| `|DN` domain ([Email] Domain) | `|DT` files today (0) | `|FB` file area | `|FG` / `|FS` file group |
| `|FK` / `|FU` KB / files uploaded | `|FO` first call | `|HK` hotkeys | `|IL` hidden |
| `|KT` KB today | `|LO` last call | `|MB` message area | `|MD` menu |
| `|ME` e-mails sent (0) | `|MF` drafts (0) | `|MG` / `|MS` message group | `|ML` / `|UM` lightbar index (Off) |
| `|MN` area's echo tag | `|MP` posts | `|MT` messages in the area | `|MU` / `|MW` mail (0) |
| `|NA` callers online | `|ND` node | `|NE` minutes to the next event | `|NT` nodes |
| `|OS` Windows / Linux | `|PC` post/call ratio | `|PW` password change days (0) | `|QA` `|QE` `|QL` QWK settings |
| `|QO` a random line of QUOTES.TXT | `|RD` / `|RK` ratio | `|SB` `|SC` (0) | `|SD` level name |
| `|SI` how the caller connected | `|SK` KB per day | `|SL` level | `|SN` sysop |
| `|SP` KB per message | `|ST` minutes per day | `|SX` max download | `|TB` time bank |
| `|TC` system calls | `|TE` Ansi / Ascii | `|TI` 12-hour time | `|TM` / `|TS` 24-hour time (with seconds) |
| `|TL` minutes left | `|TO` minutes online | `|U#` user number | `|U1`-`|U3` (empty) |
| `|UA` address | `|UB` `|UJ` Normal | `|UC` city | `|UD` data phone |
| `|UE` editor | `|UF` date format | `|UG` gender | `|UH` alias (name if none) |
| `|UI` comment | `|UK` e-mail (empty) | `|UL` language | `|UN` name |
| `|UO` country | `|UP` phone | `|UQ` Standard | `|US` screen lines |
| `|UX` / `|UY` caller's address | `|UZ` post code (address line 3) | `|VR` PB-X version | `|XD` / `|XS` expiry days / level |
| `|FLxy` flag y of set x On/Off | `|FDxy` the flag | `|FN` first name | `|PS` posts |

Values PB-X doesn't keep show what is in brackets.

## Formatting the next value

`|$C##` centre, `|$L##` pad on the left, `|$R##` pad on the right, `|$T##`
cut to ## characters, `|$c##C` `|$l##C` `|$r##C` the same with the
character C, `|PD` a space each side.  `|$D##C` / `|$X##C` repeat C
(never past the end of the line on screens narrower than 80 columns).

## Actions

| | |
|-|-|
| `|CL` clear screen, `|CR` new line, `|NL` new line only when the cursor isn't at column 1 (PB-X's own), `|BS` backspace | `|BE` beep, `|DE` half-second delay |
| `|PA` "press Enter" pause, `|PN` wait for any key, `|PE` for Enter | `|PB` empty the keyboard buffer |
| `|PI` a `|`, `|CHx` the character x, `|HXnn` the byte nn (hex) | `|XX` nothing |
| `|SA` / `|RA` save / restore the colour | `|SS` / `|RS` save / restore the cursor |
| `|RP##` the More line counter | `|-Y` / `|-N` the next Yes/No defaults to Yes / No |
| `|IS##` the next answer is at most ## long | `|IN##` `|IF` `|IB` accepted (no effect) |
| `|CY` / `|CN` iCE colours on / off | `|SF##` terminal font ##, `|TF` `|LF` default font, `|CD` `|LC` default colours |
| `|T1`-`|T0` theme colours (PBX.INI [Codes] ThemeColors) | `|AA` `|AO` `|PO` accepted (ProBoard's ^B/^C/^E do this) |
| `|DFname|` show display file `name` | `|#B#style#y#header#text#` box, wait for a key; `|#I...` box, no wait; `|#X#style#header#x1#y1#x2#y2#` draw a box |

### Prompts that move: `|ANname|`

Plays `NAME.ANM` from the caller's theme (TXTFILES; `NAME.C40.ANM`,
`NAME.C132.ANM` for those widths) while PB-X waits for a key: a spinner behind a
menu prompt, a moving "press Enter".  Put it anywhere in a menu prompt, a
language prompt or a display file.  Mystic's rcspause `.anm` files have the same
format:

    ; remarks above the first number
    120
    |10-
    |10\
    :wait 500

| Line | |
|---|---|
| a number alone | milliseconds between the frames below it (30 or more). A second number starts another animation beside the first, up to 10 |
| text | a frame, drawn from where the cursor waits. Display codes and ANSI codes work; `|[X##|[Y##` draw somewhere else. Cursor and colour are put back after each frame |
| `:wait 500` | nothing for 500 milliseconds |
| `:stop 30` | stand still after 30 seconds |
| `:end text` | drawn once when a key is pressed, to tidy up |

It starts once everything has been sent, and ends at a key or when something
else writes on the screen (a node message).  Idle time counts as always.
Callers without ANSI see nothing of it.

Pop-ups (Mystic's format; the screen behind a pop-up is put back afterwards):

| Code | Does |
|------|------|
| `|#Y#style#y#header#text#` | a Yes/No box at row y (centred). Y / N, Left / Right and Enter. The answer is used by the next Yes/No question, which then isn't asked. |
| `|#V#style#x#y#header#K-text,K-text,...#` | a lightbar list at x,y. Up / Down / Enter or a hotkey. `K-` with no text is a hidden hotkey, an empty entry is a blank line. The key chosen is typed into the next input (a menu or prompt). |
| `|#H#colour#highlight#desc#nK-text,K-text#` | a horizontal lightbar at the cursor; n is the option picked first (`2A-Option A,B-Option B`). Left / Right / Enter or a hotkey; the key goes to the next input. |

The style number is accepted; the box uses the `|#B` frame. Esc closes a pop-up
with no key (No for `|#Y`).

## Running programs

| Code | Runs |
|------|------|
| `|PX<pex> [args]|` | a PEX (as menu function 60) |
| `|DX<add-on> [args]|` | a PB-X add-on (DLL) |
| `|JS<script> [args]|` | a JavaScript module (the JavaScript engine) |
| `|PY<script> [args]|` | a Python script: PBX.INI [Codes] Python, default `python *SSCRIPTS\pbxmpy.py *U %s` |
| `|MX<script> [args]|` | a Mystic MPL script: [Codes] MPL, default `*SBATS\PBXMPL.BAT *# *K %s *$` |

In a command, `%s` is the script and its parameters; the `*` codes are
those of door command lines.  Mystic's whole-prompt forms work in
language prompts: a prompt `@NAME` shows the display file NAME, `!NAME`
runs the MPL script and `#NAME` the Python script.  (ProBoard's own
`@pNAME@` / `@aNAME@` have a closing `@`.)  pbxcfg: Shift-F4, "Display
codes and scripts".

## Sound, music and pictures

| Code | |
|------|-|
| `|AU<file>|` | play a sound file on the caller's terminal: `<file>` in PBX.INI [Codes] SoundDir (default `SOUNDS\` in the system folder; `.wav` if no extension).  Sent with SyncTERM's audio APCs, as Shadowscope's play_wav.mpy does (store `ESC _ SyncTERM:C;S;snd_<name>;<base64> ESC \`, `A;Load;S=250`, `A;Queue;C=2;S=250`): RGTerm, IcyTerm, SyncTERM, BBSTerm and web terminals play it |
| `|AU<http(s)://...>|` | TAP+ (TERMinator's `OSC 800`, as RGTerm / IcyTerm play it): `cache;<url>;<name>` then `play;<name>;0;0` |
| `|AUSTOP|` | stop: SyncTERM channel 2 and every TAP+ channel |
| `|AM<music>|` | ANSI music: `ESC [ M <music> ^N` |
| `|IG<file>|` | a Sixel picture: `<file>.SIX` in the text files folder (or a full path), sent as it is (SyncTERM, IcyTerm, BBSTerm, xterm) |


Only ANSI callers get these.  Sixel pictures already inside a display file
(`ESC P q ... ESC \\`) go out untouched too.  TAP+ pictures: not done yet
(the TAP+ picture commands weren't available).  ANSI music, SyncTERM / TAP / TAP+ strings
(`ESC ] ... ESC \`, `ESC _ ... ESC \`, also DCS / PM / SOS) already in a
display file or prompt go out exactly as they are: no codes are read
inside them.  Doors that make their own sound (DOOMDoor's CTerm APC
pictures and sound, the DOSBox door, Duke 3D) talk to the terminal
directly and need nothing from PB-X.

## Renegade codes

All of Renegade's `%XX` MCI codes (`%UN` `%RN` `%BN` `%TL` `%DA` `%PA`
`%CL` `%DFfile%` ...; `%PW` shows nothing) and the colours `^0`-`^9`
(Renegade's default scheme; display files only, as ProBoard's `^` in
language prompts switches the highlight colour).  A `%` right after a ^F
or ^K code is ProBoard's fill character, as before.

## RemoteAccess codes

ProBoard's ^F / ^K codes are RemoteAccess's, and stay as ProBoard has
them.  PB-X adds the RemoteAccess ones ProBoard didn't have:

| Code | |
|------|-|
| `^K!NAME|` | show display file NAME |
| `^K$` | callers today (BINLOG.PB) |
| `^K&` / `^K'` | files tagged / their KB (0) |
| `^K(` | the language's name |
| `^K[cc` | colour cc (hex, as in RA's colour table) |
| `^K/` | clear to the end of the line |
| `^K]nnn` | language prompt nnn (three digits) |
| `^F]` | the user's comment |
| `^F_` | minutes left this session |
| `.` between ^F / ^K and the letter | one more character of width (RA's padding; ProBoard's @ # % work as before) |
| `^X<command>|` | run a command, as menu function 7 - only with PBX.INI [Codes] TextShells = Yes (pbxcfg Shift-F4, Display codes and scripts; default No, as RA's "Text shells") |

`^F#` and `^F%` (RA: file group, address line 2) are left out because
ProBoard reads `#` and `%` after ^F as fill characters.

## Screen sizes

For a screen `NAME`, a caller narrower than 80 columns gets `NAME.C40.ANS`
and a caller 132 columns or wider gets `NAME.C132.ANS` when that file
exists (Mystic names them the same way); otherwise `NAME.ANS`.  Size
variants follow the language fallback chain too.

## In prompts and other text

Every code above also works in language prompts, menu prompts and any
other text PB-X shows (message text included, as in Mystic); `|PA` pauses
in a prompt too.  Only `|DI` (speed) and the `^0`-`^9` colours are for
display files alone.

So a prompt can be replaced by a screen: set the prompt's text in the
language editor to `|DFP123|` and make `P123.ANS` (and `.ASC`).

## Pre-login check (PBX.INI [Login])

`BotCheck = ANTIBOT` runs that PEX right before LOGINHDR, as ProBoard 2.30
runs ANTIBOT.PEX.  `BotCheckSkip` lists the connection types that don't get
it (default `rlogin ssh local`; others: telnet, telnet-tls, websocket,
websocket-tls).  pbxcfg: PB-X Settings, "Pre-login PEX" / "Skip for".

## Login header (LOGINHDR)

The first thing a caller sees (it replaced "ProBoard v2.22b ... Freeware")
is the display file `LOGINHDR` in the text files folder: `.RIP`, `.AVP`,
`.AVT`, `.ANS` or `.ASC` as for any screen, with the size variants
(`LOGINHDR.C40.ANS`, `LOGINHDR.C132.ANS`) and every display code.  It is
shown right after PB-X has found out whether the caller has ANSI/RIP, then
`INTRO<node>` / `INTRO` / `LOGO` follow as before.  Without a LOGINHDR file
the caller sees `PB-X v0.2`.

Messages written on PB-X get the tear line `--- PB-X v0.2` and the PID
`PB-X 0.2 J` (H Hudson, S Squish, J JAM).  Every PB-X program shows the
same version (src/pb2/pbx_version.h).  ProBoard's own version number
(2.22b), which PEX files and the `VERSION` codes report, is unchanged.

## Where the "press Enter" pause goes

Prompt 006 is printed at the cursor. To put it on a line of its own in the middle, as Mystic's rcspause does, start it with `|NL|[X33` in the theme's language file: `"|NL|[X33\07[ \04PRESS ENTER\07 ]"`.

To make it move as Mystic's rcspause does: put `RCSPAUSE.ANM` in the theme's TXTFILES and give prompt 006 the flags 2 (no colours of its own, so the background stays): `006 _S_PRESS_ENTER_TO_CONTINUE 7 15 0 2 "" "|NL|ANRCSPAUSE|"`. For Yes/No questions as a lightbar see prompts 812 and 813 in PROMPTS.md.

## File listings: V = view

At the prompts 134 (more) and 347 (end of list), `V` shows a listed file: what is in an archive (ZIP, ARC, ARJ, LZH, ZOO, RAR), or a text / ANSI file a page at a time. Display codes and terminal strings in the file are not acted on. Prompts 492 (which file), 493 (can't be viewed), 494 (the text added after 134 / 347). A theme can put a view key of its own as the 6th hotkey of prompt 134 and the 4th of prompt 347 (`YNCTEV`, `CTEV`) with its own text; then 494 isn't added.

`|24`-`|31` (Mystic): backgrounds 0-7 in their bright version (iCE colours; other
terminals blink).
