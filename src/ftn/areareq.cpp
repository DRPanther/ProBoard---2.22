/*
 * areareq.cpp - see areareq.hpp
 *
 * Copyright (C) 2026 PB-X contributors.  GPL 3.
 */
#include "areareq.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

void pbx_ftn_signal(const char *name);               /* msg.cpp: tells pbxd that mail waits */

typedef std::string S;

static S up(S s) { for(char& c : s) c = char(toupper((unsigned char)c)); return s; }

namespace {
struct Req
{
   S tag, net;
   bool file = false;                                 /* a file echo: FileFix */
   FtnAddr uplink;                                    /* asked now */
   time_t at = 0;
   bool granted = false;                              /* it said yes; mail may take a while */
   std::vector<FtnAddr> tried;
};
std::vector<Req> g_req;
S g_file;

void load(const FtnConfig& c)
{
   S file = c.workDir + "/AREAREQ.DAT";
   if(file == g_file) return;
   g_file = file;
   g_req.clear();
   FILE *f = fopen(file.c_str(), "rt");
   if(!f) return;
   char b[2048];
   while(fgets(b, sizeof b, f))
   {
      std::vector<S> w;
      for(char *p = strtok(b, " \t\r\n"); p; p = strtok(nullptr, " \t\r\n")) w.push_back(p);
      Req r;
      if(w.size() < 5 || w[0][0] == ';' || !r.uplink.parse(w[2])) continue;
      r.file = w[0][0] == '*';
      r.tag = w[0].substr(r.file); r.net = w[1]; r.at = time_t(atoll(w[3].c_str())); r.granted = w[4] == "yes";
      for(size_t i = 5; i < w.size(); i++) { FtnAddr a; if(a.parse(w[i])) r.tried.push_back(a); }
      g_req.push_back(r);
   }
   fclose(f);
}
void save()
{
   FILE *f = fopen(g_file.c_str(), "wt");
   if(!f) return;
   fprintf(f, "; echoes asked for: tag, network, uplink, when, granted, uplinks tried before (* = a file echo)\n");
   for(const Req& r : g_req)
   {
      fprintf(f, "%s%s %s %s %lld %s", r.file ? "*" : "", r.tag.c_str(), r.net.c_str(), r.uplink.str(false, true).c_str(), (long long)r.at, r.granted ? "yes" : "no");
      for(const FtnAddr& a : r.tried) fprintf(f, " %s", a.str(false, true).c_str());
      fprintf(f, "\n");
   }
   fclose(f);
}

void mail(FtnConfig& c, FtnOutbound& out, const FtnAddr& to, const S& fromName, const S& toName, const S& subj, const std::vector<S>& body, const FtnLog& log)
{
   FtnMsg r;
   r.orig = c.akaFor(to);
   r.dest = to;
   r.from = fromName; r.to = toName; r.subj = subj;
   r.when = time(NULL);
   r.attr = FA_PRIVATE;
   char id[16];
   snprintf(id, sizeof id, "%08x", ftn_serial(c.workDir));
   r.kludges = { "MSGID: " + r.orig.str() + " " + id, "PID: PB-X pbxtoss", "TZUTC: " + ftn_tzutc(r.when), "CHRS: CP437 2" };
   r.body = body;
   r.body.push_back("--- PB-X pbxtoss AreaFix");
   const FtnLink *rt = c.routeFor(to);
   if(rt && out.netmail(*rt, r)) pbx_ftn_signal("FTNPOST.SEM");
   else log("!AreaFix: no route to " + to.str());
}

void command(FtnConfig& c, FtnOutbound& out, const FtnLink& l, bool file, const S& line, const FtnLog& log)
{
   mail(c, out, l.addr, c.sysopName.empty() ? "Sysop" : c.sysopName, file ? S("FileFix") : l.areaMgr.empty() ? S("AreaFix") : l.areaMgr, l.areafixPw, { line }, log);
}

std::vector<FtnEcho>& list(FtnConfig& c, bool file) { return file ? c.fileEchoes : c.echoes; }
FtnEcho *find(FtnConfig& c, const Req& r) { return r.file ? c.fileEcho(r.tag) : c.echo(r.tag); }
void store(FtnConfig& c, bool file, const FtnLog& log) { if(!(file ? c.saveFileEchoes() : c.saveAreas())) log("!AreaFix: the echo list can't be saved"); }

/* the next uplink of that network that wasn't asked; nullptr = none left */
const FtnLink *next(const FtnConfig& c, const Req& r, const FtnAddr *not_this)
{
   for(const FtnLink& l : c.links)
   {
      if(!l.active || !l.uplink || l.areafixPw.empty() || c.network(l.addr) != r.net || (not_this && l.addr == *not_this)) continue;
      if(std::find(r.tried.begin(), r.tried.end(), l.addr) == r.tried.end()) return &l;
   }
   return nullptr;
}

/* this uplink won't do.  false = r is finished and can go */
bool move_on(FtnConfig& c, FtnOutbound& out, Req& r, const S& why, bool tellIt, const FtnLog& log)
{
   log("  AreaFix: " + r.tag + ": " + r.uplink.str() + " " + why);
   if(tellIt)                                          /* a late yes would bring the mail twice */
      if(const FtnLink *l = c.link(r.uplink)) command(c, out, *l, r.file, "-" + r.tag, log);
   r.tried.push_back(r.uplink);
   FtnEcho *e = find(c, r);
   if(!e) return false;                                /* the sysop took it out */
   for(size_t i = 0; i < e->links.size(); ) if(e->links[i] == r.uplink) e->links.erase(e->links.begin() + long(i)); else i++;
   if(const FtnLink *l = next(c, r, nullptr))
   {
      if(std::find(e->links.begin(), e->links.end(), l->addr) != e->links.end()) { store(c, r.file, log); return false; }
      e->links.insert(e->links.begin(), l->addr);
      r.uplink = l->addr; r.at = time(nullptr); r.granted = false;
      command(c, out, *l, r.file, "+" + r.tag, log);
      log("  AreaFix: " + r.tag + ": asked " + l->addr.str());
      store(c, r.file, log);
      return true;
   }
   log("  AreaFix: " + r.tag + ": no uplink has it");
   for(const FtnAddr& a : e->links)
      if(const FtnLink *l = c.link(a))
         if(!l->uplink) mail(c, out, a, r.file ? "FileFix" : "AreaFix", "Sysop", S(r.file ? "FileFix: " : "AreaFix: ") + r.tag, { r.tag + ": none of our uplinks could get this echo.  You are not subscribed to it.", "" }, log);
   if(!e->area) list(c, r.file).erase(list(c, r.file).begin() + (e - &list(c, r.file)[0]));
   store(c, r.file, log);
   return false;
}
}

