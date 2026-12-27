/*
 * pbx_mailbox.cpp - PB-X: the Mailbox (menu function 82 "mailbox", menus
 * plan spec D): one lightbar list of everything addressed to the caller -
 * BBS email and Internet email (the [Email] MailArea that pbxmail uses),
 * netmail, and private messages in every other area - newest first, with
 * an Inbox and a Sent folder, the Message Center's reader, sending (local
 * email, netmail, Internet email), deleting, and mail forwarding on / off
 * (pbxmail's DATA\MAIL\FORWARD.TXT).
 *
 * Screens (theme TXTFILES, size variants, Mystic codes):
 *   MAILBOX    the list.  |!1 top line of the list, |!2 bottom line, |!3
 *              where the cursor goes on quit.  |&1 folder name (prompt 446 /
 *              447), |&2 messages in it, |&3 new ones, |&4 the caller's
 *              e-mail address, |&5 forwarding address (empty: off)
 *   MAILBOXH   help (?)
 * Prompts 443-460 (pbx_newprompts.hpp); reading uses the Message Center
 * reader (ANSIMRD, prompts 404 ...).  docs/MAILBOX.md.
 *
 * Copyright (C) 2026 PB-X contributors.  GPL 3.
 */
#define Use_MsgBase
#include <string>
#include <vector>
#include <algorithm>
#include <map>
#include <ctime>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include "proboard.hpp"
#include "pbx_prompt.hpp"
#include "pbx_platform.h"
#include "pbx_settings.hpp"
#include "pbx_codes.hpp"
#include "pbx_msgc.hpp"
#include "pbx_callerset.hpp"

