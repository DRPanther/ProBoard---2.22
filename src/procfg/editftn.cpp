/*
 * editftn.cpp - PB-X: pbxcfg's "Internet & FidoNet" screens
 *
 *   News (Usenet)   PBX.INI [News] + [News Server N]   pbxnews, docs/NEWS.md
 *   Email           PBX.INI [Email]          pbxmail, docs/EMAIL.md
 *   FidoNet         FTN.INI [FTN] [Domains] [Mailer] [FileRequest] [Link ...]
 *                   pbxtoss / pbxbink / pbxfreq, docs/FTN.md
 *
 * The files are edited line by line: comments, other sections and keys
 * pbxcfg doesn't show are kept.  A setting left at its default isn't
 * written unless it was already in the file.  Both files hold passwords.
 */
#include "pbx_dbglog.hpp"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <string>
#include <vector>
#include <algorithm>
#include <dirent.h>
#include <tswin.hpp>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <unistd.h>
#endif
#include "listedit.hpp"
#include "procfg.hpp"
#include "pbx_platform.h"

#include "pbx_settings.hpp"
#include "addonget.hpp"
#include "pbx_newscfg.hpp"
#define Use_DynamicArrayFile
#include "area.hpp"
#include "netmail.hpp"

/* ------------------------------------------------- a line-keeping INI */