S
ftn_request_new(FtnConfig& c, FtnOutbound& out, const FtnAddr& from, const S& tag, bool file, const FtnLog& log)
{
   load(c);
   Req r;
   r.tag = tag; r.file = file;
   r.net = c.network(from);
   const FtnLink *l = next(c, r, &from);
   if(!l) return "";
   r.uplink = l->addr; r.at = time(nullptr);
   FtnEcho e;
   e.tag = tag;
   e.links = { l->addr, from };
   list(c, file).push_back(e);
   g_req.push_back(r);
   save();
   command(c, out, *l, r.file, "+" + tag, log);
   log("  AreaFix: " + tag + " for " + from.str() + ": asked " + l->addr.str());
   return l->addr.str();
}

bool
ftn_request_open(const FtnConfig& c, const S& tag, bool file)
{
   load(c);
   for(const Req& r : g_req) if(r.tag == tag && r.file == file && !r.granted) return true;
   return false;
}

void
ftn_request_mail(const FtnConfig& c, const S& tag, const FtnAddr& from, bool file)
{
   load(c);
   for(size_t i = 0; i < g_req.size(); i++)
      if(g_req[i].tag == tag && g_req[i].file == file && g_req[i].uplink == from) { g_req.erase(g_req.begin() + long(i)); save(); return; }
}

/* is tag a word of the line?  Takes it out, so the name itself says nothing.
   "-TAG" is an answer about leaving the echo: not the one we wait for */
static bool
take_tag(S& line, const S& tag)
{
   auto part = [](char ch) { return isalnum((unsigned char)ch) || strchr("._-$&/", ch) != nullptr; };
   bool found = false;
   for(size_t p = 0; (p = line.find(tag, p)) != S::npos; )
   {
      size_t e = p + tag.size();
      bool a = p == 0 || !part(line[p - 1]);
      size_t q = e;
      while(q < line.size() && line[q] == '.') q++;                /* "TAG.......... added" */
      bool b = q == line.size() || q > e || !part(line[q]);
      if(a && b && !(q == e + 1 && q < line.size() && isalnum((unsigned char)line[q]))) { line.replace(p, tag.size(), " "); found = true; p++; }
      else p = e;
   }
   return found;
}

