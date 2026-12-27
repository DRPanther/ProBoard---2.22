# pbxcfg - what PB-X added to ProBoard's configuration program

## Search for a setting (Shift-F8, or the last item of the main menu)

Type one or more words (`port`, `ssh port`, `nokill`). With more than one
result pick one from the list; pbxcfg goes to that menu, with the cursor on the
setting. The list is made from the menus themselves, so new settings are in it.

## Lists of message and file areas

| Key | Does |
|---|---|
| Alt-F | show only the areas with this text in the name, data name, group or kind (empty = all) |
| Alt-O | order: own order, number, name, group and name, data name, kind and name |
| Alt-N | unsubscribe from the echo (message areas) |

**An area keeps its number for good.** What callers chose, tagged files, menus,
AREAS.BBS and the settings go by it, so nothing changes it and no new area gets
the number of a deleted one (only when all 10000 are used, or when you type it at
Alt-A).

The list shows the areas in **your own order**, which is kept apart from the numbers
(`MSGORDER.PBX`, `FILORDER.PBX` in DATA; without them: by number). Ins makes a new area
at that place in the list, Alt-M moves the marked areas to where the bar is and Alt-S
sorts them by name: only the order changes. New areas from echoes and Alt-A come
last. Scans, file lists and "next area" (`/M=+`, `/F=+`) follow this order; the lists
callers pick from stay sorted by name. A new area without a name isn't made.

## Unsubscribe

Alt-N, or the question when an echo area is deleted. The form is filled in from
the link's settings: uplink, area manager's name (AreaFix; per link
`AreaManager`), password, `-ECHO` as the command. Everything can be changed and
three more commands added (`?` lists the common ones). It becomes a netmail to
that system; choose whether PB-X calls now or sends it with the next call.
**Unlink here** takes the uplink off the area in AREAS.BBS.

## Netmail (Internet & FidoNet, FidoNet, Netmail)

Lists the netmail area, newest first: Enter reads, Ins writes, Alt-R replies,
Del deletes, Alt-S sends what is waiting (`pbxtoss scan`, `pbxbink poll`).

## Copy and paste

Ctrl-C, Ctrl-X and Ctrl-V in every field; the right mouse button pastes in
pbxcfg's window. In lists Alt-C copies an entry and Ctrl-P pastes it, Alt-U and
Alt-D move it.
