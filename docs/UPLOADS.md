# Uploads and file search

## What happens to an upload

1. **Name.** Characters that mean something to a command line (`& ; $ ( ) %` ...)
   become `_`. A file that can't be renamed is removed.
2. **Virus scan** by ClamAV: PB-X sends the file to `clamd` over TCP
   (INSTREAM), so clamd can run on another computer. An infected file goes to
   the bad file area when "action" is Move, otherwise it is deleted.
3. **The scanner command** of pbxcfg, when one is set, runs after ClamAV. Use
   it for any other scanner that has a command-line version.
4. **Description.** From the archive: `FILE_ID.DIZ`, else `DESC.SDI`, an
   `.NFO`, or `README`. The caller sees it and can use it or type another.
   ZIP needs nothing else; for RAR, 7Z, ARJ, LZH and TAR set a command that
   prints the file.
5. **Tags.** The caller can add words; they are kept as `#tag` in the
   description.

## Approving uploads (menu function 101)

With `Approval = Yes` a new file is not in any list, and can't be downloaded,
until somebody with `ApproveLevel` or more has looked at it.  It waits in
`UPLOADS\HOLD\<number>`, outside the file areas, so no other part of PB-X
(web pages, file search, file requests, FTP) can find it either.  The caller
is told so.  Uploads of callers with `ApproveLevel` don't wait; attachments of
mail and QWK packets don't either.  It counts for uploads on the web pages too.

Menu function 101 goes through the waiting files: **A**pprove (it goes in its
area and list), **D**elete, **M**ove (another file area), **E**dit the text,
**V**iew what is in the archive, **G**et (download it), **N**ext, **P**revious,
**Q**uit.  With data `check` it only says how many are waiting, and nothing
when there are none: good for a login menu.

A file that failed the virus scan is kept there too, unless "action" is
Delete.  Only callers with `FailedLevel` see it.

```
[Uploads]
Approval     = No
ApproveLevel = 100
FailedLevel  = 255
```

## Mass upload

Files that were copied into the folders of the file areas, not uploaded, are
in no list yet. `SYSTOOLS\MASSUPLD.PY` (`tools/scripts/massupld.py`) finds
them, scans them with ClamAV when it answers, takes the description from the
archive (the rules above) and adds them to the area's list and to the index.
Menu item, function 7: `python C:\PB\SYSTOOLS\MASSUPLD.PY -p`.

| Option | |
|---|---|
| `-n` | only say what would be added |
| `-f` | look in every folder; without it, only in folders that changed since the last run |
| `-a12` | only area 12 |
| `-p` | wait for a key at the end, for a menu |
| `-D<dir>`, `-M<dir>=<folder>` | as for pbxd; pbxd's own `-M` also counts |

Lists are only added to, and files are never changed, moved or deleted. A file
newer than a minute waits for the next run, because it may still be being
copied. An infected file is reported and stays out of the lists. Files named
`*.bak`, `*.tmp`, `*.part`, `*.pre-*` and the like are passed over; more masks
go in PBX.INI `[Uploads] MassIgnore`, with spaces between them. CD-ROM areas
are left alone. The scanner command of pbxcfg isn't run. The log is
`LOGS\MASSUPLD.LOG`.

## File search (menu function 35)

The search looks in the file name and the whole description.

| Typed | Finds |
|---|---|
| `space game` | both words |
| `"space game"` | the phrase |
| `game -demo` | game, without demo |
| `#doors` | the tag |
| `#` | lists the tags in use |

Any `#word` in a description is a tag, also in descriptions typed by the sysop.
The menu item's data says which areas are searched (`*` = all).

## Settings

pbxcfg, Options, File Transfer; PBX.INI:

```
[Uploads]
VirusScan        = ClamAV            ; or None
ClamAV           = 127.0.0.1:3310    ; clamd's TCPAddr / TCPSocket
WithoutScanner   = Keep              ; clamd doesn't answer: Keep (and log) or Reject
Description      = Yes
DescriptionLines = 12
Unpack           =                   ; e.g. 7z e -so %s file_id.diz
```

ClamAV on Windows: install it, run `freshclam` once, and in `clamd.conf` set
`TCPSocket 3310` and `TCPAddr 127.0.0.1`. clamd refuses files larger than its
`StreamMaxLength`; those count as not scanned.

Test: `tests/smoke_upload.cpp`.

## Colours in descriptions

A FILE_ID.DIZ can have ANSI (colours, and the cursor movements that place its
text), the codes `|00` to `|23` and PCBoard's `@X` codes.  A picture without line
ends is wrapped at the width in its SAUCE record, empty columns on its left go
when it is wider than fits, and in the classic list one wider than 45 starts at
the left of the next line.  PB-X draws it, keeps the result in the
file list with `|` codes, and shows it in colour in the file lists.  Lines that
are already in a list with ANSI colours show in colour too.  No other code or
escape sequence of a description is ever carried out.  Callers without ANSI,
the web pages and the file search get the plain text.