static int                                                          /* 1 yes, -1 no, 0 says nothing */
verdict(const S& line)
{
   for(const char *w : { "UNLINKED", "UNSUBSCRIBED", "DISCONNECTED", "DEACTIVATED", "REMOVED" }) if(line.find(w) != S::npos) return 0;   /* about leaving */
   for(const char *w : { "FORWARD", "PENDING", "QUEUED", "REQUESTED FROM" }) if(line.find(w) != S::npos) return 1;
   for(const char *w : { " NOT ", "N'T ", "CANNOT", "NO SUCH", "UNKNOWN", "DENIED", "REFUSED", "REJECT", "INVALID", "UNAVAILABLE", "NO ACCESS", "FAILED", "ERROR", "NONE OF" })
      if((" " + line + " ").find(w) != S::npos) return -1;
   for(const char *w : { "ADDED", "NOW BE EXPORTED", "LINKED", "SUBSCRIBED", "CONNECTED", "ACTIVATED", "ALREADY", "SUCCESS", " OK" }) if(line.find(w) != S::npos) return 1;
   return 0;
}

void
ftn_request_answer(FtnConfig& c, FtnOutbound& out, const FtnMsg& m, const FtnLog& log)
{
   load(c);
   if(g_req.empty()) return;
   const FtnLink *l = c.link(m.orig);
   if(!l || !l->uplink) return;
   /* only its area manager's mail, not what the sysop there writes */
   S who = up(m.from), mgr = up(l->areaMgr);
   bool robot = !mgr.empty() && who.compare(0, mgr.size(), mgr) == 0;
   for(const char *x : { "AREAFIX", "AREA FIX", "AREAMGR", "AREA MANAGER", "AREALINK", "ECHOMGR", "SBBSECHO", "FILEFIX", "FILE FIX", "FILEMGR", "ALLFIX" }) if(who.find(x) != S::npos) robot = true;
   if(!robot) return;
   const bool file = who.find("FILE") != S::npos || who.find("ALLFIX") != S::npos;
   bool password = false, changed = false;
   std::vector<int> said(g_req.size(), 0);
   std::vector<size_t> asked;                          /* Mystic: "Command: +TAG", and the answer on the next line: "Result: ..." */
   for(const S& raw : m.body)
   {
      S line = up(raw);
      if(line.compare(0, 3, "---") == 0) break;
      const size_t at = line.find_first_not_of(' ');
      if(at != S::npos && line.compare(at, 7, "RESULT:") == 0)
      {
         int v = verdict(line);
         for(size_t i : asked) if(v && !said[i]) said[i] = v;
         asked.clear();
         continue;
      }
      const bool cmd = at != S::npos && line.compare(at, 8, "COMMAND:") == 0;
      if(cmd) asked.clear();
      for(size_t i = 0; i < g_req.size(); i++)
      {
         S t = line;
         if(g_req[i].granted || g_req[i].file != file || g_req[i].uplink != l->addr || !take_tag(t, g_req[i].tag)) continue;
         if(cmd) { asked.push_back(i); continue; }
         int v = verdict(t);
         if(v && !said[i]) said[i] = v;
      }
      if(line.find("PASSWORD") != S::npos && (line.find("WRONG") != S::npos || line.find("INCORRECT") != S::npos || line.find("INVALID") != S::npos || line.find("REFUSED") != S::npos || line.find("BAD") != S::npos)) password = true;
      if(line.find("REQUEST WAS REFUSED") != S::npos) password = true;
   }
   bool all = password && std::find(said.begin(), said.end(), 1) == said.end();      /* the whole request was refused */
   if(all) log("!AreaFix: " + l->addr.str() + " refused our request: look at its AreaFix password (FTN.INI)");
   for(size_t i = 0, k = 0; i < g_req.size(); k++)
   {
      Req& r = g_req[i];
      const int v = k < said.size() ? said[k] : 0;
      const bool mine = !r.granted && r.file == file && r.uplink == l->addr;
      bool keep = true;
      if(v > 0) { r.granted = true; r.at = time(nullptr); changed = true; log("  AreaFix: " + r.tag + ": " + l->addr.str() + " said yes"); }
      else if(v < 0 || (all && mine)) { keep = move_on(c, out, r, all ? "refused the request" : "doesn't have it", false, log); changed = true; }
      if(keep) i++; else g_req.erase(g_req.begin() + long(i));
   }
   if(changed) save();
}

void
ftn_request_check(FtnConfig& c, FtnOutbound& out, const FtnLog& log)
{
   load(c);
   bool changed = false;
   const time_t now = time(nullptr), days = time_t(std::max(1, c.requestDays)) * 86400;
   for(size_t i = 0; i < g_req.size(); )
   {
      Req& r = g_req[i];
      bool keep = true;
      if(r.granted) { if(now - r.at > 60 * 86400) { keep = false; changed = true; } }      /* a quiet echo */
      else if(now - r.at > days) { keep = move_on(c, out, r, "didn't answer", true, log); changed = true; }
      if(keep) i++; else g_req.erase(g_req.begin() + long(i));
   }
   if(changed) save();
}
