/*
 * tosser.cpp - pbxtoss: inbound mail (see tosser.hpp)
 */
#include "pbx_dbglog.hpp"
#include "autoarea.hpp"
#include "scanner.hpp"
#include "tosser.hpp"
#include "ftnarc.hpp"
#include "areafix.hpp"
#include "areareq.hpp"
#include "tic.hpp"
#include "proboard.hpp"
#include "msgbase.hpp"
#include "pbx_platform.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>

#ifdef _WIN32
static const char SEP = '\\';
#else
static const char SEP = '/';
#endif

/* ------------------------------------------------------------- dupes */

struct Fnv
{
   uint64_t h = 1469598103934665603ULL;
   void operator()(const std::string& s)
   {
      for(unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
      h ^= 0xFF; h *= 1099511628211ULL;
   }
};

static std::string
dupe_up(std::string t)
{
   for(char& c : t) c = char(toupper((unsigned char)c));
   return t;
}

uint64_t
ftn_dupe_text_hash(const std::string& tag, const FtnMsg& m)
{
   Fnv mix;
   mix(dupe_up(tag)); mix("TEXT");
   mix(m.from); mix(m.to); mix(m.subj); mix(m.date);
   for(std::string l : m.body)                          /* what systems on the way change: blanks, tear line */
   {
      while(!l.empty() && isspace((unsigned char)l.back())) l.pop_back();
      if(!l.empty() && l != "---" && l.compare(0, 4, "--- ") != 0) mix(l);
   }
   return mix.h;
}

uint64_t
ftn_dupe_hash(const std::string& tag, const FtnMsg& m)
{
   std::string id = m.kludge("MSGID");
   if(id.empty()) return ftn_dupe_text_hash(tag, m);      /* FTS-0009 says to use one; some old software doesn't */
   Fnv mix;
   mix(dupe_up(tag));
   mix("MSGID"); mix(id);
   if(tag.empty())
   {
      /* netmail: one MSGID can go to several people, and robots use one for all parts of an answer */
      mix(m.dest.str(false, true)); mix(m.to); mix(std::to_string(ftn_dupe_text_hash(tag, m)));
   }
   return mix.h;
}

bool
FtnDupes::load(const std::string& p, int days)
{
   all.clear();
   if(f) { fclose(f); f = nullptr; }
   uint32_t cut = uint32_t(time(NULL)) - uint32_t(days > 0 ? days : 365) * 86400u;
   std::string keep;
   bool rewrite = false;
   if(FILE *r = fopen(p.c_str(), "rb"))
   {
      unsigned char b[12];
      size_t n;
      while((n = fread(b, 1, 12, r)) == 12)
      {
         uint64_t h = 0;
         for(int i = 7; i >= 0; i--) h = h << 8 | b[i];
         uint32_t t = b[8] | b[9] << 8 | b[10] << 16 | uint32_t(b[11]) << 24;
         if(t < cut) { rewrite = true; continue; }
         all.insert(h);
         keep.append((char *)b, 12);
      }
      if(n) rewrite = true;                              /* a record that was cut off: what comes after it would be misread */
      fclose(r);
   }
   if(rewrite)
   {
      std::string tmp = p + ".new";
      if(FILE *o = fopen(tmp.c_str(), "wb"))
      {
         bool ok = fwrite(keep.data(), 1, keep.size(), o) == keep.size();
         if(fclose(o) == 0 && ok) { remove(p.c_str()); if(rename(tmp.c_str(), p.c_str()) != 0) return false; }
         else { remove(tmp.c_str()); return false; }
      }
      else return false;
   }
   f = fopen(p.c_str(), "ab");
   return f != nullptr;
}

bool
FtnDupes::add(uint64_t h)
{
   if(!all.insert(h).second) return true;
   uint32_t t = uint32_t(time(NULL));
   unsigned char b[12];
   for(int i = 0; i < 8; i++) b[i] = uint8_t(h >> (8 * i));
   for(int i = 0; i < 4; i++) b[8 + i] = uint8_t(t >> (8 * i));
   return f && fwrite(b, 1, 12, f) == 12 && fflush(f) == 0;
}

void
ftn_area_msgids(int area, const std::string& tag, std::unordered_set<uint64_t>& to)
{
   MsgArea ma;
   if(!ma.read(area) || ma.msgBaseType != MSGBASE_JAM) return;
   char h[1024];
   pbx_host_path((std::string(ma.path) + ".JHR").c_str(), h, sizeof h);
#ifndef _WIN32
   pbx_resolve_case(h, sizeof h);
#endif
   FILE *f = fopen(h, "rb");
   if(!f) return;
   std::string d;
   char buf[65536];
   for(size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0; ) d.append(buf, n);
   fclose(f);
   auto u32 = [&](size_t p) { return uint32_t((unsigned char)d[p]) | uint32_t((unsigned char)d[p + 1]) << 8 | uint32_t((unsigned char)d[p + 2]) << 16 | uint32_t((unsigned char)d[p + 3]) << 24; };
   size_t p = 1024;
   while(p + 76 <= d.size())
   {
      if(d.compare(p, 4, std::string("JAM\0", 4)) != 0)                  /* a hole */
      {
         p = d.find(std::string("JAM\0", 4), p + 1);
         if(p == std::string::npos) break;
         continue;
      }
      size_t s = p + 76, e = std::min(d.size(), s + size_t(u32(p + 8)));
      p = e;
      while(s + 8 <= e)
      {
         const uint32_t id = u32(s) & 0xFFFF, len = u32(s + 4);
         if(len > e - s - 8) break;
         if(id == 4) { FtnMsg m; m.kludges.push_back("MSGID: " + d.substr(s + 8, len)); to.insert(ftn_dupe_hash(tag, m)); }
         s += 8 + len;
      }
   }
}

/* ------------------------------------------------------------- areas */

static void
cpy(char *dst, const std::string& s, size_t max)
{
   strncpy(dst, s.c_str(), max);
   dst[max] = 0;
}

long
pbx_write_area(int area, const FtnMsg& m, uint32_t attr, const std::string& note)
{
   Message msg;
   if(!msg.setArea(area)) return -1;
   cpy(msg.from, m.from, 35);
   cpy(msg.to, m.to, 35);
   cpy(msg.subj, m.subj, 65);
   time_t when = m.when ? m.when : time(NULL);
   struct tm lt = *localtime(&when);
   msg.postDate.set(lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900);
   msg.postTime.set(lt.tm_hour, lt.tm_min, lt.tm_sec);
   time_t now = time(NULL);
   lt = *localtime(&now);
   msg.recvDate.set(lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900);
   msg.recvTime.set(lt.tm_hour, lt.tm_min, lt.tm_sec);
   FtnAddr o = m.orig;
   if(!m.area.empty() && m.originAddr().valid()) o = m.originAddr();
   msg.origZone = o.zone; msg.origNet = o.net; msg.origNode = o.node; msg.origPoint = o.point;
   msg.destZone = m.dest.zone; msg.destNet = m.dest.net; msg.destNode = m.dest.node; msg.destPoint = m.dest.point;
   msg.cost = m.cost;
   msg.attr = attr;

   std::string t;
   for(const std::string& k : m.kludges) t += "\1" + k + "\r";
   if(m.area.empty())
   {
      t += "\1INTL " + std::to_string(m.dest.zone) + ":" + std::to_string(m.dest.net) + "/" + std::to_string(m.dest.node) +
           " " + std::to_string(m.orig.zone) + ":" + std::to_string(m.orig.net) + "/" + std::to_string(m.orig.node) + "\r";
      if(m.orig.point) t += "\1FMPT " + std::to_string(m.orig.point) + "\r";
      if(m.dest.point) t += "\1TOPT " + std::to_string(m.dest.point) + "\r";
   }
   if(!note.empty()) t += note + "\r";
   for(const std::string& l : m.body) t += l + "\r";
   if(!m.area.empty())
   {
      for(const std::string& l : ftn_seenby_lines(m.seenby)) t += "\1" + l + "\r";
      for(const std::string& l : ftn_seenby_lines(m.path, "PATH: ", false)) t += "\1" + l + "\r";
   }
   for(const std::string& v : m.via) t += "\1" + v + "\r";

   FILE *f = fopen(pbx_msgtmp.c_str(), "wb");
   if(!f) return -1;
   fwrite(t.data(), 1, t.size(), f);
   fclose(f);
   long n = msg.msgBase()->appendMsg(msg);
   remove(pbx_msgtmp.c_str());
   return n;
}

/* ------------------------------------------------------------- toss */

struct Tosser
{
   FtnConfig& c;
   FtnOutbound& out;
   std::function<void(const std::string&)> log;
   TossStats st;
   FtnDupes dupes;
   bool lost = false;        /* PB-X: a message of this packet couldn't be stored anywhere */
   std::map<int, std::unordered_set<uint64_t>> there;     /* what is in the areas themselves, read when needed */

