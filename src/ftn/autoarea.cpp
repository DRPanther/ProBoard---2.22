/* autoarea.cpp - see autoarea.hpp */
#include "autoarea.hpp"
#include "ftnarc.hpp"
#include "proboard.hpp"
#include "msgbase.hpp"
#include "pbx_platform.h"
#include <cstdio>
#include <cstring>
#include <vector>

typedef std::string S;
typedef std::function<void(const S&)> Log;

static S up(S s) { for(char& c : s) c = char(toupper((unsigned char)c)); return s; }
static S trim(const S& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == S::npos ? S() : s.substr(a, b - a + 1); }
static bool yes(const S& v) { return !v.empty() && strchr("YyTt1", v[0]); }

S
ftn_echo_tag(const S& s)
{
   S t = up(trim(s));
   if(t.empty() || t.size() > 60) return "";
   for(char c : t) if((unsigned char)c <= ' ' || (unsigned char)c > 126 || strchr("*?\"<>|,;", c)) return "";
   return t;
}

/* the link's own setting, else [New Areas] */
static S
opt(const FtnConfig& c, const FtnLink& l, const char *key, const char *def)
{
   for(const S& sec : c.ini.sections)
   {
      if(sec.size() < 6 || up(sec.substr(0, 5)) != "LINK ") continue;
      S as = c.ini.get(sec, "Address");
      if(as.empty()) as = trim(sec.substr(5));
      FtnAddr a;
      if(!a.parse(as) || a.zone != l.addr.zone || a.net != l.addr.net || a.node != l.addr.node || a.point != l.addr.point) continue;
      S v = trim(c.ini.get(sec, key));
      if(!v.empty()) return v;
   }
   S v = trim(c.ini.get("New Areas", key));
   return v.empty() ? S(def) : v;
}

static S
data_file(const char *name)
{
   char h[1024];
   pbx_host_path(FileName(syspath, (char *)name), h, sizeof h);
#ifndef _WIN32
   pbx_resolve_case(h, sizeof h);
#endif
   return h;
}

/* one record of a file of fixed records; false: it couldn't be written whole */
static bool
put_record(const S& file, long rec, const void *data, size_t size)
{
   FILE *f = fopen(file.c_str(), "r+b");
   if(!f) f = fopen(file.c_str(), "w+b");
   if(!f) return false;
   bool ok = fseek(f, rec * long(size), SEEK_SET) == 0 && fwrite(data, size, 1, f) == 1;
   return fclose(f) == 0 && ok;
}

static bool
same(const char *field, size_t size, const S& name)
{
   S s(field, strnlen(field, size));
   return up(trim(s)) == up(trim(name));
}

static void
fill(char *dst, size_t size, const S& s)
{
   memset(dst, 0, size);
   memcpy(dst, s.data(), s.size() < size - 1 ? s.size() : size - 1);
}

/* the number (1..255) of a group, made when it isn't there; 0 = no group */
static int
group(const char *file, const S& name, int level, const Log& log)
{
   if(name.empty()) return 0;
   S p = data_file(file);
   int n = 0, empty = 0;
   if(FILE *f = fopen(p.c_str(), "rb"))
   {
      _AreaGroup g;
      while(fread(&g, sizeof g, 1, f) == 1)
      {
         n++;
         if(same(g.name, sizeof g.name, name)) { fclose(f); return n; }
         if(!g.name[0] && !empty) empty = n;
      }
      fclose(f);
   }
   if(empty) n = empty; else n++;
   if(n > 255) { log("!no room for a new group " + name); return 0; }
   _AreaGroup g;
   memset((void *)&g, 0, sizeof g);
   fill(g.name, sizeof g.name, name);
   g.level = uint16_t(level);
   if(!put_record(p, n - 1, &g, sizeof g)) { log("!can't write " + p); return 0; }
   log("new group " + std::to_string(n) + ": " + name);
   return n;
}

/* a file or folder name made of a tag */
static S
safe_name(const S& tag)
{
   S r;
   for(char c : tag) r += isalnum((unsigned char)c) || strchr(".-_", c) ? c : '_';
   while(!r.empty() && r.back() == '.') r.back() = '_';
   if(r.empty() || r[0] == '.') r = "_" + r;
   return r;
}

