# Mailbox (menu function 82 `mailbox`)

Menu data: `mailbox` (the list, Inbox), `mailbox sent` (the list on the Sent
folder), `mailbox send` (the send pop-up straight away, then back to the menu).

One lightbar list of everything addressed to the caller, newest first:

| Mark (prompt 445) | What |
|---|---|
| E | BBS email: the email area (`PBX.INI [Email] MailArea`, the one pbxmail uses) |
| I | Internet email: in the email area, from an Internet address (pbxmail's `REPLYADDR`) |
| N | netmail (every netmail area) |
| P | private messages in any other area that allows private messages |

Tab (or Left / Right) switches between the **Inbox** and **Sent** (what the
caller wrote).  Deleting (D) removes the message, as pbxmail's IMAP Trash
does; there is no separate Trash list.

## Keys (prompt 448, in this order)

W write (pop-up, prompts 450 / 451: L local email, N netmail, I Internet
email), D delete, F forwarding on / off, Q quit, ? help (screen MAILBOXH), A
attachments (ProBoard's personal-files download).  Arrows / PgUp / PgDn /
Home / End move, Enter reads with the Message Center's reader (ANSIMRD);
N / P in the reader go through the whole mailbox.

## Sending

* **L** asks for the BBS user (prompt 452), then Subject and the editor.
* **N** is ProBoard's own netmail writing in the first netmail area (it asks
  the address).
* **I** asks for the address (453, at most 35 characters), then Subject and
  the editor; pbxmail sends it through the relay.

Mail written here is private.  After saving, prompt 461 offers to attach
files: they are uploaded into pbxmail's attachment folder
(`<AttachDir><area>_<number>\`).  pbxmail sends them with Internet mail
(and with forwarded or IMAP / POP3 copies); a BBS user gets them as personal
files, downloaded with A.

## Forwarding

F turns forwarding of new mail to the caller's own address on (prompt 457,
458) or off (456, 459).  It is pbxmail's `DATA\MAIL\FORWARD.TXT`.

## Screens

`MAILBOX`: `|!1` top line of the list (and its column), `|!2` bottom line,
`|!3` where the cursor goes on quit; `|&1` folder name (446 / 447), `|&2`
messages, `|&3` new ones, `|&4` the caller's e-mail address, `|&5` the
forwarding address (empty: off).  List lines: prompts 443 / 444 (`|&1`
mark, `|&2` from (Sent: to), `|&3` subject, `|&4` date, `|&5` new mark,
`|&6` number, `|&7` area).  `MAILBOXH`: help.  Without MAILBOX PB-X draws a
plain list.

## You've got mail

During the call, when a menu is shown (at most once a minute), new mail to
the caller in the email area or a netmail area since the call began shows
prompt 462 (`|&1` from, `|&2` how many).  Put `|AU<sound>|` in it for a
sound (Shadowscope: `|AUyouGotmail|`).

## Long Internet addresses

The send question takes addresses up to 50 characters (as does the To question in the email area). A message's To field holds 35, so a longer address is also kept whole in a `TO-ADDR` kludge, which pbxmail sends to (the To field shows the first 35 characters).

## Sysop mail monitor (`mailbox monitor`)

Menu data `mailbox monitor` opens the same list but with **every user's** mail
(the email area, every netmail area, and private messages everywhere), newest
first, each line as `from > to`.  Sysop only (level 255 or the config Sysop
name); anyone else gets "Sysop only."  Read any message with Enter; writing,
forwarding and the attachment key are off here.  Put it on the SYSOP menu.

## Monitoring notice

On entering the Mailbox (once per call) PB-X shows the theme screen `MAILMON`
if there is one, otherwise prompt 821 (MAILMON_NOTICE), then a pause.  Use it
to tell callers their mail is monitored.  A theme's own `MAILMON.ANS` /
`.ASC` / `.C40` overrides the prompt.