   std::unordered_set<uint64_t>& inArea(const FtnEcho& e)
   {
      auto it = there.find(e.area);
      if(it == there.end()) { it = there.emplace(e.area, std::unordered_set<uint64_t>()).first; ftn_area_msgids(e.area, e.tag, it->second); }
      return it->second;
   }
   void remember(uint64_t h) { if(!dupes.add(h)) { if(!warned) say("!%s", "DUPES.DAT can't be written"); warned = true; } }
   bool warned = false;

   void say(const char *fmt, ...) __attribute__((format(printf, 2, 3)))
   {
      char b[2048];
      va_list a;
      va_start(a, fmt);
      vsnprintf(b, sizeof b, fmt, a);
      va_end(a);
      log(b);                     /* pbxtoss logs it */
   }

   void bad(const FtnMsg& m, const std::string& why)
   {
      st.bad++;
      say("  bad: %s%s from %s: %s", m.area.empty() ? "netmail" : "echo ", m.area.c_str(), m.from.c_str(), why.c_str());
      if(!c.badArea) { lost = true; return; }       /* the packet is kept (.bad) */
      FtnMsg b = m;
      std::string note = "[pbxtoss: " + why + "]";
      if(!m.area.empty()) note += "\rAREA:" + m.area;
      if(pbx_write_area(c.badArea, b, MSGATTR_SENT | (m.area.empty() ? MSGATTR_NETMAIL : MSGATTR_ECHOMAIL), note) < 1)
      {
         say("!can't write to the bad area %d", c.badArea);
         lost = true;
      }
   }