namespace
{
struct MailItem
{
   int  area = 0;
   long num = 0;
   char type = 'P';                 /* E I N P */
   std::string who, subj, date;
   bool fresh = false;
   long long sortKey = 0;                        /* yyyymmddhhmmss: more than 32 bits (long on Windows) */
};

std::string lowerS(std::string s) { for(char& c : s) c = char(tolower((unsigned char)c)); return s; }
std::string trimS(std::string s)
{
   size_t a = s.find_first_not_of(" \t\r\n");
   if(a == std::string::npos) return "";
   size_t b = s.find_last_not_of(" \t\r\n");
   return s.substr(a, b - a + 1);
}

int mailArea()
{
   PbxSettings st;
   st.load(syspath);
   return atoi(st.get("Email", "MailArea", "0").c_str());
}

std::string emailAddress()
{
   PbxSettings st;
   st.load(syspath);
   std::string dom = st.get("Email", "Domain");
   if(dom.empty()) return "";
   std::string s;
   for(char ch : lowerS(trimS(user.name)))
   {
      if(ch == ' ') ch = '.';
      if(isalnum((unsigned char)ch) || ch == '.' || ch == '_' || ch == '+' || ch == '-') s += ch;
   }
   std::string o;
   for(char ch : s) if(!(ch == '.' && !o.empty() && o.back() == '.')) o += ch;
   while(!o.empty() && o.back() == '.') o.pop_back();
   while(!o.empty() && o[0] == '.') o.erase(0, 1);
   return o + "@" + dom;
}

/* pbxmail's folder (DATA\MAIL\) */
std::string mailDir()
{
   std::string d;
   if(pbx_data_dir()) d = pbx_data_dir();
   else { char h[1024]; pbx_host_path(syspath, h, sizeof h); d = h; }
   if(!d.empty() && d.back() != '/' && d.back() != '\\') d += '/';
   return d + "MAIL/";
}

/* a kludge of a message ("REPLYADDR"), from the base's own kludges or ^A lines in the text */
std::string kludge(Message& m, const char *name)
{
   std::vector<std::string> kl;
   std::string want = std::string(name) + ":";
   if(m.msgBase()->readKludges(m, kl))
   {
      for(auto& k : kl) if(!strnicmp(k.c_str(), want.c_str(), want.size())) return trimS(k.substr(want.size()));
      return "";
   }
   for(const std::string& l : pbx_mc_text(m, true, 400))
      if(l.size() > 1 && l[0] == '@' && !strnicmp(l.c_str() + 1, want.c_str(), want.size())) return trimS(l.substr(1 + want.size()));
   return "";
}

std::string fmtDate(Date d)
{
   char b[16];
   snprintf(b, sizeof b, "%02d %s %02d", d[0], months_short[d[1]], d[2] % 100);
   return b;
}

char mark(char t)
{
   std::string m = S_MB_TYPE_MARKS;
   int i = t == 'E' ? 0 : t == 'I' ? 1 : t == 'N' ? 2 : 3;
   size_t a = 0;
   for(int k = 0; k < i; k++) { a = m.find(',', a); if(a == std::string::npos) return t; a++; }
   return a < m.size() && m[a] != ',' ? m[a] : t;
}

/* every message for (sent = false) or from (sent = true) the caller */
std::vector<MailItem> collect(bool sent, bool all = false)   /* all: every mail, for the sysop monitor */
{
   std::vector<MailItem> v;
   int ea = mailArea();
   for(int a = 1; a <= MsgArea::highAreaNum(); a++)
   {
      MsgArea ma;
      if(!ma.read(a) || !pbx_mc_can_read(ma)) continue;
      bool email = a == ea, net = ma.msgKind == MSG_NET;
      if(!email && !net && (ma.msgType == MSG_PUB || ma.msgType == MSG_TOALL)) continue;      /* no private messages there */
      for(long n : pbx_mc_numbers(a))
      {
         Message m;
         if(!m.read(n, a) || !m.readAccess()) continue;
         if(!all) { bool mine = sent ? pbx_mc_from_me(m) : pbx_mc_to_me(m); if(!mine) continue; }
         if(!email && !net && !(m.attr & MSGATTR_PRIVATE)) continue;
         MailItem it;
         it.area = a;
         it.num = n;
         it.type = email ? (kludge(m, sent ? "TO-ADDR" : "REPLYADDR").empty() && !strchr(sent ? m.to : m.from, '@') ? 'E' : 'I')
                         : net ? 'N' : 'P';
         it.who = all ? (std::string(m.from) + " > " + m.to) : std::string(sent ? m.to : m.from);
         it.subj = m.subj;
         it.date = fmtDate(m.postDate);
         it.fresh = !sent && !(m.attr & MSGATTR_RECEIVED);
         /* by arrival here: the written date is the sender's own clock, often hours ahead or behind ours */
         auto key = [](long long y, int mo, int d, int h, int mi, int s) { return ((((y * 100 + mo) * 100 + d) * 100 + h) * 100 + mi) * 100 + s; };
         it.sortKey = key(m.postDate.year(), m.postDate[1], m.postDate[0], m.postTime[0], m.postTime[1], m.postTime[2]);
         if(m.arrived)
         {
            time_t at = time_t(m.arrived);
            if(struct tm *t = gmtime(&at)) it.sortKey = key(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
         }
         v.push_back(it);
      }
   }
   std::stable_sort(v.begin(), v.end(), [](const MailItem& x, const MailItem& y) {
      return x.sortKey != y.sortKey ? x.sortKey > y.sortKey : x.area == y.area && x.num > y.num; });
   return v;
}

/* ---------------------------------------------------------- forwarding */
std::string forwardOf()
{
   FILE *f = fopen((mailDir() + "FORWARD.TXT").c_str(), "rb");
   if(!f) return "";
   char line[512];
   std::string r;
   while(fgets(line, sizeof line, f))
   {
      std::string l = line;
      size_t eq = l.find('=');
      if(eq == std::string::npos || l[0] == ';') continue;
      if(!stricmp(trimS(l.substr(0, eq)).c_str(), user.name)) r = trimS(l.substr(eq + 1));
   }
   fclose(f);
   return r;
}

void setForward(const std::string& addr)
{
   std::string path = mailDir() + "FORWARD.TXT", out;
   if(FILE *f = fopen(path.c_str(), "rb"))
   {
      char line[512];
      while(fgets(line, sizeof line, f))
      {
         std::string l = line;
         size_t eq = l.find('=');
         if(eq != std::string::npos && l[0] != ';' && !stricmp(trimS(l.substr(0, eq)).c_str(), user.name)) continue;
         out += l;
         if(!out.empty() && out.back() != '\n') out += "\r\n";
      }
      fclose(f);
   }
   if(!addr.empty()) out += std::string(user.name) + " = " + addr + "\r\n";
   pbx_mkdir(mailDir().c_str());
   if(FILE *f = fopen(path.c_str(), "wb")) { fwrite(out.data(), 1, out.size(), f); fclose(f); }
   LOG(1, "Mail forwarding %s%s", addr.empty() ? "off" : "to ", addr.c_str());
}

void forwarding()
{
   std::string cur = forwardOf();
   if(!cur.empty())
   {
      pbx_mc_info({ cur });
      io << S_MB_FWD_IS_ON;
      if(io.ask(0)) { setForward(""); io << S_MB_FWD_OFF; }
      return;
   }
   std::string a = trimS(pbx_mc_ask(S_MB_FWD_ASK, 70, ""));
   if(a.empty()) return;
   if(a.find('@') == std::string::npos || a.find(' ') != std::string::npos) { io << S_MB_BAD_ADDRESS; return; }
   setForward(a);
   pbx_mc_info({ a });
   io << S_MB_FWD_ON;
}

/* ---------------------------------------------------------- attachments */
/* upload files into pbxmail's attachment folder for the message
   (<AttachDir><area>_<number>\): pbxmail sends them with Internet mail;
   a BBS user gets them as personal files (download with A) */
void attach(int area, long num, const std::string& localTo)
{
   io << S_MB_ATTACH_ASK;
   if(!io.ask(0)) return;
   PbxSettings st;
   st.load(syspath);
   std::string dos = st.get("Email", "AttachDir");
   if(dos.empty()) dos = std::string(syspath) + "MAILATT\\";
   if(dos.back() != '\\') dos += '\\';
   dos += std::to_string(area) + "_" + std::to_string(num) + "\\";
   char host[1024];
   pbx_host_path(dos.c_str(), host, sizeof host);
   {
      std::string h = host, part;
      for(size_t i = 0; i < h.size(); i++)          /* every level of the folder */
         if((h[i] == '/' || h[i] == '\\') && i > 2) { part = h.substr(0, i); pbx_mkdir(part.c_str()); }
      pbx_mkdir(h.c_str());
   }
   upload((char *)(dos + " /D /N").c_str());
   if(localTo.empty()) return;
   /* personal files for the BBS user (as pbxmail does for incoming mail) */
   std::vector<std::string> names;
   DirScan scan((char *)(dos + "*.*").c_str());
   for(; int(scan); scan++) names.push_back((char *)scan.name());
   if(names.empty()) return;
   File f(FN_PVTFILES_PB, fmode_rw | fmode_copen);
   if(!f.opened()) return;
   for(const std::string& n : names)
   {
      _PrivateFile pvt;
      int rec;
      f.rewind();
      for(rec = 0;; rec++) { if(f.read(&pvt, sizeof pvt) != sizeof pvt) break; if(!pvt.fname[0]) break; }
      memset(&pvt, 0, sizeof pvt);
      snprintf(pvt.fname, sizeof pvt.fname, "%s%s", dos.c_str(), n.c_str());
      snprintf(pvt.to, sizeof pvt.to, "%s", localTo.c_str());
      snprintf(pvt.from, sizeof pvt.from, "%s", user.name);
      pvt.date.today();
      f.seek(long(rec) * long(sizeof pvt));
      f.write(&pvt, sizeof pvt);
      LOG(1, "Mail #%ld: file %s for %s", num, n.c_str(), localTo.c_str());
   }
}

/* --------------------------------------------------------------- send */
void send()
{
   int c = pbx_mc_popup(S_MB_SEND_TITLE, S_MB_SEND_LIST);
   int ea = mailArea();
   if(c == 'N')
   {
      for(int a = 1; a <= MsgArea::highAreaNum(); a++)
      {
         MsgArea ma;
         if(ma.read(a) && ma.msgKind == MSG_NET && pbx_mc_can_write(ma)) { pbx_mc_post(a, nullptr); return; }
      }
      io << S_MC_NO_POST_ACCESS;
      pbx_mc_key();
      return;
   }
   if(c != 'L' && c != 'I') return;
   if(ea <= 0) { io << S_MB_NO_EMAIL; return; }
   pbx_mc_cls();
   std::string to;
   if(c == 'L')
   {
      to = trimS(pbx_mc_ask(S_MB_ASK_USER, 35, ""));
      if(to.empty()) return;
      User u;
      if(!u.search((char *)to.c_str()) && !(cfg.allowalias && u.search((char *)to.c_str(), TRUE, FALSE, TRUE)))
      {
         pbx_mc_info({ to });
         io << S_MB_NO_USER;
         return;
      }
      to = u.name;
   }
   else
   {
      if(emailAddress().empty()) { io << S_MB_NO_EMAIL; return; }
      to = trimS(pbx_mc_ask(S_MB_ASK_ADDRESS, 50, ""));   /* PB-X: 50 (longer than the 35 of Message.to: TO-ADDR kludge) */
      if(to.empty()) return;
      if(to.find('@') == std::string::npos || to.find(' ') != std::string::npos) { io << S_MB_BAD_ADDRESS; return; }
   }
   long nr = pbx_mc_post_to(ea, to);
   if(nr > 0) attach(ea, nr, c == 'L' ? to : "");
}

/* --------------------------------------------------------------- list */
void drawLine(std::vector<MailItem>& v, int i, int x, int y, bool bar, bool tmpl)
{
   pbx_mc_goto(x, y);
   if(i < 0 || i >= int(v.size())) { io << "\x1b[0m"; if(!tmpl) io.clreol(); else { for(int k = x; k < 80; k++) io << ' '; } return; }
   MailItem& it = v[size_t(i)];
   MsgArea ma;
   ma.read(it.area);
   pbx_mc_info({ std::string(1, mark(it.type)), it.who, it.subj, it.date, it.fresh ? S_MC_NEW_MARK : " ",
                 std::to_string(it.num), (char *)ma.name });
   io << (bar ? S_MB_LINE_BAR : S_MB_LINE);
   io << "\x1b[0m";
   if(!tmpl) io.clreol();
}
} // namespace

void pbx_mailbox(const std::string& data)
{
   /* "mailbox send": the send pop-up, then back to the menu;
      "mailbox sent": the list opens on the Sent folder */
   std::string arg;
   {
      std::string d = lowerS(data);
      size_t sp = d.find(' ');
      if(sp != std::string::npos) arg = trimS(d.substr(sp + 1));
      size_t sl = arg.find(' ');
      if(sl != std::string::npos) arg.resize(sl);
   }
   bool monitor = arg == "monitor";                    /* PB-X: sysop reads everyone's mail */
   if(monitor)
   {
      if(user.level < 255 && stricmp(user.name, cfg.sysopname) != 0) { io << "\r\nSysop only.\r\n"; return; }
   }
   else
   {
      static bool noticeShown = false;                 /* once per call: the monitoring notice */
      if(!noticeShown)
      {
         noticeShown = true;
         if(!pbx_mc_screen("MAILMON")) io << S_MAILMON_NOTICE;
         io << "\r\n" << S_PRESS_ENTER_TO_CONTINUE;
      }
   }
   if(arg == "send") { send(); return; }
   bool sent = arg == "sent";
   std::string keys = S_MB_KEYS;
   auto K = [&](int k, int i) { return k < 256 && i < int(keys.size()) && toupper(k) == toupper((unsigned char)keys[size_t(i)]); };
   int sel = 0;
   bool first = true;
   for(;;)
   {
      std::vector<MailItem> v = collect(sent, monitor);
      long fresh = 0;
      for(auto& it : v) if(it.fresh) fresh++;
      if(first && !sent && fresh && !monitor && !pbx_caller_set(PBX_SET_MAILLIST))   /* straight to the new mail, the oldest first */
      {
         for(int i = int(v.size()) - 1; i >= 0; i--)
         {
            if(!v[size_t(i)].fresh) continue;
            bool del = false;
            int r = pbx_mc_read_one(v[size_t(i)].area, v[size_t(i)].num, del);
            sel = i;
            if(r == 3) { pbx_mc_cls(); return; }
            if(r == 0 && !del) break;
         }
         first = false;
         continue;
      }
      first = false;
      pbx_mc_info({ sent ? S_MB_FOLDER_SENT : S_MB_FOLDER_INBOX, std::to_string(v.size()), std::to_string(fresh),
                    emailAddress(), forwardOf() });
      bool tmpl = pbx_mc_screen("MAILBOX");
      int x = 1, y1 = 3, y2 = pbx_mc_rows() - 2, yq = pbx_mc_rows();
      if(tmpl && pbx_screen_info[1].set) { x = pbx_screen_info[1].x; y1 = pbx_screen_info[1].y; }
      if(tmpl && pbx_screen_info[2].set) y2 = pbx_screen_info[2].y;
      if(tmpl && pbx_screen_info[3].set) yq = pbx_screen_info[3].y;
      if(!tmpl)
      {
         pbx_mc_goto(1, 1);
         pbx_say((char *)S_MB_HEAD, { (char *)(sent ? S_MB_FOLDER_SENT : S_MB_FOLDER_INBOX), std::to_string(v.size()), std::to_string(fresh), emailAddress() });
      }
      if(y2 < y1) y2 = y1;
      int rows = y2 - y1 + 1, top = 0;
      if(sel >= int(v.size())) sel = int(v.size()) - 1;
      if(sel < 0) sel = 0;
      if(v.empty())
      {
         pbx_mc_goto(1, yq);
         pbx_mc_info({ sent ? S_MB_FOLDER_SENT : S_MB_FOLDER_INBOX });
         if(!tmpl) io << S_MB_EMPTY;
      }
      bool redraw = true, rebuild = false;
      while(!rebuild)
      {
         if(sel < top) { top = sel; redraw = true; }
         if(sel >= top + rows) { top = sel - rows + 1; redraw = true; }
         if(redraw) { for(int r = 0; r < rows; r++) drawLine(v, top + r, x, y1 + r, top + r == sel, tmpl); redraw = false; }
         pbx_mc_goto(1, yq);
         int k = pbx_mc_key();
         int old = sel;
         if(k == MK_UP) sel--;
         else if(k == MK_DOWN) sel++;
         else if(k == MK_PGUP) sel -= rows;
         else if(k == MK_PGDN) sel += rows;
         else if(k == MK_HOME) sel = 0;
         else if(k == MK_END) sel = int(v.size()) - 1;
         else if(k == 9 || k == MK_LEFT || k == MK_RIGHT) { sent = !sent; sel = 0; rebuild = true; }
         else if(K(k, 3) || k == MK_ESC) { pbx_mc_goto(1, yq); pbx_mc_cls(); return; }
         else if(K(k, 4)) { pbx_mc_help("MAILBOXH"); rebuild = true; }
         else if(K(k, 0) && !monitor) { send(); rebuild = true; }
         else if(K(k, 2) && !monitor) { pbx_mc_goto(1, yq); forwarding(); rebuild = true; }
         else if(K(k, 5) && !monitor) { pbx_mc_cls(); download((char *)"/P"); rebuild = true; }   /* attachments = personal files */
         else if(K(k, 1) && !v.empty())
         {
            Message m;
            pbx_mc_goto(1, yq);
            io << S_MC_DELETE_ASK;
            if(io.ask(0) && m.read(v[size_t(sel)].num, v[size_t(sel)].area)) { m.remove(); io << S_MC_DELETED; }
            rebuild = true;
         }
         else if(k == 13 && !v.empty())
         {
            for(;;)                            /* the reader; N / P go through the whole mailbox */
            {
               bool del = false;
               int r = pbx_mc_read_one(v[size_t(sel)].area, v[size_t(sel)].num, del);
               v[size_t(sel)].fresh = false;
               if(r == 1 && sel + 1 < int(v.size())) { sel++; continue; }
               if(r == 2 && sel > 0) { sel--; continue; }
               if(r == 3) { pbx_mc_cls(); return; }
               break;
            }
            rebuild = true;
         }
         if(sel < 0) sel = 0;
         if(sel >= int(v.size())) sel = int(v.size()) - 1;
         if(sel != old && !redraw && !rebuild)
         {
            if(old >= top && old < top + rows) drawLine(v, old, x, y1 + old - top, false, tmpl);
            if(sel >= top && sel < top + rows) drawLine(v, sel, x, y1 + sel - top, true, tmpl);
         }
      }
   }
}

/* "You've got mail" (prompt 462): new mail to the caller in the email area or
   a netmail area since the call began, checked at most once a minute when a
   menu is shown */
void pbx_mail_notify()
{
   static std::map<int, long> seen;
   static time_t last = 0;
   time_t now = time(nullptr);
   if(user_recnr < 0 || now - last < 60) return;
   bool first = last == 0;
   last = now;
   int ea = mailArea();
   long count = 0;
   std::string from;
   for(int a = 1; a <= MsgArea::highAreaNum(); a++)
   {
      MsgArea ma;
      if(!ma.read(a) || (a != ea && ma.msgKind != MSG_NET) || !pbx_mc_can_read(ma)) continue;
      long hi = ma.highMsg();
      long was = seen.count(a) ? seen[a] : hi;
      seen[a] = hi;
      if(first || hi <= was) continue;
      for(long n : pbx_mc_numbers(a))
      {
         if(n <= was) continue;
         Message m;
         if(m.read(n, a) && m.readAccess() && pbx_mc_to_me(m) && !pbx_mc_from_me(m)) { count++; from = m.from; }
      }
   }
   if(!count) return;
   pbx_mc_info({ from, std::to_string(count) });
   io << S_MB_YOU_GOT_MAIL;
   LOG(2, "You've got mail: %ld new", count);
}