static int
level(const S& v)
{
   int n = atoi(v.c_str());
   return n < 0 ? 0 : n > 65535 ? 65535 : n;
}

/* Names = Auto | Real name | Handle | Handle or real name | Free
   -> _MsgArea.flags.  Auto: real names in FidoNet (zones 1-6), handles in the
   other networks */
static uint8_t
name_kind(const S& v0, int zone)
{
   S v = up(v0);
   if(v == "REAL NAME" || v == "REAL") return 0;
   if(v == "FREE") return 1;
   if(v == "HANDLE OR REAL NAME") return 2;
   if(v == "HANDLE") return 3;
   return zone >= 1 && zone <= 6 ? 0 : 3;
}

FtnEcho *
ftn_new_echo(FtnConfig& c, const FtnLink& l, const S& tag0, const Log& log, bool sure)
{
   S tag = ftn_echo_tag(tag0);
   S how = up(opt(c, l, "CreateAreas", "No"));
   if(tag.empty() || !l.active) return nullptr;
   if(how[0] == 'P')                                /* Pass-through: only for the links, not in the BBS */
   {
      if(!l.uplink || !sure) return nullptr;                 /* a link below us can't invent echoes */
      FtnEcho e;
      e.tag = tag;
      e.links.push_back(l.addr);
      c.echoes.push_back(e);
      if(!c.saveAreas()) log("!can't save AREAS.BBS: " + tag + " is linked for this run only");
      log("new pass-through echo: " + tag + " from " + l.addr.str());
      return &c.echoes.back();
   }
   if(!yes(how)) return nullptr;

   S file = data_file("MESSAGES.PB");
   int area = 0, n = 0, empty = 0;
   S folder = opt(c, l, "MsgFolder", "");
   if(folder.empty()) folder = cfg.msgpath[0] ? S(cfg.msgpath) : S(syspath) + "MSGBASE\\";
   if(folder.back() != '\\' && folder.back() != '/') folder += '\\';
   S path = folder + safe_name(tag);
   if(path.size() > 76) { log("!no area for " + tag + ": the path is too long: " + path); return nullptr; }
   S want = path;
   if(FILE *f = fopen(file.c_str(), "rb"))
   {
      std::vector<S> paths;
      _MsgArea a;
      while(fread(&a, sizeof a, 1, f) == 1)
      {
         n++;
         if(!a.name[0]) { if(!empty) empty = n; continue; }
         paths.push_back(up(S(a.path, strnlen(a.path, sizeof a.path))));
         /* an echomail area with this tag that only isn't in AREAS.BBS yet */
         if(same(a.tag, sizeof a.tag, tag) && (a.msgKind == MSG_ECHO || a.msgKind == MSG_PVTECHO)) area = n;
      }
      fclose(f);
      for(int k = 2; k < 100; k++)
      {
         bool used = false;
         for(const S& p : paths) if(p == up(want)) used = true;
         if(!used) break;
         want = path + "_" + std::to_string(k);
      }
   }
   if(!area)
   {
      area = n < 10000 ? n + 1 : empty;             /* a number that no area had: what callers chose goes by it */
      if(!area) { log("!no area for " + tag + ": 10000 areas already"); return nullptr; }
      _MsgArea a;
      memset((void *)&a, 0, sizeof a);
      a.areaNum = uint16_t(area);
      fill(a.name, sizeof a.name, tag);
      fill(a.tag, sizeof a.tag, tag);
      fill(a.path, sizeof a.path, want);
      fill(a.qwkname, sizeof a.qwkname, tag);
      a.msgType = MSG_PUB;
      a.msgKind = MSG_ECHO;
      a.msgBaseType = MSGBASE_JAM;
      a.readLevel = uint16_t(level(opt(c, l, "ReadLevel", "25")));
      a.writeLevel = uint16_t(level(opt(c, l, "WriteLevel", "25")));
      a.sysopLevel = uint16_t(level(opt(c, l, "SysopLevel", "255")));
      a.flags = name_kind(opt(c, l, "Names", "Auto"), l.addr.zone);
      a.maxMsgs = uint16_t(level(opt(c, l, "MaxMsgs", "0")));
      a.msgKillDays = uint16_t(level(opt(c, l, "KillDays", "0")));
      S origin = opt(c, l, "Origin", c.bbsName.c_str());
      fill(a.origin, sizeof a.origin, origin);
      FtnAddr me = c.akaFor(l.addr);
      for(size_t i = 0; i < c.akas.size(); i++)
         if(c.akas[i].zone == me.zone && c.akas[i].net == me.net && c.akas[i].node == me.node && c.akas[i].point == me.point) { a.aka = uint16_t(i); break; }
      int g = group("MGROUPS.PB", opt(c, l, "MsgGroup", c.domainFor(l.addr.zone).c_str()), a.readLevel, log);
      if(g) a.groups[0] = uint8_t(g); else a.allGroups = true;
      if(!put_record(file, area - 1, &a, sizeof a)) { log("!can't write " + file); return nullptr; }
      MsgArea::close();                             /* read it again */
      log("new message area " + std::to_string(area) + ": " + tag + " from " + l.addr.str());
   }
   FtnEcho e;
   e.tag = tag;
   e.area = area;
   e.links.push_back(l.addr);
   c.echoes.push_back(e);
   if(!c.saveAreas()) log("!can't save AREAS.BBS: " + tag + " is linked for this run only");
   return &c.echoes.back();
}

