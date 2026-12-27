/*
 * pbx_newprompts.hpp - PB-X: language prompts added after ProBoard's 0-399
 *
 * A language file (.PBL / .TXT) made before these existed simply has fewer
 * prompts: pbx and pbxcfg fill the missing ones from this table, so every
 * theme gets them and the sysop changes them in pbxcfg's language editor or
 * LANG\<theme>\<theme>.TXT like any other prompt.
 *
 * 495-537: BBS list, gallery, text files, invisible logon; 538 and up: the
 * lists, headings and lines that were fixed in the program until 2026-12-23
 * (docs/PROMPTS.md).
 * 400-469: the Message Center (menu function 82, docs/MSGCENTER.md).  The
 * texts are Mystic-style (pipe codes, |&n fields filled by PB-X); the
 * Mystic prompt number each one replaces is in the comment.
 */
#pragma once
#include <cstring>

struct PbxNewPrompt
{
   int         num;
   const char *name;
   unsigned char color, highlight, promptcolor, flags;   /* flags: LANG_PROMPT 1, LANG_NOCOLOR 2 */
   const char *hotkeys;
   const char *text;
};

static const PbxNewPrompt pbx_new_prompts[] = {
   /* --- Message Center: read question, reader, index --- */
   { 400, "MC_READ_QUESTION",   7, 15, 15, 1, "FNBYSQ", "|CR|09Read messages: |15F|07orward, |15N|07ew, |15B|07y you, |15Y|07ours, |15S|07earch, |15Q|07uit? " },   /* 112 */
   { 401, "MC_BEGIN_READING",   7, 15, 15, 1, "",       "|CR|09Begin reading at |07(|151|07-|15|&1|07): " },          /* 338 */
   { 402, "MC_NOTHING_FOUND",   7, 15,  0, 0, "",       "|CR|12No messages found.|CR" },                           /* 113 */
   { 403, "MC_EMPTY_AREA",      7, 15,  0, 0, "",       "|CR|12There are no messages in this area.|CR" },          /* 114 */
   { 404, "MC_READER_PROMPT",   7, 15, 15, 1, "",       "|09[|15|&1 |07of |15|&2|09] |07Reading Messages |08(|15?|08/|07Help|08)|07: " },  /* 116 */
   { 405, "MC_END_OF_AREA",     7, 15,  0, 0, "",       "|CR|14End of messages in this area.|CR|PA" },            /* 118 */
   { 406, "MC_ASK_TO",          7, 15, 15, 1, "",       "|CR|09To |08(|07Enter|08=|07All|08)|07: |15" },          /* 119 */
   { 407, "MC_ASK_SUBJECT",     7, 15, 15, 1, "",       "|09Subject: |15" },                                       /* 120 */
   { 408, "MC_POST_ABORTED",    7, 15,  0, 0, "",       "|CR|12Message aborted.|CR" },                             /* 109 */
   { 409, "MC_NO_POST_ACCESS",  7, 15,  0, 0, "",       "|CR|12You can't post in this area.|CR" },                 /* 105 */
   { 410, "MC_INDEX_LINE",      7, 15,  0, 2, "",       "|10|&5|07|$L05|&1  |03|$R30|&2 |11|$R18|&3 |09|$R17|&4" },   /* 401: &1 number &2 subject &3 from &4 to &5 new mark */
   { 411, "MC_INDEX_LINE_BAR",  7, 15,  0, 2, "",       "|16|10|&5|15|17|$L05|&1  |$R30|&2 |$R18|&3 |$R17|&4|16" },  /* 400 */
   { 412, "MC_NEW_MARK",        7, 15,  0, 2, "",       "*" },
   { 413, "MC_JUMP_TO",         7, 15, 15, 1, "",       "|CR|09Jump to message |07(|151|07-|15|&1|07): " },    /* 403 */
   { 414, "MC_DELETE_ASK",      7, 15, 15, 1, "YN",     "|CR|09Delete this message? " },                         /* 402 */
   { 415, "MC_NEWSCAN_ON",      7, 15,  0, 0, "",       "|CR|15|&1 |07is now in your new message scan.|CR" },  /* Mystic 405 ("will be scanned") */
   { 416, "MC_NEWSCAN_OFF",     7, 15,  0, 0, "",       "|CR|15|&1 |07is no longer in your new message scan.|CR" },  /* Mystic 404 ("will NOT be scanned") */
   { 417, "MC_IGNORE_NEWSCAN",  7, 15, 15, 1, "YN",     "|CR|09Remove |15|&1 |09from your new message scan? " },  /* 495 */
   { 418, "MC_FORWARD_AREA",    7, 15, 15, 1, "",       "|CR|09Forward to which area |08(|15?|08=|07list|08)|07: " },  /* 492 */
   { 419, "MC_MOVE_AREA",       7, 15, 15, 1, "",       "|CR|09Move to which area |08(|15?|08=|07list|08)|07: " },     /* 282 */
   { 420, "MC_EXPORT_FILE",     7, 15, 15, 1, "",       "|CR|09Export to file: " },                               /* 415 */
   { 421, "MC_EXPORTED",        7, 15,  0, 0, "",       "|CR|07Message exported to |15|&1|07.|CR" },             /* 327 */
   { 422, "MC_NO_THREAD_BACK",  7, 15,  0, 0, "",       "|CR|12No earlier message in this thread.|CR" },          /* 128 */
   { 423, "MC_NO_THREAD_FWD",   7, 15,  0, 0, "",       "|CR|12No more replies.|CR" },                            /* 199 */
   { 424, "MC_SEARCH_FOR",      7, 15, 15, 1, "",       "|CR|09Search for: |15" },                                /* 310 / 396 */
   { 425, "MC_SCANNING_AREA",   7, 15,  0, 0, "",       "|CR|07Scanning |15|&1|07...|CR" },
   { 426, "MC_MANDATORY",       7, 15,  0, 0, "",       "|CR|14You must read the new messages in |15|&1|14.|CR|PA" },   /* 302 / 406 */
   { 427, "MC_QUOTE_HEADER",    7, 15,  0, 2, "",       "On |&1, |&2 said the following..." },
   { 428, "MC_STATUS_WORDS",    7, 15,  0, 2, "",       "Local,Echo,Priv,Sent,Del,Read" },                       /* 490 */
   { 429, "MC_READER_KEYS",     7, 15,  0, 2, "",       "NPAJGITHL[]+RDEFMXKQ?" },
   { 430, "MC_INDEX_KEYS",      7, 15,  0, 2, "",       "EJAGQ?" },
   { 431, "MC_COMMANDS_TITLE",  7, 15,  0, 2, "",       " Commands " },
   { 432, "MC_COMMANDS_LIST",   7, 15,  0, 2, "",       "N-Next,P-Previous,A-Again,J-Jump,G-Next area,I-Ignore rest,T-Newscan,H-Set last read,L-List,[-Thread back,]-Thread forward,+-Next reply,R-Reply,D-Delete,E-Edit,F-Forward,M-Move,X-Export,K-Kludges,Q-Quit,?-Help" },
   { 433, "MC_NO_NEW",          7, 15,  0, 0, "",       "|CR|07No new messages.|CR" },
   { 434, "MC_GROUP_LINE",      7, 15,  0, 2, "",       "|15|$L03|&1|08) |07|&2" },
   { 435, "MC_GROUP_ASK",       7, 15, 15, 1, "",       "|CR|09Group number |08(|07Enter|08=|07quit|08)|07: " },
   { 436, "MC_AREA_NO_ACCESS",  7, 15,  0, 0, "",       "|CR|12You don't have access to that area.|CR" },
   { 437, "MC_SAVED",           7, 15,  0, 0, "",       "|CR|07Message saved.|CR" },
   { 438, "MC_DELETED",         7, 15,  0, 0, "",       "|CR|07Message deleted.|CR" },
   { 439, "MC_FORWARDED_NOTE",  7, 15,  0, 2, "",       "* Forwarded from |&1 by |&2" },
   { 440, "MC_SET_LASTREAD",    7, 15,  0, 0, "",       "|CR|07Last read set to message |15|&1|07.|CR" },
   { 442, "MC_PERSONAL_ASK",    7, 15, 15, 1, "YN",     "|CR|15You have |14|&1 |15new personal message(s).  |07Read them now? " },   /* Mystic personalscan; |AU<sound>| in it plays a sound */
   /* --- Mailbox (function 82 "mailbox"): email + netmail + private messages --- */
   { 443, "MB_LINE",            7, 15,  0, 2, "",       "|11 |&1 |10|&5 |07|$R22|&2 |15|$R32|&3 |03|&4" },   /* &1 type &2 from (or to) &3 subject &4 date &5 new mark &6 number &7 area */
   { 444, "MB_LINE_BAR",        7, 15,  0, 2, "",       "|17|11 |&1 |10|&5 |15|$R22|&2 |$R32|&3 |&4|16" },
   { 445, "MB_TYPE_MARKS",      7, 15,  0, 2, "",       "E,I,N,P" },        /* BBS email, Internet email, netmail, private message */
   { 446, "MB_FOLDER_INBOX",    7, 15,  0, 2, "",       "Inbox" },
   { 447, "MB_FOLDER_SENT",     7, 15,  0, 2, "",       "Sent" },
   { 448, "MB_KEYS",            7, 15,  0, 2, "",       "WDFQ?A" },         /* write, delete, forwarding, quit, help, attachments (download); Tab: Inbox / Sent */
   { 449, "MB_EMPTY",           7, 15,  0, 0, "",       "|CR|07No mail in |15|&1|07.|CR|PA" },
   { 450, "MB_SEND_TITLE",      7, 15,  0, 2, "",       " Send " },
   { 451, "MB_SEND_LIST",       7, 15,  0, 2, "",       "L-Local email,N-Netmail,I-Internet email" },
   { 452, "MB_ASK_USER",        7, 15, 15, 1, "",       "|CR|09Send to which user: |15" },
   { 453, "MB_ASK_ADDRESS",     7, 15, 15, 1, "",       "|CR|09Internet address: |15" },
   { 454, "MB_NO_USER",         7, 15,  0, 0, "",       "|CR|12There is no user |15|&1|12 here.|CR|PA" },
   { 455, "MB_BAD_ADDRESS",     7, 15,  0, 0, "",       "|CR|12That is not an e-mail address.|CR|PA" },
   { 456, "MB_FWD_IS_ON",       7, 15, 15, 1, "YN",     "|CR|07Your mail is forwarded to |15|&1|07.  Turn forwarding off? " },
   { 457, "MB_FWD_ASK",         7, 15, 15, 1, "",       "|CR|09Forward your mail to (e-mail address, Enter = no): |15" },
   { 458, "MB_FWD_ON",          7, 15,  0, 0, "",       "|CR|07New mail will be forwarded to |15|&1|07.|CR|PA" },
   { 459, "MB_FWD_OFF",         7, 15,  0, 0, "",       "|CR|07Forwarding is off.|CR|PA" },
   { 460, "MB_NO_EMAIL",        7, 15,  0, 0, "",       "|CR|12You don't have an e-mail address on this BBS.|CR|PA" },
   { 461, "MB_ATTACH_ASK",      7, 15, 15, 1, "YN",     "|CR|09Attach a file to this mail? " },
   { 462, "MB_YOU_GOT_MAIL",    7, 15,  0, 0, "",       "|CR|14You've got mail from |15|&1|14!  |07(|&2 new)|CR|PA" },   /* during the call, at the next menu; |AU<sound>| plays a sound */
   { 463, "MC_NO_PERSONAL",     7, 15,  0, 0, "",       "|CR|13There are no new messages.|CR|CR|PA" },   /* function 82 personal found nothing (Mystic personalscan) */
   { 464, "MC_DRAFTS_ASK",      7, 15, 15, 1, "YN",     "|CR|14You have |15|&1|14 saved draft message(s).  |07Review them now? " },   /* Mystic 532-537: 82 drafts /SCAN */
   { 465, "MC_NO_DRAFTS",       7, 15,  0, 0, "",       "|CR|07You have no saved draft messages.|CR|PA" },
   { 466, "MC_DRAFT_SAVED",     7, 15,  0, 0, "",       "|CR|07Your message was saved as a draft.|CR|PA" },
   { 467, "MC_UPLOAD_NONE",     7, 15,  0, 0, "",       "|CR|12No file was received.|CR|PA" },   /* editor: Upload content */
   { 468, "NS_ASK_NODE",        7, 15, 15, 1, "",       "|09Send a message to which node |08(|150|08=|07everybody|08)|07: " },   /* function 83 (Mystic NS) */
   { 469, "NS_ASK_TEXT",        7, 15, 15, 1, "",       "|CR|09Message|08: |07" },
   { 470, "NS_SENT",            7, 15,  0, 0, "",       "|CR|CR|07Message sent.|CR|PA" },
   { 471, "NS_NO_NODE",         7, 15,  0, 0, "",       "|CR|CR|12Nobody is on node |15|&1|12.|CR|PA" },
   { 472, "NS_RECEIVED",        7, 15,  0, 0, "",       "|CR|CR|14Message from |15|&1|14 (node |15|&2|14):|CR|07|&3|CR|PA" },   /* &1 name, &2 node, &3 text */
   { 473, "NS_SYSTEM",          7, 15,  0, 0, "",       "|CR|CR|14System message:|CR|07|&3|CR|PA" },
   { 474, "EV_SENDING",         7, 15,  0, 0, "",       "|CR|14Sending validation code to |15|&1 |14... |XX" },   /* function 84 (Mystic -V): Mystic 547 */
   { 475, "EV_SENT",            7, 15,  0, 0, "",       "Sent|CR" },                                              /* 548 */
   { 476, "EV_SEND_FAILED",     7, 15,  0, 0, "",       "|12Unable to send|CR|CR|PA" },                          /* 549 */
   { 477, "EV_ASK_CODE",        7, 15, 15, 1, "",       "|CR|09Enter e-mail validation code: |11" },             /* 550 */
   { 478, "EV_OK",              7, 15,  0, 0, "",       "|CR|14Your e-mail address has been verified!|CR|CR|PA" },   /* 551 */
   { 479, "EV_FAILED",          7, 15,  0, 0, "",       "|CR|12E-mail validation failed.|CR|CR|PA" },            /* 552 */
   { 480, "EV_ASK_EMAIL",       7, 15, 15, 1, "",       "|CR|09Your e-mail address: |11" },
   { 481, "EV_ALREADY",         7, 15,  0, 0, "",       "|CR|07Your e-mail address |15|&1|07 is already verified.|CR|CR|PA" },
   { 482, "TFA_ASK_CODE",        7, 15, 15, 1, "",        "|CR|09Authenticator code: |11" },
   { 483, "TFA_WRONG",           7, 15,  0, 0, "",        "|CR|12That code isn't right.|CR" },
   { 484, "TFA_SETUP",           7, 15,  0, 0, "",        "|15Two-factor login|07: add this account to your authenticator app (Google Authenticator, Authy, ...):|CR|07scan the code below, or type the key |15|&1|07 (account |15|&3|07 at |15|&2|07).|CR" },
   { 485, "TFA_NOT_ON",          7, 15,  0, 0, "",        "|CR|12Two-factor login was not turned on.|CR|CR|PA" },
   { 486, "TFA_ON",              7, 15,  0, 0, "",        "|CR|14Two-factor login is on.  You'll be asked for a code each time you log in.|CR|CR|PA" },
   { 487, "TFA_DISABLED",        7, 15,  0, 0, "",        "|CR|07Two-factor login isn't used on this BBS.|CR|CR|PA" },
   { 488, "TFA_IS_REQUIRED",     7, 15,  0, 0, "",        "|CR|07Two-factor login is required for your account; it can't be turned off.|CR|CR|PA" },
   { 489, "TFA_ASK_OFF",         7, 15, 15, 1, "YN",      "|CR|09Turn two-factor login off? " },
   { 490, "TFA_OFF",             7, 15,  0, 0, "",        "|CR|07Two-factor login is off.|CR|CR|PA" },
   { 491, "TFA_MUST_SETUP",      7, 15,  0, 0, "",        "|CR|14Your account needs two-factor login.  Set it up now.|CR" },
   { 492, "FV_WHICH",            7, 15, 15, 1, "",        "|09View which file |08(|07its letter, |15Enter|08=|07none|08)|07: |15" },   /* V in a file listing */
   { 493, "FV_CANT_VIEW",        7, 15,  0, 0, "",        "|CR|12|&1 can't be viewed.|CR|PA" },
   { 494, "FV_VIEW_KEY",         7, 15,  0, 0, "",        " |08[|15V|08]|07iew " },   /* added after prompts 134 / 347 when they have no view key of their own */
   { 495, "BL_HEAD",             7, 15,  0, 0, "",        "|CL|15BBS name                 Type    Phone / address                Software|CR|08|$D79\xC4" "|CR" },   /* function 89 (Mystic 260) */
   { 496, "BL_LINE",             7, 15,  0, 0, "",        "|15|$R25|&1 |08|$R06|&2  |07|$R30|&3 |07|$R10|&4|CR" },   /* 261: &1 name &2 type &3 phone or address &4 software */
   { 497, "BL_FOOT",             7, 15,  0, 0, "",        "|08|$D79\xC4" "|CR|PA" },   /* 262 */
   { 498, "BL_EXT_HEAD",         7, 15,  0, 0, "",        "|CR|15Extended BBS listing:|CR" },   /* 264 */
   { 499, "BL_EXT_INFO",         7, 15,  0, 0, "",        "|CR|09BBS name       |08: |15|&1|CR|09BBS type       |08: |07|&2|CR|09Telnet address |08: |07|&3|CR|09Phone number   |08: |07|&9|CR|09Max baud rate  |08: |07|&7|CR|09Location       |08: |07|&5|CR|09Sysop name     |08: |07|&6|CR|09Software       |08: |07|&4|CR|09Added by       |08: |07|&8|CR|09Last verified  |08: |07|&0|CR" },   /* 265 */
   { 500, "BL_EXT_ASK",          7, 15, 15, 1, "DVQ",     "|CR|08(|15Enter|08) |07Continue, |08(|15D|08)|07elete, |08(|15V|08)|07erify, |08(|15Q|08)|07uit?" },   /* 267 */
   { 501, "BL_SEARCH",           7, 15, 15, 1, "",        "|CR|09Search for |08(|15Enter|08=|07all|08)|07:|15" },   /* 292 */
   { 502, "BL_ASK_NAME",         7, 15, 15, 1, "",        "|09BBS name        |08:|15" },   /* 284 */
   { 503, "BL_ASK_TYPE",         7, 15, 15, 1, "DTB",     "|09Reached by |08(|15D|08)|07ial-up, |08(|15T|08)|07elnet, |08(|15B|08)|07oth:|15" },   /* 361 */
   { 504, "BL_ASK_PHONE",        7, 15, 15, 1, "",        "|09Phone number    |08:|15" },   /* 283 */
   { 505, "BL_ASK_TELNET",       7, 15, 15, 1, "",        "|09Telnet address  |08:|15" },   /* 330 */
   { 506, "BL_ASK_BAUD",         7, 15, 15, 1, "",        "|09Max baud rate   |08:|15" },   /* 287 */
   { 507, "BL_ASK_SYSOP",        7, 15, 15, 1, "",        "|09Sysop name      |08:|15" },   /* 286 */
   { 508, "BL_ASK_LOCATION",     7, 15, 15, 1, "",        "|09Location        |08:|15" },   /* 285 */
   { 509, "BL_ASK_SOFTWARE",     7, 15, 15, 1, "",        "|09BBS software    |08:|15" },   /* 288 */
   { 510, "BL_ASK_SAVE",         7, 15, 15, 1, "YN",      "|CR|09Save this entry to the BBS list?" },   /* 290 */
   { 511, "BL_ASK_DELETE",       7, 15, 15, 1, "YN",      "|CR|09Delete this BBS from the list?" },   /* 294 */
   { 512, "BL_ASK_VERIFY",       7, 15, 15, 1, "YN",      "|CR|09Is this BBS still online?" },   /* 266 */
   { 513, "BL_EMPTY",            7, 15,  0, 0, "",        "|CR|07No entries found in the BBS list.|CR|PA" },
   { 514, "BL_ASK_DOWNLOAD",     7, 15, 15, 1, "YN",      "|CR|09Download the BBS list?" },   /* bbslist.mps */
   { 515, "BL_TYPES",            7, 15,  0, 2, "",        "Dialup,Telnet,Both" },   /* dial-up, telnet, both */
   { 516, "FB_NO_FOLDER",        7, 15,  0, 0, "",        "|CR|12That folder isn't available right now.|CR|PA" },   /* functions 88 / 90 */
   { 517, "FB_HEAD",             7, 15,  0, 0, "",        "|15|&1|CR|08|$D79\xC4" "|CR" },   /* without a theme screen: &1 folder */
   { 518, "FB_GALLERY_FOOT",     7, 15,  0, 0, "",        "|08[|15Enter|08] |07View  |08[|15Esc|08] |07Back  |08[|15Ctrl-D|08] |07Download  |08Type to search|07: |15|$R16|&3" },   /* &1 number &2 of &3 search text */
   { 519, "FB_TEXT_FOOT",        7, 15,  0, 0, "",        "|08[|15Enter|08] |07Read  |08[|15D|08] |07Download  |08[|15?|08] |07Help  |08[|15Esc|08] |07Back   |08|&1/|&2     " },
   { 520, "FB_VIEW_HEAD",        7, 15,  0, 0, "",        "|15|&1|CR|08|$D79\xC4" },   /* the viewer without a theme screen: &1 title */
   { 521, "FB_VIEW_FOOT",        7, 15,  0, 0, "",        "|08[|15Arrows|08/|15PgUp|08/|15PgDn|08] |07Move  |08[|15Enter|08] |07Full screen  |08[|15D|08] |07Download  |08[|15Esc|08] |07Back  |15|$L03|&1%" },   /* &1 percent */
   { 522, "FB_VIEW_HELP",        7, 15,  0, 0, "",        "|15Viewer|CR|CR|07Arrows, PgUp, PgDn, Home, End   |08move|CR|07Enter                           |08full screen, as it was drawn|CR|07D                               |08download|CR|07Esc                             |08back|CR" },
   { 523, "FB_GALLERY_HELP",     7, 15,  0, 0, "",        "|15Gallery|CR|CR|07Arrows, PgUp, PgDn, Home, End   |08move|CR|07Enter                           |08open|CR|07Type letters                    |08search, Ctrl-A again, Ctrl-Y clear|CR|07Ctrl-D                          |08download|CR|07Esc                             |08back|CR" },
   { 524, "FB_TEXT_HELP",        7, 15,  0, 0, "",        "|15Text files|CR|CR|07Arrows, PgUp, PgDn, Home, End   |08move|CR|07Enter                           |08read|CR|07D                               |08download|CR|07Esc                             |08back|CR|07S, T                            |08sort by title, by author|CR|07U, E, C, K                      |08sysop: title and author, edit, new, delete|CR" },
   { 525, "FB_PLAIN_LINE",       7, 15,  0, 0, "",        "|15|$L04|&1|08) |07|&2 |08|&3|CR" },   /* callers without ANSI: &1 number &2 name &3 <DIR> */
   { 526, "FB_PLAIN_ASK",        7, 15, 15, 1, "",        "|CR|09Number |08(|15Enter|08=|07back|08)|07:|15" },
   { 527, "GF_ASK_TITLE",        7, 15, 15, 1, "",        "|CR|09Title  |08:|15" },   /* function 90, sysop U */
   { 528, "GF_ASK_AUTHOR",       7, 15, 15, 1, "",        "|09Author |08:|15" },
   { 529, "BL_ALREADY",          7, 15,  0, 0, "",        "|CR|12|&1 is already in the BBS list.|CR|PA" },
   { 530, "BL_NOT_YOURS",        7, 15,  0, 0, "",        "|CR|12Only the caller who added this BBS can delete it.|CR" },
   { 531, "GF_ASK_NAME",         7, 15, 15, 1, "",        "|CR|09Name of the new file |08(|15Enter|08=|07none|08)|07:|15" },   /* function 90, sysop C */
   { 532, "GF_ASK_DELETE",       7, 15, 15, 1, "YN",      "|CR|09Delete the file |15|&1|09?" },                                    /* sysop K */
   { 533, "ITEM_NOT_AVAILABLE",  7, 15,  0, 0, "",        "|CR|12That isn't available to you right now.|CR|PA" },   /* function 91 */
   { 534, "ASK_INVISIBLE",       7, 15, 15, 1, "YN",      "|CR|09Log on invisibly?" },                       /* PBX.INI [Login] InvisibleLevel */
   { 535, "INVISIBLE_STATUS",    7, 15,  0, 2, "",        "Invisible" },                                       /* who's online, sysop only */
   { 536, "INVISIBLE_CALLS",     7, 15,  0, 0, "",        "|CR|15Invisible calls today|CR" },                 /* last callers, sysop only */
   { 537, "INVISIBLE_LINE",      7, 15,  0, 0, "",        "|07|$R35|&1 |08node |07|&4  |15|&2|08-|15|&3|CR" },   /* &1 name &2 in &3 out &4 node */
   { 538, "USERLIST_ROW",        7, 15,  0, 0, "",         "|14|$R30|&1 |11|$R18|&2  |10|&3, |&4 |11|$L05|&5 |15|&6|CR" },   /* &1 name &2 city &3 last date &4 time &5 calls &6 level name */
   { 539, "ONLINE_ROW",          7, 15,  0, 0, "",         "|12|$L05|&1    |11|$R35|&2   |14|$R15|&3  |15" },   /* who's online: &1 node &2 name &3 city, then the status (USER_ONLINE_STATUS_...) */
   { 540, "ONLINE_ROW_FREE",     7, 15,  0, 0, "",         "|12|$L05|&1    " },   /* &1 node, then USER_ONLINE_NO_USER_ONLINE */
   { 541, "TOPS_HEAD",           7, 15,  0, 0, "",         "|CR|CL|15\xD6|$D05\xC4\xD2|$D27\xC4\xD2|$D09\xC4\xB7|CR\xBA|14 Pos |15\xBA|11 |$R26|&1|15\xBA|11 |$L07|&2 |15\xBA|CR\xC7|$D05\xC4\xD7|$D27\xC4\xD7|$D09\xC4\xB6|CR" },   /* top lists: &1 title &2 unit */
   { 542, "TOPS_ROW",            7, 15,  0, 0, "",         "|15\xBA |11|$L03|&1 |15\xBA|14 |$R25|&2 |15\xBA|13|$L08|&3 |15\xBA|CR" },   /* &1 place &2 name &3 number */
   { 543, "TOPS_FOOT",           7, 15,  0, 0, "",         "|15\xD3|$D05\xC4\xD0|$D27\xC4\xD0|$D09\xC4\xBD|CR" },
   { 544, "TOPS_TIME",           7, 15,  0, 2, "",         "|&1h |&2'" },   /* top online: &1 hours &2 minutes */
   { 545, "ARC_HEAD",            7, 15,  0, 0, "",         "|CR|CL|CR|15\xC9|$D22\xCD\xD1|$D37\xCD\xBB|CR\xBA|14 |$R20|&1 |15\xB3|14 |$R36|&2|15\xBA|CR\xCC|$D16\xCD\xCB|$D05\xCD\xCF|$D07\xCD\xCB|$D07\xCD\xCB|$D10\xCD\xCB|$D10\xCD\xB9|CR\xBA|11 |$R15|&3|15\xBA|11 |$R12|&4|15\xBA|11 |$R06|&5|15\xBA|11 |$R09|&6|15\xBA|11 |$R09|&7|15\xBA|CR\xCC|$D16\xCD\xCE|$D13\xCD\xCE|$D07\xCD\xCE|$D10\xCD\xCE|$D10\xCD\xB9|CR" },   /* archive viewer: &1 file &2 area &3-&7 the five headings (prompts ARCHIVE_HEADER_...) */
   { 546, "ARC_ROW",             7, 15,  0, 0, "",         "|15\xBA|11 |$R15|&1|15\xBA|13 |$R11|&2 |15\xBA|10 |&3 |15\xBA|14 |$L08|&4 |15\xBA|11 |$L08|&5 |15\xBA|CR" },   /* &1 name &2 date &3 time &4 size &5 packed size */
   { 547, "ARC_FOOT",            7, 15,  0, 0, "",         "|15\xC8|$D16\xCD\xCA|$D13\xCD\xCA|$D07\xCD\xCA|$D10\xCD\xCA|$D10\xCD\xBC|CR|CR" },
   { 548, "MSGAREA_ITEM",        7, 15,  0, 0, "",         "|14|$L04|&1. |15|&2 |11|&3 " },   /* message area list: &1 number &2 new mail mark or space &3 name (already as wide as the column) */
   { 549, "NEWMAIL_MARK",        7, 15,  0, 2, "",         "*" },
   { 550, "FILEAREA_ITEM",       7, 15,  0, 0, "",         "|14|$L04|&1. |11|&2 " },   /* file area list: &1 number &2 name (as wide as the column) */
   { 551, "GROUP_ITEM",          7, 15,  0, 0, "",         " |14|$L03|&1. |11|$R29|&2 " },   /* message and file group lists: &1 number &2 name */
   { 552, "COMBINED_ITEM",       7, 15,  0, 0, "",         " |14|$L03|&1. |10|&2 |11|$R30|&3 " },   /* areas to combine / check for mail: &1 number &2 mark or space &3 name */
   { 553, "COMBINED_MARK",       7, 15,  0, 2, "",         "\xFB" },
   { 554, "MSGPROMPT_NEXTCHAIN", 7, 15,  0, 0, "",         "[|14+|11" },   /* end of the reader option line: + (a next message in the chain) ... */
   { 555, "MSGPROMPT_BOTHCHAIN", 7, 15,  0, 0, "",         "/|14-|11] " },   /* ... and - as well */
   { 556, "MSGPROMPT_ENDCHAIN",  7, 15,  0, 0, "",         "] " },   /* ... or no - */
   { 557, "MSGPROMPT_PREVCHAIN", 7, 15,  0, 0, "",         "[|14-|11] " },   /* only - */
   { 558, "MSGPROMPT_END",       7, 15,  0, 0, "",         "[|14?|11]: <|15|&1|11> |15" },   /* &1 the key Enter stands for */
   { 559, "INPUT_COLOR",         7, 15,  0, 2, "",         "" },   /* the typing box: empty = the prompt colour of pbxcfg, else colour codes, e.g. |15|17 (white on blue) */
   { 560, "SYSOP_ONLY",          7, 15,  0, 0, "",         "|CR|15Sysop only.|CR" },
   { 561, "DRAW_NO_ANSI",        7, 15,  0, 0, "",         "|CR|15The ANSI editor needs ANSI.|CR" },
   { 562, "DRAW_FAILED",         7, 15,  0, 0, "",         "|CR|15The ANSI editor didn't start.|CR" },
   { 563, "NET_CONNECTING",      7, 15,  0, 0, "",         "|CR|15Connecting to |&1...|CR" },   /* &1 BBS, BBSLink, DoorParty */
   { 564, "NET_FAILED",          7, 15,  0, 0, "",         "Could not connect.|CR|CR" },
   { 565, "NET_REFUSED",         7, 15,  0, 0, "",         "|&1 refused the connection.|CR|CR" },
   { 566, "NET_NOT_SET_UP",      7, 15,  0, 0, "",         "|CR|CR|15|&1 isn't set up on this BBS.|CR|CR" },
   { 567, "NET_CLOSED",          7, 15,  0, 0, "",         "|CR|CR|07Connection closed.|CR" },
   { 568, "JS_NOT_FOUND",        7, 15,  0, 0, "",         "|CR|15JavaScript module not found: |&1|CR" },
   { 569, "ASK_SWITCH_THEME",    7, 15, 15, 1, "YN",       "|CR|CR|15Switch to this theme?" },
   { 570, "NO_FILES_TAGGED",     7, 15,  0, 0, "",         "|CR|CR|11No files tagged!  " },
   { 571, "SCRIPT_NOT_FOUND",    7, 15,  0, 0, "",         "|CR|CR|12Scriptfile not found! " },
   { 572, "CHAT_REQUEST",        7, 15,  0, 2, "",         "Chat request. Press [C] to chat , or [A] to abort" },   /* on the sysop screen */
   { 573, "AREA_NONE",           7, 15,  0, 2, "",         "* None *" },   /* no message / file area picked */
   { 574, "AREA_PERSONAL",       7, 15,  0, 2, "",         "Personal Files" },
   { 575, "AREA_GLOBAL",         7, 15,  0, 2, "",         "Global" },
   { 576, "POPUP_YES",           7, 15,  0, 2, "",         " Yes " },   /* yes / no pop-ups */
   { 577, "POPUP_NO",            7, 15,  0, 2, "",         " No " },
   { 578, "POPUP_YESNO",         7, 15,  0, 2, "",         "Y-Yes,N-No" },   /* key-text, as in Mystic lists */
   { 579, "POPUP_CONFIRM",       7, 15,  0, 2, "",         "Confirm" },
   { 580, "MC_READ_HEAD",        7, 15,  0, 0, "",         "|03From: |15|$R36|&1 |03Msg#: |15|&2 of |&3|CR|03  To: |15|$R36|&4 |03Date: |15|&5 |&6|CR|03Subj: |15|&7|CR|03Stat: |15|&8|CR|01|$D79\xC4" },   /* reader without the theme screen ANSIMRD */
   { 581, "MC_EDIT_HEAD",        7, 15,  0, 0, "",         "|03  To: |15|&1|CR|03Subj: |15|&2|CR|01|$D79\xC4" },   /* editor without the theme screen MSG_EDITOR */
   { 582, "MC_DRAFTS_TITLE",     7, 15,  0, 2, "",         " Draft Messages " },
   { 583, "MC_DRAFT_TITLE",      7, 15,  0, 2, "",         " Draft " },
   { 584, "MC_DRAFT_MENU",       7, 15,  0, 2, "",         "R-Resume writing,D-Delete draft,Q-Quit" },
   { 585, "MC_TAGLINE_FIND",     7, 15,  0, 0, "",         "|CR|07Search: " },
   { 586, "MC_TAGMODE_TITLE",    7, 15,  0, 2, "",         "Tagline mode" },
   { 587, "MC_TAGMODE_MENU",     7, 15,  0, 2, "",         "O-On: pick one each time,G-Global: one at random,P-Personal: one at random,F-Off: no taglines" },
   { 588, "UE_SCREEN",           7, 15,  0, 0, "",         "|CL|CR|11User record |12|&1|15|&2|&3|CR|CR|11UserName : |14|&4|CR|CR|11City     : |14|&5|CR|11Password : |14|&6|CR|CR|11Level    : |14|$R05|&7  |11Loglevel : |14|&8|CR|CR|11# Calls  : |14|$R05|&9  |11Last Call: |14|&0|CR" },   /* the sysop user editor: &2 &3 = the next two */
   { 589, "UE_DELETED",          7, 15,  0, 2, "",         "  [DELETED]" },
   { 590, "UE_NOKILL",           7, 15,  0, 2, "",         "  [NOKILL]" },
   { 591, "UE_ASK",              7, 15, 15, 1, "S+-FLVQDN", "|CR|CR|11<|14+/-|11> <|14F|11>irst <|14L|11>ast Le<|14v|11>el <|14Q|11>uit <|14S|11>earch <|14D|11>elete <|14N|11>oKill " },   /* keys in this order: search next previous first last level quit delete nokill */
   { 592, "UE_ASK_LEVEL",        7, 15,  0, 0, "",         "|CR|CR|11New level: |14" },
   { 593, "UE_ASK_SEARCH",       7, 15,  0, 0, "",         "|CR|CR|11Search for string: |14" },
   { 594, "UE_SEARCHING",        7, 15,  0, 0, "",         "|15|CR|CR|15Searching..." },
   { 595, "SEC_FROM",            7, 15,  0, 2, "",         "PB-X Security Manager" },   /* failed-password messages */
   { 596, "SEC_SUBJECT",         7, 15,  0, 2, "",         "Password violation" },
   { 597, "SEC_TO_USER",         7, 15,  0, 2, "",         "Someone failed to login using your name on |&1, at |&2|CR" },
   { 598, "SEC_TO_SYSOP",        7, 15,  0, 2, "",         "Someone failed to login as '|&3' on |&1, at |&2|CR" },
   { 599, "FWD_HEADER",          7, 15,  0, 2, "",         "|$D70-|CR ** Original message to     : |&1|CR|CR ** Original post date/time : |&2  |&3|CR|CR ** Forwarded by |&4|CR|$D70-|CR|CR" },   /* forwarded messages: &1 to &2 date &3 time &4 user */
   { 600, "QUOTE_HEADER",        7, 15,  0, 2, "",         "On <|&1, |&2>, |&3 wrote to |&4 :|CR|CR" },   /* replies in echo areas: &1 date &2 time &3 from &4 to */
   { 601, "EXPORT_HEADER",       7, 15,  0, 2, "",         "Message #|$R05|&1 [|&2] |&3|CRFrom: |$R46|&4   Posted: |&5|CRTo  : |$R46|&6 |&7|CRSubj: |&8|CR|CR" },   /* exported messages: &3 flags &7 = EXPORT_RECEIVED */
   { 602, "EXPORT_RECEIVED",     7, 15,  0, 2, "",         "Received: |&1" },
   { 603, "EV_SUBJECT",          7, 15,  0, 2, "",         "Your e-mail validation code" },   /* the validation e-mail */
   { 604, "EV_BODY",             7, 15,  0, 2, "",         "Hello |&1,|CR|CRYour e-mail validation code for |&2 is:|CR|CR    |&3|CR|CRType it in on the BBS to validate this address.|CR" },
   { 605, "XTRN_NONE",           7, 15,  0, 0, "",         "|CR|07No doors.|CR" },   /* JavaScript door list */
   { 606, "XTRN_ASK",            7, 15,  0, 0, "",         "|CR|07Which (Enter to quit): " },
   { 607, "READ_QUOTE_COLOR",    7, 15,  0, 2, "",         "|11" },   /* classic reader: quoted lines */
   { 608, "READ_TEXT_COLOR",     7, 15,  0, 2, "",         "|15" },   /* classic reader: other lines */
   { 609, "PF_LINE",             7, 15,  0, 0, "",         "     |15* |14|$R12|&1 |15-|10 |&2|14 |15- " },   /* personal files found: &1 file &2 date (then PERSONAL_FILE_FROM) */
   { 610, "MAILCHK_AREA",        7, 15,  0, 0, "",         "|11|$R33|&1: |14" },   /* mail check: &1 area */
   { 611, "ED_RULER",            7, 15,  0, 0, "",         "|CR|10 [##] |15[|$D71-]|CR|CR" },   /* line editor */
   { 612, "ED_LINE",             7, 15,  0, 0, "",         " |14[|15|$L02|&1|14]:|11 " },   /* line editor: &1 line number */
   { 613, "ED_SHOW",             7, 15,  0, 0, "",         "|14[|15|$L02|&1|14]:|11 |&2|CR" },   /* line editor list: &1 line number &2 text */
   { 614, "NODELIST_ROW",        7, 15,  0, 0, "",         "|10 |$R06|&1 |14|$L05|&2 |15|$R28|&3 |11|$R28|&4 |14|$L04|&5|CR" },   /* nodelist: &1 type &2 number &3 name &4 city &5 cost */
   { 615, "PROTOCOL_ROW",        7, 15,  0, 0, "",         "|11<|14|&1|11>|15 |&2|CR" },   /* protocol menu: &1 key &2 name */
   { 616, "PROTOCOL_BACK",       7, 15,  0, 0, "",         "|CR|11<|14-|11> " },   /* before NO_DEFAULT_PROTOCOL / PROTOCOL_MENU_GOBACK */
   { 617, "RAWDIR_ROW",          7, 15,  0, 0, "",         "|15|$R12|&1 |14|$L07|&2  |11|&3  |10|&4|CR" },   /* directory list: &1 file &2 size &3 date &4 time */
   { 618, "MSG_NUMBER",          7, 15,  0, 0, "",         "|14#|&1|CR" },   /* after a message is saved */
   { 619, "LANGUAGE_ROW",        7, 15,  0, 0, "",         "|15 |$L03|&1. |11|&2|CR" },   /* language list: &1 number &2 name */
   { 620, "TAGGED_ROW",          7, 15,  0, 0, "",         "    |14|$L02|&1|15 - |11|$R12|&2|15 |10 (|&3)|CR" },   /* tagged files: &1 number &2 file &3 area */
   { 621, "DATEFORMAT_ROW",      7, 15,  0, 0, "",         "|14   |&1. |11|&2|CR" },   /* &1 number &2 format */
   { 622, "USERSEARCH_ROW",      7, 15,  0, 0, "",         "|11 |$R32|&1 |13|$R22|&2 |10|$R22|&3|CR" },   /* users found: &1 name &2 city &3 country */
   { 623, "AREA_PROGRESS",       7, 15,  0, 0, "",         "|15|$L03|&1 - |&2" },   /* area being searched: &1 number &2 name */
   { 624, "MB_HEAD",             7, 15,  0, 0, "",         "|15 |&1 |03(|&2, |&3 new)  |07|&4" },   /* mailbox without a theme screen: &1 folder &2 messages &3 new &4 e-mail address */
   { 625, "MC_INDEX_HEAD",       7, 15,  0, 0, "",         "|15 |&1" },   /* message index without a theme screen: &1 area */
   { 626, "MC_AREA_ROW",         7, 15,  0, 0, "",         "|15|$L05|&1 |07|&2|CR" },   /* areas to copy / move to: &1 number &2 name */
   { 627, "BOX1",                7, 15,  0, 2, "",         "Frame=1 Edge=31,31,31,31 Shadow=0 Header=31 Text=23 Low=23,31 High=112,112" },   /* pop-up boxes, style 1 (the number in |#V#1# |#Y#1# ...): docs/PROMPTS.md */
   { 628, "BOX2",                7, 15,  0, 2, "",         "Frame=1 Edge=31,31,31,31 Shadow=0 Header=31 Text=23 Low=23,31 High=112,112" },   /* style 2 */
   { 629, "BOX3",                7, 15,  0, 2, "",         "Frame=1 Edge=31,31,31,31 Shadow=0 Header=31 Text=23 Low=23,31 High=112,112" },   /* style 3 and up */
   { 630, "QUOTE_LINE",          7, 15,  0, 0, "",         "|01|$D79\xC4" },   /* above the quote window without a theme screen */
   { 441, "MC_TAGLINE_ASK",     7, 15, 15, 1, "",       "|CR|09Tagline |08(|15Enter|08=|07use, |15R|08=|07random, |15S|08=|07search, |15N|08=|07none|08)|07: " },
   { 631, "MRC_TOP", 7, 15, 0, 2, "", "|07|17 |15#|$R16|&1 |11|$R30|&2 |07|$R27|&3|16" },
   { 632, "MRC_BOTTOM", 7, 15, 0, 2, "", "|07|17 |15|&1|07 here  Lag |15|$L03|&2|07  Named |15|$L02|&3|07  |15|&5|07 boards |15|&6|07 rooms  |15|$R04|&7|07 |$R09|&8 |11|$R06|&4 |07/? = help|16" },
   { 633, "MRC_INPUT", 7, 15, 0, 2, "", "|11>|07 " },
   { 634, "MRC_UP", 7, 15, 0, 2, "", "connected" },
   { 635, "MRC_DOWN", 7, 15, 0, 2, "", "no hub" },
   { 636, "MRC_SCROLLED", 7, 15, 0, 2, "", "|&1 lines back, PgDn" },
   { 637, "MRC_STAMP", 7, 15, 0, 2, "", "|08|&1|16|07 " },
   { 638, "MRC_STAMP_ME", 7, 15, 0, 2, "", "|15|20|&1|16|07 " },
   { 639, "MRC_OFF", 12, 15, 0, 2, "", "|CR|12Inter-BBS chat isn't running right now.|CR|PA" },
   { 640, "MRC_NEEDANSI", 12, 15, 0, 2, "", "|CR|12Inter-BBS chat needs ANSI graphics.|CR|PA" },
   { 641, "MRC_WELCOME", 7, 15, 0, 2, "", "|11Welcome to Multi Relay Chat, |15|&1|11.  /? shows the commands, /q leaves." },
   { 642, "MRC_CONNECTING", 7, 15, 0, 2, "", "|14The board is still connecting to the chat network ..." },
   { 643, "MRC_HUBDOWN", 7, 15, 0, 2, "", "|12The connection to the chat network is down.  It comes back by itself." },
   { 644, "MRC_LOST", 7, 15, 0, 2, "", "|12The chat server has stopped.  /q leaves." },
   { 645, "MRC_ENTERS", 7, 15, 0, 2, "", "|07- |11|&1|03 has joined the chat" },
   { 646, "MRC_LEAVES", 7, 15, 0, 2, "", "|07- |12|&1|04 has left the chat" },
   { 647, "MRC_JOINSROOM", 7, 15, 0, 2, "", "|07- |11|&1|03 has entered the room" },
   { 648, "MRC_LEAVESROOM", 7, 15, 0, 2, "", "|07- |12|&1|04 has left the room" },
   { 649, "MRC_NOWIN", 7, 15, 0, 2, "", "|07- |11You are now in |15#|&1" },
   { 650, "MRC_BADROOM", 7, 15, 0, 2, "", "|12A room name is 1 to 20 letters and digits, without spaces." },
   { 651, "MRC_LONGTOPIC", 7, 15, 0, 2, "", "|12A topic is 55 characters at most." },
   { 652, "MRC_USAGE_MSG", 7, 15, 0, 2, "", "|14/t name message   (/r message answers the last one)" },
   { 653, "MRC_USAGE_CTCP", 7, 15, 0, 2, "", "|14/ctcp name|08/|14#room|08/|14* version|08/|14time|08/|14ping" },
   { 654, "MRC_DIRECT_TO", 7, 15, 0, 2, "", "|15* |08(|14DirectMsg|08->|15|&1|08) |&2" },
   { 655, "MRC_WHO", 7, 15, 0, 2, "", "|11In |15#|&1|11: |07|&2" },
   { 656, "MRC_TWITS", 7, 15, 0, 2, "", "|11Not shown to you: |07|&1" },
   { 657, "MRC_SHIELD", 7, 15, 0, 2, "", "|12You can't broadcast while your own shield is on." },
   { 658, "MRC_CTCP", 7, 15, 0, 2, "", "|14|&1|07: |15|&2" },
   { 659, "MRC_NEWNICK", 7, 15, 0, 2, "", "|10The network calls you |15|&1|10 now." },
   { 660, "MRC_TERMINATED", 7, 15, 0, 2, "", "|12The network ended your chat: |15|&1" },
   { 661, "MRC_COLOR", 7, 15, 0, 2, "", "|&1You write in this colour now." },
   { 662, "MRC_NOTHEME", 7, 15, 0, 2, "", "|12There is no chat theme |15|&1|12 for your screen size." },
   { 663, "MRC_SETTINGS", 7, 15, 0, 2, "", "|11/set |07textcolor |15|&1|07  nickcolor |15|&2|07  clock |15|&3|07  shield |15|&4|07  theme |15|&5|07  pin |15|&6|07  room |15|&7" },
   { 664, "MRC_HELP", 7, 15, 0, 2, "", "|15/join|07 room  |15/who|07  |15/rooms|07  |15/bbses|07  |15/topic|07 text  |15/me|07 action|CR|15/t|07 name text = private  |15/r|07 text = answer it  |15/b|07 text = everywhere|CR|15/set|07 your settings  |15/theme|07 name  |15/twit|07 add/del name  |15/ctcp|07 name version|CR|15/cls  /motd  /version  /identify /register|07 password  |15/quit|07 [text]|CR|07PgUp PgDn = scroll, Up Down = earlier lines, Left Right = colour, Tab = name" },
   { 665, "MSP_RECEIVED", 7, 15, 0, 2, "", "|CR|CR|14Message from |15|&1|14 at |15|&2|14:|CR|07|&3|CR|PA" },
   { 666, "MSP_OFF", 7, 15, 0, 2, "", "|CR|12Messages to other boards aren't available.|CR|PA" },
   { 667, "MSP_HEAD", 7, 15, 0, 2, "", "|CL|CR |15Send a message to another board|CR|CR" },
   { 668, "MSP_ROW", 7, 15, 0, 2, "", " |15|$L02|&1  |11|$R30|&2 |07|&3|CR" },
   { 669, "MSP_ASK", 7, 15, 0, 2, "", "|CR |14Number, Enter = back|08: |07" },
   { 670, "MSP_ASK_ANY", 7, 15, 0, 2, "", "|CR |14Number, or user@host, Enter = back|08: |07" },
   { 671, "MSP_ASKING", 7, 15, 0, 2, "", "|CR|03Who is on at |11|&1|03?|CR|CR|07" },
   { 672, "MSP_NOLIST", 7, 15, 0, 2, "", "|12|&1 doesn't say who is on.|CR" },
   { 673, "MSP_ASK_WHO", 7, 15, 0, 2, "", "|CR|14Message for, Enter = nobody|08: |07" },
   { 674, "MSP_ASK_TEXT", 7, 15, 0, 2, "", "|CR|14Your message|08: |07" },
   { 675, "MSP_SENT", 7, 15, 0, 2, "", "|CR|10|&1 at |&2 has your message.|CR|PA" },
   { 676, "MSP_REFUSED", 7, 15, 0, 2, "", "|CR|12Not delivered to |&1: |07|&2|CR|PA" },
   { 677, "MSP_FAILED", 7, 15, 0, 2, "", "|CR|12|&1 doesn't answer.|CR|PA" },
   { 678, "LOGIN_TRIES", 7, 15, 0, 2, "", "|CR|CR|14You have |15|&1|14 more |&2 before this account is locked." },
   { 679, "LOGIN_TRY", 7, 15, 0, 2, "", "try" },
   { 680, "LOGIN_TRYS", 7, 15, 0, 2, "", "tries" },
   { 681, "LOGIN_RESET_ASK", 7, 15, 0, 2, "", "|CR|CR|14Forgot it?  A code can be sent to your verified email address, and with that|CR|14you choose a new password.  Send it?" },
   { 682, "LOGIN_LOCKED", 7, 15, 0, 2, "", "|CR|CR|12This account is locked after too many wrong passwords.|CR|14Only the sysop can unlock it.|CR" },
   { 683, "RESET_SENT", 7, 15, 0, 2, "", "|CR|CR|10A code is on its way to |15|&1|10." },
   { 684, "RESET_ASK_CODE", 7, 15, 0, 2, "", "|CR|14Code from the email, Enter = stop|08: |07" },
   { 685, "RESET_ASK_NEW", 7, 15, 0, 2, "", "|CR|14New password (|&1 to 15 characters)|08: |07" },
   { 686, "RESET_ASK_AGAIN", 7, 15, 0, 2, "", "|CR|14The same again|08: |07" },
   { 687, "RESET_DIFFERENT", 7, 15, 0, 2, "", "|CR|12Too short, or not the same twice." },
   { 688, "RESET_OK", 7, 15, 0, 2, "", "|CR|CR|10Your new password works from now on.|CR" },
   { 689, "RESET_FAILED", 7, 15, 0, 2, "", "|CR|12No new password was set." },
   { 690, "RESET_SUBJECT", 7, 15, 0, 2, "", "Your password reset code" },
   { 691, "RESET_BODY", 7, 15, 0, 2, "", "Hello |&1,|CR|CRSomeone, most likely you, asked for a new password at |&2.|CRThe code is |&3 and works only during that call.|CR|CRIf it wasn't you, do nothing: your password stays as it is.|CR" },
   { 692, "LOCK_TO_SYSOP", 7, 15, 0, 2, "", "The account of |&1 was locked after |&2 wrong passwords.|CRUnlock it in pbxcfg, User Editor.|CR" },
   { 693, "LOGOUT_ALERT", 7, 15, 0, 2, "", "&1 just logged off node &2" },
   { 694, "NEWUSER_ASK_EMAIL", 7, 15, 0, 2, "", "|CR|CR|14Your email address, Enter = none|08: |07" },
   { 695, "UL_VIRUS", 7, 15, 0, 2, "", "|CR|12|&1 has a virus in it (|&2) and was not accepted." },
   { 696, "UL_NOSCAN", 7, 15, 0, 2, "", "|CR|12|&1 couldn't be checked for viruses and was not accepted.  Please try again later." },
   { 697, "UL_DIZ_HEAD", 7, 15, 0, 2, "", "|CR|14|&1 describes itself:|CR" },
   { 698, "UL_DIZ_LINE", 7, 15, 0, 2, "", "   |07|&1|CR" },
   { 699, "UL_DIZ_ASK", 7, 15, 0, 2, "", "|CR|14Use this description?" },
   { 700, "UL_ASK_TAGS", 7, 15, 0, 2, "", "|CR|14Tags for the search, e.g. utils ansi door, Enter = none|08: |07" },
   { 701, "FS_TAGS_HEAD", 7, 15, 0, 2, "", "|CR|14Tags in use:|CR|CR" },
   { 702, "FS_TAG", 7, 15, 0, 2, "", "|11|$R20|&1 |08|$L05|&2  " },
   { 703, "FS_NO_TAGS", 7, 15, 0, 2, "", "|CR|07No files have tags yet.|CR" },
   { 704, "FS_ASK_TAG", 7, 15, 0, 2, "", "|CR|CR|14Search for|08: |07" },
   { 705, "FS_HINT", 7, 15, 0, 2, "", "|CR|08Words: all of them.  \"two words\"  -without  #tag  # = list the tags|CR" },
   { 706, "DATE_MONTHS", 7, 15, 0, 2, "", "Jan,Feb,Mar,Apr,May,Jun,Jul,Aug,Sep,Oct,Nov,Dec" },
   { 707, "DATE_MONTHS_LONG", 7, 15, 0, 2, "", "January,February,March,April,May,June,July,August,September,October,November,December" },
   { 708, "DATE_DAYS", 7, 15, 0, 2, "", "Mon,Tue,Wed,Thu,Fri,Sat,Sun" },
   { 709, "DATE_DAYS_2", 7, 15, 0, 2, "", "Mo,Tu,We,Th,Fr,Sa,Su" },
   { 710, "DATE_DAYS_LONG", 7, 15, 0, 2, "", "Monday,Tuesday,Wednesday,Thursday,Friday,Saturday,Sunday" },
   { 711, "SCR_LOGIN", 7, 15, 0, 2, "", "Press [Enter] to login as sysop" },
   { 712, "SCR_USER", 7, 15, 0, 2, "", "|&1 <|&2>" },
   { 713, "SCR_TIME", 7, 15, 0, 2, "", " [|&1 bps]  [Online: |&2]  [Left: |&3]" },
   { 714, "SCR_HANDLE", 7, 15, 0, 2, "", "[Handle: |&1]" },
   { 715, "SCR_FLAGS", 7, 15, 0, 2, "", "[Flags: |&1]" },
   { 716, "SCR_CITY", 7, 15, 0, 2, "", "[City: |&1]" },
   { 717, "SCR_PHONES", 7, 15, 0, 2, "", "[Data: |&1]  [Tel: |&2]" },
   { 718, "SCR_TOTALS", 7, 15, 0, 2, "", "[#Calls: |&1]     [#DL: |&2]     [K DL: |&3]     [#UL: |&4]     [K UL: |&5]" },
   { 719, "SCR_COMMENT", 7, 15, 0, 2, "", "[|&1]" },
   { 720, "SCR_SYSTEM", 7, 15, 0, 2, "", "[System calls: |&1]        [#Msgs: |&2]        [#Users: |&3]" },
   { 721, "SCR_CHAT", 7, 15, 0, 2, "", "[Chat: |&1]" },
   { 722, "SCR_LASTCALLER", 7, 15, 0, 2, "", "[Last Caller: |&1]" },
   { 723, "SCR_LASTTIME", 7, 15, 0, 2, "", "[|&1] [|&2-|&3]" },
   { 724, "SCR_TODAY", 7, 15, 0, 2, "", "[DOB: |&1]   [Time used today: |&2]   [Kbytes DL today: |&3]" },
   { 725, "SCR_KEYS_1", 7, 15, 0, 2, "", " [ShF1] Macro Help         [AltM] Edit Current Menu    [AltS] Static" },
   { 726, "SCR_KEYS_2", 7, 15, 0, 2, "", " [AltC] Chat               [AltE] Edit User            [AltH] Hang Up" },
   { 727, "SCR_KEYS_3", 7, 15, 0, 2, "", " [AltI] Image              [AltJ] DOS Shell            [AltL] Lock Out" },
   { 728, "SCR_KEYS_4", 7, 15, 0, 2, "", " [AltR] Reset Chat   [Ctrl-Lt/Rt] Level               [Up/Dn] Timer" },
   { 729, "SCR_KEYS_5", 7, 15, 0, 2, "", " [Home] Reset Status     [F2-F10] Status          [PgUp/PgDn] Cycle status" },
   { 730, "MATRIX_ASK_PASSWORD", 7, 15, 0, 2, "", "|CR|CR|09Matrix password: |15" },
   { 731, "MATRIX_WRONG", 7, 15, 0, 2, "", "|CR|CR|12That is not the matrix password.|CR|CR|PA" },
   { 732, "MATRIX_SHOW_PASSWORD", 7, 15, 0, 2, "", "|CR|CR|09Your account is validated.  The matrix password is: |15|&1|CR|CR|PA" },
   { 733, "MATRIX_NOT_YET", 7, 15, 0, 2, "", "|CR|CR|14Your account has not been validated yet.  Please call again later.|CR|CR|PA" },
   { 734, "MATRIX_NOT_FOUND", 7, 15, 0, 2, "", "|CR|CR|12Name or password not right.|CR|CR|PA" },
   { 735, "MATRIX_NAME_TAKEN", 7, 15, 0, 2, "", "|CR|CR|12That name already has an account.|CR|CR|PA" },
   { 736, "MATRIX_APPLIED", 7, 15, 0, 2, "", "|CR|CR|10Thank you, |15|&1|10.  Your account will be looked at by the sysop.|CR|CR|PA" },
   { 737, "SETTING_NAMES", 7, 15, 0, 2, "", "Quote window,Lightbar message reader,Start at the message list,Start at the mail list,Lightbar file list,Full screen node chat,Available for chat and node messages,Auto-signature,QWKE mail packets" },
   { 738, "SETTING_ONOFF", 7, 15, 0, 2, "", "On,Off" },
   { 739, "SETTING_CHANGED", 7, 15, 0, 2, "", "|CR|CR|09|&1|08: |15|&2|CR" },
   { 740, "SIG_NONE", 7, 15, 0, 2, "", "|CR|CR|14You have no signature yet.|CR" },
   { 741, "SIG_VIEW", 7, 15, 0, 2, "", "|CR|CR|09Your signature (|15|&1|09):|CR|CR|07" },
   { 742, "SIG_SUBJECT", 7, 15, 0, 2, "", "Your signature" },
   { 743, "QUOTE_NUM_LINE", 7, 15, 0, 2, "", "|15|$R03|&1|08: |07|&2|CR" },
   { 744, "QUOTE_NUM_FROM", 7, 15, 0, 2, "", "|CR|09First line to quote (Enter = none): |15" },
   { 745, "QUOTE_NUM_TO", 7, 15, 0, 2, "", "|CR|09Last line to quote (Enter = |15|&1|09): |15" },
   { 746, "SETREAD_ASK", 7, 15, 0, 2, "", "|CR|CR|09Mark messages as read in every area, up to which date?|CR|08(|07MM/DD/YYYY|08, |07A|08 = all of them, Enter = stop)|09: |15" },
   { 747, "SETREAD_BAD", 7, 15, 0, 2, "", "|CR|12That is not a date.|CR" },
   { 748, "SETREAD_DONE", 7, 15, 0, 2, "", "|CR|CR|10Done: |15|&1|10 areas set.|CR" },
   { 749, "FL_HEAD", 7, 15, 0, 2, "", "|17|15 |$R50|&1 |11|&2|16|07" },
   { 750, "FL_LINE", 7, 15, 0, 2, "", "|12|&1|15|$R14|&2|10|$L07|&3 |03|&4 |07|&5" },
   { 751, "FL_LINE_BAR", 7, 15, 0, 2, "", "|17|14|&1|15|$R14|&2|15|$L07|&3 |15|&4 |15|&5" },
   { 752, "FL_FOOT", 7, 15, 0, 2, "", "|08[|15Space|08] tag  [|15Enter|08] description  [|15D|08]ownload  [|15V|08]iew  [|15E|08]dit tags  [|15Q|08]uit" },
   { 753, "FL_KEYS", 7, 15, 0, 2, "", "DVEQ" },
   { 754, "FL_TAG_MARK", 7, 15, 0, 2, "", "\xFE" },
   { 755, "FL_EMPTY", 7, 15, 0, 2, "", "|CR|14No files in this area.|CR" },
   { 756, "CHAT_ME", 7, 15, 0, 2, "", "|17|15 |&1|16|07" },
   { 757, "CHAT_OTHER", 7, 15, 0, 2, "", "|17|15 |&1|11  -  Esc ends the chat|16|07" },
   { 758, "USER_UNAVAILABLE", 7, 15, 0, 2, "", "|CR|14|&1 doesn't want to be disturbed.|CR" },
   { 759, "QWK_SCAN", 7, 15, 0, 2, "", "|CR|09|$R40|&1 |15|$L05|&2" },
   { 760, "QWK_NOTHING", 7, 15, 0, 2, "", "|CR|CR|14No new messages in your areas.|CR" },
   { 761, "QWK_READY", 7, 15, 0, 2, "", "|CR|CR|10|&1 messages, |&2 for you.  Packet: |15|&3|CR" },
   { 762, "QWK_SET_READ", 7, 15, 15, 1, "YN", "|CR|CR|09Did the packet arrive?  Mark these messages as read?" },
   { 763, "QWK_NO_REP", 7, 15, 0, 2, "", "|CR|CR|12No reply packet (|&1.REP) was received.|CR" },
   { 764, "QWK_POSTED", 7, 15, 0, 2, "", "|CR|CR|10|&1 messages posted, |&2 not (no access or no such area).|CR" },
   { 765, "MATRIX_ASK_NAME", 7, 15, 0, 2, "", "|CR|CR|09Your name: |15" },
   { 766, "MATRIX_ASK_USER_PASSWORD", 7, 15, 0, 2, "", "|CR|09Your password: |15" },
   { 767, "RSS_FEEDS_HEAD", 7, 15, 0, 0, "", "|15News|CR|08|$D79Ä" },
   { 768, "RSS_FEED", 7, 15, 0, 0, "", " |14|&1 |07|&2 |08|&3  |&4" },
   { 769, "RSS_FEED_BAR", 7, 15, 0, 0, "", "|17 |14|&1 |15|&2 |07|&3  |&4 |16" },
   { 770, "RSS_ITEMS_HEAD", 7, 15, 0, 0, "", "|15|&1 |08- |07|&2 |08(|&3)|CR|08|$D79Ä" },
   { 771, "RSS_ITEM", 7, 15, 0, 0, "", " |14|&1 |08|&2 |07|&3" },
   { 772, "RSS_ITEM_BAR", 7, 15, 0, 0, "", "|17 |14|&1 |07|&2 |15|&3 |16" },
   { 773, "RSS_LIST_FOOT", 7, 15, 0, 0, "", "|08[|15Up|08/|15Down|08] |07Choose  |08[|15Enter|08] |07Read  |08[|15Q|08] |07Back" },
   { 774, "RSS_READ_HEAD", 7, 15, 0, 0, "", "|15|&1|CR|11|&2 |08- |07|&3 |08(|&4/|&5)|CR|08|$D79Ä" },
   { 775, "RSS_READ_FOOT", 7, 15, 0, 0, "", "|08[|15Space|08] |07Page  |08[|15N|08/|15P|08] |07Next/Previous  |08[|15Q|08] |07Back" },
   { 776, "RSS_ASK_NUMBER", 7, 15, 15, 1, "", "|CR|09Number |08(|15Enter|08=|07back|08)|07:|15 " },
   { 777, "RSS_EMPTY", 7, 15, 0, 0, "", "|CR|07No news here yet. |08|&1|CR|PA" },
   { 778, "NEEDS_80_COLUMNS", 7, 15, 0, 0, "", "|CR|12You need 80 columns or more for this.|CR|07Set your terminal to 80 columns and call|CRagain to play it.|CR" },
   { 779, "AI_HEAD", 7, 15, 0, 0, "", "|CR|15|&1|CR|08|$D79Ä|CR" },
   { 780, "AI_HELP", 7, 15, 0, 0, "", "|07Type a message and press Enter.|CR|15/new|07 starts over, |15/q|07 goes back, |15Esc|07 stops waiting.|CR|CR" },
   { 781, "AI_YOU", 7, 15, 0, 0, "", "|14|&1|08> |15" },
   { 782, "AI_THEM", 7, 15, 0, 0, "", "|13|&1|08:|CR|07" },
   { 783, "AI_WAIT", 7, 15, 0, 0, "", "|08thinking |&1 |&2s" },
   { 784, "AI_LEVEL", 7, 15, 0, 0, "", "|CR|12Sorry, |&1 is for callers with security level |&2 or higher.|CR" },
   { 785, "AI_OFF", 7, 15, 0, 0, "", "|CR|07This chat is switched off.|CR" },
   { 786, "AI_FAILED", 7, 15, 0, 0, "", "|12No answer: |07|&1|CR|CR" },
   { 787, "AI_STOPPED", 7, 15, 0, 0, "", "|08(Stopped waiting.)|CR|CR" },
   { 788, "AI_NO_BRIDGE", 7, 15, 0, 0, "", "|12The bridge to Claude is not running. |07Messages wait for it.|CR|CR" },
   { 789, "AI_EARLIER", 7, 15, 0, 0, "", "|13An answer from earlier:|CR|07" },
   { 790, "AI_NEW", 7, 15, 0, 0, "", "|07Started over.|CR|CR" },
   { 791, "AI_LIMIT", 7, 15, 0, 0, "", "|07That was the last message for this visit.|CR" },
   { 792, "UL_HELD", 7, 15, 0, 0, "", "|CR|10|&1: thank you!  |07New files are looked at first.|CR|07Yours will be in the list after that.|CR" },
   { 793, "APP_LEVEL", 7, 15, 0, 0, "", "|CR|12Approving uploads is for callers with a higher security level.|CR" },
   { 794, "APP_COUNT", 7, 15, 0, 0, "", "|CR|14Uploads waiting for approval: |15|&1|CR|PA" },
   { 795, "APP_NONE", 7, 15, 0, 0, "", "|CR|07No uploads are waiting.|CR" },
   { 796, "APP_FILE", 7, 15, 0, 0, "", "|15Upload |&1 of |&2|CR|08|$D79Ä|CR|07File: |15|&3 |07(|&4 KB)|CR|07From: |15|&5|07, |&6|CR|07Goes to: |15|&7|CR" },
   { 797, "APP_FAILED", 7, 15, 0, 0, "", "|12Failed the scan: |15|&1|CR" },
   { 798, "APP_KEYS", 7, 15, 15, 1, "ADMEVGNPQ", "|CR|15A|07pprove |15D|07elete |15M|07ove |15E|07dit text |15V|07iew |15G|07et |15N|07ext |15P|07revious |15Q|07uit: " },
   { 799, "APP_ASK_FAILED", 7, 15, 15, 1, "YN", "|CR|12This file failed the scan (|&1).  |07Approve it anyway? " },
   { 800, "APP_ASK_DELETE", 7, 15, 15, 1, "YN", "|CR|07Delete |15|&1|07? " },
   { 801, "APP_ASK_AREA", 7, 15, 15, 1, "", "|CR|07Number of the file area |08(Enter = as it is)|07: |15" },
   { 802, "APP_NO_AREA", 7, 15, 0, 0, "", "|CR|12There is no file area |&1.|CR" },
   { 803, "APP_ASK_DESC", 7, 15, 15, 1, "", "|07Description |08(empty line = done)|07: |15" },
   { 804, "APP_THERE", 7, 15, 0, 0, "", "|CR|12|&1 is already in |&2.|CR" },
   { 805, "APP_CANT", 7, 15, 0, 0, "", "|CR|12|&1 can't be put in |&2.|CR" },
   { 806, "APP_GONE", 7, 15, 0, 0, "", "|CR|07Somebody else already did |&1.|CR" },
   { 807, "APP_NO_VIEW", 7, 15, 0, 0, "", "|CR|07This is not an archive PB-X can look into.|CR" },
   { 809, "MA_HEAD", 7, 15, 0, 0, "", "|CR|15Message areas|07: |15|MG|CR|08|$D77Ä|CR" },   /* 809-811: the list with numbers (82 "areas list"), without SA_HEAD / SA_ASK */
   { 810, "MA_ROW", 7, 15, 0, 0, "", "|15|$L05|&1  |07|$R32|&2" },
   { 811, "MA_ASK", 7, 15, 15, 1, "", "|08|$D77Ä|CR|07Message area |08[|15?|08/|15List|08]|07: |15" },
   { 812, "ASK_YES_BAR", 7, 15, 0, 2, "", "" },   /* Yes / No as a bar (Mystic 316): Yes picked.  Empty: prompts 010 / 011 */
   { 813, "ASK_NO_BAR", 7, 15, 0, 2, "", "" },    /* ... No picked (Mystic 317) */
   { 808, "NS_KEYS", 7, 15, 15, 1, "RC", "|CR|07[|15R|07]eply, [|15C|07]hat or [|15Enter|07] to go on: |15" },   /* under 472; Enter always goes on */
   { 814, "AV_HEAD", 7, 15, 0, 0, "", "|15View what is in a file|08 - |07pick a file area|CR|08|$D77Ä" },   /* 814-820: menu function 34 */
   { 815, "AV_AREA", 7, 15, 0, 0, "", " |14|$L04|&1  |07|&2" },
   { 816, "AV_AREA_BAR", 7, 15, 0, 0, "", "|17 |14|$L04|&1  |15|&2 |16" },
   { 817, "AV_AREAS_FOOT", 7, 15, 0, 0, "", "|08[|15Enter|08] |07Open  |08[|15/|08] |07Type a name  |08[|15Esc|08] |07Back  |15|&1" },
   { 818, "AV_FILES_FOOT", 7, 15, 0, 0, "", "|08[|15Enter|08] |07View  |08[|15/|08] |07Find  |08[|15Esc|08] |07Back" },
   { 819, "AV_ASK_AREA", 7, 15, 15, 1, "", "|CR|09Number |08(|15?|08=|07list|08, |15/|08=|07type a name|08, |15Enter|08=|07back|08)|07: |15" },
   { 820, "AV_FIND", 7, 15, 15, 1, "", "|07Find: |15" },
   { 821, "MAILMON_NOTICE", 12, 15, 0, 0, "", "|CR|12  *** NOTICE ***|CR|CR|07  All incoming and outgoing e-mail and netmail on this board are monitored|CR|07  by AI for illegal and dangerous subjects.  I am not partial to monitoring|CR|07  anyone's privacy, but there should be little expectation of privacy when|CR|07  you are a guest in my house.|CR" },   /* shown on entering the Mailbox (82); a themed MAILMON screen overrides */
};
static const int pbx_num_new_prompts = int(sizeof pbx_new_prompts / sizeof pbx_new_prompts[0]);
static const int PBX_LANG_PROMPTS = 822;                  /* 0 .. 820: new prompts always go at the end (sysop 2026-12-23) */

/* the built-in text of prompt n (>= 400); nullptr if there is none */
static inline const PbxNewPrompt *pbx_new_prompt(int n)
{
   for(int i = 0; i < pbx_num_new_prompts; i++) if(pbx_new_prompts[i].num == n) return &pbx_new_prompts[i];
   return nullptr;
}
