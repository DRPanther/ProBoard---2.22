# PB-X's own language prompts (495 and up)

Every line PB-X shows is a language prompt: change it for one theme in
`LANG\<theme>\<theme>.TXT` or pbxcfg's language editor.  A theme that doesn't
have a number uses the built-in text (`src/pb2/pbx_newprompts.hpp`).
Prompts 0-399 are ProBoard's; 400-469 are in MSGCENTER.md.

`|&1` `|&2` ... are the values.  Before one, `|$R##` pads it on the right,
`|$L##` on the left, `|$C##` centres it; in PB-X's lists a longer value is cut
to that width.  So columns, colours, order and widths of the lists are all in
the prompt.

## Pop-up boxes: BOX1 (627), BOX2 (628), BOX3 (629)
The number is the style in `|#V#1#...`, `|#Y#1#...`, `|#B#1#...`, `|#X#1#...`
and in MSG_EDITOR.INI.  The same settings as Mystic's theme.ini `[Box1]`; a
colour is foreground + background * 16:

    Frame=6 Edge=127,120,127,120 Shadow=8 Header=31 Text=113 Low=113,127 High=30,31

| | Mystic | |
|---|---|---|
| Frame | Frame | 1 single, 2 double, 3 and 4 mixed, 5 and 6 blocks, 7 none, 8 `.-.` |
| Edge | Attr1, Attr2, Attr3, Attr4 | top and left; right and bottom; bottom left corner; top right corner |
| Shadow | Shadow / ShadowAttr | 0 = no shadow, else its colour |
| Header, Text | HeaderAttr, TextAttr | |
| Low | BarLow, BarLowKey | items |
| High | BarHigh, BarHighKey | the item under the bar |

## The typing box: INPUT_COLOR (559)
Empty = the prompt colour in pbxcfg.  Else colour codes, for example
`|04|16` (red on black) or `|15|19` (white on cyan).

## Not prompts
The local screen's status lines and sysop help (F-keys), the version
screen, month names, and what add-ons print (they have their own settings).