namespace {

std::string
trimS(const std::string& s)
{
   size_t a = 0, b = s.size();
   while(a < b && isspace((unsigned char)s[a])) a++;
   while(b > a && isspace((unsigned char)s[b - 1])) b--;
   return s.substr(a, b - a);
}

bool
same(const std::string& a, const std::string& b)
{
   if(a.size() != b.size()) return false;
   for(size_t i = 0; i < a.size(); i++) if(tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
   return true;
}

struct Ini
{
   struct L { std::string sec, key, val, comment, raw; };
   std::vector<L> lines;
   std::string path;

   /* value and a trailing " ; comment" (a ';' or '#' after white space, as FTN.INI's reader) */
   static void split(const std::string& v, std::string& val, std::string& comment)
   {
      for(size_t i = 1; i < v.size(); i++)
         if((v[i] == ';' || v[i] == '#') && isspace((unsigned char)v[i - 1])) { val = trimS(v.substr(0, i)); comment = v.substr(i); return; }
      val = trimS(v); comment.clear();
   }
   bool load(const std::string& dosName)
   {
      char host[1024];
      pbx_host_path((std::string(syspath) + dosName).c_str(), host, sizeof host);
#ifndef _WIN32
      pbx_resolve_case(host, sizeof host);
#endif
      path = host;
      lines.clear();
      FILE *f = fopen(host, "rb");
      if(!f) return false;
      char buf[1024];
      std::string sec;
      while(fgets(buf, sizeof buf, f))
      {
         L l;
         l.raw = buf;
         while(!l.raw.empty() && (l.raw.back() == '\n' || l.raw.back() == '\r')) l.raw.pop_back();
         std::string t = trimS(l.raw);
         if(t.size() > 1 && t[0] == '[' && t.back() == ']') sec = trimS(t.substr(1, t.size() - 2));
         else if(!t.empty() && t[0] != ';' && t[0] != '#' && t.find('=') != std::string::npos)
         {
            l.key = trimS(t.substr(0, t.find('=')));
            split(t.substr(t.find('=') + 1), l.val, l.comment);
         }
         l.sec = sec;
         lines.push_back(l);
      }
      fclose(f);
      return true;
   }
   bool save()
   {
      FILE *f = fopen(path.c_str(), "wb");
      if(!f) return false;
      for(const L& l : lines) fprintf(f, "%s\r\n", l.raw.c_str());
      return fclose(f) == 0;
   }
   bool has(const std::string& s, const std::string& k) const
   {
      for(const L& l : lines) if(!l.key.empty() && same(l.sec, s) && same(l.key, k)) return true;
      return false;
   }
   std::string get(const std::string& s, const std::string& k, const std::string& def = "") const
   {
      for(const L& l : lines) if(!l.key.empty() && same(l.sec, s) && same(l.key, k)) return l.val;
      return def;
   }
   std::vector<std::string> getAll(const std::string& s, const std::string& k) const
   {
      std::vector<std::string> v;
      for(const L& l : lines) if(!l.key.empty() && same(l.sec, s) && same(l.key, k)) v.push_back(l.val);
      return v;
   }
   static std::string rawOf(const std::string& k, const std::string& v, const std::string& comment)
   {
      std::string r = k;
      while(r.size() < 15) r += ' ';
      r += " = " + v;
      if(!comment.empty()) { while(r.size() < 34) r += ' '; r += "   " + comment; }
      return r;
   }
   int sectionEnd(const std::string& s) const     /* index after the section's last key line; -1 = no section */
   {
      int last = -1;
      for(size_t i = 0; i < lines.size(); i++)
         if(same(lines[i].sec, s)) { if(!lines[i].key.empty() || last < 0) last = int(i); }
      return last < 0 ? -1 : last + 1;
   }
   void addSection(const std::string& s)
   {
      if(sectionEnd(s) >= 0) return;
      if(!lines.empty() && !trimS(lines.back().raw).empty()) { L b; b.sec = lines.back().sec; lines.push_back(b); }
      L h; h.sec = s; h.raw = "[" + s + "]";
      lines.push_back(h);
   }
   void set(const std::string& s, const std::string& k, const std::string& v)
   {
      for(L& l : lines)
         if(!l.key.empty() && same(l.sec, s) && same(l.key, k)) { l.val = v; l.raw = rawOf(l.key, v, l.comment); return; }
      addSection(s);
      L l; l.sec = s; l.key = k; l.val = v; l.raw = rawOf(k, v, "");
      lines.insert(lines.begin() + sectionEnd(s), l);
   }
   void setAll(const std::string& s, const std::string& k, const std::vector<std::string>& vals)
   {
      int pos = -1;
      for(size_t i = 0; i < lines.size();)
         if(!lines[i].key.empty() && same(lines[i].sec, s) && same(lines[i].key, k)) { if(pos < 0) pos = int(i); lines.erase(lines.begin() + i); }
         else i++;
      if(vals.empty()) return;
      addSection(s);
      if(pos < 0) pos = sectionEnd(s);
      for(const std::string& v : vals) { L l; l.sec = s; l.key = k; l.val = v; l.raw = rawOf(k, v, ""); lines.insert(lines.begin() + pos++, l); }
   }
   std::vector<std::string> sections(const std::string& prefix) const
   {
      std::vector<std::string> v;
      for(const L& l : lines)
         if(l.key.empty() && !l.sec.empty() && l.sec.size() >= prefix.size() && same(l.sec.substr(0, prefix.size()), prefix))
         {
            bool dup = false;
            for(auto& x : v) if(same(x, l.sec)) dup = true;
            if(!dup) v.push_back(l.sec);
         }
      return v;
   }
   /* section a and the one after it (b) change places */
   void swapSections(const std::string& a, const std::string& b)
   {
      std::vector<L> la, lb, r;
      for(const L& l : lines) { if(same(l.sec, a)) la.push_back(l); if(same(l.sec, b)) lb.push_back(l); }
      bool da = false, db = false;
      for(const L& l : lines)
      {
         if(same(l.sec, a)) { if(!da) r.insert(r.end(), lb.begin(), lb.end()); da = true; }
         else if(same(l.sec, b)) { if(!db) r.insert(r.end(), la.begin(), la.end()); db = true; }
         else r.push_back(l);
      }
      lines.swap(r);
   }
   void removeSection(const std::string& s)
   {
      for(size_t i = 0; i < lines.size();) if(same(lines[i].sec, s)) lines.erase(lines.begin() + i); else i++;
   }
};

/* ------------------------------------------------ a generic settings form */

enum { K_STR, K_YES, K_CHOICE, K_PASS };   /* K_PASS: a K_STR shown as *** */

struct Item
{
   const char *label;
   const char *key;
   int kind;
   int len;                     /* K_STR: longest value */
   const char *def;             /* as written in the file ("Yes", "StartTLS", "") */
   const char **choices;        /* K_CHOICE */
};

/* the form; true if something changed */
bool
editItems(Ini& ini, const std::string& sec, const char *title, const Item *it, int n, const char *footer)
{
   struct Val { char s[256]; byte b; };                  /* (an API key can have 160 characters) */
   std::vector<Val> v(n);
   std::vector<Field> frm(n);
   int lw = 0;
   for(int i = 0; i < n; i++) if((int)strlen(it[i].label) > lw) lw = (int)strlen(it[i].label);
   for(int i = 0; i < n; i++)
   {
      std::string cur = ini.get(sec, it[i].key, it[i].def);
      memset(&v[i], 0, sizeof v[i]);
      snprintf(v[i].s, sizeof v[i].s, "%s", cur.c_str());
      if(it[i].kind == K_YES) v[i].b = !cur.empty() && strchr("YyTt1", cur[0]) ? 1 : 0;
      if(it[i].kind == K_CHOICE)
         for(int k = 0; it[i].choices[k]; k++) if(same(cur, it[i].choices[k])) v[i].b = byte(k);
      Field f;
      memset((void *)&f, 0, sizeof f);
      bool str = it[i].kind == K_STR || it[i].kind == K_PASS;
      f.type  = str ? FRM_STRING : it[i].kind == K_YES ? FRM_YESNO : FRM_CHOICE;
      f.value = str ? (void *)v[i].s : (void *)&v[i].b;
      if(it[i].kind == K_PASS) f.flags = FRM_MASK;
      f.data  = it[i].kind == K_CHOICE ? (void *)it[i].choices : NULL;
      f.len   = str ? (it[i].len > 255 ? 255 : it[i].len) : 3;
      f.width = str ? (f.len > 74 - lw - 6 ? 74 - lw - 6 : f.len) : 12;
      f.x     = lw + 6;
      f.y     = i + 2;
      frm[i]  = f;
   }
   const int most = 19;                                  /* more scrolls; the help line stays free */
   int rows = n > most ? most : n;
   int h = rows + 3 + (n > most ? 1 : 0);
   int y1 = (25 - h) / 2;
   if(y1 < 1) y1 = 1;
   FormWindow w(3, y1, 77, y1 + h - 1, 0x3F, SHADOW | BRACKETS | CENTERED_X, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.define(frm.data(), n, 0x3E, 0x4E);
   w.escKeeps = true;
   w.open();
   w.attrib(0x3F);
   w.title(title, 0x3E);
   std::string text = "\n";
   for(int i = 0; i < n; i++)
   {
      std::string l = std::string("  ") + it[i].label;
      while((int)l.size() < lw + 3) l += ' ';
      w.labels.push_back(l + ":");
      text += l + ":" + (i + 1 < n ? "\n" : "");
   }
   if(n > most) w.viewRows = rows;
   else w << text.c_str();
   tsw_showfooter(footer, BAR_NORM, BAR_HIGH);
   tsw_cursoron();
   w.process();
   tsw_cursoroff();

   /* Esc: if something changed, Save or Cancel (as ProBoard's own screens) */
   std::vector<std::string> nvs(n);
   bool changed = false;
   for(int i = 0; i < n; i++)
   {
      nvs[i] = it[i].kind == K_STR || it[i].kind == K_PASS ? trimS(v[i].s) : it[i].kind == K_YES ? (v[i].b ? "Yes" : "No") : it[i].choices[v[i].b];
      std::string old = ini.get(sec, it[i].key, it[i].def);
      if(!(it[i].kind == K_STR || it[i].kind == K_PASS ? nvs[i] == old : same(nvs[i], old))) changed = true;
   }
   if(!changed || ask_save() != 0) return false;
   for(int i = 0; i < n; i++)
   {
      std::string old = ini.get(sec, it[i].key, it[i].def);
      if(it[i].kind == K_STR || it[i].kind == K_PASS ? nvs[i] == old : same(nvs[i], old)) continue;
      ini.set(sec, it[i].key, nvs[i]);
   }
   return true;
}

/* a list of "Key = value" lines of one section as up to n strings */
bool
editList(Ini& ini, const std::string& sec, const char *key, const char *title, int n, const char *footer)
{
   std::vector<std::string> nv = ini.getAll(sec, key);
   (void)n;
   if(!edit_list(nv, title, footer)) return false;
   ini.setAll(sec, key, nv);
   return true;
}

void
saved(Ini& ini, bool changed)
{
   if(changed) pbx_logf(PBXL_NORMAL, "settings saved: %s", ini.path.c_str());
   if(changed && !ini.save())
   {
      tsw_showfooter((std::string("\x1Can't write ") + ini.path + "\x1   - press a key").c_str(), BAR_NORM, BAR_HIGH);
      KB.get();
   }
}

int
pickMenu(menu_item *items, const char *title, int x1, int y1, int x2, int y2)
{
   PopMenu menu(items, 0x70, 0x5E);
   menu.open(x1, y1, x2, y2, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
   menu.title(title, 0x5E);
   tsw_showfooter("", BAR_COLOR);
   return menu.process();
}

/* ----------------------------------------------------------- Email */

const char *relayTls[] = { "StartTLS", "TLS", "No", NULL };
const char *spamF[]    = { "None", "SpamAssassin", "Rspamd", NULL };
const char *virusF[]   = { "None", "ClamAV", NULL };
const char *delivery[] = { "Relay", "Direct", NULL };
const char *dkimHow[] = { "Direct", "Always", "No", NULL };

void
editEmail()
{
   static const Item servers[] = {
      { "Mail domain"                , "Domain"        , K_STR, 60, "", NULL },
      { "Email message area #"       , "MailArea"      , K_STR, 5 , "", NULL },
      { "Lowest level with an address","MinLevel"      , K_STR, 5 , "0", NULL },
      { "SMTP port (25)"             , "SmtpPort"      , K_STR, 5 , "0", NULL },
      { "Submission port (587)"      , "SubmissionPort", K_STR, 5 , "0", NULL },
      { "SMTPS port (465)"           , "SmtpsPort"     , K_STR, 5 , "0", NULL },
      { "POP3 port (110)"            , "Pop3Port"      , K_STR, 5 , "0", NULL },
      { "POP3S port (995)"           , "Pop3sPort"     , K_STR, 5 , "0", NULL },
      { "IMAP port (143)"            , "ImapServerPort", K_STR, 5 , "0", NULL },
      { "IMAPS port (993)"           , "ImapsPort"     , K_STR, 5 , "0", NULL },
      { "JMAP HTTPS port"            , "JmapsPort"     , K_STR, 5 , "0", NULL },
      { "JMAP plain HTTP port"       , "JmapPort"      , K_STR, 5 , "0", NULL },
      { "JMAP address (URL)"         , "JmapUrl"       , K_STR, 80, "", NULL },
      { "Listen on (empty = all)"    , "Listen"        , K_STR, 60, "", NULL },
      { "TLS certificate (PEM)"      , "CertFile"      , K_STR, 80, "", NULL },
      { "TLS private key (PEM)"      , "KeyFile"       , K_STR, 80, "", NULL },
      { "Logins only over TLS"       , "LoginNeedsTLS" , K_YES, 0 , "Yes", NULL },
      { "Largest message (KB)"       , "MaxSizeKB"     , K_STR, 8 , "10240", NULL },
      { "POP3 DELE deletes"          , "Pop3Delete"    , K_YES, 0 , "Yes", NULL },
   };
   static const Item relay[] = {
      { "Relay (smart host:port)"    , "Relay"              , K_STR, 70, "", NULL },
      { "Relay security"             , "RelayTLS"           , K_CHOICE, 0, "StartTLS", relayTls },
      { "Relay user"                 , "RelayUser"          , K_STR, 70, "", NULL },
      { "Relay password"             , "RelayPassword"      , K_STR, 70, "", NULL },
      { "Retry every (minutes)"      , "RetryMinutes"       , K_STR, 5 , "15", NULL },
      { "Give up after (hours)"      , "GiveUpHours"        , K_STR, 5 , "72", NULL },
      { "Catch-all IMAP host:port"   , "Imap"               , K_STR, 70, "", NULL },
      { "Catch-all uses TLS"         , "ImapTLS"            , K_YES, 0 , "Yes", NULL },
      { "Catch-all user"             , "ImapUser"           , K_STR, 70, "", NULL },
      { "Catch-all password"         , "ImapPassword"       , K_STR, 70, "", NULL },
      { "Folder to fetch"            , "ImapFolder"         , K_STR, 60, "INBOX", NULL },
      { "Delivered mail goes to"     , "ImapDeliveredFolder", K_STR, 60, "BBS-Delivered", NULL },
      { "Refused mail goes to"       , "ImapRejectedFolder" , K_STR, 60, "BBS-Rejected", NULL },
      { "Check every (seconds)"      , "ImapPollSeconds"    , K_STR, 6 , "120", NULL },
      { "Attachments folder"         , "AttachDir"          , K_STR, 80, "", NULL },
      { "Keep attachments (days)"    , "AttachKeepDays"     , K_STR, 5 , "30", NULL },
      { "Also forward netmail area #", "ForwardNetmailArea" , K_STR, 5 , "0", NULL },
   };
   static const Item filters[] = {
      { "Spam filter"                , "SpamFilter"     , K_CHOICE, 0, "None", spamF },
      { "Spam filter host:port"      , "SpamHost"       , K_STR, 60, "", NULL },
      { "Refuse at score (0 = never)", "SpamRejectScore", K_STR, 8 , "0", NULL },
      { "Spam subject tag"           , "SpamSubjectTag" , K_STR, 20, "[SPAM]", NULL },
      { "Virus scanner"              , "VirusFilter"    , K_CHOICE, 0, "None", virusF },
      { "Virus scanner host:port"    , "VirusHost"      , K_STR, 60, "", NULL },
   };
   static const Item sending[] = {
      { "Send mail through"          , "Delivery"       , K_CHOICE, 0, "Relay", delivery },
      { "DNS servers (empty=system)" , "DnsServers"     , K_STR, 70, "", NULL },
      { "EHLO name (empty=domain)"   , "HeloName"       , K_STR, 60, "", NULL },
      { "Check DANE (TLSA)"          , "DANE"           , K_YES, 0 , "Yes", NULL },
      { "Follow MTA-STS policies"    , "MTASTS"         , K_YES, 0 , "Yes", NULL },
      { "CA list (PEM, empty=default)","CaFile"         , K_STR, 80, "", NULL },
      { "Warn when CA list older (days)","CaWarnDays"   , K_STR, 5 , "45", NULL },
      { "Sign mail (DKIM)"           , "DKIM"           , K_CHOICE, 0, "Direct", dkimHow },
      { "DKIM selector"              , "DkimSelector"   , K_STR, 40, "pbx", NULL },
      { "DKIM key (empty=DKIM.KEY)"  , "DkimKeyFile"    , K_STR, 80, "", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'S', 6, 6, "     Servers and security" },
         { 'R', 6, 6, "     Relay and catch-all mailbox" },
         { 'D', 6, 6, "     Sending: relay or direct" },
         { 'F', 6, 6, "     Spam and virus filters" },
         { 'N', 6, 6, "     Who may send netmail by email" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "Email (PBX.INI [Email], PBXMAIL)", 36, 12, 76, 18);
      if(c < 1) break;
      Ini ini;
      ini.load("PBX.INI");
      bool ch = false;
      const char *foot = "Ports: 0 = off.  Restart PBXMAIL to use changes.  See docs\\EMAIL.md";
      if(c == 1) ch = editItems(ini, "Email", "Email - servers and security", servers, sizeof servers / sizeof *servers, foot);
      if(c == 2) ch = editItems(ini, "Email", "Email - relay and catch-all mailbox", relay, sizeof relay / sizeof *relay,
                                "Relay: sends mail out.  Catch-all: the mailbox at your web host");
      if(c == 3) ch = editItems(ini, "Email", "Email - sending: relay or direct", sending, sizeof sending / sizeof *sending,
                                "Direct = straight to their mail server, port 25.  CA list: tools\\pbxcaupd.py");
      if(c == 5) ch = editList(ini, "Email", "NetmailFrom", "Who may send netmail by email", 20,
                               "<email address>; <name on the netmail>    e.g.  me@gmail.com; Joe Sysop");
      if(c == 4) ch = editItems(ini, "Email", "Email - spam and virus filters", filters, sizeof filters / sizeof *filters,
                                "spamd 783, rspamd 11333, clamd 3310.  Filter down: mail still gets in");
      saved(ini, ch);
   }
}

/* ---------------------------------------------------------- FidoNet */

const char *packers[]  = { "ZIP", "None", NULL };
const char *md5s[]     = { "Yes", "No", "Required", NULL };
const char *noyes[]    = { "No", "Yes", NULL };
const char *tapDetect[] = { "Yes", "Always", "No", NULL };   /* Yes = terminals that answer tapquery */
const char *sendModes[] = { "Immediately", "AtLogoff", "ByEvent", NULL };
const char *fboxes[]   = { "No", "Hold", "Crash", NULL };
const char *ips[]      = { "Any", "4", "6", NULL };
const char *flavours[] = { "Normal", "Crash", "Hold", "Direct", NULL };
const char *sessions[] = { "Binkp", "FTP", "Directory", NULL };
const char *escapes[]  = { "Auto", "Legacy", "Modern", NULL };

std::vector<std::string> g_links;
std::vector<std::string> g_linkNames;

void
linkLine(int i, int x, int y)
{
   std::string s = g_links[i].substr(5);
   while(s.size() < 26) s += ' ';
   s += g_linkNames[i];
   if(s.size() > 58) s.resize(58);
   tsw_maputs(x + 1, y, 0x5F, s.c_str());
}

const char *nameKinds[] = { "Auto", "Real name", "Handle", "Handle or real name", "Free", NULL };

const char *sysopKinds[] = { "Auto", "Yes", "No", NULL };       /* Auto: a node yes, a point no */
const char *newAreaHow[] = { "No", "Yes", "Pass-through", NULL };

/* areas made by pbxtoss (src/ftn/autoarea.cpp); a link's own setting wins */
static const Item g_newAreas[] = {
   { "Make message areas"         , "CreateAreas"    , K_CHOICE, 0 , "No", newAreaHow },
   { "... in message group"       , "MsgGroup"       , K_STR, 40, "", NULL },
   { "... level to read, list"    , "ReadLevel"      , K_STR, 5 , "25", NULL },
   { "... level to write"         , "WriteLevel"     , K_STR, 5 , "25", NULL },
   { "... sysop level"            , "SysopLevel"     , K_STR, 5 , "255", NULL },
   { "... name of the writer"     , "Names"          , K_CHOICE, 0, "Auto", nameKinds },
   { "... messages kept (0 = all)", "MaxMsgs"        , K_STR, 5 , "0", NULL },
   { "... days kept (0 = all)"    , "KillDays"       , K_STR, 5 , "0", NULL },
   { "... folder"                 , "MsgFolder"      , K_STR, 60, "", NULL },
   { "... origin line"            , "Origin"         , K_STR, 58, "", NULL },
   { "Make file areas"            , "CreateFileAreas", K_YES, 0 , "No", NULL },
   { "... in file group"          , "FileGroup"      , K_STR, 40, "", NULL },
   { "... level"                  , "FileLevel"      , K_STR, 5 , "25", NULL },
   { "... folder"                 , "FileFolder"     , K_STR, 60, "", NULL },
};
static const int g_newAreasN = sizeof g_newAreas / sizeof *g_newAreas;

/* the same for one link: what it doesn't set shows as [New Areas] has it */
static bool
editNewAreasOf(Ini& ini, const std::string& sec)
{
   std::vector<Item> it(g_newAreas, g_newAreas + g_newAreasN);
   std::vector<std::string> def(g_newAreasN);
   for(int i = 0; i < g_newAreasN; i++)
   {
      def[i] = ini.get("New Areas", it[i].key, it[i].def);
      it[i].def = def[i].c_str();
   }
   return editItems(ini, sec, ("Link " + sec.substr(5) + " - new areas").c_str(), it.data(), g_newAreasN,
                    "Name Auto: real names in FidoNet, handles elsewhere.  Group empty: the domain");
}

void
editLink(Ini& ini, const std::string& sec)
{
   static const Item main[] = {
      { "Name"                       , "Name"           , K_STR, 60, "", NULL },
      { "Active"                     , "Active"         , K_YES, 0 , "Yes", NULL },
      { "Our address to it (empty=auto)","Aka"          , K_STR, 40, "", NULL },
      { "Session type"               , "Session"        , K_CHOICE, 0, "Binkp", sessions },
      { "Binkp host:port (empty=no calls)", "Host", K_STR, 70, "", NULL },
      { "Session password"           , "SessionPassword", K_STR, 40, "", NULL },
      { "Packet password (8)"        , "PacketPassword" , K_STR, 8 , "", NULL },
      { "AreaFix password"           , "AreaFixPassword", K_STR, 40, "", NULL },
      { "Area manager's name there"  , "AreaManager"    , K_STR, 35, "AreaFix", NULL },
      { "TIC password"               , "TicPassword"    , K_STR, 40, "", NULL },
      { "CRAM-MD5"                   , "CramMD5"        , K_CHOICE, 0, "Yes", md5s },
      { "Packer"                     , "Packer"         , K_CHOICE, 0, "ZIP", packers },
      { "File box"                   , "FileBox"        , K_CHOICE, 0, "No", fboxes },
      { "File box folder (empty=auto)","FileBoxDir"     , K_STR, 70, "", NULL },
      { "Uplink"                     , "Uplink"         , K_YES, 0 , "No", NULL },
      { "May take sysop echoes"      , "Sysop"          , K_CHOICE, 0, "Auto", sysopKinds },
      { "Max packet (KB)"            , "MaxPktKB"       , K_STR, 6 , "512", NULL },
      { "Max bundle (KB)"            , "MaxArcKB"       , K_STR, 6 , "2048", NULL },
      { "IP version"                 , "IP"             , K_CHOICE, 0, "Any", ips },
      { "Mail flavour"               , "Flavour"        , K_CHOICE, 0, "Normal", flavours },
   };
   static const Item more[] = {
      { "Hide AKAs"                  , "HideAkas"       , K_YES, 0 , "No", NULL },
      { "Timeout (seconds, 0=default)","Timeout"        , K_STR, 5 , "0", NULL },
      { "Block size (0 = default)"   , "BlockSize"      , K_STR, 5 , "0", NULL },
      { "File name escaping"         , "Escape"         , K_CHOICE, 0, "Auto", escapes },
      { "Upload limit (KB/s, 0=none)", "UploadLimitKB"  , K_STR, 6 , "0", NULL },
      { "Download limit (KB/s)"      , "DownloadLimitKB", K_STR, 6 , "0", NULL },
      { "Crash limiter (KB, 0=off)"  , "CrashLimitKB"   , K_STR, 6 , "0", NULL },
      { "FTP host[:port]"            , "FtpHost"        , K_STR, 60, "", NULL },
      { "FTP login"                  , "FtpUser"        , K_STR, 40, "", NULL },
      { "FTP password"               , "FtpPassword"    , K_STR, 40, "", NULL },
      { "FTP in folder (theirs->us)" , "FtpInDir"       , K_STR, 60, "", NULL },
      { "FTP out folder (us->them)"  , "FtpOutDir"      , K_STR, 60, "", NULL },
      { "Passive FTP"                , "FtpPassive"     , K_YES, 0 , "Yes", NULL },
      { "Directory in (theirs->us)"  , "DirIn"          , K_STR, 70, "", NULL },
      { "Directory out (us->them)"   , "DirOut"         , K_STR, 70, "", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'M', 6, 6, "     Main settings" },
         { 'B', 6, 6, "     Binkp options, FTP, directory" },
         { 'R', 6, 6, "     Netmail routes" },
         { 'N', 6, 6, "     New areas (message, file)" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, sec.c_str(), 34, 12, 76, 17);
      if(c < 1) break;
      bool ch = false;
      if(c == 1) ch = editItems(ini, sec, ("Link " + sec.substr(5) + " - main").c_str(), main, sizeof main / sizeof *main,
                                "Passwords as the link has them.  No host: the link calls us");
      if(c == 2) ch = editItems(ini, sec, ("Link " + sec.substr(5) + " - options").c_str(), more, sizeof more / sizeof *more,
                                "As Mystic's echomail node.  FTP / Directory only when Session type says so");
      if(c == 3) ch = editList(ini, sec, "Route", ("Link " + sec.substr(5) + " - netmail routes").c_str(), 8,
                               "Address patterns whose netmail goes via this link, e.g. 7777:*  or  1:*");
      if(c == 4) ch = editNewAreasOf(ini, sec);
      saved(ini, ch);
   }
}

/* a small box that asks for one line; Enter = that; "" = Esc or nothing */
static std::string
askLine(const char *title, const char *label, const char *hint, const std::string& def, int len = 60)
{
   char v[256];
   snprintf(v, sizeof v, "%s", def.c_str());
   int lw = int(strlen(label));
   Field f[1];
   memset((void *)f, 0, sizeof f);
   f[0].type = FRM_STRING; f[0].value = v; f[0].len = len; f[0].width = 56 - lw; f[0].x = lw + 6; f[0].y = 2;
   FormWindow w(8, 10, 72, 13, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   KEY keys[] = { KEY_ENT, 0 };
   w.define(f, 1, 0x3E, 0x4E, keys);
   w.open();
   w.attrib(0x3F);
   w.title(title, 0x3E);
   w << "\n  " << label << ":";
   tsw_showfooter(hint, BAR_NORM, BAR_HIGH);
   tsw_cursoron();
   int r = w.process();
   tsw_cursoroff();
   return r == ED_HOT ? trimS(v) : std::string();
}

/* the address of a new link -> its section, "" = none */
static std::string
newLinkSection(Ini& ini)
{
   std::string a = askLine("New link", "Address", "The link's address with its domain, e.g. 7777:1/0@sstest", "", 40);
   if(a.empty()) return "";
   std::string sec = "Link " + a;
   if(ini.sectionEnd(sec) >= 0) { tsw_beep(); return ""; }
   return sec;
}

static void
setLinkAddress(Ini& ini, const std::string& sec)
{
   std::string a = sec.substr(5);
   size_t at = a.find('@');
   ini.set(sec, "Address", at == std::string::npos ? a : a.substr(0, at));
   if(at != std::string::npos || !ini.get(sec, "Domain").empty()) ini.set(sec, "Domain", at == std::string::npos ? "" : a.substr(at + 1));
}

void
editLinks(Ini& ini)
{
   static std::vector<Ini::L> clip;                     /* Alt-C */
   KEY hot[] = { KEY_INS, KEY_DEL, KEY_ALTC, KEY_CTLP, KEY_ALTU, KEY_ALTD, 0 };
   int at = 0;
   for(;;)
   {
      g_links = ini.sections("Link ");
      g_linkNames.clear();
      for(auto& s : g_links) g_linkNames.push_back(ini.get(s, "Name"));
      int n = int(g_links.size());
      SelectWindow sw(n, 0x70, linkLine, 0, NULL, hot);
      sw.open(10, 5, 72, 20, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
      sw.title("Links (FTN.INI [Link ...])", 0x5E);
      if(at >= n) at = n - 1;
      if(at < 0) at = 0;
      sw.current = at;
      tsw_showfooter("\x1<Ins>\x1 Add \x1<Del>\x1 Del \x1<Enter>\x1 Edit \x1<AltC>\x1 Copy \x1<CtrlP>\x1 Paste \x1<AltU>\x1/\x1<AltD>\x1 Move", BAR_NORM, BAR_HIGH);
      int c = sw.process();
      at = sw.current;
      bool on = at >= 0 && at < n;
      if(c == SL_ESC) break;
      if(c == SL_HOTKEY)
      {
         switch(sw.hotkey)
         {
            case KEY_INS:
            {
               std::string sec = newLinkSection(ini);
               if(sec.empty()) break;
               ini.addSection(sec);
               setLinkAddress(ini, sec);
               ini.set(sec, "Name", "");
               saved(ini, true);
               editLink(ini, sec);
               at = n;
               break;
            }
            case KEY_DEL:
               if(on && ask_confirm((char *)("Remove " + g_links[at] + "?").c_str()))
               {
                  ini.removeSection(g_links[at]);
                  saved(ini, true);
               }
               break;
            case KEY_ALTC:
               if(!on) break;
               clip.clear();
               for(const Ini::L& l : ini.lines) if(same(l.sec, g_links[at])) clip.push_back(l);
               tsw_showfooter(("Copied: " + g_links[at] + " - Ctrl-P makes a link like it.  Press a key").c_str(), BAR_COLOR);
               KB.get();
               break;
            case KEY_CTLP:
            {
               if(clip.empty()) { tsw_beep(); break; }
               std::string sec = newLinkSection(ini);
               if(sec.empty()) break;
               ini.addSection(sec);
               for(Ini::L l : clip) if(!l.key.empty()) { l.sec = sec; ini.lines.push_back(l); }
               setLinkAddress(ini, sec);
               saved(ini, true);
               editLink(ini, sec);
               at = n;
               break;
            }
            case KEY_ALTU: if(on && at > 0)     { ini.swapSections(g_links[at - 1], g_links[at]); at--; saved(ini, true); } break;
            case KEY_ALTD: if(on && at < n - 1) { ini.swapSections(g_links[at], g_links[at + 1]); at++; saved(ini, true); } break;
         }
         continue;
      }
      if(c >= 0 && c < n) editLink(ini, g_links[c]);
   }
}

/* ---- domains: "Domain = <name> <zones...>" as two fields ---- */

static std::vector<std::string> g_domains;

static void
splitDomain(const std::string& s, std::string& name, std::string& zones)
{
   size_t a = s.find_first_of(" \t");
   name = trimS(s.substr(0, a));
   zones = a == std::string::npos ? "" : trimS(s.substr(a));
}

static void
domainLine(int i, int x, int y)
{
   std::string n, z;
   splitDomain(g_domains[i], n, z);
   char b[80];
   snprintf(b, sizeof b, "%-14.14s  %-40.40s", n.c_str(), z.c_str());
   tsw_maputs(x + 1, y, 0x5F, b);
}

/* false = Esc without a change */
static bool
domainForm(std::string& line)
{
   std::string n, z;
   splitDomain(line, n, z);
   char name[9], zones[121];
   snprintf(name, sizeof name, "%s", n.c_str());
   snprintf(zones, sizeof zones, "%s", z.c_str());
   Field f[2];
   memset((void *)f, 0, sizeof f);
   f[0].type = f[1].type = FRM_STRING;
   f[0].value = name;  f[0].len = 8;   f[0].width = 9;  f[0].x = 14; f[0].y = 2;
   f[1].value = zones; f[1].len = 120; f[1].width = 44; f[1].x = 14; f[1].y = 3;
   static void (*help)(int) = [](int i) {
      tsw_showfooter(i == 0 ? "The network's name, 8 letters at most, e.g. fidonet" : "Its zone or zones with spaces between them, e.g. 1 2 3 4", BAR_COLOR);
   };
   FormWindow w(9, 9, 71, 13, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.define(f, 2, 0x3E, 0x4E, NULL, help);
   w.open();
   w.attrib(0x3F);
   w.title("Domain", 0x3E);
   w << "\n  Domain   :\n  Zone(s)  :";
   tsw_cursoron();
   for(;;)
   {
      w.process();
      n = trimS(name); z.clear();
      for(const char *p = zones; *p; p++) z += *p == ',' ? ' ' : *p;
      z = trimS(z);
      if(n.empty() && z.empty()) break;
      if(!n.empty() && n.find_first_of(" \t") == std::string::npos && !z.empty() && z.find_first_not_of("0123456789 ") == std::string::npos) break;
      tsw_showfooter("A domain needs a name without spaces, and numbers as zones - press a key", BAR_COLOR);
      tsw_beep();
      KB.get();
   }
   tsw_cursoroff();
   std::string nv = n.empty() ? "" : n + " " + z;
   std::string on, oz;
   splitDomain(line, on, oz);
   if(on == n && oz == z) return false;
   line = nv;
   return true;
}

static bool
editDomains(Ini& ini)
{
   g_domains = ini.getAll("Domains", "Domain");
   std::vector<std::string> old = g_domains;
   KEY hot[] = { KEY_INS, KEY_DEL, KEY_ALTU, KEY_ALTD, 0 };
   int at = 0;
   for(;;)
   {
      int n = int(g_domains.size());
      SelectWindow sw(n, 0x70, domainLine, 0, NULL, hot);
      sw.open(10, 6, 71, 19, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
      sw.title("Domain          Zone(s)", 0x5E);
      if(at >= n) at = n - 1;
      if(at < 0) at = 0;
      sw.current = at;
      tsw_showfooter("\x1<Ins>\x1 Add \x1<Del>\x1 Remove \x1<Enter>\x1 Edit \x1<AltU>\x1/\x1<AltD>\x1 Move", BAR_NORM, BAR_HIGH);
      int c = sw.process();
      at = sw.current;
      if(c == SL_ESC) break;
      bool on = at >= 0 && at < n;
      if(c == SL_HOTKEY)
      {
         if(sw.hotkey == KEY_INS) { std::string s; if(domainForm(s) && !s.empty()) { g_domains.push_back(s); at = n; } }
         if(sw.hotkey == KEY_DEL && on && ask_confirm((char *)("Remove " + g_domains[at] + "?").c_str())) g_domains.erase(g_domains.begin() + at);
         if(sw.hotkey == KEY_ALTU && on && at > 0)     { std::swap(g_domains[at], g_domains[at - 1]); at--; }
         if(sw.hotkey == KEY_ALTD && on && at < n - 1) { std::swap(g_domains[at], g_domains[at + 1]); at++; }
         continue;
      }
      if(c >= 0 && c < n && domainForm(g_domains[c]) && g_domains[c].empty()) g_domains.erase(g_domains.begin() + c);
   }
   if(g_domains == old) return false;
   ini.setAll("Domains", "Domain", g_domains);
   return true;
}

/* [FTN] PrimaryAka: the address other systems see first */
static bool
editPrimaryAka(Ini& ini)
{
   std::vector<std::string> v = { "(automatic)" };
   for(int i = 0; i < num_aka; i++)
   {
      char b[64];
      snprintf(b, sizeof b, akas[i].point ? "%d:%d/%d.%d" : "%d:%d/%d", akas[i].zone, akas[i].net, akas[i].node, akas[i].point);
      v.push_back(b);
   }
   std::vector<const char *> ch;
   for(auto& s : v) ch.push_back(s.c_str());
   ch.push_back(NULL);
   Item it[] = { { "Primary address (AKA)", "PrimaryAka", K_CHOICE, 0, "(automatic)", ch.data() } };
   return editItems(ini, "FTN", "Primary address", it, 1, "Shown first to a link without Hide AKAs.  Automatic: the one for that link");
}

void
editFtn()
{
   static const Item general[] = {
      { "Sysop name"                 , "SysopName"  , K_STR, 35, "", NULL },
      { "BBS name"                   , "BBSName"    , K_STR, 60, "", NULL },
      { "Inbound"                    , "Inbound"    , K_STR, 70, "FTN\\IN", NULL },
      { "Unsecure inbound"           , "Unsecure"   , K_STR, 70, "FTN\\IN\\UNSECURE", NULL },
      { "Outbound (BSO)"             , "Outbound"   , K_STR, 70, "FTN\\OUT", NULL },
      { "File boxes"                 , "FileBoxes"  , K_STR, 70, "FTN\\FILEBOX", NULL },
      { "Temp"                       , "Temp"       , K_STR, 70, "FTN\\TEMP", NULL },
      { "Work folder"                , "WorkDir"    , K_STR, 70, "FTN", NULL },
      { "Log"                        , "Log"        , K_STR, 70, "FTN\\PBXFTN.LOG", NULL },
      { "Nodelists folder"           , "Nodelists"  , K_STR, 70, "", NULL },
      { "New nodelists also from"    , "NodelistFrom", K_STR, 200, "", NULL },
      { "Netmail area #"             , "NetmailArea", K_STR, 5 , "0", NULL },
      { "Bad mail area # (empty=none)","BadArea"    , K_STR, 5 , "", NULL },
      { "Dupes area # (empty=none)"  , "DupeArea"   , K_STR, 5 , "", NULL },
      { "Keep dupe records (days)"   , "DupeDays"   , K_STR, 5 , "30", NULL },
      { "AreaFix: next uplink after days", "RequestDays", K_STR, 3 , "2", NULL },
      { "Default packer"             , "Packer"     , K_CHOICE, 0, "ZIP", packers },
      { "Echo list (AREAS.BBS)"      , "AreasFile"  , K_STR, 70, "", NULL },
      { "File echo list"             , "FileEchoesFile", K_STR, 70, "", NULL },
   };
   static const Item mailer[] = {
      { "pbxd answers binkp calls"   , "AnswerCalls"   , K_CHOICE, 0, "No", noyes },
      { "Binkp port(s) (24554 24556)", "Port"          , K_STR, 40, "24554", NULL },
      { "After mail arrives, run"    , "AfterReceive"  , K_STR, 70, "pbxtoss toss", NULL },
      { "Send posted mail"           , "SendMail"      , K_CHOICE, 0, "Immediately", sendModes },
      { "  By event: every N minutes", "SendEvery"     , K_STR, 5 , "0", NULL },
      { "  Sending runs"             , "SendCommand"   , K_STR, 70, "pbxtoss scan & pbxbink poll", NULL },
      { "Listen on (empty = all)"    , "Listen"        , K_STR, 60, "", NULL },
      { "Location"                   , "Location"      , K_STR, 60, "Somewhere", NULL },
      { "Node info"                  , "NodeInfo"      , K_STR, 60, "115200,TCP,BINKP", NULL },
      { "Session timeout"            , "Timeout"       , K_STR, 8 , "5m", NULL },
      { "Connect timeout"            , "ConnectTimeout", K_STR, 8 , "1m", NULL },
      { "Tries before holding"       , "Try"           , K_STR, 5 , "10", NULL },
      { "Hold after tries"           , "Hold"          , K_STR, 8 , "10m", NULL },
      { "Call delay (seconds)"       , "CallDelay"     , K_STR, 6 , "60", NULL },
      { "Rescan delay (seconds)"     , "RescanDelay"   , K_STR, 6 , "60", NULL },
      { "Most calls in"              , "MaxServers"    , K_STR, 3 , "4", NULL },
      { "Most calls out"             , "MaxClients"    , K_STR, 3 , "4", NULL },
      { "Log level"                  , "LogLevel"      , K_STR, 2 , "4", NULL },
      { "Screen log level"           , "ConLog"        , K_STR, 2 , "4", NULL },
   };
   static const Item freq[] = {
      { "Answer file requests"       , "Enabled" , K_YES, 0 , "Yes", NULL },
      { "Highest file area level"    , "Level"   , K_STR, 5 , "10", NULL },
      { "Most files per request"     , "MaxFiles", K_STR, 5 , "10", NULL },
      { "Most MB per request"        , "MaxMB"   , K_STR, 6 , "50", NULL },
      { "Answer unknown systems"     , "Unsecure", K_YES, 0 , "Yes", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'G', 6, 6, "     General and folders" },
         { 'D', 6, 6, "     Domains (zones)" },
         { 'L', 6, 6, "     Links" },
         { 'M', 6, 6, "     Mailer (binkp)" },
         { 'F', 6, 6, "     File requests" },
         { 'A', 6, 6, "     Magic file request names" },
         { 'N', 6, 6, "     New areas from links" },
         { 'T', 6, 6, "     Netmail: read, write, reply" },
         { 'E', 6, 6, "     Echoes: pass-through, links" },
         { 'I', 6, 6, "     File echoes: pass-through, links" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "FidoNet (FTN.INI)", 34, 9, 76, 20);
      if(c < 1) break;
      if(c == 8) { netmail_menu(); continue; }
      if(c == 9 || c == 10) { edit_echoes(c == 10); continue; }
      Ini ini;
      if(!ini.load("FTN.INI"))
      {
         if(!ask_confirm((char *)"FTN.INI isn't there yet - make it?")) continue;
         ini.set("FTN", "SysopName", "");
      }
      bool ch = false;
      const char *foot = "Relative folders: under the system folder.  'pbxtoss config' checks";
      switch(c)
      {
         case 1: ch = editItems(ini, "FTN", "FidoNet - general", general, sizeof general / sizeof *general, foot); break;
         case 2:
         {
            menu_item dom[] = {
               { 'D', 6, 6, "     Domains and their zones" },
               { 'P', 6, 6, "     Primary address (AKA)" },
               { 'A', 6, 6, "     Our addresses (AKAs)" },
               { 0, 0, 0, NULL }
            };
            int k = pickMenu(dom, "Domains (zones)", 38, 13, 74, 17);
            if(k == 1) ch = editDomains(ini);
            if(k == 2) ch = editPrimaryAka(ini);
            if(k == 3) edit_akas();
            break;
         }
         case 3: editLinks(ini); break;
         case 4: ch = editItems(ini, "Mailer", "FidoNet - mailer (binkd)", mailer, sizeof mailer / sizeof *mailer,
                                "Times: seconds, or with m / h.  pbxbink writes DATA\\BINKD.CFG from these"); break;
         case 5: ch = editItems(ini, "FileRequest", "FidoNet - file requests", freq, sizeof freq / sizeof *freq,
                                "Files from file areas up to this level; FILESIDX.PB is searched"); break;
         case 6: ch = editList(ini, "FileRequest", "Magic", "FidoNet - magic names", 10,
                               "<NAME> <file> [password], e.g.  FILES C:\\PB\\ALLFILES.TXT"); break;
         case 7: ch = editItems(ini, "New Areas", "FidoNet - new areas from links", g_newAreas, g_newAreasN,
                                "Pass-through: a new echo goes to the links below us, not in the BBS.  Links can differ"); break;
      }
      saved(ini, ch);
   }
}

/* ------------------------------------------------------------ News */
/* PBX.INI [News] (general) and [News Server N] (one per server); see
   src/pb2/pbx_newscfg.hpp and docs/NEWS.md                               */

std::vector<std::string> g_newsSecs;          /* "News Server 1" ...       */
std::vector<std::string> g_newsLines;

void
newsLine(int i, int x, int y)
{
   std::string s = g_newsLines[i];
   if(s.size() > 58) s.resize(58);
   tsw_maputs(x + 1, y, 0x5F, s.c_str());
}

/* the server sections, renumbered 1..n in file order after a removal */
void
newsRenumber(Ini& ini)
{
   std::vector<std::string> secs = ini.sections("News Server ");
   for(size_t i = 0; i < secs.size(); i++)
   {
      std::string want = "News Server " + std::to_string(i + 1);
      if(same(secs[i], want)) continue;
      for(auto& l : ini.lines)
         if(same(l.sec, secs[i]))
         {
            l.sec = want;
            if(l.key.empty() && !trimS(l.raw).empty() && trimS(l.raw)[0] == '[') l.raw = "[" + want + "]";
         }
   }
}

/* run "pbxnews <args>" (next to pbxcfg) and give back what it printed */
std::string
runPbxnews(const std::string& args)
{
   char self[1024] = "";
#ifdef _WIN32
   GetModuleFileNameA(NULL, self, sizeof self);
#else
   ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
   if(n > 0) self[n] = 0;
#endif
   std::string dir = self;
   size_t sl = dir.find_last_of("\\/");
   dir = sl == std::string::npos ? std::string(".") : dir.substr(0, sl);
   char sys[1024];
   pbx_host_path(syspath, sys, sizeof sys);
   std::string sd = sys;
   while(sd.size() > 3 && (sd.back() == '\\' || sd.back() == '/')) sd.pop_back();
#ifdef _WIN32
   std::string cmd = "\"\"" + dir + "\\pbxnews.exe\" -D\"" + sd + "\" " + args + " 2>&1\"";
   FILE *p = _popen(cmd.c_str(), "r");
#else
   std::string cmd = "\"" + dir + "/pbxnews\" -D\"" + sd + "\" " + args + " 2>&1";
   FILE *p = popen(cmd.c_str(), "r");
#endif
   if(!p) return "can't start pbxnews";
   std::string out;
   char buf[512];
   while(fgets(buf, sizeof buf, p)) out += buf;
#ifdef _WIN32
   _pclose(p);
#else
   pclose(p);
#endif
   return out;
}

/* a window with some lines of text; waits for a key */
void
showText(const char *title, const std::string& text)
{
   std::vector<std::string> l;
   size_t p = 0;
   while(p < text.size())
   {
      size_t e = text.find('\n', p);
      if(e == std::string::npos) e = text.size();
      std::string x = text.substr(p, e - p);
      while(!x.empty() && x.back() == '\r') x.pop_back();
      if(x.size() > 68) x.resize(68);
      l.push_back(x);
      p = e + 1;
   }
   if(l.size() > 16) l.erase(l.begin(), l.end() - 16);
   int h = int(l.size()) + 3;
   Window w(4, (25 - h) / 2, 76, (25 - h) / 2 + h - 1, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.open();
   w.title(title, 0x3E);
   w << "\n";
   for(auto& x : l) { w << " "; w << x.c_str(); w << "\n"; }
   tsw_showfooter("Press a key", BAR_NORM, BAR_HIGH);
   KB.get();
}

/* ----------------------------------------- the server's newsgroup list */

struct GRow { std::string name, desc; long count; };
std::vector<GRow>       g_grp;          /* every group the server has (GROUPS<n>.TXT) */
std::vector<int>        g_view;         /* the ones the filter lets through */
std::vector<std::string> g_subNames;    /* groups this server is linked to */

bool
isSub(const std::string& g)
{
   for(auto& x : g_subNames) if(same(x, g)) return true;
   return false;
}

void
groupLine(int i, int x, int y)
{
   const GRow& r = g_grp[g_view[i]];
   std::string l = isSub(r.name) ? "\xFE " : "  ";
   std::string n = r.name;
   if(n.size() > 38) n = n.substr(0, 37) + "~";
   l += n;
   while(l.size() < 41) l += ' ';
   char c[16];
   snprintf(c, sizeof c, "%8ld ", r.count);
   l += c;
   l += r.desc;
   if(l.size() > 72) l.resize(72);
   while(l.size() < 72) l += ' ';
   tsw_maputs(x + 1, y, 0x5F, l.c_str());
}

/* * and ? wildcards, no case */
bool
wildMatch(const char *p, const char *s)
{
   for(; *p; p++, s++)
   {
      if(*p == '*')
      {
         while(p[1] == '*') p++;
         if(!p[1]) return true;
         for(; *s; s++) if(wildMatch(p + 1, s)) return true;
         return false;
      }
      if(!*s) return false;
      if(*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s)) return false;
   }
   return !*s;
}

/* the filter: words separated by spaces or commas; a word with * or ? is a
   wildcard for the group name, any other word is looked for in the name and
   the description.  A group shows if any word matches (no words: all). */
bool
filterHit(const GRow& r, const std::vector<std::string>& words)
{
   if(words.empty()) return true;
   for(const std::string& w : words)
   {
      if(w.find_first_of("*?") != std::string::npos) { if(wildMatch(w.c_str(), r.name.c_str())) return true; continue; }
      std::string lw = w, ln = r.name, ld = r.desc;
      for(char& c : lw) c = char(tolower((unsigned char)c));
      for(char& c : ln) c = char(tolower((unsigned char)c));
      for(char& c : ld) c = char(tolower((unsigned char)c));
      if(ln.find(lw) != std::string::npos || ld.find(lw) != std::string::npos) return true;
   }
   return false;
}

std::string
groupsFile(const std::string& n)
{
   std::string d = pbx_data_dir() ? pbx_data_dir() : "";
   if(d.empty()) { char h[1024]; pbx_host_path(syspath, h, sizeof h); d = h; }
   if(!d.empty() && d.back() != '/' && d.back() != '\\')
#ifdef _WIN32
      d += '\\';
#else
      d += '/';
#endif
#ifdef _WIN32
   return d + "NEWS\\GROUPS" + n + ".TXT";
#else
   return d + "NEWS/GROUPS" + n + ".TXT";
#endif
}

bool
loadGroups(const std::string& n)
{
   g_grp.clear();
   FILE *f = fopen(groupsFile(n).c_str(), "rb");
   if(!f) return false;
   char buf[2048];
   while(fgets(buf, sizeof buf, f))
   {
      std::string l = buf;
      while(!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
      std::vector<std::string> c;
      size_t p = 0;
      for(int k = 0; k < 4; k++) { size_t t = l.find('\t', p); if(t == std::string::npos) break; c.push_back(l.substr(p, t - p)); p = t + 1; }
      c.push_back(p <= l.size() ? l.substr(p) : "");
      if(c.empty() || c[0].empty()) continue;
      GRow r;
      r.name = c[0];
      long hi = c.size() > 1 ? atol(c[1].c_str()) : 0, lo = c.size() > 2 ? atol(c[2].c_str()) : 0;
      r.count = hi >= lo && hi > 0 ? hi - lo + 1 : 0;
      r.desc = c.size() > 4 ? c[4] : "";
      g_grp.push_back(r);
   }
   fclose(f);
   std::sort(g_grp.begin(), g_grp.end(), [](const GRow& a, const GRow& b) { return a.name < b.name; });
   return true;
}

/* ------------------------------- subscribing to a group (task 6) */

/* PBX.INI [Messages] DefaultFormat -> MSGBASE_* (default JAM) */
uint8_t
defaultMsgFormat()
{
   PbxSettings st;
   st.load(syspath);
   std::string f = st.get("Messages", "DefaultFormat", "JAM");
   if(same(f, "Hudson")) return MSGBASE_HUDSON;
   if(same(f, "Squish")) return MSGBASE_SQUISH;
   if(same(f, "MSG") || same(f, "Fido *.MSG")) return MSGBASE_SDM;
   return MSGBASE_JAM;
}

/* the Data name (tag) is 60 characters; a longer newsgroup name keeps the
   rest in the record's spare bytes: extra[0..1] = "DN", then the rest */
void
setDataName(_MsgArea& ma, const std::string& g)
{
   memset(ma.tag, 0, sizeof ma.tag);
   strncpy(ma.tag, g.c_str(), sizeof ma.tag - 1);
   if(ma.extra[0] == 'D' && ma.extra[1] == 'N') memset(ma.extra, 0, sizeof ma.extra - 1);   /* PB-X: the last byte holds flags */
   if(g.size() > sizeof ma.tag - 1)
   {
      ma.extra[0] = 'D'; ma.extra[1] = 'N';
      strncpy((char *)ma.extra + 2, g.c_str() + sizeof ma.tag - 1, sizeof ma.extra - 3);
   }
}

std::vector<std::string> g_areaLines;
std::vector<int>         g_areaNums;

void
areaPickLine(int i, int x, int y)
{
   std::string s = g_areaLines[i];
   if(s.size() > 70) s.resize(70);
   while(s.size() < 70) s += ' ';
   tsw_maputs(x + 1, y, 0x5F, s.c_str());
}

/* pick one of the message areas that exist; 0 = none */
int
pickMsgArea(const char *title)
{
   MsgArea ma;
   g_areaLines.clear();
   g_areaNums.clear();
   for(int i = 1; i <= ma.numAreas(); i++)
   {
      if(!ma.read(i) || !ma.name[0]) continue;
      char b[160];
      snprintf(b, sizeof b, "%5d  %-38.38s %s", i, ma.name, ma.tag);
      g_areaLines.push_back(b);
      g_areaNums.push_back(i);
   }
   if(g_areaNums.empty()) { showText("Link to a message base", "There are no message areas yet."); return 0; }
   SelectWindow sw(int(g_areaNums.size()), 0x70, areaPickLine, 0, NULL, NULL);
   sw.open(3, 3, 76, 21, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
   sw.title(title, 0x5E);
   tsw_showfooter("\x1<Enter>\x1 Link to this area   \x1<Esc>\x1 Cancel", BAR_NORM, BAR_HIGH);
   int c = sw.process();
   return c >= 0 && c < (int)g_areaNums.size() ? g_areaNums[c] : 0;
}

/* a new message area for newsgroup g; its number, 0 = cancelled */
int
newMsgArea(const std::string& g)
{
   MsgArea ma;
   int n = ma.numAreas() + 1;
   for(int i = 1; i <= ma.numAreas(); i++) if(ma.read(i) && !ma.name[0]) { n = i; break; }

   uint8_t fmt = defaultMsgFormat();
   uint16_t hb = 0;
   if(fmt == MSGBASE_HUDSON)
   {
      bool used[201] = { false };
      for(int i = 1; i <= ma.numAreas(); i++)
         if(ma.read(i) && ma.name[0] && ma.msgBaseType == MSGBASE_HUDSON && ma.hudsonBase <= 200) used[ma.hudsonBase] = true;
      for(int b = 1; b <= 200; b++) if(!used[b]) { hb = uint16_t(b); break; }
   }

   CLEAR_OBJECT(*((_MsgArea *)&ma));
   strncpy(ma.name, g.c_str(), sizeof ma.name - 1);
   setDataName(ma, g);
   ma.msgKind     = MSG_NEWS;
   ma.msgBaseType = fmt;
   ma.hudsonBase  = hb;
   ma.readLevel   = 10;
   ma.writeLevel  = 10;
   ma.sysopLevel  = 32000;
   ma.msgKillDays = 30;
   ma.rcvKillDays = 14;
   ma.maxMsgs     = 500;
   if(fmt != MSGBASE_HUDSON)
   {
      std::string dir = cfg.msgpath[0] ? cfg.msgpath : (std::string(syspath) + "MSGBASE\\");
      if(dir.back() != '\\') dir += '\\';
      std::string f;
      for(char c : g) f += isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_' ? char(toupper((unsigned char)c)) : '_';
      std::string p = dir + f;
      if(fmt == MSGBASE_SDM) p += '\\';
      strncpy(ma.path, p.c_str(), sizeof ma.path - 1);
   }
   ma.areaNum = uint16_t(n);

   std::string want = g;
   ma.edit();
   if(strcmp(ma.tag, want.substr(0, sizeof ma.tag - 1).c_str())) setDataName(ma, ma.tag);   /* tag edited */
   if(!ma.name[0] || ask_save() != 0) return 0;
   if(!ma.write(n)) { showText("New message area", "Can't write MESSAGES.PB"); return 0; }
   if(ma.msgBaseType == MSGBASE_SDM)
   {
      char h[1024];
      pbx_host_path(ma.path, h, sizeof h);
      size_t hl = strlen(h);
      while(hl > 3 && (h[hl - 1] == '\\' || h[hl - 1] == '/')) h[--hl] = 0;
      pbx_mkdir(h);
   }
   return n;
}

/* Space on an untagged group: a new message base or an existing one, then the link */
void
subscribeGroup(Ini& ini, const std::string& sec, const std::string& g)
{
   menu_item items[] = {
      { 'N', 6, 6, "     Create a new message base" },
      { 'L', 6, 6, "     Link to an existing message base" },
      { 0, 0, 0, NULL }
   };
   std::string t = g;
   if(t.size() > 38) t.resize(38);
   int c = pickMenu(items, t.c_str(), 30, 10, 76, 13);
   int area = 0;
   if(c == 1) area = newMsgArea(g);
   if(c == 2) area = pickMsgArea(("Link " + t + " to").c_str());
   if(area <= 0) return;
   NewsLinkCfg k;
   k.area = area;
   k.group = g;
   std::vector<std::string> all = ini.getAll(sec, "Area");
   all.push_back(k.line());
   ini.setAll(sec, "Area", all);
   saved(ini, true);
}

/* ------------------------------ unsubscribing from a group (task 7) */

/* the message area's own files, then the record */
void
deleteMsgArea(int n)
{
   MsgArea ma;
   if(!ma.read(n) || !ma.name[0]) return;
   char h[1024];
   pbx_host_path(ma.path, h, sizeof h);
   std::string base = h;
   std::vector<std::string> ext;
   if(ma.msgBaseType == MSGBASE_JAM)    ext = { ".jhr", ".jdt", ".jdx", ".jlr" };
   if(ma.msgBaseType == MSGBASE_SQUISH) ext = { ".sqd", ".sqi", ".sql" };
   for(const std::string& e : ext)
   {
      std::string f = base + e;
#ifndef _WIN32
      char c[1024];
      snprintf(c, sizeof c, "%s", f.c_str());
      pbx_resolve_case(c, sizeof c);
      f = c;
#endif
      remove(f.c_str());
   }
   if(ma.msgBaseType == MSGBASE_SDM && !base.empty())
   {
      while(base.size() > 3 && (base.back() == '\\' || base.back() == '/')) base.pop_back();
#ifdef _WIN32
      WIN32_FIND_DATAA fd;
      HANDLE fh = FindFirstFileA((base + "\\*.MSG").c_str(), &fd);
      if(fh != INVALID_HANDLE_VALUE)
      {
         do remove((base + "\\" + fd.cFileName).c_str()); while(FindNextFileA(fh, &fd));
         FindClose(fh);
      }
      _rmdir(base.c_str());
#else
      std::string cmd = "rm -f \"" + base + "\"/*.[Mm][Ss][Gg] && rmdir \"" + base + "\" 2>/dev/null";
      if(system(cmd.c_str())) {}
#endif
   }
   ma.clear(n);
}

/* "Unsubscribe?"  Yes: the link goes, then "delete the area?"; true if unsubscribed */
bool
unsubscribeGroup(Ini& ini, const std::string& sec, const std::string& g)
{
   std::string t = g;
   if(t.size() > 30) t = t.substr(0, 29) + "~";
   if(!ask_confirm((char *)("Unsubscribe from " + t + "?").c_str())) return false;
   std::vector<std::string> keep;
   std::vector<int> areas;
   for(const std::string& a : ini.getAll(sec, "Area"))
   {
      NewsLinkCfg k;
      if(k.parse(a) && same(k.group, g)) { areas.push_back(k.area); continue; }
      keep.push_back(a);
   }
   ini.setAll(sec, "Area", keep);
   saved(ini, true);
   for(int n : areas)
   {
      MsgArea ma;
      if(n <= 0 || !ma.read(n) || !ma.name[0]) continue;
      if(ask_confirm((char *)("Delete message area #" + std::to_string(n) + " and its files?").c_str()))
         deleteMsgArea(n);
   }
   return true;
}

std::vector<std::string> g_subLines;

void
subLine(int i, int x, int y)
{
   std::string s = g_subLines[i];
   if(s.size() > 70) s.resize(70);
   while(s.size() < 70) s += ' ';
   tsw_maputs(x + 1, y, 0x5F, s.c_str());
}

/* "Subscribed groups": the server's links; Space untags (unsubscribes) */
void
listSubscribed(Ini& ini, const std::string& sec)
{
   KEY hot[] = { ' ', 0 };
   int pos = 0;
   for(;;)
   {
      std::vector<NewsLinkCfg> links;
      g_subLines.clear();
      for(const std::string& a : ini.getAll(sec, "Area"))
      {
         NewsLinkCfg k;
         if(!k.parse(a)) continue;
         MsgArea ma;
         std::string an = ma.read(k.area) && ma.name[0] ? ma.name : "(no such area)";
         char b[200];
         snprintf(b, sizeof b, "\xFE %5d  %-38.38s %s", k.area, k.group.c_str(), an.c_str());
         g_subLines.push_back(b);
         links.push_back(k);
      }
      if(pos >= (int)links.size()) pos = links.empty() ? 0 : int(links.size()) - 1;
      SelectWindow sw(int(links.size()), 0x70, subLine, 0, NULL, hot);
      sw.open(3, 3, 76, 21, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
      sw.title(("Subscribed groups - " + sec + " (" + std::to_string(links.size()) + ")").c_str(), 0x5E);
      if(!links.empty()) sw.show(pos);
      tsw_showfooter("\x1<Space>\x1 Untag (unsubscribe)   \x1<Esc>\x1 Back", BAR_NORM, BAR_HIGH);
      int c = sw.process();
      pos = sw.current;
      if(c == SL_ESC) break;
      if(c == SL_HOTKEY && sw.hotkey == ' ' && pos >= 0 && pos < (int)links.size())
         unsubscribeGroup(ini, sec, links[pos].group);
   }
}

/* "Check for newsgroups": every group the server has, filtered */
void
browseGroups(Ini& ini, const std::string& sec)
{
   std::string n = sec.substr(12);
   PbxSettings stx;
   stx.load(syspath);
   NewsCfgAll all;
   all.load(stx);
   bool hideBin = all.hideBinaryGroups;
   if(!loadGroups(n))
   {
      tsw_showfooter("Getting the newsgroup list from the server (can take a minute) ...", BAR_NORM, BAR_HIGH);
      std::string out = runPbxnews("-s " + n + " list");
      if(!loadGroups(n)) { showText("Can't get the newsgroup list", out); return; }
   }
   static char filter[61] = "";
   KEY hot[] = { 'F', 'f', 'R', 'r', ' ', 0 };
   int pos = 0;
   for(;;)
   {
      g_subNames.clear();
      for(const std::string& a : ini.getAll(sec, "Area"))
      {
         NewsLinkCfg k;
         if(k.parse(a)) g_subNames.push_back(k.group);
      }
      std::vector<std::string> words;
      {
         std::string w;
         for(const char *c = filter; ; c++)
         {
            if(!*c || *c == ' ' || *c == ',') { if(!w.empty()) words.push_back(w); w.clear(); if(!*c) break; }
            else w += *c;
         }
      }
      g_view.clear();
      long hidden = 0;
      for(int i = 0; i < (int)g_grp.size(); i++)
      {
         if(hideBin && NewsCfgAll::isBinaryGroup(g_grp[i].name)) { hidden++; continue; }
         if(filterHit(g_grp[i], words)) g_view.push_back(i);
      }
      if(pos >= (int)g_view.size()) pos = g_view.empty() ? 0 : int(g_view.size()) - 1;
      SelectWindow sw(int(g_view.size()), 0x70, groupLine, 0, NULL, hot);
      sw.open(2, 2, 77, 22, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
      std::string t = "Newsgroups on server " + n + ": " + std::to_string(g_view.size()) + " of " + std::to_string(g_grp.size());
      if(filter[0]) t += std::string("  filter: ") + filter;
      if(hideBin) t += "  (binaries hidden)";
      if(t.size() > 70) t.resize(70);
      sw.title(t.c_str(), 0x5E);
      if(!g_view.empty()) sw.show(pos);
      tsw_showfooter("\x1<Space>\x1 Tag  \x1<F>\x1 Filter (words or wildcards: comp.os.*)  \x1<R>\x1 Reload  \x1<Esc>\x1 Back", BAR_NORM, BAR_HIGH);
      int c = sw.process();
      pos = sw.current;
      if(c == SL_ESC) break;
      if(c == SL_HOTKEY && (sw.hotkey == 'F' || sw.hotkey == 'f'))
      {
         Window w(6, 10, 74, 13, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
         w.open();
         w.title("Filter the newsgroups", 0x3E);
         w << "\n  Filter : ";
         tsw_showfooter("e.g.  bbs   or   comp.os.*   or   *.retro.* alt.bbs.*   (empty = all)", BAR_NORM, BAR_HIGH);
         tsw_cursoron();
         w.scan(filter, 60, 52);
         tsw_cursoroff();
         pos = 0;
         continue;
      }
      if(c == SL_HOTKEY && (sw.hotkey == 'R' || sw.hotkey == 'r'))
      {
         tsw_showfooter("Getting the newsgroup list from the server (can take a minute) ...", BAR_NORM, BAR_HIGH);
         std::string out = runPbxnews("-s " + n + " list");
         if(!loadGroups(n)) { showText("Can't get the newsgroup list", out); return; }
         continue;
      }
      if(c == SL_HOTKEY && sw.hotkey == ' ' && pos >= 0 && pos < (int)g_view.size())
      {
         const std::string g = g_grp[g_view[pos]].name;
         if(!isSub(g)) subscribeGroup(ini, sec, g);
         else unsubscribeGroup(ini, sec, g);
         continue;
      }
   }
}

void
editNewsServer(Ini& ini, const std::string& sec)
{
   static const Item main[] = {
      { "Name (shown in lists)"      , "Name"      , K_STR, 40, "", NULL },
      { "News server"                , "Server"    , K_STR, 60, "", NULL },
      { "Port (0 = 119, TLS 563)"    , "Port"      , K_STR, 5 , "0", NULL },
      { "TLS (secure)"               , "TLS"       , K_YES, 0 , "No", NULL },
      { "User name"                  , "User"      , K_STR, 60, "", NULL },
      { "Password"                   , "Password"  , K_PASS, 60, "", NULL },
      { "Reader mode"                , "ReaderMode", K_YES, 0 , "Yes", NULL },
      { "Verify certificate"         , "VerifyCert", K_YES, 0 , "No", NULL },
      { "CA file"                    , "CAFile"    , K_STR, 70, "", NULL },
      { "Server turned off"          , "Disabled"  , K_YES, 0 , "No", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'S', 6, 6, "     Server settings" },
         { 'L', 6, 6, "     Area links (newsgroups)" },
         { 'T', 6, 6, "     Test server" },
         { 'C', 6, 6, "     Check for newsgroups" },
         { 'G', 6, 6, "     Subscribed groups" },
         { 0, 0, 0, NULL }
      };
      std::string title = sec + " - " + ini.get(sec, "Name", ini.get(sec, "Server"));
      if(title.size() > 38) title.resize(38);
      int c = pickMenu(items, title.c_str(), 36, 12, 76, 18);
      if(c < 1) break;
      bool ch = false;
      if(c == 1) ch = editItems(ini, sec, (sec + " - settings").c_str(), main, sizeof main / sizeof *main,
                                "Port 0: 119, or 563 with TLS.  Login only if the server needs one");
      if(c == 2) ch = editList(ini, sec, "Area", (sec + " - area links").c_str(), 12,
                               "<area #> <newsgroup> [flags x n t a r o b i s g] [attachment folder]");
      saved(ini, ch);
      if(c == 3)
      {
         tsw_showfooter("Testing the server - logging in ...", BAR_NORM, BAR_HIGH);
         std::string out = runPbxnews("-s " + sec.substr(12) + " test");
         bool ok = out.find("TEST OK") != std::string::npos;
         showText(ok ? "Server settings are VALID" : "Server settings are NOT valid", out);
      }
      if(c == 4) browseGroups(ini, sec);
      if(c == 5) listSubscribed(ini, sec);
   }
}

void
editNewsServers(Ini& ini)
{
   KEY hot[] = { KEY_INS, KEY_DEL, 0 };
   for(;;)
   {
      g_newsSecs = ini.sections("News Server ");
      g_newsLines.clear();
      for(auto& sc : g_newsSecs)
      {
         std::string n = sc.substr(12), name = ini.get(sc, "Name"), srv = ini.get(sc, "Server");
         std::string l = n;
         while(l.size() < 4) l += ' ';
         l += name.empty() ? srv : name;
         while(l.size() < 30) l += ' ';
         l += srv + "  (" + std::to_string(ini.getAll(sc, "Area").size()) + " groups)";
         if(!ini.get(sc, "Disabled").empty() && strchr("YyTt1", ini.get(sc, "Disabled")[0])) l += " off";
         g_newsLines.push_back(l);
      }
      SelectWindow sw(int(g_newsSecs.size()), 0x70, newsLine, 0, NULL, hot);
      sw.open(10, 5, 72, 20, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
      sw.title("News servers (PBX.INI [News Server N])", 0x5E);
      tsw_showfooter("\x1<Ins>\x1 - Add server     \x1<Del>\x1 - Remove server     \x1<Enter>\x1 - Edit", BAR_NORM, BAR_HIGH);
      int c = sw.process();
      if(c == SL_ESC) break;
      if(c == SL_HOTKEY && sw.hotkey == KEY_INS)
      {
         std::string sec = "News Server " + std::to_string(g_newsSecs.size() + 1);
         ini.addSection(sec);
         for(const char *k : { "Name", "Server", "Port", "TLS", "User", "Password", "ReaderMode", "VerifyCert", "CAFile", "Disabled" })
            ini.set(sec, k, !strcmp(k, "Port") ? "0" : !strcmp(k, "TLS") || !strcmp(k, "VerifyCert") || !strcmp(k, "Disabled") ? "No"
                             : !strcmp(k, "ReaderMode") ? "Yes" : "");
         saved(ini, true);
         editNewsServer(ini, sec);
         continue;
      }
      if(c == SL_HOTKEY && sw.hotkey == KEY_DEL)
      {
         if(sw.current >= 0 && sw.current < (int)g_newsSecs.size() &&
            ask_confirm((char *)("Remove " + g_newsSecs[sw.current] + " and its area links?").c_str()))
         {
            ini.removeSection(g_newsSecs[sw.current]);
            newsRenumber(ini);
            saved(ini, true);
         }
         continue;
      }
      if(c >= 0 && c < (int)g_newsSecs.size()) editNewsServer(ini, g_newsSecs[c]);
   }
}

void
editNews()
{
   /* the old layout (one server straight in [News]) becomes [News Server 1] */
   {
      PbxSettings st;
      st.load(syspath);
      if(!st.get("News", "Server").empty() || !st.getAll("News", "Area").empty())
      {
         NewsCfgAll a;
         a.load(st);
         a.save(st);
         st.save();
      }
   }
   static const Item general[] = {
      { "Hostname (Message-IDs)"     , "Hostname"     , K_STR, 60, "", NULL },
      { "Organization"               , "Organization" , K_STR, 60, "", NULL },
      { "Tagline"                    , "Tagline"      , K_STR, 79, "", NULL },
      { "Flags (every link)"         , "Flags"        , K_STR, 20, "", NULL },
      { "First import (#)"           , "FirstImport"  , K_STR, 6 , "100", NULL },
      { "Max groups/post (0=any)"    , "MaxNewsgroups", K_STR, 4 , "5", NULL },
      { "Timeout (seconds)"          , "Timeout"      , K_STR, 5 , "60", NULL },
      { "Gateway turned off"         , "Disabled"     , K_YES, 0 , "No", NULL },
      { "Hide binary groups (lists)" , "HideBinaryGroups", K_YES, 0 , "No", NULL },
      { "Ignore binary posts"        , "IgnoreBinaries", K_YES, 0 , "No", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'G', 6, 6, "     General settings" },
         { 'S', 6, 6, "     News servers" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "News (PBX.INI, PBXNEWS)", 36, 12, 76, 15);
      if(c < 1) break;
      Ini ini;
      ini.load("PBX.INI");
      bool ch = false;
      if(c == 1) ch = editItems(ini, "News", "News - general", general, sizeof general / sizeof *general,
                                "Used for every news server.  Hostname: your domain, e.g. shadowscope.com");
      if(c == 2) editNewsServers(ini);
      saved(ini, ch);
   }
}

}  // namespace


/* PB-X: the ANSI editor (src/pbxdraw) on pbxcfg's own screen: its window, or
   the caller's terminal.  file: a host path, or "" for a new picture. */
extern "C" int pbxdraw_main(int argc, char **argv);

void
runAnsiEditor(const std::string& file)
{
   Ini ini;
   ini.load("PBX.INI");
   std::string art = ini.get("Draw", "ArtDir"), fonts = ini.get("Draw", "FontDir");
   char host[1024];
   if(art.empty()) art = cfg.txtpath;
   if(!art.empty()) { pbx_host_path(art.c_str(), host, sizeof host); art = host; }
   if(!fonts.empty()) { pbx_host_path(fonts.c_str(), host, sizeof host); fonts = host; }
   std::vector<std::string> a = { "pbxdraw", "-d", art, "-t", fonts };
   if(!file.empty()) a.push_back(file);
   std::vector<char *> v;
   for(std::string& s : a) v.push_back(&s[0]);
   v.push_back(NULL);
   SaveBuffer under;
   under.copy(1, 1, tsw_hsize, tsw_vsize);
   CursorState cs(TRUE);
   pbxdraw_main(int(a.size()), v.data());
   under.paste(1, 1);
}

/* the certificate's empty fields: what is there already (the pair and the
   script that ssacme.py uses) */
static bool
fillCertificate(Ini& ini)
{
   auto there = [](const std::string& dos) {
      char h[1024];
      pbx_host_path(dos.c_str(), h, sizeof h);
      FILE *f = fopen(h, "rb");
      if(f) fclose(f);
      return f != NULL;
   };
   const char *C = "Certificate";
   std::string sys = (char *)syspath, dir = ini.get(C, "Folder");
   std::string up = sys;                                    /* syspath may be the DATA folder */
   if(up.size() > 5 && same(up.substr(up.size() - 5), "DATA\\")) up.resize(up.size() - 5);
   if(dir.empty()) dir = up + "DATA\\CERTS";
   if(dir.back() != '\\') dir += '\\';
   bool done = false;
   auto fill = [&](const char *k, const std::string& v) { if(ini.get(C, k).empty() && there(v)) { ini.set(C, k, v); done = true; } };
   if(ini.get(C, "CertFile").empty() && ini.get(C, "KeyFile").empty() && ini.get("Email", "CertFile").empty() &&
      there(dir + "fullchain.pem") && there(dir + "domain.key"))
   {
      fill("CertFile", dir + "fullchain.pem");
      fill("KeyFile", dir + "domain.key");
   }
   fill("AcmeScript", up + "ssacme.py");
   return done;
}

static bool
encryptOn()
{
   Ini ini;
   ini.load("PBX.INI");
   std::string v = ini.get("Login", "EncryptPasswords", "Yes");
   return v.empty() || strchr("YyTt1", v[0]) != NULL;
}

/* after the encryption setting was changed: what it means now */
void
encrypt_warn(bool was, bool now)
{
   if(was == now) return;
   showText("Passwords", now ? "Encryption is ON.  Passwords that are readable now are encrypted when\npbxd starts, or when the caller logs in."
                             : "Encryption is OFF.  Passwords set from now on are readable in the\nuser file.  The encrypted ones stay encrypted.");
}

/* PB-X Settings > Logging, passwords, programs */
static void
editSystem()
{
   static const char *lv[]   = { "Off", "Error", "Warning", "Normal", "Verbose", "Debug", NULL };
   static const char *own[]  = { "(same)", "Off", "Error", "Warning", "Normal", "Verbose", "Debug", NULL };
   static const char *fmt[]  = { "JSON", "Text", NULL };
   static const Item logs[] = {
      { "Level for every program"    , "Level"       , K_CHOICE, 0, "Normal", lv },
      { "  pbx (the nodes)"          , "PBX"         , K_CHOICE, 0, "(same)", own },
      { "  pbxd (monitor, servers)"  , "PBXD"        , K_CHOICE, 0, "(same)", own },
      { "  pbxcfg"                   , "PBXCFG"      , K_CHOICE, 0, "(same)", own },
      { "  pbxmail"                  , "PBXMAIL"     , K_CHOICE, 0, "(same)", own },
      { "  pbxtoss"                  , "PBXTOSS"     , K_CHOICE, 0, "(same)", own },
      { "  pbxbink"                  , "PBXBINK"     , K_CHOICE, 0, "(same)", own },
      { "  pbxfreq"                  , "PBXFREQ"     , K_CHOICE, 0, "(same)", own },
      { "  pbxnews"                  , "PBXNEWS"     , K_CHOICE, 0, "(same)", own },
      { "Format"                     , "Format"      , K_CHOICE, 0, "JSON", fmt },
      { "Folder"                     , "Folder"      , K_STR, 70, "LOGS", NULL },
      { "Largest file (KB)"          , "MaxSizeKB"   , K_STR, 7 , "5120", NULL },
      { "Full files kept"            , "Keep"        , K_STR, 3 , "5", NULL },
   };
   static const Item pw[] = {
      { "Encrypt passwords"          , "EncryptPasswords", K_YES, 0, "Yes", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'L', 6, 6, "     Logging" },
         { 'P', 6, 6, (char *)(encryptOn() ? "     Passwords (encryption is ON)" : "     Passwords (encryption is OFF)") },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "Logging, passwords, programs", 36, 12, 76, 15);
      if(c < 1) break;
      Ini ini;
      ini.load("PBX.INI");
      if(c == 1) saved(ini, editItems(ini, "Logging", "Logging (PBX.INI [Logging])", logs, sizeof logs / sizeof *logs,
                                      "One run only:  <program> --log=debug.   Debug has the most detail"));
      if(c == 2)
      {
         bool was = encryptOn();
         saved(ini, editItems(ini, "Login", was ? "Passwords: encryption is ON now" : "Passwords: encryption is OFF now", pw, sizeof pw / sizeof *pw,
                              "Yes = ON (ProBoard 2.30 can't use them).  No = OFF: readable in the user file"));
         encrypt_warn(was, encryptOn());
      }
   }
}

/* Shift-F4: PB-X Settings - the general screen, and display codes / scripts */
/* QWK networking (pbxqwk): this board's packet name, hubs we call, boards that call us */
static void
editQwkLinks(bool hub)
{
   static const Item hubIt[] = {
      { "On"                         , "Enabled"     , K_YES, 3, "Yes", NULL },
      { "Hub's packet name (ID)"     , "ID"          , K_STR, 8, "", NULL },
      { "Its name"                   , "Name"        , K_STR, 40, "", NULL },
      { "FTP address[:port]"         , "Host"        , K_STR, 60, "", NULL },
      { "FTP user (empty = our ID)"  , "User"        , K_STR, 40, "", NULL },
      { "FTP password"               , "Password"    , K_PASS, 40, "", NULL },
      { "Folder on its FTP server"   , "RemoteDir"   , K_STR, 60, "", NULL },
      { "Or: folder on this computer", "Directory"   , K_STR, 70, "", NULL },
      { "Tagline"                    , "Tagline"     , K_STR, 70, "", NULL },
   };
   static const Item nodeIt[] = {
      { "On"                         , "Enabled"     , K_YES, 3, "Yes", NULL },
      { "Its packet name (ID)"       , "ID"          , K_STR, 8, "", NULL },
      { "Its name"                   , "Name"        , K_STR, 40, "", NULL },
      { "Folder for its packets"     , "Directory"   , K_STR, 70, "", NULL },
      { "Its password for our FTP server", "Password", K_PASS, 40, "", NULL },
      { "Tagline"                    , "Tagline"     , K_STR, 70, "", NULL },
   };
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      char txt[12][60];
      menu_item m[13];
      for(int i = 0; i < 12; i++)
      {
         std::string sec = std::string(hub ? "QWK Hub " : "QWK Node ") + std::to_string(i + 1);
         std::string id = ini.get(sec, "ID"), n = ini.get(sec, "Name");
         snprintf(txt[i], sizeof txt[i], " %2d  %-8.8s  %-25.25s ", i + 1, id.empty() ? "-" : id.c_str(), n.c_str());
         m[i] = { i < 9 ? word('1' + i) : word('A' + i - 9), 2, 1, txt[i] };
      }
      m[12] = { 0, 0, 0, NULL };
      int k = pickMenu(m, hub ? "QWK hubs we call" : "Boards that call us", 34, 8, 76, 21);
      if(k < 1) return;
      std::string sec = std::string(hub ? "QWK Hub " : "QWK Node ") + std::to_string(k);
      std::string t = sec + " (PBX.INI [" + sec + "])";
      bool ch = hub ? editItems(ini, sec, t.c_str(), hubIt, sizeof hubIt / sizeof *hubIt, "FTP address or folder.  The areas come next")
                    : editItems(ini, sec, t.c_str(), nodeIt, sizeof nodeIt / sizeof *nodeIt, "Its login on our FTP server: the ID and this password.  Areas come next");
      if(!ini.get(sec, "ID").empty())
         ch = editList(ini, sec.c_str(), "Area", "Message areas", 40,
                       "<our area> <conference there>[ g]  e.g. 12 2001  (g: pass other networks on)") || ch;
      saved(ini, ch);
   }
}

/* [Post 1] ...: pbxpost ads, docs/POST.md */
static void
editPosts()
{
   static const Item it[] = {
      { "Name"                       , "Name"        , K_STR, 40, "", NULL },
      { "Posted by \"pbxpost ads\""  , "Enabled"     , K_YES, 3, "Yes", NULL },
      { "Text or ANSI file"          , "File"        , K_STR, 80, "", NULL },
      { "Message areas (1, 5, 9)"    , "Areas"       , K_STR, 80, "", NULL },
      { "From"                       , "From"        , K_STR, 35, "", NULL },
      { "To"                         , "To"          , K_STR, 35, "All", NULL },
      { "Subject ({date} {bbs})"     , "Subject"     , K_STR, 70, "", NULL },
      { "Address (netmail areas only)", "Address"    , K_STR, 40, "", NULL },
   };
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      const int N = 15;
      char txt[N][60];
      menu_item m[N + 1];
      for(int i = 0; i < N; i++)
      {
         std::string n = ini.get("Post " + std::to_string(i + 1), "Name");
         snprintf(txt[i], sizeof txt[i], " %2d  %-36.36s ", i + 1, n.empty() ? "-" : n.c_str());
         m[i] = { i < 9 ? word('1' + i) : word('A' + i - 9), 2, 1, txt[i] };
      }
      m[N] = { 0, 0, 0, NULL };
      int k = pickMenu(m, "Messages to post", 34, 6, 76, 22);
      if(k < 1) return;
      std::string sec = "Post " + std::to_string(k);
      saved(ini, editItems(ini, sec, ("Message " + std::to_string(k) + " (PBX.INI [" + sec + "])").c_str(), it, sizeof it / sizeof *it,
                           "Event (Shift-F1, Command): pbxpost.exe ads   or   ads <number>"));
   }
}

/* [AI 1] ... [AI 9]: menu function 100, docs/AI.md */
static void
editAi()
{
   static const char *kinds[] = { "Program", "Model", "Claude", NULL };
   static const char *who[]   = { "Gemini", "OpenAI", "Anthropic", NULL };
   static const Item it[] = {
      { "On"                          , "Enabled"     , K_YES, 3, "No", NULL },
      { "Name (menu function 100)"    , "Name"        , K_STR, 30, "", NULL },
      { "Lowest security level"       , "MinLevel"    , K_STR, 5, "", NULL },
      { "Kind"                        , "Kind"        , K_CHOICE, 0, "Program", kinds },
      { "Program: command"            , "Command"     , K_STR, 200, "", NULL },
      { "Model: provider"             , "Provider"    , K_CHOICE, 0, "Gemini", who },
      { "  model"                     , "Model"       , K_STR, 60, "", NULL },
      { "  if that one fails"         , "Fallback"    , K_STR, 60, "", NULL },
      { "  API key"                   , "ApiKey"      , K_PASS, 250, "", NULL },
      { "  or: file with api_key ="   , "KeyFile"     , K_STR, 120, "", NULL },
      { "  address (blank = theirs)"  , "BaseUrl"     , K_STR, 120, "", NULL },
      { "  persona (text file)"       , "Persona"     , K_STR, 120, "", NULL },
      { "  messages in one visit"     , "MaxMessages" , K_STR, 5, "50", NULL },
      { "Claude: folder of the bridge", "Folder"      , K_STR, 120, "", NULL },
      { "Seconds to wait"             , "Timeout"     , K_STR, 5, "", NULL },
   };
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      const int N = 9;
      char txt[N][60];
      menu_item m[N + 1];
      for(int i = 0; i < N; i++)
      {
         std::string sec = "AI " + std::to_string(i + 1), n = ini.get(sec, "Name"), on = ini.get(sec, "Enabled", "No"), kind = ini.get(sec, "Kind", "Program"), lv = ini.get(sec, "MinLevel");
         if(lv.empty()) lv = same(kind, "Claude") ? "255" : "25";
         snprintf(txt[i], sizeof txt[i], " %d  %-16.16s %-7.7s %5.5s  %-3s ", i + 1, n.empty() ? "-" : n.c_str(), n.empty() ? "" : kind.c_str(), n.empty() ? "" : lv.c_str(), n.empty() ? "" : strchr("YyTt1", on[0]) ? "On" : "Off");
         m[i] = { word('1' + i), 2, 1, txt[i] };
      }
      m[N] = { 0, 0, 0, NULL };
      int k = pickMenu(m, "AI chats", 34, 8, 76, 18);
      if(k < 1) return;
      std::string sec = "AI " + std::to_string(k);
      saved(ini, editItems(ini, sec, ("AI chat " + std::to_string(k) + " (PBX.INI [" + sec + "])").c_str(), it, sizeof it / sizeof *it,
                           "Level blank = 25, Claude 255.  Claude can change your computer!  docs/AI.md"));
   }
}

/* [RSS Feed 1] ...: pbxrss, menu function 99, docs/RSS.md */
static void
editFeeds()
{
   static const Item it[] = {
      { "On"                         , "Enabled"     , K_YES, 3, "Yes", NULL },
      { "Name callers see"           , "Name"        , K_STR, 40, "", NULL },
      { "Address(es) of the feed"    , "Url"         , K_STR, 80, "", NULL },
      { "Items to keep"              , "Keep"        , K_STR, 3, "50", NULL },
      { "Lowest level that sees it"  , "Level"       , K_STR, 5, "0", NULL },
      { "On the web pages"           , "Web"         , K_YES, 3, "Yes", NULL },
      { "Post new items in area (0=no)", "Area"      , K_STR, 5, "0", NULL },
      { "Take out of titles (a|b)"   , "StripTitle"  , K_STR, 70, "", NULL },
   };
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      const int N = 15;
      char txt[N][60];
      menu_item m[N + 2];
      for(int i = 0; i < N; i++)
      {
         std::string sec = "RSS Feed " + std::to_string(i + 1), n = ini.get(sec, "Name");
         snprintf(txt[i], sizeof txt[i], " %2d  %-36.36s ", i + 1, n.empty() ? "-" : n.c_str());
         m[i] = { i < 9 ? word('1' + i) : word('A' + i - 9), 2, 1, txt[i] };
      }
      char dates[60];
      snprintf(dates, sizeof dates, "  S  %-36s ", "How dates look in the reader");
      m[N] = { 'S', 2, 1, dates };
      m[N + 1] = { 0, 0, 0, NULL };
      int k = pickMenu(m, "News feeds", 34, 5, 76, 22);
      if(k < 1) return;
      if(k == N + 1)
      {
         static const Item d[] = {
            { "In lists"                  , "ShortDate"  , K_STR, 20, "%e %b", NULL },
            { "Under a title"             , "LongDate"   , K_STR, 30, "%d %b %Y %H:%M", NULL },
         };
         saved(ini, editItems(ini, "News Reader", "News reader (PBX.INI [News Reader])", d, sizeof d / sizeof *d,
                              "%d %e %D day  %b %m month  %y %Y year  %a weekday  %H %M time  %I %p am/pm"));
         continue;
      }
      std::string sec = "RSS Feed " + std::to_string(k);
      saved(ini, editItems(ini, sec, ("News feed " + std::to_string(k) + " (PBX.INI [" + sec + "])").c_str(), it, sizeof it / sizeof *it,
                           "pbxrss fetches them (Schedule).  Menu function 99.  docs/RSS.md"));
   }
}

static void
edit_theme_picker()
{
   static const char *pickers[] = { "PEX", "Built-in", NULL };
   static const Item picker[] = {
      { "Theme list shown by"        , "Picker"      , K_CHOICE, 0, "PEX", pickers },
      { "Preview screen (each theme)", "Preview"     , K_STR, 8 , "THEMEPRV", NULL },
      { "List colour (attribute)"    , "BarColor"    , K_STR, 3 , "7", NULL },
      { "Highlight colour"           , "BarHighColor", K_STR, 3 , "31", NULL },
      { "List row"                   , "ListRow"     , K_STR, 3 , "5", NULL },
      { "List column"                , "ListColumn"  , K_STR, 3 , "3", NULL },
      { "List width"                 , "ListWidth"   , K_STR, 3 , "34", NULL },
   };
   Ini ini;
   ini.load("PBX.INI");
   saved(ini, editItems(ini, "Themes", "Theme picker before login (PBX.INI [Themes])", picker, sizeof picker / sizeof *picker,
                        "Built-in: list with previews.  Header, themes, Ask: in General settings"));
}

void
edit_pbx_menu()
{
   static const Item codes[] = {
      { "Python command (|PY, #)"    , "Python"      , K_STR, 79, "python *SSCRIPTS\\pbxmpy.py *U %s", NULL },
      { "MPL command (|MX, !)"       , "MPL"         , K_STR, 79, "*SBATS\\PBXMPL.BAT *# *K %s *$", NULL },
      { "Theme colours |T1-|T0 (hex)", "ThemeColors" , K_STR, 29, "0F 03 0D 0B 09 0E 1F 0C 8C 0A", NULL },
      { "Text shells (^X in files)"  , "TextShells"  , K_YES, 0 , "No", NULL },
      { "Sound files (|AU) folder"   , "SoundDir"    , K_STR, 70, "", NULL },
   };
   static const Item pet[] = {
      { "40 column PETSCII port on"  , "Enabled40"   , K_YES, 0 , "No", NULL },
      { "40 column port"             , "Port40"      , K_STR, 5 , "6400", NULL },
      { "80 column PETSCII port on"  , "Enabled80"   , K_YES, 0 , "No", NULL },
      { "80 column port"             , "Port80"      , K_STR, 5 , "6401", NULL },
   };
   static const Item tap[] = {
      { "Send TAP+ to"               , "Detect"        , K_CHOICE, 0, "Yes", tapDetect },
      { "Media URL (cache files)"    , "MediaUrl"      , K_STR, 79, "", NULL },
      { "stopall after a door"       , "StopAllDoor"   , K_YES, 0 , "Yes", NULL },
      { "stopall on a menu change"   , "StopAllMenu"   , K_YES, 0 , "Yes", NULL },
      { "stopall at logoff"          , "StopAllLogoff" , K_YES, 0 , "Yes", NULL },
   };
   static const Item jsItems[] = {
      { "Synchronet exec folder"     , "ExecDir"     , K_STR, 70, "", NULL },
      { "JS modules/doors folder"    , "ModsDir"     , K_STR, 70, "", NULL },
      { "JS data folder"             , "DataDir"     , K_STR, 70, "", NULL },
      { "QWK ID doors see (PBX)"     , "QwkId"       , K_STR, 8 , "", NULL },
   };
   static const Item sshItems[] = {
      { "SSH server on"              , "Enabled"     , K_YES, 0 , "No", NULL },
      { "SSH port"                   , "Port"        , K_STR, 5 , "22", NULL },
      { "Host key file"              , "HostKey"     , K_STR, 70, "", NULL },
   };
   static const Item tlsItems[] = {
      { "Telnet over TLS on"         , "Enabled"     , K_YES, 0 , "No", NULL },
      { "Telnet over TLS port"       , "Port"        , K_STR, 5 , "992", NULL },
   };
   static const Item wsItems[] = {
      { "WebSocket server on"        , "Enabled"     , K_YES, 0 , "No", NULL },
      { "WebSocket port (ws://)"     , "Port"        , K_STR, 5 , "8080", NULL },
      { "Secure port (wss://, 0=off)", "TLSPort"     , K_STR, 5 , "0", NULL },
   };
   static const char *webFront[] = { "Home", "Terminal", NULL };
   static const Item webItems[] = {
      { "Web server on"              , "Enabled"     , K_YES, 0 , "No", NULL },
      { "Host name (bbs.example.com)", "HostName"    , K_STR, 60, "", NULL },
      { "https port (0 = off)"       , "TLSPort"     , K_STR, 5 , "443", NULL },
      { "http port (0 = off)"        , "Port"        , K_STR, 5 , "80", NULL },
      { "Send http callers to https" , "RedirectToTLS", K_YES, 0, "Yes", NULL },
      { "Tell browsers: only https"  , "HSTS"        , K_YES, 0 , "Yes", NULL },
      { "Title (blank = BBS name)"   , "Title"       , K_STR, 60, "", NULL },
      { "Telnet address shown"       , "TelnetAddress", K_STR, 60, "", NULL },
      { "Front page"                 , "FrontPage"   , K_CHOICE, 0, "Home", webFront },
      { "Everybody sees the callers" , "PublicLists" , K_YES, 0 , "Yes", NULL },
      { "Message areas"              , "Messages"    , K_YES, 0 , "Yes", NULL },
      { "Writing messages"           , "Posting"     , K_YES, 0 , "Yes", NULL },
      { "File areas"                 , "Files"       , K_YES, 0 , "Yes", NULL },
      { "Uploading files"            , "Uploads"     , K_YES, 0 , "Yes", NULL },
      { "... from level"             , "UploadLevel" , K_STR, 5 , "0", NULL },
      { "... to area (0: upload dir)", "UploadArea"  , K_STR, 5 , "0", NULL },
      { "... at most (MB)"           , "MaxUploadMB" , K_STR, 4 , "50", NULL },
      { "New callers can sign up"    , "SignUp"      , K_YES, 0 , "No", NULL },
      { "... a day from one address" , "SignUpsPerDay", K_STR, 3, "3", NULL },
      { "Level to log in"            , "LoginLevel"  , K_STR, 5 , "0", NULL },
      { "Log in only over https"     , "LoginNeedsTLS", K_YES, 0, "Yes", NULL },
      { "Logged out after (minutes)" , "SessionMinutes", K_STR, 4, "60", NULL },
      { "Files folder (WEB\\WWW)"    , "Root"        , K_STR, 70, "", NULL },
      { "Pages folder (WEB\\PAGES)"  , "Pages"       , K_STR, 70, "", NULL },
   };
   static const Item webLimits[] = {
      { "Web terminals at once"      , "MaxSessions" , K_STR, 4 , "20", NULL },
      { "... from one address"       , "SessionsPerAddress", K_STR, 3, "3", NULL },
      { "... started in a minute"    , "ConnectsPerMinute", K_STR, 3, "10", NULL },
      { "Idle terminal ends (min)"   , "IdleMinutes" , K_STR, 4 , "30", NULL },
      { "Pages a minute per address" , "RequestsPerMinute", K_STR, 5, "600", NULL },
      { "Ban after failed logins"    , "FailedLogins", K_STR, 3 , "5", NULL },
      { "... within (minutes)"       , "WindowMinutes", K_STR, 4, "30", NULL },
      { "Ban lasts (minutes)"        , "BanMinutes"  , K_STR, 6 , "60", NULL },
      { "Ban connection floods"      , "BanConnectFloods", K_YES, 0, "Yes", NULL },
      { "Also put in DENYLIST.TXT"   , "AddToDenyList", K_YES, 0, "No", NULL },
      { "Bans file (DATA\\WEBBANS.TXT)", "BansFile" , K_STR, 70, "", NULL },
      { "Folder: node addresses"     , "NodeAddressFolder", K_STR, 70, "", NULL },
      { "Other names / origins"      , "ExtraOrigins", K_STR, 79, "", NULL },
      { "Log file (LOGS\\WEB.LOG)"   , "LogFile"     , K_STR, 70, "", NULL },
      { "Repeat https errors (min)"  , "TLSFailRepeatMinutes", K_STR, 4, "10", NULL },
      { "Record web terminals"       , "Capture"     , K_YES, 0 , "No", NULL },
      { "Recordings folder"          , "CaptureFolder", K_STR, 70, "", NULL },
   };
   static const Item certItems[] = {
      { "Certificate file (PEM)"     , "CertFile"    , K_STR, 70, "", NULL },
      { "Key file (PEM)"             , "KeyFile"     , K_STR, 70, "", NULL },
      { "Domain (Let's Encrypt)"     , "Domain"      , K_STR, 60, "", NULL },
      { "Email for Let's Encrypt"    , "Email"       , K_STR, 60, "", NULL },
      { "Renew with days left"       , "RenewDaysLeft", K_STR, 3, "30", NULL },
      { "Port 80 answers LE (port)"  , "HttpPort"    , K_STR, 5 , "0", NULL },
      { "Test server (staging)"      , "Staging"     , K_YES, 0 , "No", NULL },
      { "Certificate folder"         , "Folder"      , K_STR, 70, "", NULL },
      { "ACME script (ssacme.py)"    , "AcmeScript"  , K_STR, 70, "", NULL },
      { "Python command"             , "Python"      , K_STR, 40, "", NULL },
   };
   static const char *tagModes[] = { "On", "Off", "Global", "Personal", NULL };
   static const Item tags[] = {
      { "New callers' tagline mode"  , "DefaultMode" , K_CHOICE, 0, "On", tagModes },
   };
   static const char *tfaModes[] = { "Off", "Optional", "Required", NULL };
   static const Item tfa[] = {
      { "Two-factor login"           , "TwoFactor"     , K_CHOICE, 0, "Off", tfaModes },
      { "Required from level"        , "TwoFactorLevel", K_STR, 5 , "0", NULL },
      { "Invisible logon from level" , "InvisibleLevel", K_STR, 5 , "0", NULL },     /* 0 = nobody is asked */
      { "PEX not run when invisible" , "InvisibleSkip" , K_STR, 60, "DOES MB-LOGIN", NULL },
   };
   static const Item matrix[] = {
      { "Matrix login on"            , "Enabled"     , K_YES, 3, "No", NULL },
      { "Menu"                       , "Menu"        , K_STR, 8, "MATRIX", NULL },
      { "Matrix password"            , "Password"    , K_STR, 40, "", NULL },         /* empty: none asked */
      { "Told to level and up"       , "ShowLevel"   , K_STR, 5, "25", NULL },
      { "... who has the flags"      , "ShowFlags"   , K_STR, 32, "", NULL },
   };
   static const char *onOff[] = { "On", "Off", NULL };
   static const Item callers[] = {
      { "Quote window"               , "QuoteWindow"   , K_CHOICE, 0, "On", onOff },
      { "Lightbar message reader"    , "LightbarReader", K_CHOICE, 0, "On", onOff },
      { "Start at the message list"  , "MessageList"   , K_CHOICE, 0, "On", onOff },
      { "Start at the mail list"     , "MailList"      , K_CHOICE, 0, "On", onOff },
      { "Lightbar file list"         , "LightbarFiles" , K_CHOICE, 0, "Off", onOff },
      { "Full screen node chat"      , "FullScreenChat", K_CHOICE, 0, "Off", onOff },
      { "Available for chat"         , "Available"     , K_CHOICE, 0, "On", onOff },
      { "Auto-signature"             , "AutoSignature" , K_CHOICE, 0, "Off", onOff },
      { "QWKE mail packets"          , "QWKE"          , K_CHOICE, 0, "Off", onOff },
      { "Lines in a signature"       , "SignatureLines", K_STR, 2, "5", NULL },
   };
   static const char *areaStyles[] = { "Index", "List", NULL };
   static const Item areaList[] = {
      { "Style"                      , "AreaList"      , K_CHOICE, 0, "Index", areaStyles },
      { "Columns in the list (1, 2)" , "AreaColumns"   , K_STR, 1, "2", NULL },
   };
   static const Item bbslink[] = {
      { "System code (SysCode)"      , "SysCode"     , K_STR, 40, "", NULL },
      { "Auth code (AuthCode)"       , "AuthCode"    , K_STR, 40, "", NULL },
      { "Scheme code (SchemeCode)"   , "SchemeCode"  , K_STR, 40, "", NULL },
      { "Server"                     , "Host"        , K_STR, 60, "games.bbslink.net", NULL },
      { "Port"                       , "Port"        , K_STR, 5 , "23", NULL },
   };
   static const Item mrc[] = {
      { "Multi Relay Chat on"        , "Enabled"     , K_YES, 3, "No", NULL },
      { "This board's name on MRC"   , "BBSName"     , K_STR, 40, "", NULL },
      { "Hub"                        , "Host"        , K_STR, 60, "mrc.bottomlessabyss.net", NULL },
      { "Encrypted (TLS)"            , "TLS"         , K_YES, 3, "Yes", NULL },
      { "Port (5001 TLS, 5000 not)"  , "Port"        , K_STR, 5 , "5001", NULL },
      { "Certificate list to check"  , "CAFile"      , K_STR, 80, "", NULL },
      { "Room to start in"           , "Room"        , K_STR, 20, "lobby", NULL },
      { "Chat theme (none = prompts)", "Theme"       , K_STR, 16, "original", NULL },
      { "Tell the hub callers' IP"   , "SendIP"      , K_YES, 3, "No", NULL },
      { "Shown to others: web site"  , "InfoWeb"     , K_STR, 60, "", NULL },
      { "  telnet address"           , "InfoTelnet"  , K_STR, 60, "", NULL },
      { "  SSH address"              , "InfoSSH"     , K_STR, 60, "", NULL },
      { "  sysop"                    , "InfoSysop"   , K_STR, 40, "", NULL },
      { "  about the board"          , "InfoText"    , K_STR, 80, "", NULL },
      { "Port on this computer"      , "LocalPort"   , K_STR, 5 , "5005", NULL },
   };
   static const Item msp[] = {
      { "Messages between boards on" , "Enabled"     , K_YES, 3, "No", NULL },
      { "Callers may type any host"  , "AnyHost"     , K_YES, 3, "No", NULL },
      { "Port"                       , "Port"        , K_STR, 5, "18", NULL },
      { "Active users port"          , "ActiveUsersPort", K_STR, 5, "11", NULL },
   };
   static const Item wan[] = {
      { "Look every (minutes, 0 = off)", "WanMinutes", K_STR, 4, "30", NULL },
      { "Page that tells our IPv4"   , "WanIPv4"     , K_STR, 60, "https://api.ipify.org", NULL },
      { "Page that tells our IPv6"   , "WanIPv6"     , K_STR, 60, "https://api6.ipify.org", NULL },
   };
   static const Item qwk[] = {
      { "This board's packet name"   , "BBSID"       , K_STR, 8, "", NULL },
      { "Tagline"                    , "Tagline"     , K_STR, 70, "", NULL },
   };
   static const Item ftpd[] = {
      { "FTP server on"              , "Enabled"     , K_YES, 3, "No", NULL },
      { "Port"                       , "Port"        , K_STR, 5, "21", NULL },
      { "Passive ports"              , "PassivePorts", K_STR, 13, "60000-60100", NULL },
      { "Our address outside (passive)", "PassiveAddress", K_STR, 60, "", NULL },
      { "Only with TLS"              , "RequireTLS"  , K_YES, 3, "No", NULL },
      { "Callers from level"         , "Level"       , K_STR, 5, "0", NULL },
      { "Connections, all together"  , "MaxCalls"    , K_STR, 4, "20", NULL },
      { "Connections from one address", "PerAddress" , K_STR, 3, "3", NULL },
      { "Hang up after minutes idle" , "IdleMinutes" , K_STR, 3, "5", NULL },
      { "QWK packets"                , "QWK"         , K_YES, 3, "Yes", NULL },
      { "Uploads"                    , "Uploads"     , K_YES, 3, "Yes", NULL },
      { "... from level"             , "UploadLevel" , K_STR, 5, "0", NULL },
      { "... in file area (0 = upload folder)", "UploadArea", K_STR, 5, "0", NULL },
      { "... largest file (MB)"      , "MaxUploadMB" , K_STR, 6, "50", NULL },
   };
   static const Item doorparty[] = {
      { "User name"                  , "Username"    , K_STR, 40, "", NULL },
      { "Password"                   , "Password"    , K_PASS, 40, "", NULL },
      { "BBS tag"                    , "BbsTag"      , K_STR, 20, "", NULL },
      { "Callers' password"          , "CallerPassword", K_PASS, 40, "", NULL },
      { "Server"                     , "Host"        , K_STR, 60, "dp.throwbackbbs.com", NULL },
      { "SSH port"                   , "SshPort"     , K_STR, 5 , "2022", NULL },
      { "RLogin port (in the tunnel)", "RloginPort"  , K_STR, 5 , "513", NULL },
   };
   static const Item editor[] = {
      { "New callers: spell check on", "SpellCheck"  , K_YES, 0 , "No", NULL },
   };
   static const Item draw[] = {
      { "Pictures folder"            , "ArtDir"      , K_STR, 70, "", NULL },
      { "TheDraw fonts (.TDF) folder" , "FontDir"     , K_STR, 70, "", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'G', 6, 6, "     General settings" },
         { 'D', 6, 6, "     Display codes and scripts" },
         { 'P', 6, 6, "     PETSCII (Commodore) ports" },
         { 'T', 6, 6, "     TAP+ (TERMinator) settings" },
         { 'C', 6, 6, "     TAP+ files cached at login" },
         { 'A', 6, 6, "     ANSI editor settings" },
         { 'E', 6, 6, "     Run the ANSI editor" },
         { 'J', 6, 6, "     JavaScript (Synchronet API)" },
         { 'S', 6, 6, "     SSH server" },
         { 'L', 6, 6, "     Telnet over TLS" },
         { 'W', 6, 6, "     WebSocket (web terminals)" },
         { 'R', 6, 6, "     Certificate (Let's Encrypt)" },
         { 'N', 6, 6, "     Get a new certificate now" },
         { 'H', 6, 6, "     Theme picker before login" },
         { 'I', 6, 6, "     Taglines" },
         { 'K', 6, 6, "     Message editor (spell check)" },
         { 'F', 6, 6, "     Login, matrix, callers' settings" },
         { 'B', 6, 6, "     Networks: DoorParty, QWK, FTP .." },
         { 'O', 6, 6, "     Logging, passwords, programs" },
         { 'V', 6, 6, "     Web server (pages, terminal)" },
         { 'X', 6, 6, "     AI chats (Elsie, Claude ...)" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "PB-X Settings", 40, 2, 76, 24);
      if(c < 1) break;
      if(c == 1) edit_pbx_settings();
      if(c == 19) editSystem();
      if(c == 21) editAi();
      if(c == 20) for(;;)
      {
         menu_item web[] = {
            { 'S', 6, 6, "     Site: ports, name, pages" },
            { 'L', 6, 6, "     Limits, bans, logs" },
            { 0, 0, 0, NULL }
         };
         int k = pickMenu(web, "Web server", 40, 18, 76, 21);
         if(k < 1) break;
         Ini ini;
         ini.load("PBX.INI");
         if(k == 1) saved(ini, editItems(ini, "Web", "Web server (PBX.INI [Web])", webItems, sizeof webItems / sizeof *webItems,
                              "Uses the certificate under Certificate.  pbxd restart needed.  docs/WEB.md"));
         if(k == 2) saved(ini, editItems(ini, "Web", "Web server: limits, bans, logs", webLimits, sizeof webLimits / sizeof *webLimits,
                              "ALLOWLIST.TXT and DENYLIST.TXT count here too.  pbxd restart needed"));
      }
      if(c == 18) for(;;)
      {
         menu_item nets[] = {
            { 'B', 6, 6, "     BBSLink (doors)" },
            { 'D', 6, 6, "     DoorParty (doors)" },
            { 'M', 6, 6, "     MRC (inter-BBS chat)" },
            { 'Q', 6, 6, "     QWK: this board" },
            { 'H', 6, 6, "     QWK: hubs we call" },
            { 'N', 6, 6, "     QWK: boards calling us" },
            { 'I', 6, 6, "     Instant messages (MSP)" },
            { 'R', 6, 6, "     News feeds (RSS)" },
            { 'P', 6, 6, "     Messages to post (ads)" },
            { 'F', 6, 6, "     FTP server" },
            { 'W', 6, 6, "     WAN addresses (monitor)" },
            { 0, 0, 0, NULL }
         };
         int k = pickMenu(nets, "Networks", 40, 11, 76, 23);
         if(k < 1) break;
         Ini ini;
         ini.load("PBX.INI");
         if(k == 1) saved(ini, editItems(ini, "BBSLink", "BBSLink (PBX.INI [BBSLink])", bbslink, sizeof bbslink / sizeof *bbslink,
                                          "Codes from bbslink.net.  Add-on BBSLINK, function 86, data = the door code"));
         if(k == 4) saved(ini, editItems(ini, "QWK", "QWK networking (PBX.INI [QWK])", qwk, sizeof qwk / sizeof *qwk,
                                   "Up to 8 letters, as the hub has it.  pbxqwk does the work (Schedule)"));
         if(k == 7)
         {
            bool ch = editItems(ini, "MSP", "Messages between boards (PBX.INI [MSP])", msp, sizeof msp / sizeof *msp, "Menu function 93.  Ports 18 and 11 must reach this computer");
            ch = editList(ini, "MSP", "BBS", "Boards callers can write to", 40, "<name>;<host>   e.g.  Vertrauen;vert.synchro.net") || ch;
            saved(ini, ch);
         }
         if(k == 10) saved(ini, editItems(ini, "FTP", "FTP server (PBX.INI [FTP])", ftpd, sizeof ftpd / sizeof *ftpd,
                                   "Restart pbxd after a change.  The port and passive ports must reach this PC"));
         if(k == 11) saved(ini, editItems(ini, "Network", "WAN addresses (PBX.INI [Network])", wan, sizeof wan / sizeof *wan,
                                   "Shown by pbxd, key N.  The page answers with the address that calls it"));
         if(k == 5) editQwkLinks(true);
         if(k == 6) editQwkLinks(false);
         if(k == 8) editFeeds();
         if(k == 9) editPosts();
         if(k == 3) saved(ini, editItems(ini, "MRC", "Multi Relay Chat (PBX.INI [MRC])", mrc, sizeof mrc / sizeof *mrc,
                                   "Menu function 92 (data = a room).  Restart pbxd after a change"));
         if(k == 2) saved(ini, editItems(ini, "DoorParty", "DoorParty (PBX.INI [DoorParty])", doorparty, sizeof doorparty / sizeof *doorparty,
                                   "Don't change the callers' password later (empty: name).  Add-on DOORPARTY, function 87"));
      }
      if(c == 17) for(;;)
      {
         menu_item lg[] = {
            { 'T', 6, 6, "     Two-factor, invisible logon" },
            { 'M', 6, 6, "     Matrix login" },
            { 'C', 6, 6, "     Callers' settings: the defaults" },
            { 'B', 6, 6, "     Message area list" },
            { 0, 0, 0, NULL }
         };
         int k = pickMenu(lg, "Login", 38, 14, 76, 19);
         if(k < 1) break;
         Ini ini;
         ini.load("PBX.INI");
         if(k == 2) saved(ini, editItems(ini, "Matrix", "Matrix login (PBX.INI [Matrix])", matrix, sizeof matrix / sizeof *matrix,
                              "A menu before the name is asked.  Functions 95-97.  Blank: no password"));
         if(k == 4) saved(ini, editItems(ini, "Messages", "Message area list (PBX.INI [Messages])", areaList, sizeof areaList / sizeof *areaList,
                              "Menu function 82 \"areas\".  Index: bar, MSG_INDEX.INI.  List: numbers"));
         if(k == 3) saved(ini, editItems(ini, "Callers", "Callers' settings (PBX.INI [Callers])", callers, sizeof callers / sizeof *callers,
                              "For callers who never changed them.  They do that with menu function 94"));
         if(k == 1)
         saved(ini, editItems(ini, "Login", "Login: two-factor, invisible (PBX.INI [Login])", tfa, sizeof tfa / sizeof *tfa,
                              "Two-factor: menu function 85.  Invisible: from this level (0 = off)"));
      }
      if(c == 16)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "Editor", "Message editor (PBX.INI [Editor])", editor, sizeof editor / sizeof *editor,
                              "Dictionary: DATA\\DICTIONARY.AFF and .DIC (Hunspell).  Callers: Ctrl-L"));
      }
      if(c == 15)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "Taglines", "Taglines (PBX.INI [Taglines])", tags, sizeof tags / sizeof *tags,
                              "DATA\\TAGLINES.DAT (one per line).  Callers change theirs with 82 tagmode"));
      }
      if(c == 14) edit_theme_picker();
      if(c == 2)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "Codes", "Display codes and scripts (PBX.INI [Codes])", codes, sizeof codes / sizeof *codes,
                              "%s = the script and its parameters; * codes as in door command lines"));
      }
      if(c == 3)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "PETSCII", "PETSCII ports (PBX.INI [PETSCII])", pet, sizeof pet / sizeof *pet,
                              "Every caller on these ports is PETSCII at that width.  pbxd restart needed"));
      }
      if(c == 4 || c == 5)
      {
         Ini ini;
         ini.load("PBX.INI");
         bool ch = c == 4
            ? editItems(ini, "TAP+", "TAP+ (PBX.INI [TAP+])", tap, sizeof tap / sizeof *tap,
                        "Media URL is put in front of cache files that aren't a full http(s) URL")
            : editList(ini, "TAP+", "Cache", "TAP+ files cached at login (PBX.INI [TAP+] Cache)", 12,
                       "<file or URL>[;<alias>]  e.g.  lobby.mod  or  http://bbs.com/logo.png;logo");
         saved(ini, ch);
      }
      if(c == 6)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "Draw", "ANSI editor (PBX.INI [Draw])", draw, sizeof draw / sizeof *draw,
                              "Pictures folder blank = the text files folder.  Online: menu function 80"));
      }
      if(c == 7) runAnsiEditor("");
      if(c == 8)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "JS", "JavaScript (PBX.INI [JS])", jsItems, sizeof jsItems / sizeof *jsItems,
                              "Blank = JS\\exec, JS\\mods, JS\\data in the system folder.  Menu function 81"));
      }
      if(c >= 9 && c <= 12)
      {
         Ini ini;
         ini.load("PBX.INI");
         bool ch = false;
         if(c == 9)  ch = editItems(ini, "SSH", "SSH server (PBX.INI [SSH])", sshItems, sizeof sshItems / sizeof *sshItems,
                                    "Callers log on to the BBS after SSH.  Blank key: DATA\\SSHHOST.KEY");
         if(c == 10) ch = editItems(ini, "TelnetTLS", "Telnet over TLS (PBX.INI [TelnetTLS])", tlsItems, sizeof tlsItems / sizeof *tlsItems,
                                    "Uses the certificate below (or the mail server's).  pbxd restart needed");
         if(c == 11) ch = editItems(ini, "WebSocket", "WebSocket (PBX.INI [WebSocket])", wsItems, sizeof wsItems / sizeof *wsItems,
                                    "For web terminals (fTelnet, xterm.js).  pbxd restart needed");
         bool filled = c == 12 && fillCertificate(ini);
         if(c == 12) ch = editItems(ini, "Certificate", "Certificate (PBX.INI [Certificate])", certItems, sizeof certItems / sizeof *certItems,
                                    "Blank files: the mail server's.  Domain + port 80: ssacme.py renews it");
         saved(ini, ch || filled);
      }
      if(c == 13)
      {
         std::string d = pbx_data_dir() ? pbx_data_dir() : "";
         if(d.empty()) { char h[1024]; pbx_host_path(syspath, h, sizeof h); d = h; }
         if(!d.empty() && d.back() != '/' && d.back() != '\\') d += '/';
         FILE *f = fopen((d + "CERTNOW.FLG").c_str(), "w");
         if(f) { fputs("PB-X: get a new certificate\n", f); fclose(f); }
         showText("Get a new certificate", f ? "pbxd asks Let's Encrypt within a minute (pbxd must be running).\nThe result is in PBXD.LOG; the request's own messages in the\ncertificate folder's acme.log."
                                            : "Can't write CERTNOW.FLG in the data folder.");
      }
   }
}