   static bool inList(const std::vector<FtnAddr>& v, const FtnAddr& a)
   {
      for(const FtnAddr& x : v) if(x.net == a.net && x.node == a.node && !a.point) return true;
      return false;
   }

   void echomail(FtnMsg& m, const FtnPktHeader& h, bool secure)
   {
      if(pbx_dbg_on())
         pbx_dbg("toss echomail %s from \"%s\" to \"%s\" subj \"%s\" msgid \"%s\" (packet from %s, %s inbound)",
                 m.area.c_str(), m.from.c_str(), m.to.c_str(), m.subj.c_str(), m.kludge("MSGID").c_str(),
                 h.orig.str().c_str(), secure ? "secure" : "unsecure");
      FtnAddr from = h.orig;
      if(from.domain.empty()) from.domain = c.domainFor(from.zone);
      const FtnLink *src = c.link(from);
      if(!secure) { bad(m, "echomail in the unsecure inbound"); return; }
      if(!src) { bad(m, "from " + from.str() + ", which isn't a link"); return; }
      FtnEcho *e = c.echo(m.area);
      if(!e) e = ftn_new_echo(c, *src, m.area, log);       /* [New Areas] */
      if(!e) { bad(m, "unknown echo " + m.area); return; }
      bool linked = false;
      for(const FtnAddr& a : e->links) if(a == from) linked = true;
      if(!linked) { bad(m, from.str() + " isn't linked to " + e->tag); return; }
      ftn_request_mail(c, e->tag, from, false);

      /* three times: the list by MSGID, the list by text (another MSGID or none), and
         the area itself (mail older than the list, or the list was lost) */
      const uint64_t dh = ftn_dupe_hash(e->tag, m), th = ftn_dupe_text_hash(e->tag, m);
      if(dupes.seen(dh) || dupes.seen(th) || (e->area && inArea(*e).count(dh)))
      {
         st.dupes++;
         say("  dupe in %s from %s (%s)", e->tag.c_str(), from.str().c_str(), m.kludge("MSGID").c_str());
         if(c.dupeArea) pbx_write_area(c.dupeArea, m, MSGATTR_ECHOMAIL | MSGATTR_SENT, "AREA:" + e->tag);
         return;
      }
      /* FTS-0004: forward to every link of the echo not in SEEN-BY (and not the sender);
         SEEN-BY gets us and everyone we send to; PATH gets us */
      FtnAddr me = c.akaFor(from);
      /* new here, but not for the others: it went through us before (PATH), or it is
         older than the list goes back, so nobody can say.  Kept in the area, not sent on */
      const bool own = from.point && from.net == me.net && from.node == me.node;      /* our point's PATH names us already */
      const bool been = !me.point && !own && inList(m.path, me);
      const bool old = m.when > 0 && time(NULL) - m.when > time_t(c.dupeDays > 0 ? c.dupeDays : 365) * 86400;
      if(been || old) say("  %s from %s (%s): %s, not sent on", e->tag.c_str(), from.str().c_str(), m.kludge("MSGID").c_str(), been ? "it went through us before" : "older than DupeDays");
      std::vector<const FtnLink *> to;
      for(const FtnAddr& a : e->links)
      {
         if(a == from || been || old) continue;
         const FtnLink *l = c.link(a);
         if(!l || !l->active) continue;
         if(l->addr.zone == from.zone && inList(m.seenby, l->addr)) continue;
         to.push_back(l);
      }
      std::vector<FtnAddr> sb = m.seenby;
      FtnAddr me2 = me; me2.point = 0;
      if(!me.point) sb.push_back(me2);
      for(const FtnLink *l : to) if(l->addr.zone == from.zone && !l->addr.point) sb.push_back(l->addr);
      std::vector<FtnAddr> path = m.path;
      if(!me.point && (path.empty() || path.back().net != me.net || path.back().node != me.node)) path.push_back(me2);

      FtnMsg loc = m;
      loc.seenby = sb; loc.path = path;
      if(e->area)
      {
         long n = pbx_write_area(e->area, loc, MSGATTR_ECHOMAIL | MSGATTR_SENT);
         if(pbx_dbg_on()) pbx_dbg("  -> area %d (%s) message %ld; forward to %zu link(s)", e->area, e->tag.c_str(), n, to.size());
         if(n < 1) { say("!can't write to area %d (%s)", e->area, e->tag.c_str()); bad(m, "area write failed"); return; }
         st.echomail++;
      }
      remember(dh); remember(th);  /* only now: a packet that is kept can be tossed again.  Before it goes to anyone */
      if(e->area) inArea(*e).insert(dh);
      for(const FtnLink *l : to)
      {
         FtnMsg f = loc;
         if(l->addr.zone != from.zone)
         {
            /* into another zone: SEEN-BYs of this zone mean nothing there */
            f.seenby.clear();
            if(!me.point) f.seenby.push_back(me2);
            if(!l->addr.point) f.seenby.push_back(l->addr);
         }
         if(out.echo(*l, f)) st.forwarded++;
      }
   }