| No. | Name | Keys | |
|---|---|---|---|
| 495 | BL_HEAD |  | function 89 (Mystic 260) |
| 496 | BL_LINE |  | 261: &1 name &2 type &3 phone or address &4 software |
| 497 | BL_FOOT |  | 262 |
| 498 | BL_EXT_HEAD |  | 264 |
| 499 | BL_EXT_INFO |  | 265 |
| 500 | BL_EXT_ASK | DVQ | 267 |
| 501 | BL_SEARCH |  | 292 |
| 502 | BL_ASK_NAME |  | 284 |
| 503 | BL_ASK_TYPE | DTB | 361 |
| 504 | BL_ASK_PHONE |  | 283 |
| 505 | BL_ASK_TELNET |  | 330 |
| 506 | BL_ASK_BAUD |  | 287 |
| 507 | BL_ASK_SYSOP |  | 286 |
| 508 | BL_ASK_LOCATION |  | 285 |
| 509 | BL_ASK_SOFTWARE |  | 288 |
| 510 | BL_ASK_SAVE | YN | 290 |
| 511 | BL_ASK_DELETE | YN | 294 |
| 512 | BL_ASK_VERIFY | YN | 266 |
| 513 | BL_EMPTY |  |  |
| 514 | BL_ASK_DOWNLOAD | YN | bbslist.mps |
| 515 | BL_TYPES |  | dial-up, telnet, both |
| 516 | FB_NO_FOLDER |  | functions 88 / 90 |
| 517 | FB_HEAD |  | without a theme screen: &1 folder |
| 518 | FB_GALLERY_FOOT |  | &1 number &2 of &3 search text |
| 519 | FB_TEXT_FOOT |  |  |
| 520 | FB_VIEW_HEAD |  | the viewer without a theme screen: &1 title |
| 521 | FB_VIEW_FOOT |  | &1 percent |
| 522 | FB_VIEW_HELP |  |  |
| 523 | FB_GALLERY_HELP |  |  |
| 524 | FB_TEXT_HELP |  |  |
| 525 | FB_PLAIN_LINE |  | callers without ANSI: &1 number &2 name &3 <DIR> |
| 526 | FB_PLAIN_ASK |  |  |
| 527 | GF_ASK_TITLE |  | function 90, sysop U |
| 528 | GF_ASK_AUTHOR |  |  |
| 529 | BL_ALREADY |  |  |
| 530 | BL_NOT_YOURS |  |  |
| 531 | GF_ASK_NAME |  | function 90, sysop C |
| 532 | GF_ASK_DELETE | YN | sysop K |
| 533 | ITEM_NOT_AVAILABLE |  | function 91 |
| 534 | ASK_INVISIBLE | YN | PBX.INI [Login] InvisibleLevel |
| 535 | INVISIBLE_STATUS |  | who's online, sysop only |
| 536 | INVISIBLE_CALLS |  | last callers, sysop only |
| 537 | INVISIBLE_LINE |  | &1 name &2 in &3 out &4 node |
| 538 | USERLIST_ROW |  | &1 name &2 city &3 last date &4 time &5 calls &6 level name |
| 539 | ONLINE_ROW |  | who's online: &1 node &2 name &3 city, then the status (USER_ONLINE_STATUS_...) |
| 540 | ONLINE_ROW_FREE |  | &1 node, then USER_ONLINE_NO_USER_ONLINE |
| 541 | TOPS_HEAD |  | top lists: &1 title &2 unit |
| 542 | TOPS_ROW |  | &1 place &2 name &3 number |
| 543 | TOPS_FOOT |  |  |
| 544 | TOPS_TIME |  | top online: &1 hours &2 minutes |
| 545 | ARC_HEAD |  | archive viewer: &1 file &2 area &3-&7 the five headings (prompts ARCHIVE_HEADER_...) |
| 546 | ARC_ROW |  | &1 name &2 date &3 time &4 size &5 packed size |
| 547 | ARC_FOOT |  |  |
| 548 | MSGAREA_ITEM |  | message area list: &1 number &2 new mail mark or space &3 name (already as wide as the column) |
| 549 | NEWMAIL_MARK |  |  |
| 550 | FILEAREA_ITEM |  | file area list: &1 number &2 name (as wide as the column) |
| 551 | GROUP_ITEM |  | message and file group lists: &1 number &2 name |
| 552 | COMBINED_ITEM |  | areas to combine / check for mail: &1 number &2 mark or space &3 name |
| 553 | COMBINED_MARK |  |  |
| 554 | MSGPROMPT_NEXTCHAIN |  | end of the reader option line: + (a next message in the chain) ... |
| 555 | MSGPROMPT_BOTHCHAIN |  | ... and - as well |
| 556 | MSGPROMPT_ENDCHAIN |  | ... or no - |
| 557 | MSGPROMPT_PREVCHAIN |  | only - |
| 558 | MSGPROMPT_END |  | &1 the key Enter stands for |
| 559 | INPUT_COLOR |  | the typing box: empty = the prompt colour of pbxcfg, else colour codes, e.g. \|15\|17 (white on blue) |
| 560 | SYSOP_ONLY |  |  |
| 561 | DRAW_NO_ANSI |  |  |
| 562 | DRAW_FAILED |  |  |
| 563 | NET_CONNECTING |  | &1 BBS, BBSLink, DoorParty |
| 564 | NET_FAILED |  |  |
| 565 | NET_REFUSED |  |  |
| 566 | NET_NOT_SET_UP |  |  |
| 567 | NET_CLOSED |  |  |
| 568 | JS_NOT_FOUND |  |  |
| 569 | ASK_SWITCH_THEME | YN |  |
| 570 | NO_FILES_TAGGED |  |  |
| 571 | SCRIPT_NOT_FOUND |  |  |
| 572 | CHAT_REQUEST |  | on the sysop screen |
| 573 | AREA_NONE |  | no message / file area picked |
| 574 | AREA_PERSONAL |  |  |
| 575 | AREA_GLOBAL |  |  |
| 576 | POPUP_YES |  | yes / no pop-ups |
| 577 | POPUP_NO |  |  |
| 578 | POPUP_YESNO |  | key-text, as in Mystic lists |
| 579 | POPUP_CONFIRM |  |  |
| 580 | MC_READ_HEAD |  | reader without the theme screen ANSIMRD |
| 581 | MC_EDIT_HEAD |  | editor without the theme screen MSG_EDITOR |
| 582 | MC_DRAFTS_TITLE |  |  |
| 583 | MC_DRAFT_TITLE |  |  |
| 584 | MC_DRAFT_MENU |  |  |
| 585 | MC_TAGLINE_FIND |  |  |
| 586 | MC_TAGMODE_TITLE |  |  |
| 587 | MC_TAGMODE_MENU |  |  |
| 588 | UE_SCREEN |  | the sysop user editor: &2 &3 = the next two |
| 589 | UE_DELETED |  |  |
| 590 | UE_NOKILL |  |  |
| 591 | UE_ASK | S+-FLVQDN | keys in this order: search next previous first last level quit delete nokill |
| 592 | UE_ASK_LEVEL |  |  |
| 593 | UE_ASK_SEARCH |  |  |
| 594 | UE_SEARCHING |  |  |
| 595 | SEC_FROM |  | failed-password messages |
| 596 | SEC_SUBJECT |  |  |
| 597 | SEC_TO_USER |  |  |
| 598 | SEC_TO_SYSOP |  |  |
| 599 | FWD_HEADER |  | forwarded messages: &1 to &2 date &3 time &4 user |
| 600 | QUOTE_HEADER |  | replies in echo areas: &1 date &2 time &3 from &4 to |
| 601 | EXPORT_HEADER |  | exported messages: &3 flags &7 = EXPORT_RECEIVED |
| 602 | EXPORT_RECEIVED |  |  |
| 603 | EV_SUBJECT |  | the validation e-mail |
| 604 | EV_BODY |  |  |
| 605 | XTRN_NONE |  | JavaScript door list |
| 606 | XTRN_ASK |  |  |
| 607 | READ_QUOTE_COLOR |  | classic reader: quoted lines |
| 608 | READ_TEXT_COLOR |  | classic reader: other lines |
| 609 | PF_LINE |  | personal files found: &1 file &2 date (then PERSONAL_FILE_FROM) |
| 610 | MAILCHK_AREA |  | mail check: &1 area |
| 611 | ED_RULER |  | line editor |
| 612 | ED_LINE |  | line editor: &1 line number |
| 613 | ED_SHOW |  | line editor list: &1 line number &2 text |
| 614 | NODELIST_ROW |  | nodelist: &1 type &2 number &3 name &4 city &5 cost |
| 615 | PROTOCOL_ROW |  | protocol menu: &1 key &2 name |
| 616 | PROTOCOL_BACK |  | before NO_DEFAULT_PROTOCOL / PROTOCOL_MENU_GOBACK |
| 617 | RAWDIR_ROW |  | directory list: &1 file &2 size &3 date &4 time |
| 618 | MSG_NUMBER |  | after a message is saved |
| 619 | LANGUAGE_ROW |  | language list: &1 number &2 name |
| 620 | TAGGED_ROW |  | tagged files: &1 number &2 file &3 area |
| 621 | DATEFORMAT_ROW |  | &1 number &2 format |
| 622 | USERSEARCH_ROW |  | users found: &1 name &2 city &3 country |
| 623 | AREA_PROGRESS |  | area being searched: &1 number &2 name |
| 624 | MB_HEAD |  | mailbox without a theme screen: &1 folder &2 messages &3 new &4 e-mail address |
| 625 | MC_INDEX_HEAD |  | message index without a theme screen: &1 area |
| 626 | MC_AREA_ROW |  | areas to copy / move to: &1 number &2 name |
| 627 | BOX1 |  | pop-up boxes, style 1 (the number in \|#V#1# \|#Y#1# ...): docs/PROMPTS.md |
| 628 | BOX2 |  | style 2 |
| 629 | BOX3 |  | style 3 and up |
| 630 | QUOTE_LINE |  | above the quote window without a theme screen |
| 631 | MRC_TOP | chat without a Mystic theme, first line: &1 room &2 topic &3 banner |
| 632 | MRC_BOTTOM | second last line: &1 callers here &2 delay &3 times named &4 time &5 boards &6 rooms &7 activity &8 MRC_UP or MRC_DOWN |
| 633 | MRC_INPUT | in front of what the caller types: &1 how many characters |
| 634 | MRC_UP | hub connected (in MRC_BOTTOM) |
| 635 | MRC_DOWN | hub not connected |
| 636 | MRC_SCROLLED | in place of the banner while scrolled back |
| 637 | MRC_STAMP | time in front of a line |
| 638 | MRC_STAMP_ME | the same, when the caller is named |
| 639 | MRC_OFF | MRC off or pbxd not running |
| 640 | MRC_NEEDANSI | no ANSI |
| 641 | MRC_WELCOME | first line: &1 name &2 room |
| 642 | MRC_CONNECTING | hub not there yet |
| 643 | MRC_HUBDOWN | hub lost |
| 644 | MRC_LOST | pbxd gone |
| 645 | MRC_ENTERS | sent to the others: &1 name |
| 646 | MRC_LEAVES | sent to the others |
| 647 | MRC_JOINSROOM | sent to the new room |
| 648 | MRC_LEAVESROOM | sent to the old room |
| 649 | MRC_NOWIN | after /join |
| 650 | MRC_BADROOM | /join |
| 651 | MRC_LONGTOPIC | /topic |
| 652 | MRC_USAGE_MSG | /t without a name |
| 653 | MRC_USAGE_CTCP | /ctcp |
| 654 | MRC_DIRECT_TO | a direct message sent: &1 to &2 text |
| 655 | MRC_WHO | /who |
| 656 | MRC_TWITS | /twit add, del, clear |
| 657 | MRC_SHIELD | /b with /set shield on |
| 658 | MRC_CTCP | answer to /ctcp |
| 659 | MRC_NEWNICK | name changed by the hub |
| 660 | MRC_TERMINATED | hub ended it |
| 661 | MRC_COLOR | left / right arrow |
| 662 | MRC_NOTHEME | /theme |
| 663 | MRC_SETTINGS | /set |
| 664 | MRC_HELP | /? |
| 665 | MSP_RECEIVED | instant message from another BBS: &1 name &2 board and address &3 text |
| 666 | MSP_OFF | [MSP] off |
| 667 | MSP_HEAD | function 93, above the list |
| 668 | MSP_ROW | one board: &1 number &2 name &3 address |
| 669 | MSP_ASK | under the list |
| 670 | MSP_ASK_ANY | the same with AnyHost = Yes |
| 671 | MSP_ASKING | while the list is fetched |
| 672 | MSP_NOLIST | no answer on port 11 |
| 673 | MSP_ASK_WHO | name there |
| 674 | MSP_ASK_TEXT | text |
| 675 | MSP_SENT | delivered |
| 676 | MSP_REFUSED | &2 = the other board's reason |
| 677 | MSP_FAILED | no connection |
| 678 | LOGIN_TRIES | after the 2nd wrong password: &1 tries left &2 LOGIN_TRY / LOGIN_TRYS |
| 679 | LOGIN_TRY | in LOGIN_TRIES, one left |
| 680 | LOGIN_TRYS | in LOGIN_TRIES, more left |
| 681 | LOGIN_RESET_ASK | Yes/No question after the 2nd wrong password, callers with a verified address |
| 682 | LOGIN_LOCKED | account locked, now or earlier; the call ends |
| 683 | RESET_SENT | &1 = the address, mostly hidden |
| 684 | RESET_ASK_CODE | 3 tries |
| 685 | RESET_ASK_NEW | &1 = shortest length |
| 686 | RESET_ASK_AGAIN | second time |
| 687 | RESET_DIFFERENT | asks again |
| 688 | RESET_OK | done |
| 689 | RESET_FAILED | code wrong, stopped or mail not sent |
| 690 | RESET_SUBJECT | subject of the email |
| 691 | RESET_BODY | the email: &1 name &2 board &3 code |
| 692 | LOCK_TO_SYSOP | message to the sysop: &1 name &2 tries |
| 693 | LOGOUT_ALERT | to everybody on when somebody leaves ([Login] LogoutAlert): &1 name &2 node, as function 83 |
| 694 | NEWUSER_ASK_EMAIL | new users, when pbxcfg asks for it |
| 695 | UL_VIRUS | upload: ClamAV found something: &1 file &2 virus |
| 696 | UL_NOSCAN | [Uploads] WithoutScanner = Reject |
| 697 | UL_DIZ_HEAD | above the description found in the archive: &1 file |
| 698 | UL_DIZ_LINE | one line of it |
| 699 | UL_DIZ_ASK | Yes/No question (Yes is the default) |
| 700 | UL_ASK_TAGS | after the description |
| 701 | FS_TAGS_HEAD | file search with only # typed |
| 702 | FS_TAG | one tag: &1 tag &2 number of files |
| 703 | FS_NO_TAGS | the same, none |
| 704 | FS_ASK_TAG | under the tags |
| 705 | FS_HINT | above the keyword question |
| 706 | DATE_MONTHS | month names, short (3 letters fit best), with commas |
| 707 | DATE_MONTHS_LONG | month names in full |
| 708 | DATE_DAYS | day names, 3 letters, Monday first |
| 709 | DATE_DAYS_2 | day names, 2 letters |
| 710 | DATE_DAYS_LONG | day names in full |
| 711 | SCR_LOGIN | local screen, bottom line at the login |
| 712 | SCR_USER | local status line 1, left: name, level |
| 713 | SCR_TIME | local status line 1, right: speed, minutes on, minutes left |
| 714 | SCR_HANDLE | local status line 2, left |
| 715 | SCR_FLAGS | local status line 2, right |
| 716 | SCR_CITY | local status line 3, left |
| 717 | SCR_PHONES | local status line 3, right |
| 718 | SCR_TOTALS | local status line 4 |
| 719 | SCR_COMMENT | local status line 5: the comment |
| 720 | SCR_SYSTEM | local status line 6 |
| 721 | SCR_CHAT | local status line 7: why the caller wants to chat |
| 722 | SCR_LASTCALLER | local status line 8, left |
| 723 | SCR_LASTTIME | local status line 8, right: date, from, to |
| 724 | SCR_TODAY | local status line 9 |
| 725 | SCR_KEYS_1 | local key help (F1), line 1 |
| 726 | SCR_KEYS_2 | local key help, line 2 |
| 727 | SCR_KEYS_3 | local key help, line 3 |
| 728 | SCR_KEYS_4 | local key help, line 4 |
| 729 | SCR_KEYS_5 | local key help, line 5 |
| 730 | MATRIX_ASK_PASSWORD | matrix login: asked by function 97 |
| 731 | MATRIX_WRONG | matrix login: wrong password |
| 732 | MATRIX_SHOW_PASSWORD | matrix login, function 96: \|&1 = the matrix password |
| 733 | MATRIX_NOT_YET | matrix login, function 96: level or flags too low |
| 734 | MATRIX_NOT_FOUND | matrix login, function 96 |
| 735 | MATRIX_NAME_TAKEN | matrix login, function 95 |
| 736 | MATRIX_APPLIED | matrix login, function 95: \|&1 = the new user |
| 737 | SETTING_NAMES | function 94: the settings' names, commas between them, same number and order |
| 738 | SETTING_ONOFF | function 94: On and Off, a comma between them |
| 739 | SETTING_CHANGED | function 94: \|&1 = the setting, \|&2 = On or Off |
| 740 | SIG_NONE | function 94 autosig view |
| 741 | SIG_VIEW | function 94 autosig view: \|&1 = On or Off |
| 742 | SIG_SUBJECT | function 94 autosig edit: the subject the editor shows |
| 743 | QUOTE_NUM_LINE | quoting without the window: \|&1 = line number, \|&2 = the line |
| 744 | QUOTE_NUM_FROM | quoting without the window |
| 745 | QUOTE_NUM_TO | quoting without the window: \|&1 = the last line |
| 746 | SETREAD_ASK | function 82 setread |
| 747 | SETREAD_BAD | function 82 setread |
| 748 | SETREAD_DONE | function 82 setread: \|&1 = number of areas |
| 749 | FL_HEAD | lightbar file list without the FILELIST screen, top line: \|&1 = area, \|&2 = files |
| 750 | FL_LINE | lightbar file list: \|&1 tag mark \|&2 name \|&3 size \|&4 date \|&5 description |
| 751 | FL_LINE_BAR | lightbar file list: the bar |
| 752 | FL_FOOT | lightbar file list without the FILELIST screen, bottom line |
| 753 | FL_KEYS | lightbar file list: keys for download, view, edit tags, quit, in this order |
| 754 | FL_TAG_MARK | lightbar file list: the mark of a tagged file |
| 755 | FL_EMPTY | lightbar file list |
| 756 | CHAT_ME | full screen node chat: the bar over your own half, \|&1 = your name |
| 757 | CHAT_OTHER | full screen node chat: the bar over the other half, \|&1 = the other's name |
| 758 | USER_UNAVAILABLE | node message or chat to a caller who is not available |
| 759 | QWK_SCAN | function 98 download: \|&1 = area, \|&2 = new messages in the packet |
| 760 | QWK_NOTHING | function 98 download |
| 761 | QWK_READY | function 98 download |
| 762 | QWK_SET_READ | function 98 download: Yes / No |
| 763 | QWK_NO_REP | function 98 upload: \|&1 = the board's packet name |
| 764 | QWK_POSTED | function 98 upload |
| 765 | MATRIX_ASK_NAME | matrix login, functions 95 and 96 |
| 766 | MATRIX_ASK_USER_PASSWORD | matrix login, function 96 |
| 767 | RSS_FEEDS_HEAD | news reader (function 99): over the list of feeds (no RSSFEEDS screen). |&1 = how many |
| 768 | RSS_FEED | a feed: |&1 * = something new, |&2 name (filled to the width), |&3 items, |&4 date of the newest |
| 769 | RSS_FEED_BAR | the same, the chosen one |
| 770 | RSS_ITEMS_HEAD | over a feed's items (no RSSITEMS screen): |&1 feed, |&2 how many, |&3 when they were fetched |
| 771 | RSS_ITEM | an item: |&1 * = new for this caller, |&2 date, |&3 title (filled to the width) |
| 772 | RSS_ITEM_BAR | the same, the chosen one |
| 773 | RSS_LIST_FOOT | bottom line of both lists |
| 774 | RSS_READ_HEAD | over an item (no RSSREAD screen): |&1 title, |&2 feed, |&3 date, |&4 number, |&5 of |
| 775 | RSS_READ_FOOT | bottom line of the item |
| 776 | RSS_ASK_NUMBER | the lists without a lightbar |
| 777 | RSS_EMPTY | nothing fetched yet, or no such feed (|&1) |
| 778 | NEEDS_80_COLUMNS | a door that needs 80 columns, chosen by a Commodore (PETSCII) caller with 40 (docs/PETSCII.md). |&1 = the 80 column PETSCII port |
| 779 | AI_HEAD | function 100: over a chat: \|&1 = its name |
| 780 | AI_HELP | function 100: under it, and after /help |
| 781 | AI_YOU | function 100: before the caller's message: \|&1 = the caller |
| 782 | AI_THEM | function 100: before an answer: \|&1 = the chat's name |
| 783 | AI_WAIT | function 100: while waiting: \|&1 = a turning line, \|&2 = seconds |
| 784 | AI_LEVEL | function 100: level too low: \|&1 = the chat, \|&2 = the level |
| 785 | AI_OFF | function 100: not in PBX.INI, or off |
| 786 | AI_FAILED | function 100: \|&1 = why |
| 787 | AI_STOPPED | function 100: after Esc |
| 788 | AI_NO_BRIDGE | function 100: Claude: the bridge gives no sign of life |
| 789 | AI_EARLIER | function 100: Claude: an answer that came after Esc |
| 790 | AI_NEW | function 100: after /new |
| 791 | AI_LIMIT | function 100: MaxMessages reached |
| 792 | UL_HELD | an upload that waits for approval: \|&1 = the file |
| 793 | APP_LEVEL | function 101: level too low |
| 794 | APP_COUNT | function 101 with `check`: \|&1 = how many (nothing is shown when there are none) |
| 795 | APP_NONE | function 101: nothing (left) to do |
| 796 | APP_FILE | function 101: \|&1 number, \|&2 of how many, \|&3 file, \|&4 KB, \|&5 caller, \|&6 date, \|&7 area |
| 797 | APP_FAILED | function 101: under it when a scanner refused the file: \|&1 = why |
| 798 | APP_KEYS | function 101: keys, in this order: approve, delete, other area, new description, what is in it, download, next, previous, quit |
| 799 | APP_ASK_FAILED | function 101 |
| 800 | APP_ASK_DELETE | function 101: \|&1 = the file |
| 801 | APP_ASK_AREA | function 101 |
| 802 | APP_NO_AREA | function 101 |
| 803 | APP_ASK_DESC | function 101: asked for each line |
| 804 | APP_THERE | function 101: \|&1 = the file, \|&2 = the folder |
| 805 | APP_CANT | function 101: the same |
| 806 | APP_GONE | function 101: \|&1 = the file |
| 807 | APP_NO_VIEW | function 101 |
| 808 | NS_KEYS | under a node message (472) from a caller: keys, in this order: reply, chat. Enter always goes on |
| 809 | MA_HEAD | the message areas with numbers (`areas list`): over the list; a theme's screen SA_HEAD goes first |
| 810 | MA_ROW | one area: \|&1 number, \|&2 name, \|&3 the mark for new mail |
| 812 | ASK_YES_BAR | Yes/No questions as a lightbar: the text while Yes is picked (Mystic's 316). Both 812 and 813 empty (the default): prompts 010 / 011. Both have to be the same width; `\|ANname\|` in it makes it move |
| 813 | ASK_NO_BAR | the same while No is picked (Mystic's 317) |
| 811 | MA_ASK | under the list; a theme's screen SA_ASK goes first |
| 814 | AV_HEAD | menu function 34 (view an archive): over the file areas |
| 815 | AV_AREA | a file area: \|&1 number, \|&2 name |
| 816 | AV_AREA_BAR | the same under the bar |
| 817 | AV_AREAS_FOOT | under the areas; \|&1 what the caller typed to find one |
| 818 | AV_FILES_FOOT | under the files of an area |
| 819 | AV_ASK_AREA | the question for callers without ANSI |
| 820 | AV_FIND | / in the files: what to look for |
