# Message Center (menu function 82)

Mystic-style message reading for PB-X: the read question, the lightbar
message index, the lightbar reader, new-message scans, searches, the area
index, the group list, posting, and a built-in full-screen editor with a
quote window.  ProBoard's own message functions (22-25 etc.) are not
changed; menus that want the Mystic way use function 82 instead.

Everything is outside the program, per theme (language):

* **Screens**: display files in the theme's TXTFILES, found through the
  language fallback chain, with the .C40 / .C132 size variants.  Mystic's
  own files can be copied in as they are (long names work).
* **Texts**: language prompts 400-441 (pbxcfg language editor, or
  `LANG\<theme>\<theme>.TXT`).  A language file made before these prompts
  existed gets PB-X's built-in texts until they are changed.
* **Settings for the area index and editor**: Mystic's `MSG_INDEX.INI` and
  `MSG_EDITOR.INI`, in TXTFILES, as Mystic has them.  Like the screens they
  have size versions: `NAME.C40.INI` for callers narrower than 80 columns,
  `NAME.C132.INI` for 132 or wider (Mystic's `msg_editor.c40x50.ini` /
  `.c132x36.ini` / `msg_index.c40.ini`, renamed).

## Menu data

`<mode> [/A=<area number or echo tag>]`

| Mode | |
|---|---|
| `read` | the read question (prompt 400: Forward / New / By you / Yours / Search / Quit), then the index |
| `list` | the index of the area, on the first new message |
| `areas` | the message areas: `areas index` = the area index with a bar (MSG_INDEX), `areas list` = Mystic's "Message Base Listing": numbers and a question; the one chosen becomes the current area. Without a word: PBX.INI `[Messages] AreaList` = Index (default) or List, `AreaColumns` 1 or 2 (pbxcfg: PB-X Settings, Login ...). The list shows the caller's group. Screens SA_HEAD and SA_ASK of the theme, or prompts 809-811 |
| `groups` | numbered group list (prompts 434, 435) |
| `personal` | for the login sequence: counts new messages to the caller in every area; with any, prompt 442 ("You have N new personal message(s). Read them now?", Yes = `scanme`); with none, nothing is shown |
| `post` | To / Subject, then the editor (new netmail uses ProBoard's own questions for the address) |
| `scan` | new messages in the areas of the caller's group that are in the caller's new scan |
| `scanall` | the same in every group |
| `scanme` | new messages to the caller, every area |
| `searchc` / `searchg` / `searcha` | search (from, to, subject and text) in the area / group / every area |

The new scan is ProBoard's combined-areas selection (function 17 and T in the reader change it).

`setread` asks a date and sets the last-read pointers of all areas to it (A =
everything read).

## Screens

| File | Codes |
|---|---|
| `ANSIMLST` | message index. `|!1` top line of the list, `|!2` bottom line, `|!3` where the cursor goes on quit |
| `ANSIMRD` | reader. `|!1` top of the text window, `|!2` bottom; `|&1` from, `|&2` to, `|&3` subject, `|&4` date, `|&0` time, `|&5` number, `|&6` highest number, `|&7` reply to, `|&8` next reply, `|&9` status (prompt 428) |
| `AMSGHLP1` / `AMSGHLP2` | index / reader help |
| `MSG_INDEX` (+ `MSG_INDEX.INI`, help `MSG_INDEX_HELP`) | area index |
| `MSG_EDITOR` (+ `MSG_EDITOR.INI`), `MSG_EDITOR_QUOTE`, `MSG_EDITOR_HELP` | editor |

Without a template PB-X draws a plain screen of its own.

New display codes (any screen or prompt): `|!1`-`|!9` remember the place
and colour there; `|&0`-`|&9`, `|&A`-`|&E` show a value the running function
filled in.  `|$X##C` now works in prompts too.

## Keys

* **Index**: Up, Down, Home, End; PgUp / Left / Ctrl-C a page back, PgDn / Right / Ctrl-R a page on; Enter reads; keys from prompt 430 (E write, J jump, A areas, G next area in a scan, Q quit, ? help); Esc quits.
* **Reader**: Enter / Space page down, then the next message; after the last one the area is done: back to the menu (or the area index it came from), in a scan the next area; Up/Down scroll; keys from prompt 429 in this order: N next, P previous, A again, J jump, G next area (scan), I ignore the rest, T new scan on/off, H set last read here, L back to the index, [ ] thread back / forward, + next reply, R reply, D delete, E edit, F forward, M move (sysop), X export (sysop), K or V the header lines (kludges: MSGID, REPLY, PATH, SEEN-BY ...) on / off (sysop access to the area; V as in Mystic, unless the theme uses V for something else), Q quit, ? help. Right / Left = next / previous.  D, E, F only for the author or the sysop.  Esc: a pop-up of the commands the caller may use (prompts 431, 432).
* **Area index** (MSG_INDEX.INI): Up / Down / Home / End, PgUp / Left and PgDn / Right turn the page, Enter as `action_mode` says, typing searches the names (Backspace, Ctrl-A next one, Ctrl-Y or moving ends it; the text at Coord3), Tab tags, Ctrl-S / Ctrl-U new scan on / off, Ctrl-V view (all / subscribed / unsubscribed, str21), Ctrl-P post, Ctrl-C catch up, Ctrl-F search the messages, Ctrl-N next area with new messages, Ctrl-R count again, Ctrl-Z or ? help, Esc quit. The same keys as Mystic since 26 Dec 2026 (before: Space, S, N and Q).
  `[Options]` in MSG_INDEX.INI, as in Mystic: `action_mode` = what Enter does
  on an area: `0` read it (default; it opens at the first new message, and
  after the last one or Quit the area index is back), `1` make it the current
  area and go back to the menu, `2` new scan on / off, `3` QWK scan on / off
  (PB-X has one selection for both). With 1-3 there are no tags and no Ctrl-V.
  `no_index` = `true`: 0 goes straight to the message, without the list.
  `all_groups`, `view_mode`, `show_divs`, `new_at_top`, `snap_new`, `sort`,
  `date_format`, `scan_on`, `scan_off`, `show_gaps`, `exclude_groups` and the
  `[Percent]` bar are used too. The older PB-X key
  `enter_action` = `list` / `menu` is the same as 0 / 1 and goes first.
* **Editor**: arrows, Home, End, PgUp, PgDn, Ins, Del, Backspace, Enter, Ctrl-Y delete line, Ctrl-Q quote window (Up/Down, Enter or Space adds the line, Esc closes), Ctrl-Z save, Esc the str7 menu (Continue, Save, Abort, Quote, Help, change suBject).  The first quoted line adds prompt 427 ("On <date>, <name> said the following...") and quoted lines start with the author's initials (` CO> `).

MSG_EDITOR.INI as PB-X reads it: `[Options]` text_attr, quote_attr;
`[Coords]` Coord1 = left,top of the text window, Coord2 = right,bottom,
Coord3 = 0,last text row while the quote window is open, Coord4 = 0,first
quote row,colour, Coord5 = 0,last quote row,bar colour, Coord6 = x,row,colour
of the status line; `[Prompts]` str1 To (`|&1`), str2 Subject (`|&2`), str3 /
str4 insert on / off, str6 no quote data, str7 Esc menu, str8 help, str10
abort question, str11 change subject.  Not done: spell check, drafts,
upload, taglines in the editor.

E (edit) saves the new text as a new message in place of the old one, so
the message gets the next number.

## Prompts

| No. | Name | Fields / Mystic prompt |
|---|---|---|
| 400 | MC_READ_QUESTION | 112 |
| 401 | MC_BEGIN_READING | 338 |
| 402 | MC_NOTHING_FOUND | 113 |
| 403 | MC_EMPTY_AREA | 114 |
| 404 | MC_READER_PROMPT | 116 |
| 405 | MC_END_OF_AREA | 118 |
| 406 | MC_ASK_TO | 119 |
| 407 | MC_ASK_SUBJECT | 120 |
| 408 | MC_POST_ABORTED | 109 |
| 409 | MC_NO_POST_ACCESS | 105 |
| 410 | MC_INDEX_LINE | 401: &1 number &2 subject &3 from &4 to &5 new mark |
| 411 | MC_INDEX_LINE_BAR | 400 |
| 412 | MC_NEW_MARK |  |
| 413 | MC_JUMP_TO | 403 |
| 414 | MC_DELETE_ASK | 402 |
| 415 | MC_NEWSCAN_ON | 405 (Mystic's 405 = "will be scanned") |
| 416 | MC_NEWSCAN_OFF | 404 (Mystic's 404 = "will NOT be scanned") |
| 417 | MC_IGNORE_NEWSCAN | 495 |
| 418 | MC_FORWARD_AREA | 492 |
| 419 | MC_MOVE_AREA | 282 |
| 420 | MC_EXPORT_FILE | 415 |
| 421 | MC_EXPORTED | 327 |
| 422 | MC_NO_THREAD_BACK | 128 |
| 423 | MC_NO_THREAD_FWD | 199 |
| 424 | MC_SEARCH_FOR | 310 / 396 |
| 425 | MC_SCANNING_AREA |  |
| 426 | MC_MANDATORY | 302 / 406 |
| 427 | MC_QUOTE_HEADER |  |
| 428 | MC_STATUS_WORDS | 490 |
| 429 | MC_READER_KEYS |  |
| 430 | MC_INDEX_KEYS |  |
| 431 | MC_COMMANDS_TITLE |  |
| 432 | MC_COMMANDS_LIST |  |
| 433 | MC_NO_NEW |  |
| 434 | MC_GROUP_LINE |  |
| 435 | MC_GROUP_ASK |  |
| 436 | MC_AREA_NO_ACCESS |  |
| 437 | MC_SAVED |  |
| 438 | MC_DELETED |  |
| 439 | MC_FORWARDED_NOTE |  |
| 440 | MC_SET_LASTREAD |  |
| 441 | MC_TAGLINE_ASK |  |
| 442 | MC_PERSONAL_ASK | &1 count (Mystic personalscan) |

## Taglines (Mystic 1.12 A49 style)

After a message is written (Message Center posts and mailbox mail), a tagline can be added as `... <tagline>`.

- `DATA\TAGLINES.DAT`: the global taglines, one per line (Mystic's own file can be copied as is). `DATA\TAGLINES_<n>.DAT`: user n's personal ones (n = user record number + 1).
- Each caller's mode is in `DATA\USERX\<n>.INI` (`TaglineMode`): **On** = the picker, **Global** / **Personal** = one at random, **Off** = none. New callers get `PBX.INI [Taglines] DefaultMode` (pbxcfg: PB-X Settings > Taglines; default On). Callers change theirs with menu function 82 `tagmode`.
- The picker uses Mystic's `TAGLINES` screen and `TAGLINES.INI` (Coord1/Coord2 list window, Coord3 search text, [Percent] bar, str1-str13) from the theme. Keys: Up/Down/PgUp/PgDn/Home/End, Enter uses it, Esc none, typing searches (Ctrl-A next match, Ctrl-Y clears), Ctrl-R random, Ctrl-V the other database (str7), Ctrl-K copy to personal (str8), Ctrl-N new (str12/13; into the global list only for the sysop while viewing it), Ctrl-D delete (str9; global only for the sysop, else str11).
- Without the screen or ANSI: prompt 441 (Enter use, R random, S search, N none).

## Mandatory reading

pbxcfg's message area editor has **Mandatory read** (stored in the area record's last spare byte, bit 0). A mandatory area is always part of the new-message scans (`scan`, `scanall`), even when the caller has it turned off. Menu function 82 `mandatory` (e.g. in the login sequence) goes through every mandatory area with new messages: prompt 426 (`|&1` = the area, `|&2` = how many), then each new message in the reader; quitting moves on to the next one, so the caller sees them all.

## Editor: drafts, upload, tagline mode; reader: export

- **Save as Draft** (Esc menu `F`, Mystic str18 confirms): the message goes to `DATA\DRAFTS\<user record + 1>_<date time>.TXT` (area, To, subject, the message it answers, the text). A caller who drops while writing gets a draft too.
- **82 `drafts`** (Mystic MF): a list of the caller's drafts; Resume writing (posts to the same area, To and subject) or Delete. `82 drafts /SCAN` asks prompt 464 only when there are some (Mystic's `MF /scan` at the end of the login mail scans). Prompts 464-466.
- **Upload Content** (Esc menu `U`, str13): the caller uploads a text file; its lines go in at the cursor. Nothing received: prompt 467.
- **Tagline Settings** (Esc menu `T`, Mystic str19): S select when saving / D don't ask / G global / P personal.
- **Export** (reader `X`): the sysop types a file name as before; every other caller gets the message as `MSG<n>.TXT` to download.
- A `|PA` pause now waits once (it waited twice), and Esc ends it as well as Enter.

## Spell check (Mystic style, Hunspell)

The editor checks spelling with Hunspell (src/ext/hunspell) and Mystic's dictionary files `DATA\DICTIONARY.AFF` and `DATA\DICTIONARY.DIC` (Mystic's own can be copied as they are). Without them spell check stays off.
- **Ctrl-L** turns it on or off for the caller (kept in `DATA\USERX\<n>.INI`); new callers get `PBX.INI [Editor] SpellCheck` (pbxcfg: PB-X Settings > Message editor; default No). The header shows str14 (on) / str15 (off).
- Words the dictionary doesn't know are drawn in `spell_attr` (MSG_EDITOR.INI [Options]); quoted lines aren't checked.
- **Ctrl-W**: suggestions for the word under the cursor in a box; pick one to replace it.
- `auto_suggest = true`: suggestions for the word being typed on the Coord6 line after str16 (str17 clears it); `suggest_delay = true` waits until the caller stops typing for half a second.

## Editing text files (for the news)

- **82 `edittext [n]`**: the full-screen editor on an empty page, lines of at most n characters. The text is left in `MSGTMP` in the node's folder for the program that asked (NEWS.PEX makes a news item of it); no `MSGTMP` = nothing written.
- **82 `editfile <file>`**: the full-screen editor on a text file (a name without a path is in the system folder). The old file is kept as `<file>.bak`. Give the menu item a sysop level.
- **NEWS.PEX** (sysop, level 255, while reading the news): `A` adds an item, `E` asks A)dd news item / E)dit whole file / Q)uit, as Mystic's xq-aboard. Source: `tools/pexsdk/shadowscope/NEWS.C`.