   /* Mail in the bad area whose echo exists now, or can be made now: toss it
      as if it came in again, and take it out of the bad area. */
   void retoss()
   {
      if(!c.badArea) return;
      MsgArea ma;
      if(!ma.read(c.badArea) || !ma.msgBase) return;
      long hi = ma.highMsg();
      int done = 0;
      for(long n = ma.lowMsg(); n > 0 && n <= hi; n++)
      {
         Message msg;
         if(!msg.read(n, c.badArea) || (msg.attr & MSGATTR_DELETED)) continue;
         FtnMsg m;
         ftn_load_msg(msg, m, true);
         size_t i = 0;
         while(i < m.body.size() && i < 3 && m.body[i].compare(0, 5, "AREA:")) i++;
         if(i >= m.body.size() || i >= 3 || !i || m.body[i - 1].compare(0, 10, "[pbxtoss: ")) continue;
         std::string why = m.body[i - 1], tag = ftn_echo_tag(m.body[i].substr(5));
         if(tag.empty() || (why.find("unknown echo ") == std::string::npos && why.find(" isn't linked to ") == std::string::npos)) continue;
         m.body.erase(m.body.begin(), m.body.begin() + i + 1);
         m.area = tag;
         m.orig.zone = msg.origZone; m.orig.net = msg.origNet; m.orig.node = msg.origNode; m.orig.point = msg.origPoint;
         /* who sent it to us: the last system in PATH that is a link, else the only uplink of the zone */
         const FtnLink *src = nullptr;
         if(!m.path.empty())
            for(const FtnLink& l : c.links)
               if(l.active && l.addr.zone == m.orig.zone && l.addr.net == m.path.back().net && l.addr.node == m.path.back().node && !l.addr.point) src = &l;
         const bool guess = !src;
         if(!src)
         {
            int k = 0;
            const FtnLink *one = nullptr;
            for(const FtnLink& l : c.links) if(l.active && l.uplink && l.addr.zone == m.orig.zone) { one = &l; k++; }
            if(k == 1) src = one;
         }
         if(!src) continue;
         FtnEcho *e = c.echo(tag);
         if(!e) e = ftn_new_echo(c, *src, tag, log, !guess);
         if(!e) continue;
         bool linked = false;
         for(const FtnAddr& a : e->links) if(a == src->addr) linked = true;
         if(!linked) continue;
         FtnPktHeader h;
         h.orig = src->addr;
         int wasBad = st.bad;
         echomail(m, h, true);
         if(st.bad != wasBad || lost) continue;
         Message again;
         if(again.read(n, c.badArea)) again.msgBase()->deleteMsg(again);
         done++;
      }
      if(done) say("%d message(s) of the bad area tossed again", done);
   }

