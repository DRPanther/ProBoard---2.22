/* pbx_msgc.hpp - PB-X: the Message Center (menu function 82) and its editor */
#pragma once
#include <string>
#include <vector>
#include <initializer_list>

struct Message;
class MsgArea;

enum { MK_UP = 0x101, MK_DOWN, MK_LEFT, MK_RIGHT, MK_HOME, MK_END, MK_PGUP, MK_PGDN, MK_INS, MK_DEL, MK_ESC };

int  pbx_mc_key();                                   /* a key, arrows as MK_* */
void pbx_mc_raw(const std::string& s);               /* caller text: no codes read */
void pbx_mc_goto(int x, int y);
void pbx_mc_cls();
void pbx_mc_info(std::initializer_list<std::string> v);   /* |&1 |&2 ... (10th = |&0) */
bool pbx_mc_screen(const char *name);                /* a template; false = none */
int  pbx_mc_cols();
int  pbx_mc_rows();
std::string pbx_mc_ask(const char *prompt, int max, const char *def);
int  pbx_mc_popup(const char *title, const std::string& items, int style = 1, int x = 0, int y = 0);   /* "K-text,K-text" -> the key, 0 = Esc */

bool pbx_mc_can_read(MsgArea& ma);
bool pbx_mc_can_write(MsgArea& ma);
bool pbx_mc_in_group(MsgArea& ma, int group);
std::vector<long> pbx_mc_numbers(int area);
std::vector<std::string> pbx_mc_text(Message& m, bool kludges, int width);

void pbx_mc_copy(Message& m, int toArea, bool move);
void pbx_mc_areas();
void pbx_mc_open_area(int area, bool noIndex);       /* the area index opens an area's messages */
void pbx_mc_area_index(const std::string& style);   /* "list", "index", "" = the setting */
void pbx_mc_search_areas(const std::vector<int>& areas, const std::string& text);
//                          /* pbx_msgc_areas.cpp: MSG_INDEX */

/* pbx_msged2.cpp: posting and the built-in editor */
void pbx_mc_post(int area, Message *replyTo);        /* asks To / Subject, edits, saves */
long pbx_mc_post_to(int area, const std::string& to);   /* the mailbox: To already chosen */
void pbx_edit_text(const std::string& file, int lineWidth);        /* 82 edittext / editfile */
void pbx_mc_edit(int area, Message& m);              /* edit an existing message (E) */
/* the editor: writes MSGTMP; quote = the original's lines for the quote window */
bool pbx_mystic_editor(const std::string& to, std::string& subj, const std::vector<std::string>& quote,
                       const std::string& quoteFrom, const std::string& quoteDate, bool startFromMsgtmp);

int  pbx_mc_read_one(int area, long num, bool& deleted);   /* 0 list, 1 next, 2 previous, 3 quit */
bool pbx_mc_to_me(Message& m);
bool pbx_mc_from_me(Message& m);
void pbx_mailbox(const std::string& data);           /* pbx_mailbox.cpp: mode "mailbox" */
bool pbx_mc_mandatory(MsgArea& ma);
void pbx_mail_notify();                              /* "You've got mail" at the next menu (prompt 462) */

void pbx_msgcenter(char *data);                      /* menu function 82 */

/* pbx_taglines.cpp: Mystic taglines (DATA\TAGLINES.DAT, personal TAGLINES_<n>.DAT) */
void pbx_add_tagline(const char *msgtmp);            /* after the editor: picker / random / none */
void pbx_tagline_mode_menu();                        /* function 82 "tagmode" */
void pbx_set_tagline_mode(const std::string& mode);  /* On / Off / Global / Personal */
/* pbx_msged2.cpp: drafts (DATA\DRAFTS) */
void pbx_drafts(bool scanOnly);                      /* function 82 "drafts" ( /SCAN: only ask when there are some) */
void pbx_mc_post_draft(int area, Message *orig, const std::string& subj, const std::string& to);
void pbx_editor_emergency_draft();                   /* exit_proboard while the editor is open */
void pbx_mc_help(const char *name);                  /* help screen + a key (none if it paused itself) */
bool pbx_mc_key_within(int ms);                       /* a key within ms? (it is kept) */
void pbx_node_message(char *data);                   /* pbx_nodemsg.cpp: function 83 (Mystic NS) */
void pbx_node_message_check();                       /* at the menu: waiting node messages */
void pbx_validate_email(char *data);                 /* pbx_emailval.cpp: function 84 (Mystic -V [level]) */
bool pbx_email_validated();
void pbx_email_from_userx();
void pbx_set_email(const std::string& a);
bool pbx_good_address(const std::string& a);
bool pbx_account_locked();                           /* says so; the call must end */
int  pbx_wrong_password();                           /* 0 again, 1 locked, 2 new password by email */
void pbx_right_password();
void pbx_logout_alert();                             /* pbx_nodemsg.cpp */
void pbx_2fa_menu(char *data);                       /* pbx_2fa.cpp: function 85 */
int  pbx_count_wrong_password();
int  pbx_2fa_state();
bool pbx_2fa_code_ok(const std::string& code);
void pbx_2fa_login();                                /* after the password */
void pbx_bbslink(char *data);                        /* pbx_doorlinks.cpp: function 86 */
void pbx_rss(char *data);                            /* pbx_rss.cpp: function 99 */
void pbx_ai(char *data);                             /* pbx_ai.cpp: function 100 */
void pbx_approve(char *data);                        /* pbx_hold.cpp: function 101 */
void pbx_msp(char *data);                            /* pbx_msp.cpp: function 93 */
void pbx_mrc(char *data);                            /* pbx_mrc.cpp: function 92 */
void pbx_doorparty(char *data);                      /* function 87 */
