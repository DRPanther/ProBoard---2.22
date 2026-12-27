/*
 * ftncfg.hpp - PB-X FidoNet settings: DATA\FTN.INI + AREAS.BBS + AKA.PRO
 *
 * FTN.INI holds passwords (session, packet, AreaFix, TIC): keep it out of
 * backups you share and out of Git.  See docs/FTN.md "Settings".
 */
#pragma once
#include <string>
#include <vector>
#include <map>
#include "ftnaddr.hpp"

/* Small INI reader: sections in order, repeated keys allowed, ';' '#' comments */
struct FtnIni
{
   struct Entry { std::string section, key, value; int line; };
   std::vector<Entry> entries;
   std::vector<std::string> sections;          // in file order (as written)

   bool load(const std::string& hostPath);
   std::string get(const std::string& sec, const std::string& key, const std::string& def = "") const;
   std::vector<std::string> getAll(const std::string& sec, const std::string& key) const;
};

enum FtnFileBox { FB_NONE = 0, FB_HOLD = 1, FB_CRASH = 2 };
enum FtnMd5     { MD5_NO = 0, MD5_YES = 1, MD5_REQUIRED = 2 };
enum FtnSession { SES_BINKP = 0, SES_FTP = 1, SES_DIR = 2 };   // Mystic's MailType

struct FtnLink
{
   FtnAddr     addr;                 // the link's address (5D)
   std::string name;
   bool        active = true;
   FtnAddr     aka;                  // our address towards this link (0 = by zone/domain)
   std::string host;                 // binkp host[:port]; empty = we never call (filebox / they call)
   std::string sessionPw, pktPw, areafixPw, ticPw;
   std::string areaMgr;              // the area manager's name there (AreaFix)
   int         md5 = MD5_YES;
   std::string packer = "ZIP";       // ZIP or NONE (bare .PKT)
   int         fileBox = FB_NONE;
   std::string fileBoxDir;           // host path (empty = <FileBoxes>\<domain>_z<z>n<n>n<f>[p<p>])
   std::vector<std::string> routes;  // netmail for these patterns goes via this link
   bool        sysop = true;          // may take sysop echoes (Sysop = Auto: a node yes, a point no)
   bool        uplink = false;       // AreaFix may forward requests to it; new echoes come from it
   int         maxPktKB = 512, maxArcKB = 2048;
   int         ipv = 0;              // 0 any, 4, 6
   std::string flavour = "Normal";   // Normal / Crash / Hold / Direct (BSO flavour of mail to it)
   /* Mystic's echomail node options (FTN 10) */
   int         session = SES_BINKP;  // how mail moves: binkp, FTP or a directory
   bool        hideAkas = false;     // binkp: show this link only our address for it
   int         timeoutSec = 0;       // binkp: inactive session timeout when we call (0 = [Mailer] Timeout)
   int         blockSize = 0;        // binkp: block size when we call (0 = binkd's 4096)
   std::string escape = "Auto";      // binkp file name escaping (binkd reads both; sends \x## - Auto/Modern)
   int         ulLimitKB = 0, dlLimitKB = 0;   // binkp: KB/s, 0 = no limit
   int         crashLimitKB = 0;     // our calls skip files bigger than this (they wait for the link to call)
   std::string ftpHost, ftpUser, ftpPass, ftpInDir, ftpOutDir;   // Session = FTP (remote dirs)
   bool        ftpPassive = true;
   std::string dirIn, dirOut;        // Session = Directory (host paths)
};

struct FtnEcho                        // one AREAS.BBS line
{
   std::string tag;                  // upper case
   int         area = 0;             // PB-X message area number (0 = passthru, no local area)
   std::vector<FtnAddr> links;
};

struct FtnConfig
{
   std::string sysPath;              // DOS path of the system (CONFIG.PRO)
   std::string iniPath;              // host path of FTN.INI
   FtnIni      ini;

   std::string sysopName, bbsName;
   std::string workDir;              // FTN (dupes, MSGID serials, busy flag)
   std::string inbound, unsecure, outbound, fileBoxes, temp, logFile, areasFile, nodelists;
   int         netmailArea = 0, badArea = 0, dupeArea = 0;
   int         dupeDays = 365;
   int         requestDays = 2;      // AreaFix: an uplink that is silent this long is followed by the next
   std::string defPacker = "ZIP";

   std::vector<FtnAddr> akas;        // AKA.PRO order (area "aka" = index), domains from [Domains]
   std::map<int, std::string> zoneDomain;   // zone -> domain
   std::map<std::string, int> domainZone;   // domain -> its first zone (BSO: <Outbound>\<domain> holds it)
   std::vector<FtnLink> links;
   std::vector<FtnEcho> echoes;
   std::vector<FtnEcho> fileEchoes;  // FILEECHO.BBS: #<file area> TAG <links>  (TIC, FTS-5006)
   std::string fileEchoFile;
   std::vector<std::string> errors;  // problems found while loading (shown by "pbxtoss config")

   bool load(const char *sysPath);
   void loadList(const std::string& path, std::vector<FtnEcho>& list, const std::string& what);   // false: FTN.INI missing (errors[] says why)
   bool saveAreas() const;           // rewrite AREAS.BBS (AreaFix)

   std::string domainFor(int zone) const;
   /* echoes for sysops only: a link with Sysop = No can't see or take them by AreaFix / FileFix.
      [FTN] SysopEchoes: tags with * and ?, "-TAG" = not this one, the last that fits counts */
   std::string sysopEchoes = "*SYSOP*";
   bool        sysopEcho(const std::string& tag) const;
   std::string network(const FtnAddr& a) const;      // its domain, else "zone<n>": the same for all of one network
   const FtnLink *link(const FtnAddr& a) const;
   FtnLink *link(const FtnAddr& a);
   FtnAddr akaFor(const FtnAddr& dest) const;        // best own address for mail to dest
   const FtnEcho *echo(const std::string& tag) const;
   FtnEcho *echo(const std::string& tag);
   const FtnEcho *echoForArea(int area) const;
   FtnEcho *fileEcho(const std::string& tag);
   bool saveFileEchoes() const;
   const FtnLink *routeFor(const FtnAddr& dest) const;   // netmail: direct link, Route=, then same net/zone
   std::string fileBoxOf(const FtnLink& l) const;     // host path
   bool isOurs(const FtnAddr& a) const;
};

/* "C:\PB\FTN\IN" -> host path (drive mapping, '/' on POSIX); relative -> under sysPath */
std::string ftn_host(const FtnConfig& c, const std::string& dosPath);