   void netmail(FtnMsg& m, bool secure)
   {
      if(m.dest.domain.empty()) m.dest.domain = c.domainFor(m.dest.zone);
      const uint64_t dh = ftn_dupe_hash("", m);            /* the same packet again, or a loop */
      if(dupes.seen(dh))
      {
         st.dupes++;
         say("  dupe: netmail from %s (%s) to %s", m.from.c_str(), m.orig.str().c_str(), m.dest.str().c_str());
         return;
      }
      const int wasBad = st.bad;
      const bool wasLost = lost;
      netmailNew(m, secure);
      if(st.bad == wasBad && lost == wasLost) remember(dh);
   }

   void netmailNew(FtnMsg& m, bool secure)
   {
      FtnAddr boss = m.dest; boss.point = 0;
      if(c.isOurs(m.dest) || (m.dest.point == 0 && c.isOurs(boss)))
      {
         if(ftn_is_areafix(m)) { ftn_areafix(c, out, m, log); st.areafix++; return; }   /* not kept: it holds a password */
         if(secure) ftn_request_answer(c, out, m, log);
         if(!c.netmailArea) { bad(m, "netmail for us, but no NetmailArea in FTN.INI"); return; }
         uint32_t a = MSGATTR_NETMAIL | MSGATTR_SENT;
         if(m.attr & FA_PRIVATE) a |= MSGATTR_PRIVATE;
         if(m.attr & FA_FILE) a |= MSGATTR_FILE;
         if(m.attr & FA_FREQ) a |= MSGATTR_FILEREQ;
         if(pbx_write_area(c.netmailArea, m, a) < 1) { bad(m, "can't write to the netmail area"); return; }
         st.netmail++;
         say("  netmail from %s (%s) to %s", m.from.c_str(), m.orig.str().c_str(), m.to.c_str());
         return;
      }
      /* not ours: route it (FTS-4009: add a Via line), but only for our links */
      if(!secure) { bad(m, "netmail for " + m.dest.str() + " in the unsecure inbound"); return; }
      const FtnLink *r = c.routeFor(m.dest);
      if(!r) { bad(m, "no route to " + m.dest.str()); return; }
      time_t t = time(NULL);
      struct tm g = *gmtime(&t);
      char v[128];
      snprintf(v, sizeof v, "Via %s @%04d%02d%02d.%02d%02d%02d.UTC PB-X pbxtoss",
               c.akaFor(m.dest).str().c_str(), g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec);
      if(m.via.size() > 60) { bad(m, "too many Via lines (a loop?)"); return; }
      m.via.push_back(v);
      if(out.netmail(*r, m)) { st.routed++; say("  netmail to %s routed via %s", m.dest.str().c_str(), r->addr.str().c_str()); }
   }