/* PB-X: MQTT (task 19) - PBX.INI [MQTT] and [MQTT Sub 1..8], used by pbxd */
static const char *mqttQos[]  = { "0", "1", "2", NULL };
static const char *mqttVerb[] = { "High", "Low", NULL };
static const char *mqttAct[]  = { "flag", "file", "run", NULL };

static void
editMqtt()
{
   static const Item broker[] = {
      { "MQTT on"                    , "Enabled"      , K_YES   , 0 , "No", NULL },
      { "Broker address"             , "Broker"       , K_STR   , 60, "127.0.0.1", NULL },
      { "Port"                       , "Port"         , K_STR   , 5 , "1883", NULL },
      { "TLS (encrypted, e.g. 8883)" , "TLS"          , K_YES   , 0 , "No", NULL },
      { "Keep-alive (seconds)"       , "KeepAlive"    , K_STR   , 5 , "60", NULL },
      { "User name"                  , "Username"     , K_STR   , 60, "", NULL },
      { "Password"                   , "Password"     , K_PASS  , 60, "", NULL },
      { "Client id"                  , "ClientId"     , K_STR   , 40, "pbx-bbs", NULL },
      { "Publish verbosity"          , "Verbosity"    , K_CHOICE, 0 , "High", mqttVerb },
      { "Publish QoS"                , "PublishQoS"   , K_CHOICE, 0 , "0", mqttQos },
      { "Subscribe QoS"              , "SubscribeQoS" , K_CHOICE, 0 , "1", mqttQos },
      { "Base topic"                 , "BaseTopic"    , K_STR   , 60, "pbx/bbs", NULL },
      { "Discovery prefix (HA)"      , "Discovery"    , K_STR   , 40, "homeassistant", NULL },
      { "Device id"                  , "DeviceId"     , K_STR   , 40, "pbx-bbs", NULL },
      { "Device name"                , "DeviceName"   , K_STR   , 40, "PB-X BBS", NULL },
      { "Stats every (seconds)"      , "StatsSeconds" , K_STR   , 5 , "60", NULL },
   };
   static const Item sub[] = {
      { "Name"                       , "Name"         , K_STR   , 40, "", NULL },
      { "Topic (+ and # allowed)"    , "Topic"        , K_STR   , 70, "", NULL },
      { "Action"                     , "Action"       , K_CHOICE, 0 , "flag", mqttAct },
      { "JSON field (blank = all)"   , "Json"         , K_STR   , 40, "", NULL },
      { "Value when empty"           , "Default"      , K_STR   , 40, "", NULL },
      { "File (flag / file)"         , "File"         , K_STR   , 70, "", NULL },
      { "Flag is on for"             , "On"           , K_STR   , 60, "on,yes,true,1,away,not_home", NULL },
      { "File text ({value})"        , "Template"     , K_STR   , 70, "{value}", NULL },
      { "Command (run, {value})"     , "Command"      , K_STR   , 70, "", NULL },
   };
   for(;;)
   {
      menu_item items[] = {
         { 'B', 6, 6, "     Broker and Home Assistant" },
         { 'S', 6, 6, "     Subscriptions (topics -> actions)" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "MQTT (Home Assistant)", 36, 14, 76, 17);
      if(c < 1) break;
      Ini ini;
      ini.load("PBX.INI");
      if(c == 1)
         saved(ini, editItems(ini, "MQTT", "MQTT (PBX.INI [MQTT])", broker, sizeof broker / sizeof *broker,
                              "pbxd publishes the BBS to Home Assistant.  pbxd restart needed"));
      if(c == 2)
      {
         for(;;)
         {
            std::string lines[8];
            menu_item si[9];
            for(int i = 0; i < 8; i++)
            {
               std::string sec = "MQTT Sub " + std::to_string(i + 1);
               std::string t = ini.get(sec, "Topic"), n = ini.get(sec, "Name");
               lines[i] = std::string("  ") + char('1' + i) + "  " + (t.empty() ? "(not used)" : (n.empty() ? t : n) + " - " + ini.get(sec, "Action", "flag"));
               if(lines[i].size() > 44) lines[i].resize(44);
               si[i] = { char('1' + i), 3, 3, (char *)lines[i].c_str() };
            }
            si[8] = { 0, 0, 0, NULL };
            int k = pickMenu(si, "MQTT subscriptions", 30, 9, 78, 18);
            if(k < 1) break;
            std::string sec = "MQTT Sub " + std::to_string(k);
            saved(ini, editItems(ini, sec, ("MQTT subscription " + std::to_string(k) + " (PBX.INI [" + sec + "])").c_str(),
                                 sub, sizeof sub / sizeof *sub,
                                 "flag: file made/deleted  file: text written  run: command.  pbxd restart needed"));
         }
      }
   }
}

/* Shift-F5: News, Email, FidoNet */
void
edit_internet_settings()
{
   for(;;)
   {
      menu_item items[] = {
         { 'N', 6, 6, "     News (Usenet)" },
         { 'E', 6, 6, "     Email server" },
         { 'F', 6, 6, "     FidoNet (tosser, mailer)" },
         { 'M', 6, 6, "     MQTT (Home Assistant)" },
         { 'A', 6, 6, "     AKAs (FidoNet addresses)" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "Internet & FidoNet", 40, 13, 76, 19);
      if(c < 1) break;
      if(c == 1) editNews();
      if(c == 2) editEmail();
      if(c == 3) editFtn();
      if(c == 4) editMqtt();
      if(c == 5) { edit_akas(); commit_settings(); }
   }
}

/* Shift-F1: everything pbxd runs by itself */
void edit_events_at();                        /* events.cpp: EVENTS.PRO */
void
edit_events()
{
   for(;;)
   {
      menu_item items[] = {
         { 'T', 6, 6, "     Times of the day" },
         { 'E', 6, 6, "     Every so many minutes" },
         { 'A', 6, 6, "     After mail arrives (FidoNet)" },
         { 'S', 6, 6, "     Sending posted mail (FidoNet)" },
         { 'K', 6, 6, "     Programs kept running" },
         { 'C', 6, 6, "     Claude bridge (AI chats)" },
         { 'N', 6, 6, "     Nightly: remove deleted users" },
         { 'W', 6, 6, "     Weekly: messages and file lists" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "Events (run by pbxd)", 40, 12, 78, 21);
      if(c < 1) return;
      if(c == 8)
      {
         static const char *days[] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday", NULL };
         static const Item weekly[] = {
            { "Clean up every week"              , "Weekly"       , K_YES, 0, "No", NULL },
            { "Day"                              , "WeeklyDay"    , K_CHOICE, 0, "Monday", days },
            { "At (hh:mm)"                       , "WeeklyTime"   , K_STR, 5, "04:00", NULL },
            { "Remove old messages (area limits)", "PurgeMessages", K_YES, 0, "Yes", NULL },
            { "Pack the JAM message bases"       , "PackMessages" , K_YES, 0, "Yes", NULL },
            { "Link replies"                     , "LinkMessages" , K_YES, 0, "Yes", NULL },
            { "Take missing files off the lists" , "MissingFiles" , K_YES, 0, "Yes", NULL },
         };
         Ini m;
         m.load("PBX.INI");
         saved(m, editItems(m, "Maintenance", "Weekly clean-up (PBX.INI [Maintenance])", weekly, 7, "The limits are set in each message area.  pbxmaint weekly; restart pbxd"));
         continue;
      }
      if(c == 7)
      {
         static const Item nightly[] = {
            { "Clean up the users every night"  , "Nightly"      , K_YES, 0, "No", NULL },
            { "At (hh:mm)"                      , "Time"         , K_STR, 5, "02:05", NULL },
            { "Remove users marked deleted"     , "RemoveDeleted", K_YES, 0, "Yes", NULL },
            { "Also unused for days (0 = off)"  , "UnusedDays"   , K_STR, 5, "0", NULL },
            { "  up to this level"              , "UnusedLevel"  , K_STR, 5, "25", NULL },
         };
         Ini m;
         m.load("PBX.INI");
         saved(m, editItems(m, "Maintenance", "Nightly users (PBX.INI [Maintenance])", nightly, 5, "NoKill users, the sysop and callers online always stay.  pbxmaint users"));
         continue;
      }
      if(c == 1) { edit_events_at(); commit_settings(); continue; }
      Ini ini;
      if(c == 6)
      {
         static const Item br[] = {
            { "Start it with pbxd" , "Enabled" , K_YES, 0, "No", NULL },
            { "Program"            , "Program" , K_STR, 79, "python CLAUDE\\pbxclaude.py", NULL },
         };
         ini.load("PBX.INI");
         saved(ini, editItems(ini, "AI Bridge", "Claude bridge (PBX.INI [AI Bridge])", br, 2,
                              "For AI chats of the kind Claude, docs/AI.md.  Works after pbxd is restarted"));
         continue;
      }
      if(c == 2 || c == 5)
      {
         ini.load("PBX.INI");
         saved(ini, c == 2 ? editList(ini, "Schedule", "Every", "Every so many minutes (PBX.INI [Schedule])", 0,
                                      "<minutes> <command>     e.g.  60 pbxbink poll")
                           : editList(ini, "Services", "Run", "Programs kept running (PBX.INI [Services])", 0,
                                      "A command pbxd starts with itself, starts again when it ends, and stops"));
         continue;
      }
      static const char *sm[] = { "Immediately", "After logoff", "By event", NULL };
      static const Item after[] = { { "After mail arrives, run", "AfterReceive", K_STR, 70, "pbxtoss toss", NULL } };
      static const Item send[] = {
         { "Send posted mail"        , "SendMail"    , K_CHOICE, 0, "Immediately", sm },
         { "By event: every (min)"   , "SendEvery"   , K_STR, 5, "0", NULL },
         { "Command"                 , "SendCommand" , K_STR, 79, "pbxtoss scan & pbxbink poll", NULL },
      };
      ini.load("FTN.INI");
      saved(ini, c == 3 ? editItems(ini, "Mailer", "After mail arrives (FTN.INI [Mailer])", after, 1, "Empty = nothing")
                        : editItems(ini, "Mailer", "Sending posted mail (FTN.INI [Mailer])", send, 3, "The same settings as in Internet & FidoNet, FidoNet"));
   }
}

/* F9: what a theme is made of */
void
edit_themes()
{
   for(;;)
   {
      menu_item items[] = {
         { 'M', 6, 6, "     Menu editor" },
         { 'L', 6, 6, "     Language editor (prompts)" },
         { 'O', 6, 6, "     Themes: order in the picker" },
         { 'P', 6, 6, "     Theme picker before login" },
         { 0, 0, 0, NULL }
      };
      int c = pickMenu(items, "Theme Options", 24, 9, 60, 14);
      if(c < 1) return;
      if(c == 1) menu_editor(0, NULL);
      if(c == 2) select_language(TRUE);
      if(c == 3)
      {
         Ini ini;
         ini.load("PBX.INI");
         saved(ini, editList(ini, "Themes", "Theme", "Themes, first to last (PBX.INI [Themes] Theme)", 0, "The theme's name (its folder in LANG), 8 characters at most"));
      }
      if(c == 4) edit_theme_picker();
   }
}

/* Shift-F6: add-ons.  The DLLs in ADDONS, on or off (PBX.INI [Addons] Load),
   and their settings.  ADDONS\NAME.SET describes those for a form:
      File    = DATA\NAME.INI            (or PBX.INI)
      Section = NAME
      Item    = Key;Label;text|yes|number|password|a,b,c;default
   (more Section lines start more forms).  Without a .SET the lines of
   DATA\NAME.INI, or else of PBX.INI [NAME], are edited as they are. */
static void
editRawIni(const std::string& file, const std::string& only)
{
   for(;;)
   {
      Ini ini;
      if(!ini.load(file)) { showText("Settings", ("Can't read " + file).c_str()); return; }
      std::vector<std::string> secs = only.empty() ? ini.sections("") : std::vector<std::string>{ only };
      std::string sec;
      if(secs.empty()) { showText("Settings", (file + " has no sections").c_str()); return; }
      if(secs.size() == 1) sec = secs[0];
      else
      {
         static std::vector<std::string> txt;
         txt.clear();
         if(secs.size() > 18) secs.resize(18);
         for(auto& s : secs) txt.push_back("     " + s.substr(0, 30));
         std::vector<menu_item> m;
         for(size_t i = 0; i < txt.size(); i++) m.push_back({ word('A' + i), 0, 0, (char *)txt[i].c_str() });
         m.push_back({ 0, 0, 0, NULL });
         int k = pickMenu(m.data(), file.c_str(), 36, 2, 76, 3 + int(txt.size()));
         if(k < 1) return;
         sec = secs[size_t(k - 1)];
      }
      std::vector<std::string> v;
      for(const Ini::L& l : ini.lines) if(!l.key.empty() && same(l.sec, sec)) v.push_back(l.key + " = " + l.val);
      std::vector<std::string> old = v;
      if(edit_list(v, (file + " [" + sec + "]").c_str(), "Key = value"))
      {
         /* the section's key lines again, in this order; its comments stay above them */
         size_t at = std::string::npos;
         for(size_t i = 0; i < ini.lines.size(); )
            if(!ini.lines[i].key.empty() && same(ini.lines[i].sec, sec)) { if(at == std::string::npos) at = i; ini.lines.erase(ini.lines.begin() + long(i)); }
            else i++;
         if(at == std::string::npos) at = size_t(ini.sectionEnd(sec));
         for(const std::string& s : v)
         {
            Ini::L l; l.sec = sec; l.raw = s;
            size_t e = s.find('=');
            if(e != std::string::npos) { l.key = trimS(s.substr(0, e)); l.val = trimS(s.substr(e + 1)); }
            ini.lines.insert(ini.lines.begin() + long(at++), l);
         }
         saved(ini, true);
      }
      if(secs.size() == 1) return;
   }
}

static void
addonSettings(const std::string& name)
{
   Ini def;
   if(!def.load("ADDONS\\" + name + ".SET"))
   {
      Ini own;
      if(own.load("DATA\\" + name + ".INI")) editRawIni("DATA\\" + name + ".INI", "");
      else
      {
         own.load("PBX.INI");
         bool has = false;
         for(auto& l : own.lines) if(!l.key.empty() && same(l.sec, name)) has = true;
         if(has) editRawIni("PBX.INI", name);
         else showText(name.c_str(), "This add-on has no settings pbxcfg knows of:\nno ADDONS\\NAME.SET, no DATA\\NAME.INI and\nno [NAME] section in PBX.INI.  See its manual.");
      }
      return;
   }
   struct Form { std::string section, title; std::vector<std::vector<std::string>> items; };
   std::vector<Form> forms;
   std::string file = "PBX.INI";
   for(const Ini::L& l : def.lines)
   {
      if(same(l.key, "File")) file = l.val;
      else if(same(l.key, "Section")) { size_t c = l.val.find(';'); Form f; f.section = trimS(l.val.substr(0, c)); f.title = c == std::string::npos ? f.section : trimS(l.val.substr(c + 1)); forms.push_back(f); }
      else if(same(l.key, "Item") && !forms.empty())
      {
         std::string v = trimS(l.raw.substr(l.raw.find('=') + 1));      /* not cut at " ;" */
         std::vector<std::string> p;
         size_t a = 0;
         for(;;) { size_t e = v.find(';', a); p.push_back(trimS(v.substr(a, e == std::string::npos ? e : e - a))); if(e == std::string::npos) break; a = e + 1; }
         p.resize(4);
         if(!p[0].empty() && forms.back().items.size() < 20) forms.back().items.push_back(p);
      }
   }
   while(!forms.empty())
   {
      int k = 1;
      if(forms.size() > 1)
      {
         std::vector<std::string> txt;
         std::vector<menu_item> m;
         for(auto& f : forms) txt.push_back("     " + f.title.substr(0, 32));
         for(size_t i = 0; i < txt.size(); i++) m.push_back({ word('A' + i), 0, 0, (char *)txt[i].c_str() });
         m.push_back({ 0, 0, 0, NULL });
         k = pickMenu(m.data(), name.c_str(), 36, 5, 76, 6 + int(txt.size()));
         if(k < 1) return;
      }
      Form& f = forms[size_t(k - 1)];
      std::vector<Item> it;
      std::vector<std::vector<std::string>> chS(f.items.size());
      std::vector<std::vector<const char *>> chP(f.items.size());
      for(size_t i = 0; i < f.items.size(); i++)
      {
         std::vector<std::string>& p = f.items[i];
         Item x = { p[1].c_str(), p[0].c_str(), K_STR, 79, p[3].c_str(), NULL };
         if(same(p[2], "yes")) x.kind = K_YES;
         else if(same(p[2], "password")) x.kind = K_PASS;
         else if(same(p[2], "number")) x.len = 7;
         else if(p[2].find(',') != std::string::npos)
         {
            size_t a = 0;
            for(;;) { size_t e = p[2].find(',', a); chS[i].push_back(p[2].substr(a, e == std::string::npos ? e : e - a)); if(e == std::string::npos) break; a = e + 1; }
            for(auto& c : chS[i]) chP[i].push_back(c.c_str());
            chP[i].push_back(NULL);
            x.kind = K_CHOICE; x.choices = chP[i].data();
         }
         it.push_back(x);
      }
      Ini ini;
      ini.load(file);
      if(!it.empty()) saved(ini, editItems(ini, f.section, (f.title + " (" + file + " [" + f.section + "])").c_str(), it.data(), int(it.size()), "The add-on reads this when it starts: restart pbxd after a change"));
      if(forms.size() == 1) return;
   }
}


/* PB-X: add-ons from GitHub (src/addonget).  [Addons] Repository = owner/name, one a line */
static std::string
askLine(const char *title, const char *label, int len)
{
   char v[81] = "";
   Field f;
   memset((void *)&f, 0, sizeof f);
   f.type = FRM_STRING; f.value = v; f.len = len; f.width = 60; f.x = 4; f.y = 3;
   FormWindow w(6, 9, 74, 14, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.define(&f, 1, 0x3E, 0x4E);
   w.escKeeps = true;
   w.open();
   w.title(title, 0x3E);
   w << "\n  " << label;
   tsw_cursoron();
   w.process();
   tsw_cursoroff();
   return trimS(v);
}
static bool
askTwo(const char *title, const std::string& text, const char *yes, const char *no)
{
   std::vector<std::string> l;
   std::string x;
   for(char c : text + "\n") if(c == '\n') { l.push_back(x.substr(0, 68)); x.clear(); } else x += c;
   if(l.size() > 15) l.resize(15);
   int h = int(l.size()) + 3, y = (22 - h) / 2;
   if(y < 1) y = 1;
   Window w(4, y, 76, y + h - 1, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.open();
   w.title(title, 0x3E);
   w << "\n";
   for(auto& t : l) { w << " "; w << t.c_str(); w << "\n"; }
   std::string a = std::string("  ") + yes, b = std::string("  ") + no;
   menu_item m[] = { { 0, 0, 0, (char *)b.c_str() }, { 0, 0, 0, (char *)a.c_str() }, { 0, 0, 0, NULL } };      /* "no" first: Enter alone installs nothing */
   return pickMenu(m, "", 28, y + h, 54, y + h + 3) == 2;
}
static void
addonsFromGitHub()
{
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      std::vector<std::string> repos = ini.getAll("Addons", "Repository"), txt;
      if(repos.empty()) repos.push_back("rmiles7721/PB-X");
      for(auto& r : repos) txt.push_back("  " + r.substr(0, 40));
      txt.push_back("  (another repository)");
      std::vector<menu_item> m;
      for(auto& t : txt) m.push_back({ 0, 0, 0, (char *)t.c_str() });
      m.push_back({ 0, 0, 0, NULL });
      int k = pickMenu(m.data(), "From which repository", 26, 5, 74, 6 + int(txt.size()));
      if(k < 1) return;
      std::string repo;
      if(size_t(k) == txt.size())
      {
         repo = askLine("A repository on GitHub", "owner/name, or its address:", 80);
         if(repo.empty()) continue;
         if(!addon_repo_name(repo)) { showText("GitHub", "That isn't a repository. Example: rmiles7721/PB-X"); continue; }
         if(std::find(repos.begin(), repos.end(), repo) == repos.end()) { repos.push_back(repo); ini.setAll("Addons", "Repository", repos); saved(ini, true); }
      }
      else { repo = repos[size_t(k - 1)]; if(!addon_repo_name(repo)) continue; }
      tsw_showfooter("Asking GitHub ...", BAR_COLOR);
      std::vector<AddonAsset> as;
      std::string err;
      if(!addon_list(ini.get("Addons", "ApiBase"), repo, as, err)) { showText(repo.c_str(), "Can't list its add-ons:\n" + err); continue; }
      size_t from = 0;
      const size_t PAGE = 17;
      for(;;)
      {
         size_t n = std::min(PAGE, as.size() - from);
         txt.clear(); m.clear();
         for(size_t i = from; i < from + n; i++)
         {
            const AddonAsset& a = as[i];
            char b[90];
            if(a.text.empty()) snprintf(b, sizeof b, " %-40.40s %-12.12s %6ld Kb", a.name.c_str(), a.tag.c_str(), (a.size + 1023) / 1024);
            else snprintf(b, sizeof b, " %-12.12s %-46.46s%5ld Kb", a.name.c_str(), a.text.c_str(), (a.size + 1023) / 1024);
            txt.push_back(b);
         }
         if(as.size() > PAGE) txt.push_back(from + n < as.size() ? " (more)" : " (back to the first)");
         for(auto& t : txt) m.push_back({ 0, 0, 0, (char *)t.c_str() });
         m.push_back({ 0, 0, 0, NULL });
         k = pickMenu(m.data(), repo.c_str(), 4, 3, 74, 4 + int(txt.size()));
         if(k < 1 || size_t(k) <= n) break;
         from = from + n < as.size() ? from + n : 0;
      }
      if(k < 1) continue;
      const AddonAsset& a = as[from + size_t(k - 1)];
      char host[1024];
      pbx_host_path(syspath, host, sizeof host);
      std::string sys = host;
      if(!sys.empty() && sys.back() != '/' && sys.back() != '\\') sys += '/';
      AddonPack p;
      tsw_showfooter("Downloading ...", BAR_COLOR);
      if(!addon_fetch(a, p, sys, err)) { showText(a.name.c_str(), "Not installed:\n" + err); continue; }
      std::string t;
      for(size_t i = 0; i < p.diz.size() && i < 4; i++) t += p.diz[i] + "\n";
      if(!t.empty()) t += "\n";
      for(size_t i = 0; i < p.files.size() && i < 6; i++) t += p.files[i].to + (p.files[i].merge ? "  (its new sections)" : p.files[i].keep ? "  (yours stays; new one = .NEW)" : "") + "\n";
      if(p.files.size() > 6) t += "... and " + std::to_string(p.files.size() - 6) + " more\n";
      if(!p.left.empty()) t += std::to_string(p.left.size()) + " other file(s) in it are not installed\n";
      t += "\nAn add-on is a program with full access to the BBS and this PC.\nInstall it only if you trust " + repo + ".";
      if(!askTwo(a.name.c_str(), t, "Install", "Don't install")) continue;
      if(!addon_install(p, sys, err)) { showText(a.name.c_str(), "Stopped: " + err); continue; }
      pbx_logf(PBXL_NORMAL, "add-on installed from %s: %s %s", repo.c_str(), a.name.c_str(), a.tag.c_str());
      std::string done = p.addons.empty() ? "Installed." : "Installed. It is loaded when a menu item runs it. One that works\nin the background: Always loaded, then restart pbxd (R in its window).";
      if(!p.notes.empty()) done += "\n";
      for(auto& l : p.notes) done += "\n" + l;
      showText(a.name.c_str(), done);
      return;
   }
}

void
edit_addons()
{
   for(;;)
   {
      Ini ini;
      ini.load("PBX.INI");
      std::vector<std::string> on, all;
      for(const std::string& l : ini.getAll("Addons", "Load"))
      {
         std::string w;
         for(char c : l + " ") if(c == ' ' || c == ',' || c == '\t') { if(!w.empty()) on.push_back(w); w.clear(); } else w += char(toupper((unsigned char)c));
      }
      char host[1024];
      pbx_host_path((std::string(syspath) + "ADDONS").c_str(), host, sizeof host);
#ifndef _WIN32
      pbx_resolve_case(host, sizeof host);
#endif
      if(DIR *d = opendir(host))
      {
         while(struct dirent *e = readdir(d))
         {
            std::string n = e->d_name;
            for(char& c : n) c = char(toupper((unsigned char)c));
            size_t dot = n.rfind('.');
            if(dot != std::string::npos && (n.substr(dot) == ".DLL" || n.substr(dot) == ".SO")) all.push_back(n.substr(0, dot));
         }
         closedir(d);
      }
      std::sort(all.begin(), all.end());
      std::string useV = ini.get("Addons", "LoadOnUse");
      bool onUse = useV.empty() || toupper((unsigned char)useV[0]) != 'N';
      auto isOn = [&](const std::string& n) { return std::find(on.begin(), on.end(), n) != on.end(); };
      for(const std::string& n : on) if(std::find(all.begin(), all.end(), n) == all.end()) all.push_back(n);
      if(all.size() > 18) all.resize(18);
      std::vector<std::string> txt;
      std::vector<menu_item> m;
      for(auto& n : all) { char b[60]; snprintf(b, sizeof b, " %-12.12s %-18s", n.c_str(), isOn(n) ? "always loaded" : onUse ? "when used" : "off"); txt.push_back(b); }
      for(size_t i = 0; i < txt.size(); i++) m.push_back({ word('A' + i), 0, 0, (char *)txt[i].c_str() });
      std::string useText = std::string(" Load the others when used: ") + (onUse ? "Yes" : "No");
      m.push_back({ 'Y', 0, 0, (char *)useText.c_str() });
      m.push_back({ 'Z', 0, 0, (char *)" Get add-ons from GitHub" });
      m.push_back({ 0, 0, 0, NULL });
      int k = pickMenu(m.data(), "Add-ons (DLLs in ADDONS)", 40, 3, 76, 6 + int(txt.size()));
      if(k < 1) return;
      if(size_t(k) == txt.size() + 1)
      {
         ini.set("Addons", "LoadOnUse", onUse ? "No" : "Yes");
         saved(ini, true);
         continue;
      }
      if(size_t(k) > txt.size()) { addonsFromGitHub(); continue; }
      std::string n = all[size_t(k - 1)];
      menu_item act[] = {
         { 'L', 0, 0, (char *)(isOn(n) ? "   Only when used" : "   Always loaded") },
         { 'S', 0, 0, (char *)"   Its settings" },
         { 0, 0, 0, NULL }
      };
      int a = pickMenu(act, n.c_str(), 50, 10, 74, 13);
      if(a == 1)
      {
         if(isOn(n)) on.erase(std::remove(on.begin(), on.end(), n), on.end()); else on.push_back(n);
         ini.setAll("Addons", "Load", on);
         saved(ini, true);
         showText("Add-ons", "Always loaded: for add-ons that work in the background (TGRELAY,\nWEATHER).  The others are loaded when a menu item runs them.\n\npbxd loads add-ons when it starts: restart it (R in its window).\nNodes: from the next call.");
      }
      if(a == 2) addonSettings(n);
   }
}

/* one line of FTN.INI [FTN], for editecho.cpp */
bool
ftn_setting(const char *key, const std::string& value)
{
   Ini ini;
   if(!ini.load("FTN.INI")) return false;
   ini.set("FTN", key, value);
   saved(ini, true);
   return true;
}
