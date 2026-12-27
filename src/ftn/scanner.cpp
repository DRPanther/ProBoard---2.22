/*
 * scanner.cpp - pbxtoss scan (see scanner.hpp)
 *
 * Exports messages written on the BBS (Local, not Sent): FTS-0004 echomail
 * with SEEN-BY/PATH, FTS-0009 MSGID/REPLY added when the BBS wrote none,
 * FTS-4008 TZUTC, FTS-5003 CHRS; netmail with INTL/FMPT/TOPT and a Via line
 * (FTS-4009), routed as the tosser routes.  Exported messages are marked Sent.
 */
#include "scanner.hpp"
#include "ftnarc.hpp"
#include "tosser.hpp"
#include "proboard.hpp"
#include "msgbase.hpp"
#include "pbx_platform.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <set>

static const char *PID = "PB-X pbxtoss";

static std::string
trimr(std::string s)
{
   while(!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
   return s;
}

static std::string
upper(std::string s)
{
   for(char& c : s) c = char(toupper((unsigned char)c));
   return s;
}

/* a BBS message -> FtnMsg (text, kludges in the text or in JAM subfields);
   route: with its SEEN-BY and PATH (a message that is tossed again) */
void
ftn_load_msg(Message& msg, FtnMsg& m, bool route)
{
   m.from = trimr(msg.from);
   m.to = trimr(msg.to);
   m.subj = trimr(msg.subj);
   struct tm tm;
   memset(&tm, 0, sizeof tm);
   tm.tm_year = msg.postDate.year() - 1900; tm.tm_mon = msg.postDate.month() - 1; tm.tm_mday = msg.postDate.day();
   tm.tm_hour = msg.postTime[0]; tm.tm_min = msg.postTime[1]; tm.tm_sec = msg.postTime[2];
   tm.tm_isdst = -1;
   m.when = mktime(&tm);
   if(m.when <= 0) m.when = time(NULL);
   m.date = ftn_date(m.when);

   std::string text;
   char buf[4096];
   for(long off = 0;; )
   {
      word n = msg.readText(buf, off, sizeof buf);
      if(!n) break;
      text.append(buf, n);
      off += n;
      if(text.size() > (8u << 20)) break;
   }
   std::string t2;
   for(char c : text) if(c != '\n') t2 += c == char(0x8D) ? '\r' : c;   // soft CRs: line ends here
   FtnMsg tmp;
   tmp.parseText(t2);
   m.body = tmp.body;
   m.kludges = tmp.kludges;
   std::vector<std::string> sub;
   if(msg.msgBase()->readKludges(msg, sub))
      for(const std::string& k : sub) m.kludges.push_back(k);
   /* our own SEEN-BY / PATH come later; INTL & co. are rebuilt */
   std::vector<std::string> keep;
   for(const std::string& k : m.kludges)
   {
      std::string u = upper(k.substr(0, 8));
      if(u.compare(0, 8, "SEEN-BY:") == 0 || u.compare(0, 5, "PATH:") == 0 || u.compare(0, 4, "INTL") == 0 ||
         u.compare(0, 4, "FMPT") == 0 || u.compare(0, 4, "TOPT") == 0 || u.compare(0, 3, "VIA") == 0) continue;
      keep.push_back(k);
   }
   if(route)
   {
      std::string t3;
      for(const std::string& k : m.kludges)
      {
         std::string u = upper(k.substr(0, 8));
         if(u.compare(0, 8, "SEEN-BY:") == 0) t3 += k + "\r";
         else if(u.compare(0, 5, "PATH:") == 0) t3 += "\1" + k + "\r";
      }
      FtnMsg r;
      r.parseText(t3);
      m.seenby = r.seenby;
      m.path = r.path;
   }
   m.kludges = keep;
}

static void load(Message& msg, FtnMsg& m) { ftn_load_msg(msg, m, false); }

/* the MSGID of message num in area (for REPLY) */
static std::string
msgidOf(long num, int area)
{
   Message p;
   if(num <= 0 || !p.read(num, area)) return "";
   FtnMsg pm;
   load(p, pm);
   return pm.kludge("MSGID");
}

static void
standardKludges(const FtnConfig& c, FtnMsg& m, const FtnAddr& aka, Message& msg, int area)
{
   if(m.kludge("MSGID").empty())
   {
      /* always the same for this message: when it has to go again (a disk was full, the
         program was stopped), every system on the way knows that it has it already */
      char b[16];
      const uint64_t h = ftn_dupe_text_hash(std::to_string(msg.num) + " " + std::to_string(msg.arrived) + " " + m.area, m);
      snprintf(b, sizeof b, "%08x", unsigned(uint32_t(h ^ h >> 32)));
      FtnAddr a = aka;
      m.kludges.insert(m.kludges.begin(), "MSGID: " + a.str(false, false) + " " + b);
   }
   if(m.kludge("REPLY").empty() && msg.prev > 0)
   {
      std::string r = msgidOf(msg.prev, area);
      if(!r.empty()) m.kludges.insert(m.kludges.begin() + 1, "REPLY: " + r);
   }
   if(m.kludge("PID").empty()) m.kludges.push_back(std::string("PID: ") + PID);
   if(m.kludge("TZUTC").empty()) m.kludges.push_back("TZUTC: " + ftn_tzutc(m.when));
   if(m.kludge("CHRS").empty() && m.kludge("CHARSET").empty()) m.kludges.push_back("CHRS: CP437 2");
}

ScanStats
ftn_scan(FtnConfig& c, FtnOutbound& out, bool all, const std::function<void(const std::string&)>& log)
{
   ScanStats st;
   FtnDupes dupes;                                        /* our own mail comes back over another link, too */
   auto say = [&](const char *fmt, auto... a) { char b[1024]; snprintf(b, sizeof b, fmt, a...); log(b); };
   if(!dupes.load(c.workDir + "/DUPES.DAT", c.dupeDays)) { say("!%s/DUPES.DAT can't be written: nothing is sent", c.workDir.c_str()); return st; }

   /* which echoes: ECHOTOSS.LOG (written by the BBS for each area posted to) or all */
   std::set<std::string> tags;
   char host[1024];
   pbx_host_path((c.sysPath + "ECHOTOSS.LOG").c_str(), host, sizeof host);
#ifndef _WIN32
   pbx_resolve_case(host, sizeof host);
#endif
   bool useLog = false, failed = false;
   if(!all)
      if(FILE *f = fopen(host, "rt"))
      {
         useLog = true;
         char b[256];
         while(fgets(b, sizeof b, f))
         {
            std::string t = b;
            while(!t.empty() && isspace((unsigned char)t.back())) t.pop_back();
            if(!t.empty()) tags.insert(upper(t));
         }
         fclose(f);
      }

   for(const FtnEcho& e : c.echoes)
   {
      if(!e.area) continue;
      if(useLog && !tags.count(e.tag)) continue;
      MsgArea ma;
      if(!ma.read(e.area) || !ma.msgBase) { say("!echo %s: area %d doesn't exist", e.tag.c_str(), e.area); continue; }
      FtnAddr aka;
      if(ma.aka < c.akas.size()) aka = c.akas[ma.aka];
      else if(!c.akas.empty()) aka = c.akas[0];
      long hi = ma.highMsg();
      for(long n = ma.lowMsg(); n > 0 && n <= hi; n++)
      {
         Message msg;
         if(!msg.read(n, e.area)) continue;
         if(!(msg.attr & MSGATTR_LOCAL) || (msg.attr & (MSGATTR_SENT | MSGATTR_DELETED))) continue;
         FtnMsg m;
         load(msg, m);
         m.area = e.tag;
         m.orig = aka; m.dest = aka;
         standardKludges(c, m, aka, msg, e.area);
         if(m.originLine().empty())
         {
            m.body.push_back("--- PB-X");
            std::string o = ma.origin[0] ? ma.origin : cfg.originline;
            m.body.push_back(" * Origin: " + trimr(o).substr(0, 60) + " (" + aka.str() + ")");
         }
         /* FTS-0004: SEEN-BY = us + everyone it goes to (same zone, no points); PATH = us */
         FtnAddr me = aka; me.point = 0; me.domain.clear();
         if(!aka.point) { m.seenby.push_back(me); m.path.push_back(me); }
         std::vector<const FtnLink *> to;
         for(const FtnAddr& a : e.links)
            if(const FtnLink *l = c.link(a)) if(l->active) to.push_back(l);
         for(const FtnLink *l : to) if(l->addr.zone == aka.zone && !l->addr.point) m.seenby.push_back(l->addr);
         bool sent = true;
         if(!dupes.add(ftn_dupe_hash(e.tag, m)) || !dupes.add(ftn_dupe_text_hash(e.tag, m))) { say("!%s", "DUPES.DAT can't be written: stopped"); return st; }
         for(const FtnLink *l : to)
         {
            const uint64_t gone = ftn_dupe_hash("SENT " + l->addr.str(false, true) + " " + e.tag, m);
            if(dupes.seen(gone)) continue;                /* it has it: an earlier run couldn't write to all of them */
            FtnMsg f = m;
            if(l->addr.zone != aka.zone)
            {
               f.seenby.clear();
               if(!aka.point) f.seenby.push_back(me);
               if(!l->addr.point) f.seenby.push_back(l->addr);
            }
            if(!out.echo(*l, f)) sent = false;
            else dupes.add(gone);
         }
         if(!sent) { say("!%s #%ld couldn't be written for every link: again next time", e.tag.c_str(), n); failed = true; continue; }
         msg.setFlag(MSGATTR_SENT);
         st.echomail++;
         say("  %s #%ld \"%s\" -> %u link(s)", e.tag.c_str(), n, m.subj.c_str(), unsigned(to.size()));
      }
   }
   if(useLog && !failed) remove(host);

   /* netmail */
   if(c.netmailArea)
   {
      MsgArea ma;
      if(ma.read(c.netmailArea) && ma.msgBase)
      {
         long hi = ma.highMsg();
         for(long n = ma.lowMsg(); n > 0 && n <= hi; n++)
         {
            Message msg;
            if(!msg.read(n, c.netmailArea)) continue;
            if(!(msg.attr & MSGATTR_LOCAL) || (msg.attr & (MSGATTR_SENT | MSGATTR_DELETED | MSGATTR_RECEIVED))) continue;
            FtnMsg m;
            load(msg, m);
            m.orig.zone = msg.origZone; m.orig.net = msg.origNet; m.orig.node = msg.origNode; m.orig.point = msg.origPoint;
            m.dest.zone = msg.destZone; m.dest.net = msg.destNet; m.dest.node = msg.destNode; m.dest.point = msg.destPoint;
            /* PB-X: the netmail area serves every network: our address
               for the destination (its domain / zone / net, or the link's
               own Aka), whatever AKA the area is set to */
            if(!m.orig.zone || c.isOurs(m.orig)) m.orig = c.akaFor(m.dest);
            m.orig.domain = c.domainFor(m.orig.zone);
            m.dest.domain = c.domainFor(m.dest.zone);
            if(!m.dest.valid() || !m.dest.zone) { say("!netmail #%ld has no destination address", n); continue; }
            m.attr = 0;
            if(msg.attr & MSGATTR_PRIVATE) m.attr |= FA_PRIVATE;
            if(msg.attr & MSGATTR_CRASH) m.attr |= FA_CRASH;
            if(msg.attr & MSGATTR_FILEREQ) m.attr |= FA_FREQ;
            if(msg.attr & MSGATTR_FILE) m.attr |= FA_FILE;
            if(msg.attr & MSGATTR_RECEIPTREQ) m.attr |= FA_RRQ;
            standardKludges(c, m, m.orig, msg, c.netmailArea);
            const FtnLink *r = c.routeFor(m.dest);
            if(!r) { st.noRoute++; say("!netmail #%ld to %s: no route", n, m.dest.str().c_str()); continue; }
            time_t t = time(NULL);
            struct tm g = *gmtime(&t);
            char v[128];
            snprintf(v, sizeof v, "Via %s @%04d%02d%02d.%02d%02d%02d.UTC %s", m.orig.str().c_str(),
                     g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec, PID);
            m.via.push_back(v);
            /* file attach: the subject names the files; they go to the route link with the mail */
            if(msg.attr & MSGATTR_FILE)
            {
               std::string names;
               std::string s = m.subj;
               size_t i = 0;
               while(i < s.size())
               {
                  while(i < s.size() && s[i] == ' ') i++;
                  size_t b = i;
                  while(i < s.size() && s[i] != ' ') i++;
                  if(b == i) break;
                  std::string f = s.substr(b, i - b);
                  char hf[1024];
                  pbx_host_path(f.c_str(), hf, sizeof hf);
                  if(!ftn_exists(hf)) { say("!netmail #%ld: attached file %s not found", n, f.c_str()); continue; }
                  std::string base = ftn_link_bso_base(c, *r);
                  ftn_bso_attach(base, ftn_flavour(r->flavour), hf, (msg.attr & MSGATTR_KILL) ? '^' : 0);
                  std::string nm = f.substr(f.find_last_of("\\/:") + 1);
                  names += (names.empty() ? "" : " ") + nm;
                  st.attaches++;
               }
               m.subj = names;
            }
            if(!out.netmail(*r, m)) { say("!netmail #%ld couldn't be written: again next time", n); continue; }
            if(msg.attr & MSGATTR_KILL) msg.msgBase()->deleteMsg(msg);
            else msg.setFlag(MSGATTR_SENT);
            st.netmail++;
            say("  netmail #%ld to %s (%s) via %s", n, m.to.c_str(), m.dest.str().c_str(), r->addr.str().c_str());
         }
      }
      else say("!NetmailArea %d doesn't exist", c.netmailArea);
   }
   return st;
}