FtnEcho *
ftn_new_fileecho(FtnConfig& c, const FtnLink& l, const S& tag0, const S& desc, const Log& log)
{
   S tag = ftn_echo_tag(tag0);
   if(tag.empty() || !l.active || !yes(opt(c, l, "CreateFileAreas", "No"))) return nullptr;
   S folder = opt(c, l, "FileFolder", "");
   if(folder.empty()) folder = S(syspath) + "FILES\\";
   if(folder.back() != '\\' && folder.back() != '/') folder += '\\';
   S dir = folder + safe_name(tag) + "\\";
   if(dir.size() > 66) { log("!no file area for " + tag + ": the path is too long: " + dir); return nullptr; }

   S file = data_file("FILECFG.PRO");
   int area = 0, n = 0, empty = 0;
   if(FILE *f = fopen(file.c_str(), "rb"))
   {
      _FileArea a;
      while(fread(&a, sizeof a, 1, f) == 1)
      {
         n++;
         if(!a.name[0]) { if(!empty) empty = n; continue; }
         if(same(a.filepath, sizeof a.filepath, dir)) area = n;
      }
      fclose(f);
   }
   if(!area)
   {
      area = n < 10000 ? n + 1 : empty;             /* a number that no area had: what callers chose goes by it */
      if(!area) { log("!no area for " + tag + ": 10000 areas already"); return nullptr; }
      _FileArea a;
      memset((void *)&a, 0, sizeof a);
      fill(a.name, sizeof a.name, desc.empty() ? tag : desc);
      fill(a.filepath, sizeof a.filepath, dir);
      fill(a.listpath, sizeof a.listpath, dir + "FILES.BBS");
      a.level = uint16_t(level(opt(c, l, "FileLevel", "25")));
      int g = group("FGROUPS.PB", opt(c, l, "FileGroup", c.domainFor(l.addr.zone).c_str()), a.level, log);
      if(g) a.groups[0] = uint8_t(g); else a.allGroups = true;
      char h[1024];
      pbx_host_path(dir.c_str(), h, sizeof h);
      S hd = h;
      while(hd.size() > 1 && (hd.back() == '/' || hd.back() == '\\')) hd.pop_back();
      ftn_mkdirs(hd);
      if(!put_record(file, area - 1, &a, sizeof a)) { log("!can't write " + file); return nullptr; }
      FileArea::close();                            /* read it again */
      log("new file area " + std::to_string(area) + ": " + tag + " from " + l.addr.str());
   }
   FtnEcho e;
   e.tag = tag;
   e.area = area;
   e.links.push_back(l.addr);
   c.fileEchoes.push_back(e);
   if(!c.saveFileEchoes()) log("!can't save FILEECHO.BBS: " + tag + " is linked for this run only");
   return &c.fileEchoes.back();
}
