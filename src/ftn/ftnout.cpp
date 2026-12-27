/*
 * ftnout.cpp - outgoing mail (see ftnout.hpp)
 */
#include "ftnout.hpp"
#include "ftnarc.hpp"
#include <cstdio>
#include <cstring>

#ifdef _WIN32
static const char SEP = '\\';
#else
static const char SEP = '/';
#endif

static std::string
key(const FtnAddr& a)
{
   char b[48];
   snprintf(b, sizeof b, "%d.%d.%d.%d", a.zone, a.net, a.node, a.point);
   return b;
}

std::string
ftn_link_bso_base(const FtnConfig& c, const FtnLink& l)
{
   FtnAddr a = l.addr;
   if(a.domain.empty()) a.domain = c.domainFor(a.zone);
   int dz = a.zone;
   auto it = c.domainZone.find(a.domain);
   if(it != c.domainZone.end()) dz = it->second;
   return ftn_bso_base(c.outbound, a, dz);
}

std::string
FtnOutbound::tempDir(const FtnLink& l) const
{
   return cfg.temp + SEP + "OUT" + SEP + key(l.addr);
}

bool
FtnOutbound::add(const FtnLink& l, const FtnMsg& m)
{
   std::string k = key(l.addr);
   auto it = open.find(k);
   if(it != open.end() && it->second.w.size() >= long(l.maxPktKB) * 1024 && l.maxPktKB > 0)
   {
      it->second.w.close();
      open.erase(it);
      it = open.end();
   }
   if(it == open.end())
   {
      std::string dir = tempDir(l);
      if(!ftn_mkdirs(dir)) { say("!can't make " + dir); return false; }
      char n[16];
      snprintf(n, sizeof n, "%08x", ftn_serial(cfg.temp));
      Open& o = open[k];
      o.path = dir + SEP + n + ".tmp";               // renamed to .pkt when complete
      FtnPktHeader h;
      h.orig = cfg.akaFor(l.addr);
      h.dest = l.addr;
      h.password = l.pktPw;
      if(!o.w.open(o.path, h)) { say("!can't create " + o.path); open.erase(k); return false; }
      it = open.find(k);
   }
   if(!it->second.w.add(m)) { say("!write error in " + it->second.path); return false; }
   it->second.msgs++;
   count++;
   return true;
}

bool
FtnOutbound::echo(const FtnLink& l, const FtnMsg& m0)
{
   FtnMsg m = m0;
   m.orig = cfg.akaFor(l.addr);
   m.dest = l.addr;
   m.attr = 0;
   return add(l, m);
}

bool
FtnOutbound::netmail(const FtnLink& l, const FtnMsg& m)
{
   return add(l, m);
}

bool
FtnOutbound::deliver(const FtnLink& l, const std::string& pkt)
{
   std::string name = pkt.substr(pkt.find_last_of("/\\") + 1);
   std::string dir, base;
   bool box = l.fileBox != FB_NONE;
   if(box) dir = cfg.fileBoxOf(l);
   else
   {
      base = ftn_link_bso_base(cfg, l);
      dir = base.substr(0, base.find_last_of("/\\"));
   }
   if(!ftn_mkdirs(dir)) { say("!can't make " + dir); return false; }
   if(!box && !ftn_bso_lock(base)) return false;          // the mailer is busy with this link: next time
   bool ok;
   std::string file;
   if(l.packer == "ZIP")
   {
      file = dir + SEP + ftn_bundle_name(dir, cfg.akaFor(l.addr), l.addr, l.maxArcKB > 0 ? l.maxArcKB : 2048);
      std::string err;
      ok = ftn_zip_add(file, pkt, name, err);
      if(!ok) say("!" + err);
      else remove(pkt.c_str());
   }
   else
   {
      file = dir + SEP + name;
      ok = rename(pkt.c_str(), file.c_str()) == 0;
      if(!ok) say("!can't move " + pkt + " to " + dir);
   }
   if(ok && !box) ok = ftn_bso_attach(base, ftn_flavour(l.flavour), file, '^');
   if(!box) ftn_bso_unlock(base);
   return ok;
}

void
FtnOutbound::recover()
{
   for(const FtnLink& l : cfg.links)
   {
      std::string dir = tempDir(l);
      for(const std::string& f : ftn_list_dir(dir))
      {
         if(f.size() < 5 || f.compare(f.size() - 4, 4, ".tmp") != 0) continue;
         std::string p = dir + SEP + f;
         int n = 0;
         bool ok = true;
         {
            FtnPktReader r;
            FtnMsg m;
            if(r.open(p)) while(r.next(m) == 1) { if(add(l, m)) n++; else ok = false; }
         }
         if(!ok) continue;                               /* next time */
         remove(p.c_str());
         say("a run was cut off: " + std::to_string(n) + " message(s) for " + l.addr.str() + " go now");
      }
   }
}

void
FtnOutbound::flush()
{
   for(auto& o : open)
   {
      o.second.w.close();
      std::string p = o.second.path;
      std::string pk = p.substr(0, p.size() - 4) + ".pkt";
      rename(p.c_str(), pk.c_str());
   }
   open.clear();
   /* every link's temp folder: complete packets go out */
   for(const FtnLink& l : cfg.links)
   {
      std::string dir = tempDir(l);
      for(const std::string& f : ftn_list_dir(dir))
      {
         if(!ftn_is_pkt(f)) continue;
         if(!deliver(l, dir + SEP + f)) say("packet " + f + " for " + l.addr.str() + " waits for the next run");
      }
   }
}
