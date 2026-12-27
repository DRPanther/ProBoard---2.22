/*
 * ftnmsg.cpp - FidoNet messages and packets (see ftnmsg.hpp)
 */
#include "ftnmsg.hpp"
#include "pbx_platform.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#include <share.h>
#else
#include <unistd.h>
#endif

static const char *MON[] = { "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };

static std::string
trim(const std::string& s)
{
   size_t a = 0, b = s.size();
   while(a < b && isspace((unsigned char)s[a])) a++;
   while(b > a && isspace((unsigned char)s[b - 1])) b--;
   return s.substr(a, b - a);
}

static bool
startsi(const std::string& s, const char *p)
{
   size_t n = strlen(p);
   if(s.size() < n) return false;
   for(size_t i = 0; i < n; i++)
      if(toupper((unsigned char)s[i]) != toupper((unsigned char)p[i])) return false;
   return true;
}

/* kludge name: up to ':' or the first space ("MSGID: x", "INTL 1:2/3 ...", "Via ...") */
static std::string
kname(const std::string& k)
{
   size_t e = k.find_first_of(": ");
   std::string n = k.substr(0, e);
   for(char& c : n) c = char(toupper((unsigned char)c));
   return n;
}

static std::string
kvalue(const std::string& k)
{
   size_t e = k.find_first_of(": ");
   if(e == std::string::npos) return "";
   if(k[e] == ':') e++;
   return trim(k.substr(e));
}

std::string
FtnMsg::kludge(const std::string& name) const
{
   std::string n = name;
   for(char& c : n) c = char(toupper((unsigned char)c));
   for(const std::string& k : kludges) if(kname(k) == n) return kvalue(k);
   return "";
}

std::string
FtnMsg::originLine() const
{
   for(size_t i = body.size(); i-- > 0;)
      if(body[i].compare(0, 10, " * Origin:") == 0) return body[i];
   return "";
}

FtnAddr
FtnMsg::originAddr() const
{
   std::string o = originLine();
   FtnAddr a;
   size_t r = o.rfind(')');
   size_t l = o.rfind('(', r);
   if(r == std::string::npos || l == std::string::npos) return a;
   std::string in = o.substr(l + 1, r - l - 1);
   /* "(1:2/3)" or "(1:2/3.0@fidonet)" or "(Shadowscope 1:2/3)" - take the last word */
   size_t sp = in.find_last_of(' ');
   if(sp != std::string::npos) in = in.substr(sp + 1);
   FtnAddr t;
   if(t.parse(in)) a = t;
   return a;
}

/* ------------------------------------------------------------ dates */

std::string
ftn_date(time_t t)
{
   struct tm tm = *localtime(&t);
   char b[32];
   snprintf(b, sizeof b, "%02d %s %02d  %02d:%02d:%02d", tm.tm_mday, MON[tm.tm_mon],
            tm.tm_year % 100, tm.tm_hour, tm.tm_min, tm.tm_sec);
   return b;
}

time_t
ftn_parse_date(const std::string& s0)
{
   std::string s = trim(s0);
   int d = 0, y = 0, h = 0, mi = 0, se = 0, mo = -1;
   char mon[4] = { 0 };
   char wd[4];
   if(sscanf(s.c_str(), "%d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &se) >= 5) {}
   else if(sscanf(s.c_str(), "%3s %d %3s %d %d:%d", wd, &d, mon, &y, &h, &mi) == 6) se = 0;
   else return 0;
   for(int i = 0; i < 12; i++) if(!strcasecmp(mon, MON[i])) mo = i;
   if(mo < 0 || d < 1 || d > 31) return 0;
   if(y < 100) y += y >= 80 ? 1900 : 2000;
   struct tm tm;
   memset(&tm, 0, sizeof tm);
   tm.tm_year = y - 1900; tm.tm_mon = mo; tm.tm_mday = d;
   tm.tm_hour = h; tm.tm_min = mi; tm.tm_sec = se; tm.tm_isdst = -1;
   return mktime(&tm);
}

std::string
ftn_tzutc(time_t t)
{
   struct tm lt = *localtime(&t);
   struct tm gt = *gmtime(&t);
   long dd = lt.tm_year != gt.tm_year ? (lt.tm_year > gt.tm_year ? 1 : -1) : lt.tm_yday - gt.tm_yday;
   long off = dd * 1440 + (lt.tm_hour - gt.tm_hour) * 60 + (lt.tm_min - gt.tm_min);
   char b[32];
   /* FTS-4008: "-0500"; positive offsets have no sign: "0100" */
   snprintf(b, sizeof b, "%s%02ld%02ld", off < 0 ? "-" : "", labs(off) / 60, labs(off) % 60);
   return b;
}

/* ------------------------------------------------------------ SEEN-BY / PATH */

std::vector<std::string>
ftn_seenby_lines(std::vector<FtnAddr> list, const char *prefix, bool sort)
{
   if(sort)
   {
      std::sort(list.begin(), list.end(), [](const FtnAddr& a, const FtnAddr& b)
                { return a.net != b.net ? a.net < b.net : a.node < b.node; });
      list.erase(std::unique(list.begin(), list.end(), [](const FtnAddr& a, const FtnAddr& b)
                 { return a.net == b.net && a.node == b.node; }), list.end());
   }
   std::vector<std::string> out;
   std::string line;
   int net = -1;
   for(const FtnAddr& a : list)
   {
      char b[24];
      bool fresh = line.empty();
      if(fresh || a.net != net) snprintf(b, sizeof b, "%d/%d", a.net, a.node);
      else snprintf(b, sizeof b, "%d", a.node);
      if(!fresh && line.size() + 1 + strlen(b) > 79)
      {
         out.push_back(line);
         line.clear();
         fresh = true;
         snprintf(b, sizeof b, "%d/%d", a.net, a.node);     // a new line always starts with net/node
      }
      if(fresh) line = std::string(prefix) + b;
      else line += std::string(" ") + b;
      net = a.net;
   }
   if(!line.empty()) out.push_back(line);
   return out;
}

void
ftn_parse_2d(const std::string& s, std::vector<FtnAddr>& out, int zone)
{
   FtnAddr prev;
   prev.zone = zone ? zone : 1;
   bool have = false;
   size_t i = 0;
   while(i < s.size())
   {
      while(i < s.size() && isspace((unsigned char)s[i])) i++;
      size_t b = i;
      while(i < s.size() && !isspace((unsigned char)s[i])) i++;
      if(b == i) break;
      std::string w = s.substr(b, i - b);
      FtnAddr a;
      if(w.find('/') != std::string::npos)
      {
         FtnAddr d = prev;
         if(!a.parse(w, &d)) continue;
      }
      else
      {
         if(!have) continue;                    // a bare node before any net
         if(!a.parse(w, &prev)) continue;
      }
      a.zone = prev.zone; a.point = 0; a.domain.clear();
      out.push_back(a);
      prev = a; have = true;
   }
}

/* ------------------------------------------------------------ text */

std::string
FtnMsg::text(bool) const
{
   std::string t;
   if(!area.empty()) t += "AREA:" + area + "\r";
   else
   {
      /* FTS-4001: INTL on every netmail, FMPT/TOPT for points */
      t += "\1INTL " + std::to_string(dest.zone) + ":" + std::to_string(dest.net) + "/" + std::to_string(dest.node) +
           " " + std::to_string(orig.zone) + ":" + std::to_string(orig.net) + "/" + std::to_string(orig.node) + "\r";
      if(orig.point) t += "\1FMPT " + std::to_string(orig.point) + "\r";
      if(dest.point) t += "\1TOPT " + std::to_string(dest.point) + "\r";
   }
   for(const std::string& k : kludges) t += "\1" + k + "\r";
   for(const std::string& l : body) t += l + "\r";
   if(!area.empty())
   {
      for(const std::string& l : ftn_seenby_lines(seenby)) t += l + "\r";
      for(const std::string& l : ftn_seenby_lines(path, "\1PATH: ", false)) t += l + "\r";
   }
   for(const std::string& v : via) t += "\1" + v + "\r";
   return t;
}

void
FtnMsg::parseText(const std::string& t)
{
   kludges.clear(); body.clear(); seenby.clear(); path.clear(); via.clear(); area.clear();
   std::vector<std::string> lines;
   std::string cur;
   for(size_t i = 0; i < t.size(); i++)
   {
      char c = t[i];
      if(c == '\r') { lines.push_back(cur); cur.clear(); if(i + 1 < t.size() && t[i + 1] == '\n') i++; }
      else if(c == '\n') { lines.push_back(cur); cur.clear(); }     // stray LF (not FTN, but seen)
      else cur += c;
   }
   if(!cur.empty()) lines.push_back(cur);

   size_t i = 0;
   if(!lines.empty() && startsi(lines[0], "AREA:")) { area = trim(lines[0].substr(5)); i = 1; }

   /* the trailing block: SEEN-BY, ^APATH, ^AVia (and empty lines between them) */
   size_t end = lines.size();
   while(end > i)
   {
      const std::string& l = lines[end - 1];
      if(l.empty() || startsi(l, "SEEN-BY:") || startsi(l, "\1PATH:") || startsi(l, "\1Via")) end--;
      else break;
   }
   int zone = orig.zone ? orig.zone : dest.zone;
   for(size_t j = end; j < lines.size(); j++)
   {
      const std::string& l = lines[j];
      if(startsi(l, "SEEN-BY:")) ftn_parse_2d(l.substr(8), seenby, zone);
      else if(startsi(l, "\1PATH:")) ftn_parse_2d(l.substr(6), path, zone);
      else if(startsi(l, "\1Via")) via.push_back(l.substr(1));
   }

   int fmpt = -1, topt = -1;
   for(; i < end; i++)
   {
      const std::string& l = lines[i];
      if(!l.empty() && l[0] == '\1')
      {
         std::string k = l.substr(1);
         std::string n = kname(k);
         if(n == "INTL")
         {
            /* "INTL <dest> <orig>" (4D without points) */
            std::string v = kvalue(k);
            size_t sp = v.find(' ');
            FtnAddr d, o;
            if(sp != std::string::npos && d.parse(v.substr(0, sp)) && o.parse(trim(v.substr(sp + 1))))
            {
               int dp = dest.point, op = orig.point;
               d.domain = dest.domain; o.domain = orig.domain;
               dest = d; orig = o; dest.point = dp; orig.point = op;
            }
         }
         else if(n == "FMPT") fmpt = atoi(kvalue(k).c_str());
         else if(n == "TOPT") topt = atoi(kvalue(k).c_str());
         else if(n == "PATH") ftn_parse_2d(k.substr(5), path, zone);
         else if(n == "VIA") via.push_back(k);
         else kludges.push_back(k);
      }
      else body.push_back(l);
   }
   if(fmpt >= 0) orig.point = fmpt;
   if(topt >= 0) dest.point = topt;
   /* drop empty lines at the very end of the body */
   while(!body.empty() && body.back().empty()) body.pop_back();
}

/* ------------------------------------------------------------ packets */

static void
put16(unsigned char *p, unsigned v) { p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); }
static unsigned
get16(const unsigned char *p) { return p[0] | p[1] << 8; }

bool
FtnPktWriter::open(const std::string& path, const FtnPktHeader& hh)
{
   h = hh;
   f = fopen(path.c_str(), "wb");
   if(!f) return false;
   unsigned char b[58];
   memset(b, 0, sizeof b);
   time_t t = h.when ? h.when : time(NULL);
   struct tm tm = *localtime(&t);
   put16(b + 0, h.orig.node);
   put16(b + 2, h.dest.node);
   put16(b + 4, tm.tm_year + 1900);
   put16(b + 6, tm.tm_mon);                  // 0-11 (FTS-0001)
   put16(b + 8, tm.tm_mday);
   put16(b + 10, tm.tm_hour);
   put16(b + 12, tm.tm_min);
   put16(b + 14, tm.tm_sec);
   put16(b + 16, 0);                         // baud
   put16(b + 18, 2);                         // packet version
   put16(b + 20, h.orig.net);                // FSC-0039 style: real net, AuxNet 0
   put16(b + 22, h.dest.net);
   b[24] = h.prodLo;
   b[25] = h.revMaj;
   memcpy(b + 26, h.password.c_str(), std::min<size_t>(8, h.password.size()));
   put16(b + 34, h.orig.zone);
   put16(b + 36, h.dest.zone);
   put16(b + 38, 0);                         // AuxNet
   put16(b + 40, 0x0100);                    // CWvalidation copy (byte swapped)
   b[42] = h.prodHi;
   b[43] = h.revMin;
   put16(b + 44, 0x0001);                    // capability word: type 2+
   put16(b + 46, h.orig.zone);
   put16(b + 48, h.dest.zone);
   put16(b + 50, h.orig.point);
   put16(b + 52, h.dest.point);
   memset(b + 54, 0, 4);                     // product data
   return fwrite(b, 1, 58, f) == 58;
}

bool
FtnPktWriter::add(const FtnMsg& m)
{
   if(!f) return false;
   unsigned char b[14];
   put16(b + 0, 2);
   put16(b + 2, m.orig.node);
   put16(b + 4, m.dest.node);
   put16(b + 6, m.orig.net);
   put16(b + 8, m.dest.net);
   put16(b + 10, m.attr & FA_PKTMASK);
   put16(b + 12, m.cost);
   if(fwrite(b, 1, 14, f) != 14) return false;
   char d[20];
   memset(d, 0, sizeof d);
   std::string ds = m.date.empty() ? ftn_date(m.when ? m.when : time(NULL)) : m.date;
   memcpy(d, ds.c_str(), std::min<size_t>(19, ds.size()));
   if(fwrite(d, 1, 20, f) != 20) return false;
   auto z = [&](std::string s, size_t max)
   {
      s.erase(std::remove(s.begin(), s.end(), '\0'), s.end());
      if(s.size() > max) s.resize(max);
      return fwrite(s.c_str(), 1, s.size() + 1, f) == s.size() + 1;
   };
   std::string txt = m.text();
   txt.erase(std::remove(txt.begin(), txt.end(), '\0'), txt.end());
   return z(m.to, 35) && z(m.from, 35) && z(m.subj, 71) &&
          fwrite(txt.c_str(), 1, txt.size() + 1, f) == txt.size() + 1 && fflush(f) == 0;        /* whole on the disk: FtnOutbound::recover() */
}

long
FtnPktWriter::size() const
{
   return f ? ftell(f) : 0;
}

bool
FtnPktWriter::close()
{
   if(!f) return false;
   unsigned char z[2] = { 0, 0 };
   bool ok = fwrite(z, 1, 2, f) == 2;
   ok = (fclose(f) == 0) && ok;
   f = nullptr;
   return ok;
}

FtnPktWriter::~FtnPktWriter()
{
   if(f) fclose(f);
}

bool
FtnPktReader::open(const std::string& path)
{
   err.clear();
   f = fopen(path.c_str(), "rb");
   if(!f) { err = "can't open"; return false; }
   unsigned char b[58];
   if(fread(b, 1, 58, f) != 58) { err = "short header"; return false; }
   if(get16(b + 18) != 2) { err = "not a type 2 packet"; return false; }
   h.orig.node = get16(b + 0);
   h.dest.node = get16(b + 2);
   h.orig.net = get16(b + 20);
   h.dest.net = get16(b + 22);
   char pw[9];
   memcpy(pw, b + 26, 8); pw[8] = 0;
   h.password = pw;
   h.prodLo = b[24]; h.revMaj = b[25];
   struct tm tm;
   memset(&tm, 0, sizeof tm);
   unsigned cw = get16(b + 44), cwc = get16(b + 40);
   unsigned sw = ((cwc & 0xFF) << 8) | (cwc >> 8);
   if(get16(b + 16) == 2 && cw != sw)
   {
      /* FSC-0045 type 2.2: points and domains in the header, no date */
      h.type = 22;
      h.orig.point = get16(b + 4);
      h.dest.point = get16(b + 6);
      h.orig.zone = get16(b + 34);
      h.dest.zone = get16(b + 36);
      char d[9];
      memcpy(d, b + 38, 8); d[8] = 0; h.orig.domain = ftn_lower(d);
      memcpy(d, b + 46, 8); d[8] = 0; h.dest.domain = ftn_lower(d);
      h.when = 0;
   }
   else
   {
      tm.tm_year = int(get16(b + 4)) - 1900;
      tm.tm_mon = get16(b + 6); tm.tm_mday = get16(b + 8);
      tm.tm_hour = get16(b + 10); tm.tm_min = get16(b + 12); tm.tm_sec = get16(b + 14);
      tm.tm_isdst = -1;
      h.when = (tm.tm_mon < 12 && tm.tm_mday > 0) ? mktime(&tm) : 0;
      h.orig.zone = get16(b + 34);
      h.dest.zone = get16(b + 36);
      if(cw == sw && (cw & 1))
      {
         /* type 2+ (FSC-0039/0048) */
         h.type = 21;
         h.prodHi = b[42]; h.revMin = b[43];
         if(get16(b + 46)) h.orig.zone = get16(b + 46);
         if(get16(b + 48)) h.dest.zone = get16(b + 48);
         h.orig.point = get16(b + 50);
         h.dest.point = get16(b + 52);
         if(h.orig.net == 0xFFFF && h.orig.point) h.orig.net = get16(b + 38);   // FSC-0048
      }
      else h.type = 20;
   }
   return true;
}

bool
FtnPktReader::readz(std::string& s, size_t max)
{
   s.clear();
   int c;
   while((c = fgetc(f)) != EOF)
   {
      if(c == 0) return true;
      if(s.size() < max) s += char(c);
   }
   return false;
}

int
FtnPktReader::next(FtnMsg& m)
{
   m = FtnMsg();
   unsigned char b[14];
   size_t n = fread(b, 1, 2, f);
   if(n == 0) { err = "no packet terminator"; return 0; }          // tolerated
   if(n != 2) { err = "damaged at the end"; return -1; }
   unsigned t = get16(b);
   if(t == 0) return 0;
   if(t != 2) { err = "bad message type " + std::to_string(t); return -1; }
   if(fread(b + 2, 1, 12, f) != 12) { err = "short message header"; return -1; }
   m.orig.node = get16(b + 2);
   m.dest.node = get16(b + 4);
   m.orig.net = get16(b + 6);
   m.dest.net = get16(b + 8);
   m.attr = get16(b + 10);
   m.cost = get16(b + 12);
   m.orig.zone = h.orig.zone; m.dest.zone = h.dest.zone;
   m.orig.domain = h.orig.domain; m.dest.domain = h.dest.domain;
   if(m.orig.net == h.orig.net && m.orig.node == h.orig.node) m.orig.point = h.orig.point;
   if(m.dest.net == h.dest.net && m.dest.node == h.dest.node) m.dest.point = h.dest.point;
   /* DateTime: FTS-0001 says 20 bytes, null terminated; some write it shorter */
   std::string d;
   if(!readz(d, 19)) { err = "damaged message (date)"; return -1; }
   m.date = d;
   m.when = ftn_parse_date(d);
   std::string txt;
   if(!readz(m.to, 35) || !readz(m.from, 35) || !readz(m.subj, 71) || !readz(txt, 16u << 20))
   {
      err = "damaged message (truncated)";
      return -1;
   }
   m.parseText(txt);
   return 1;
}

FtnPktReader::~FtnPktReader()
{
   if(f) fclose(f);
}

/* ------------------------------------------------------------ serials */

uint32_t
ftn_serial(const std::string& dir)
{
   std::string p = dir + "/MSGID.DAT";
#ifdef _WIN32
   int fd = sopen(p.c_str(), O_RDWR | O_CREAT | O_BINARY, SH_DENYNO, 0666);
#else
   int fd = ::open(p.c_str(), O_RDWR | O_CREAT, 0666);
#endif
   uint32_t now = uint32_t(time(NULL));
   if(fd < 0) return now;
   for(int i = 0; i < 100 && pbx_lock(fd, 0, 4) != 0; i++) pbx_delay(20);
   unsigned char b[4] = { 0, 0, 0, 0 };
   lseek(fd, 0, SEEK_SET);
   uint32_t last = 0;
   if(read(fd, b, 4) == 4) last = b[0] | b[1] << 8 | b[2] << 16 | uint32_t(b[3]) << 24;
   uint32_t s = std::max(last + 1, now);
   b[0] = uint8_t(s); b[1] = uint8_t(s >> 8); b[2] = uint8_t(s >> 16); b[3] = uint8_t(s >> 24);
   lseek(fd, 0, SEEK_SET);
   if(write(fd, b, 4) != 4) {}
   pbx_unlock(fd, 0, 4);
   close(fd);
   return s;
}
