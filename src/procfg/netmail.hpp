/* netmail.hpp - PB-X: netmail and echo subscriptions in pbxcfg (netmail.cpp, areanet.cpp) */
#ifndef PBXCFG_NETMAIL_HPP
#define PBXCFG_NETMAIL_HPP
#include <string>
#include <vector>

struct NetMail { std::string to, addr, from, subj, text; long reply = 0; bool crash = false; };

/* runs a program next to pbxcfg without a window; its exit code, -1 = can't start */
int  run_quiet(const std::string& prog, const std::string& args, std::string& out);
bool netmail_post(const NetMail& m, std::string& err);         /* into the netmail area, as waiting */
void netmail_send(const std::string& address);                  /* scan, and call that link ("" = every link with mail) */
void netmail_menu();                                            /* list, read, write, reply, delete */
void note(const char *title, const std::string& text);         /* a box; waits for a key */

/* areanet.cpp */
/* the form; del: the area is about to be deleted.  -1 = Esc, 0 = nothing sent, 1 = sent and unlinked */
int  net_unsubscribe(int area, const std::string& name, bool del);
bool net_is_echo(int area);
void net_area_gone(int area, bool file);                        /* out of AREAS.BBS / FILEECHO.BBS */
#endif