   /* one packet; false: bad packet (left renamed .bad) */
   bool packet(const std::string& path, bool secure)
   {
      FtnPktReader r;
      std::string name = path.substr(path.find_last_of("/\\") + 1);
      if(!r.open(path)) { say("!%s: %s", name.c_str(), r.error().c_str()); return false; }
      FtnPktHeader h = r.header();
      if(h.orig.domain.empty()) h.orig.domain = c.domainFor(h.orig.zone);
      if(h.dest.domain.empty()) h.dest.domain = c.domainFor(h.dest.zone);
      if(!c.isOurs(h.dest)) { say("!%s is for %s, not us", name.c_str(), h.dest.str().c_str()); return false; }
      const FtnLink *l = c.link(h.orig);
      if(l && !l->pktPw.empty())
      {
         bool ok = h.password.size() == l->pktPw.size();
         for(size_t i = 0; ok && i < h.password.size(); i++)
            if(toupper((unsigned char)h.password[i]) != toupper((unsigned char)l->pktPw[i])) ok = false;
         if(!ok) { say("!%s from %s: wrong packet password", name.c_str(), h.orig.str().c_str()); return false; }
      }
      say("packet %s from %s (%s)", name.c_str(), h.orig.str(false, true).c_str(), secure ? "secure" : "unsecure");
      FtnMsg m;
      int k, n = 0;
      while((k = r.next(m)) == 1)
      {
         n++;
         if(m.orig.domain.empty()) m.orig.domain = c.domainFor(m.orig.zone);
         if(!m.area.empty()) echomail(m, h, secure && l);
         else netmail(m, secure && l);
      }
      if(k < 0) say("!%s: %s after %d message(s)", name.c_str(), r.error().c_str(), n);
      return k == 0;              /* PB-X: damaged: kept as .bad.  What was in it already is a dupe next time */
   }

   void dir(const std::string& d, bool secure)
   {
      if(d.empty()) return;
      for(const std::string& f : ftn_list_dir(d))
      {
         std::string p = d + SEP + f;
         if(ftn_is_bundle(f) && ftn_file_size(p) == 0) { remove(p.c_str()); continue; }   // truncated ARCmail
         if(!ftn_is_bundle(f)) continue;
         st.bundles++;
         std::string err;
         std::vector<std::string> got;
         if(!ftn_is_zip(p) || !ftn_unzip(p, d, got, err))
         {
            say("!%s: %s - renamed .bad", f.c_str(), err.empty() ? "not a ZIP bundle" : err.c_str());
            rename(p.c_str(), (p + ".bad").c_str());
            continue;
         }
         remove(p.c_str());
      }
      for(const std::string& f : ftn_list_dir(d))
      {
         if(!ftn_is_pkt(f)) continue;
         std::string p = d + SEP + f;
         st.packets++;
         lost = false;
         bool ok = packet(p, secure);
         if(ok && lost)
         {
            /* PB-X: never throw mail away: a message had nowhere to go
               (no BadArea, or it couldn't be written), so the packet stays */
            std::string bd = d + SEP + "BAD";
            ftn_mkdirs(bd);
            std::string b = bd + SEP + f;
            for(int i = 1; ftn_exists(b) && i < 1000; i++) b = bd + SEP + std::to_string(i) + "_" + f;
            if(rename(p.c_str(), b.c_str()) == 0)
               say("!%s kept in %s: a message in it couldn't be stored (set BadArea in FTN.INI)", f.c_str(), bd.c_str());
            else
            {
               say("!%s kept as .bad: a message in it couldn't be stored (set BadArea in FTN.INI)", f.c_str());
               rename(p.c_str(), (p.substr(0, p.size() - 4) + ".bad").c_str());
            }
         }
         else if(ok) remove(p.c_str());
         else
         {
            st.badPackets++;
            std::string b = p.substr(0, p.size() - 4) + ".bad";
            rename(p.c_str(), b.c_str());
         }
      }
   }
};

TossStats
ftn_toss(FtnConfig& c, FtnOutbound& out, const std::function<void(const std::string&)>& log)
{
   Tosser t{ c, out, log, {}, {} };
   if(!t.dupes.load(c.workDir + SEP + "DUPES.DAT", c.dupeDays))
   {
      t.say("!%s%cDUPES.DAT can't be written: nothing is tossed, the mail stays in the inbound", c.workDir.c_str(), SEP);
      return t.st;
   }
   t.retoss();
   t.dir(c.inbound, true);
   if(c.unsecure != c.inbound) t.dir(c.unsecure, false);
   for(int pass = 0; pass < 2; pass++)
   {
      if(pass && c.unsecure == c.inbound) break;
      TicStats ts = ftn_tic_toss(c, pass ? c.unsecure : c.inbound, !pass, log);
      t.st.tics += ts.received; t.st.badTics += ts.bad;
   }
   ftn_request_check(c, out, log);
   return t.st;
}
