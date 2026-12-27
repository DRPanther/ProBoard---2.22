/*
 * ftncfg.cpp - PB-X FidoNet settings (see ftncfg.hpp)
 */
#include "ftncfg.hpp"
#include "pbx_platform.h"
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <algorithm>

static std::string
trim(const std::string& s)
{
   size_t a = 0, b = s.size();
   while(a < b && isspace((unsigned char)s[a])) a++;
   while(b > a && isspace((unsigned char)s[b - 1])) b--;
   return s.substr(a, b - a);
}

static bool
ieq(const std::string& a, const std::string& b)
{
   if(a.size() != b.size()) return false;
   for(size_t i = 0; i < a.size(); i++)
      if(tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
   return true;
}

static std::string
upper(std::string s)
{
   for(char& c : s) c = char(toupper((unsigned char)c));
   return s;
}

static bool
yes(const std::string& v, bool def)
{
   if(v.empty()) return def;
   return strchr("YyTt1", v[0]) != nullptr;
}

/* strip a trailing comment: " ; ..." (a ';' that follows white space) */
static std::string
uncomment(const std::string& v)
{
   for(size_t i = 1; i < v.size(); i++)
      if((v[i] == ';' || v[i] == '#') && isspace((unsigned char)v[i - 1])) return trim(v.substr(0, i));
   return trim(v);
}

static std::vector<std::string>
words(const std::string& s)
{
   std::vector<std::string> w;
   std::string cur;
   for(char c : s)
   {
      if(isspace((unsigned char)c) || c == ',') { if(!cur.empty()) w.push_back(cur), cur.clear(); }
      else cur += c;
   }
   if(!cur.empty()) w.push_back(cur);
   return w;
}

bool
FtnIni::load(const std::string& host)
{
   entries.clear(); sections.clear();
   FILE *f = fopen(host.c_str(), "rt");
   if(!f) return false;
   char buf[2048];
   std::string sec;
   int n = 0;
   while(fgets(buf, sizeof buf, f))
   {
      n++;
      std::string t = trim(buf);
      if(t.empty() || t[0] == ';' || t[0] == '#') continue;
      if(t[0] == '[' && t.back() == ']')
      {
         sec = trim(t.substr(1, t.size() - 2));
         sections.push_back(sec);
         continue;
      }
      size_t eq = t.find('=');
      if(eq == std::string::npos) continue;
      entries.push_back({ sec, trim(t.substr(0, eq)), uncomment(t.substr(eq + 1)), n });
   }
   fclose(f);
   return true;
}

std::string
FtnIni::get(const std::string& sec, const std::string& key, const std::string& def) const
{
   for(const Entry& e : entries)
      if(ieq(e.section, sec) && ieq(e.key, key)) return e.value;
   return def;
}

std::vector<std::string>
FtnIni::getAll(const std::string& sec, const std::string& key) const
{
   std::vector<std::string> v;
   for(const Entry& e : entries)
      if(ieq(e.section, sec) && ieq(e.key, key)) v.push_back(e.value);
   return v;
}

std::string
ftn_host(const FtnConfig& c, const std::string& dos0)
{
   std::string dos = dos0;
   if(dos.empty()) return dos;
   bool abs = (dos.size() > 1 && dos[1] == ':') || dos[0] == '\\' || dos[0] == '/';
   if(!abs)
   {
      std::string s = c.sysPath;
      if(!s.empty() && s.back() != '\\' && s.back() != '/') s += '\\';
      dos = s + dos;
   }
   char host[1024];
   pbx_host_path(dos.c_str(), host, sizeof host);
#ifndef _WIN32
   pbx_resolve_case(host, sizeof host);
#endif
   std::string r = host;
   while(r.size() > 1 && (r.back() == '/' || r.back() == '\\')) r.pop_back();
   return r;
}

std::string
FtnConfig::domainFor(int zone) const
{
   auto it = zoneDomain.find(zone);
   return it == zoneDomain.end() ? std::string() : it->second;
}

static bool
wildTag(const char *p, const char *s)
{
   for(; *p; p++, s++)
   {
      if(*p == '*') { for(p++; ; s++) { if(wildTag(p, s)) return true; if(!*s) return false; } }
      if(!*s || (*p != '?' && toupper((unsigned char)*p) != toupper((unsigned char)*s))) return false;
   }
   return !*s;
}

bool
FtnConfig::sysopEcho(const std::string& tag) const
{
   bool yes = false;
   for(size_t p = 0; p < sysopEchoes.size(); )
   {
      size_t e = sysopEchoes.find_first_of(" ,;\t", p); if(e == std::string::npos) e = sysopEchoes.size();
      std::string w = sysopEchoes.substr(p, e - p);
      p = e + 1;
      if(w.empty()) continue;
      const bool no = w[0] == '-';
      if(wildTag(w.c_str() + no, tag.c_str())) yes = !no;
   }
   return yes;
}

std::string
FtnConfig::network(const FtnAddr& a) const
{
   std::string d = a.domain.empty() ? domainFor(a.zone) : a.domain;
   return d.empty() ? "zone" + std::to_string(a.zone) : ftn_lower(d);
}

bool
FtnConfig::isOurs(const FtnAddr& a) const
{
   for(const FtnAddr& k : akas) if(k == a) return true;
   return false;
}

const FtnLink *
FtnConfig::link(const FtnAddr& a) const
{
   for(const FtnLink& l : links) if(l.addr == a) return &l;
   return nullptr;
}

FtnLink *
FtnConfig::link(const FtnAddr& a)
{
   for(FtnLink& l : links) if(l.addr == a) return &l;
   return nullptr;
}

FtnAddr
FtnConfig::akaFor(const FtnAddr& dest) const
{
   if(const FtnLink *l = link(dest)) if(l->aka.valid()) return l->aka;
   std::string d = dest.domain.empty() ? domainFor(dest.zone) : dest.domain;
   const FtnAddr *best = nullptr;
   int score = -1;
   for(const FtnAddr& k : akas)
   {
      int s = 0;
      if(!d.empty() && k.domain == d) s += 4;
      if(k.zone == dest.zone) s += 2;
      if(k.zone == dest.zone && k.net == dest.net) s += 1;
      if(s > score) { score = s; best = &k; }
   }
   return best ? *best : FtnAddr();
}

const FtnEcho *
FtnConfig::echo(const std::string& tag) const
{
   std::string t = upper(tag);
   for(const FtnEcho& e : echoes) if(e.tag == t) return &e;
   return nullptr;
}

FtnEcho *
FtnConfig::echo(const std::string& tag)
{
   std::string t = upper(tag);
   for(FtnEcho& e : echoes) if(e.tag == t) return &e;
   return nullptr;
}

const FtnEcho *
FtnConfig::echoForArea(int area) const
{
   for(const FtnEcho& e : echoes) if(area && e.area == area) return &e;
   return nullptr;
}

/* Netmail routing: a direct link first (mail for a link goes to it), then
   Route= patterns, then (as Mystic A47) the boss of a point, a link in the
   same net, a link in the same zone. */
const FtnLink *
FtnConfig::routeFor(const FtnAddr& dest) const
{
   if(const FtnLink *l = link(dest)) if(l->active) return l;
   for(const FtnLink& l : links)
      if(l.active) for(const std::string& r : l.routes) if(ftn_match(r, dest)) return &l;
   FtnAddr boss = dest; boss.point = 0;
   if(const FtnLink *l = link(boss)) if(l->active) return l;
   for(const FtnLink& l : links) if(l.active && l.addr.zone == dest.zone && l.addr.net == dest.net && !l.addr.point) return &l;
   for(const FtnLink& l : links) if(l.active && l.addr.zone == dest.zone && !l.addr.point) return &l;
   return nullptr;
}

std::string
FtnConfig::fileBoxOf(const FtnLink& l) const
{
   if(!l.fileBoxDir.empty()) return ftn_host(*this, l.fileBoxDir);
   char b[64];
   std::string d = l.addr.domain.empty() ? domainFor(l.addr.zone) : l.addr.domain;
   if(l.addr.point) snprintf(b, sizeof b, "_z%dn%dn%dp%d", l.addr.zone, l.addr.net, l.addr.node, l.addr.point);
   else snprintf(b, sizeof b, "_z%dn%dn%d", l.addr.zone, l.addr.net, l.addr.node);
   return fileBoxes + (fileBoxes.empty() ? "" : "/") + (d.empty() ? std::string("ftn") : d) + b;
}

static std::string
sysdir(const char *s)
{
   std::string r = s ? s : "";
   if(!r.empty() && r.back() != '\\' && r.back() != '/') r += '\\';
   return r;
}

void
FtnConfig::loadList(const std::string& path, std::vector<FtnEcho>& list, const std::string& what)
{
   /* AREAS.BBS:  first line "BBS name ! Sysop", then  [#area] TAG link link ...
      (a line may start with a path instead of #n - other tossers' style -
      then the area is looked up by tag).  ';' lines are comments. */
   FILE *f = fopen(path.c_str(), "rt");
   if(f)
   {
      char buf[4096];
      bool first = true;
      while(fgets(buf, sizeof buf, f))
      {
         std::string t = trim(buf);
         if(first) { first = false; if(t.find('!') != std::string::npos) continue; }
         if(t.empty() || t[0] == ';' || t[0] == '-') continue;
         std::vector<std::string> w = words(t);
         if(w.size() < 2) continue;
         FtnEcho e;
         size_t i = 0;
         if(w[0][0] == '#') { e.area = atoi(w[0].c_str() + 1); i = 1; }
         else if(w[0] == "P" || w[0] == "p" || w[0].find_first_of(":\\/") != std::string::npos) i = 1;
         if(i >= w.size()) continue;
         e.tag = upper(w[i++]);
         FtnAddr prev;
         bool havePrev = false;
         for(; i < w.size(); i++)
         {
            FtnAddr a;
            if(!a.parse(w[i], havePrev ? &prev : nullptr)) { errors.push_back(what + " " + e.tag + ": bad link " + w[i]); continue; }
            if(w[i].find('@') == std::string::npos) a.domain = domainFor(a.zone);
            e.links.push_back(a);
            prev = a; havePrev = true;
         }
         bool dup = false;
         for(const FtnEcho& x : list) if(x.tag == e.tag) dup = true;
         if(dup) { errors.push_back(what + ": " + e.tag + " is listed twice"); continue; }
         list.push_back(e);
      }
      fclose(f);
   }
}

bool
FtnConfig::load(const char *sp)
{
   sysPath = sysdir(sp);
   errors.clear(); links.clear(); echoes.clear(); fileEchoes.clear(); akas.clear(); zoneDomain.clear(); domainZone.clear();

   {
      char host[1024];
      pbx_host_path((sysPath + "FTN.INI").c_str(), host, sizeof host);
#ifndef _WIN32
      pbx_resolve_case(host, sizeof host);
#endif
      iniPath = host;
   }
   if(!ini.load(iniPath)) { errors.push_back("FTN.INI not found: " + iniPath); return false; }

   const char *F = "FTN";
   sysopName = ini.get(F, "SysopName");
   bbsName   = ini.get(F, "BBSName");
   workDir   = ftn_host(*this, ini.get(F, "WorkDir",   "FTN"));
   inbound   = ftn_host(*this, ini.get(F, "Inbound",   "FTN\\IN"));
   unsecure  = ftn_host(*this, ini.get(F, "Unsecure",  "FTN\\IN\\UNSECURE"));
   outbound  = ftn_host(*this, ini.get(F, "Outbound",  "FTN\\OUT"));
   fileBoxes = ftn_host(*this, ini.get(F, "FileBoxes", "FTN\\FILEBOX"));
   temp      = ftn_host(*this, ini.get(F, "Temp",      "FTN\\TEMP"));
   logFile   = ftn_host(*this, ini.get(F, "Log",       "FTN\\PBXFTN.LOG"));
   nodelists = ftn_host(*this, ini.get(F, "Nodelists", "NODELIST"));
   netmailArea = atoi(ini.get(F, "NetmailArea", "0").c_str());
   badArea     = atoi(ini.get(F, "BadArea", "0").c_str());
   dupeArea    = atoi(ini.get(F, "DupeArea", "0").c_str());
   dupeDays    = atoi(ini.get(F, "DupeDays", "365").c_str());
   sysopEchoes = ini.get(F, "SysopEchoes", "*SYSOP*");
   for(char& ch : sysopEchoes) ch = char(toupper((unsigned char)ch));
   requestDays = atoi(ini.get(F, "RequestDays", "2").c_str());
   defPacker   = upper(ini.get(F, "Packer", "ZIP"));
   {
      std::string a = ini.get(F, "AreasFile");
      if(a.empty())
      {
         areasFile = iniPath;
         size_t sl = areasFile.find_last_of("/\\");
         areasFile = (sl == std::string::npos ? std::string() : areasFile.substr(0, sl + 1)) + "AREAS.BBS";
      }
      else areasFile = ftn_host(*this, a);
   }

   for(const std::string& d : ini.getAll("Domains", "Domain"))
   {
      std::vector<std::string> w = words(d);
      if(w.size() < 2) { errors.push_back("[Domains] Domain = " + d + ": need <name> <zone> ..."); continue; }
      std::string name = ftn_lower(w[0]);
      if(name.size() > 8) { errors.push_back("domain " + name + " is longer than 8 characters"); name.resize(8); }
      for(size_t i = 1; i < w.size(); i++) zoneDomain[atoi(w[i].c_str())] = name;
      if(!domainZone.count(name)) domainZone[name] = atoi(w[1].c_str());
   }

   /* FidoNet is zones 1 to 6, also when [Domains] names only our own */
   for(int z = 1; z <= 6; z++)
   {
      std::string d = domainFor(z);
      if(d.compare(0, 4, "fido") != 0) continue;
      for(int k = 1; k <= 6; k++) if(!zoneDomain.count(k)) zoneDomain[k] = d;
      break;
   }

   /* AKA.PRO: ProBoard's address list (area AKA numbers index it) */
   {
      char host[1024];
      pbx_host_path((sysPath + "AKA.PRO").c_str(), host, sizeof host);
#ifndef _WIN32
      pbx_resolve_case(host, sizeof host);
#endif
      FILE *f = fopen(host, "rb");
      if(f)
      {
         unsigned char r[8];
         while(fread(r, 1, 8, f) == 8)
         {
            FtnAddr a;
            a.zone = r[0] | r[1] << 8; a.net = r[2] | r[3] << 8;
            a.node = r[4] | r[5] << 8; a.point = r[6] | r[7] << 8;
            a.domain = domainFor(a.zone);
            akas.push_back(a);
         }
         fclose(f);
      }
      if(akas.empty() || !akas[0].valid())
         errors.push_back("no addresses in AKA.PRO (pbxcfg: Options > AKAs)");
   }

   /* [Link <address>] sections */
   for(const std::string& sec : ini.sections)
   {
      if(sec.size() < 6 || !ieq(sec.substr(0, 5), "Link ")) continue;
      FtnLink l;
      /* the address: the [Link ...] line, or Address = / Domain = in the section (they win) */
      std::string as = ini.get(sec, "Address");
      if(as.empty()) as = trim(sec.substr(5));
      std::string dm = ftn_lower(trim(ini.get(sec, "Domain")));
      if(!dm.empty() && as.find('@') == std::string::npos) as += "@" + dm;
      if(!l.addr.parse(as))
      {
         errors.push_back("[" + sec + "]: bad address");
         continue;
      }
      if(l.addr.domain.empty()) l.addr.domain = domainFor(l.addr.zone);
      if(link(l.addr)) { errors.push_back("[" + sec + "] is there twice"); continue; }
      l.name      = ini.get(sec, "Name");
      l.active    = yes(ini.get(sec, "Active"), true);
      std::string a = ini.get(sec, "Aka");
      if(!a.empty())
      {
         if(!l.aka.parse(a)) errors.push_back("[" + sec + "] Aka = " + a + ": bad address");
         else if(l.aka.domain.empty()) l.aka.domain = domainFor(l.aka.zone);
      }
      l.host      = ini.get(sec, "Host");
      l.sessionPw = ini.get(sec, "SessionPassword");
      l.pktPw     = ini.get(sec, "PacketPassword");
      l.areafixPw = ini.get(sec, "AreaFixPassword");
      l.areaMgr   = ini.get(sec, "AreaManager");
      l.ticPw     = ini.get(sec, "TicPassword");
      if(l.pktPw.size() > 8) { errors.push_back("[" + sec + "] PacketPassword is longer than 8 (FTS-0001)"); l.pktPw.resize(8); }
      std::string m = upper(ini.get(sec, "CramMD5", "Yes"));
      l.md5 = m[0] == 'R' || m[0] == 'F' ? MD5_REQUIRED : yes(m, true) ? MD5_YES : MD5_NO;
      l.packer    = upper(ini.get(sec, "Packer", defPacker));
      if(l.packer != "ZIP" && l.packer != "NONE") { errors.push_back("[" + sec + "] Packer = " + l.packer + ": ZIP or None"); l.packer = "ZIP"; }
      std::string fb = upper(ini.get(sec, "FileBox", "No"));
      l.fileBox = fb[0] == 'H' ? FB_HOLD : fb[0] == 'C' || fb[0] == 'A' ? FB_CRASH : FB_NONE;
      l.fileBoxDir = ini.get(sec, "FileBoxDir");
      for(const std::string& r : ini.getAll(sec, "Route"))
         for(const std::string& w : words(r)) l.routes.push_back(w);
      l.uplink    = yes(ini.get(sec, "Uplink"), false);
      {
         std::string s = ftn_lower(ini.get(sec, "Sysop", "Auto"));
         l.sysop = s == "yes" || (s != "no" && (!l.addr.point || l.uplink));
      }
      l.maxPktKB  = atoi(ini.get(sec, "MaxPktKB", "512").c_str());
      l.maxArcKB  = atoi(ini.get(sec, "MaxArcKB", "2048").c_str());
      std::string ip = ini.get(sec, "IP", "Any");
      l.ipv = ip == "4" ? 4 : ip == "6" ? 6 : 0;
      std::string fl = upper(ini.get(sec, "Flavour", "Normal"));
      l.flavour = fl[0] == 'C' ? "Crash" : fl[0] == 'H' ? "Hold" : fl[0] == 'D' ? "Direct" : "Normal";
      std::string se = upper(ini.get(sec, "Session", "Binkp"));
      l.session = se[0] == 'F' ? SES_FTP : se[0] == 'D' ? SES_DIR : SES_BINKP;
      if(se[0] != 'F' && se[0] != 'D' && se[0] != 'B') errors.push_back("[" + sec + "] Session = " + se + ": Binkp, FTP or Directory");
      l.hideAkas  = yes(ini.get(sec, "HideAkas"), false);
      l.timeoutSec = atoi(ini.get(sec, "Timeout", "0").c_str());
      l.blockSize = atoi(ini.get(sec, "BlockSize", "0").c_str());
      if(l.blockSize && (l.blockSize < 128 || l.blockSize > 32767)) { errors.push_back("[" + sec + "] BlockSize: 128 to 32767"); l.blockSize = 0; }
      std::string es = upper(ini.get(sec, "Escape", "Auto"));
      l.escape = es[0] == 'L' ? "Legacy" : es[0] == 'M' ? "Modern" : "Auto";
      l.ulLimitKB = atoi(ini.get(sec, "UploadLimitKB", "0").c_str());
      l.dlLimitKB = atoi(ini.get(sec, "DownloadLimitKB", "0").c_str());
      l.crashLimitKB = atoi(ini.get(sec, "CrashLimitKB", "0").c_str());
      l.ftpHost   = ini.get(sec, "FtpHost");
      l.ftpUser   = ini.get(sec, "FtpUser");
      l.ftpPass   = ini.get(sec, "FtpPassword");
      l.ftpInDir  = ini.get(sec, "FtpInDir");
      l.ftpOutDir = ini.get(sec, "FtpOutDir");
      l.ftpPassive = yes(ini.get(sec, "FtpPassive"), true);
      if(!ini.get(sec, "DirIn").empty()) l.dirIn = ftn_host(*this, ini.get(sec, "DirIn"));
      if(!ini.get(sec, "DirOut").empty()) l.dirOut = ftn_host(*this, ini.get(sec, "DirOut"));
      if(l.session == SES_FTP && l.ftpHost.empty()) errors.push_back("[" + sec + "] Session = FTP needs FtpHost");
      if(l.session == SES_DIR && l.dirIn.empty() && l.dirOut.empty()) errors.push_back("[" + sec + "] Session = Directory needs DirIn / DirOut");
      links.push_back(l);
   }

   loadList(areasFile, echoes, "AREAS.BBS");
   {
      std::string fe = ini.get(F, "FileEchoesFile");
      if(fe.empty())
      {
         fileEchoFile = areasFile;
         size_t sl = fileEchoFile.find_last_of("/\\");
         fileEchoFile = (sl == std::string::npos ? std::string() : fileEchoFile.substr(0, sl + 1)) + "FILEECHO.BBS";
      }
      else fileEchoFile = ftn_host(*this, fe);
   }
   loadList(fileEchoFile, fileEchoes, "FILEECHO.BBS");
   for(const FtnEcho& e : fileEchoes)
      for(const FtnAddr& a : e.links)
         if(!link(a)) errors.push_back("FILEECHO.BBS " + e.tag + ": " + a.str() + " has no [Link] section");
   for(const FtnEcho& e : echoes)
      for(const FtnAddr& a : e.links)
         if(!link(a)) errors.push_back("AREAS.BBS " + e.tag + ": " + a.str() + " has no [Link] section");
   return true;
}

static bool
saveList(const std::string& path, const std::vector<FtnEcho>& list, const std::string& head, const char *what)
{
   std::string tmp = path + ".new";
   FILE *f = fopen(tmp.c_str(), "wt");
   if(!f) return false;
   fprintf(f, "%s\n", head.c_str());
   fprintf(f, "; PB-X %s: #<area> TAG <links>  (pbxtoss, AreaFix)\n", what);
   for(const FtnEcho& e : list)
   {
      fprintf(f, "#%-4d %-30s", e.area, e.tag.c_str());
      for(const FtnAddr& a : e.links) fprintf(f, " %s", a.str().c_str());
      fprintf(f, "\n");
   }
   if(fclose(f) != 0) return false;
   std::string bak = path + ".bak";
   remove(bak.c_str());
   rename(path.c_str(), bak.c_str());
   return rename(tmp.c_str(), path.c_str()) == 0;
}

bool
FtnConfig::saveAreas() const
{
   return saveList(areasFile, echoes, bbsName + " ! " + sysopName, "echomail areas");
}

bool
FtnConfig::saveFileEchoes() const
{
   return saveList(fileEchoFile, fileEchoes, bbsName + " ! " + sysopName, "file echoes");
}

FtnEcho *
FtnConfig::fileEcho(const std::string& tag)
{
   std::string t = upper(tag);
   for(FtnEcho& e : fileEchoes) if(e.tag == t) return &e;
   return nullptr;
}
