/*
 * pbxtoss.cpp - PB-X FidoNet tosser / scanner
 *
 *   pbxtoss config        check FTN.INI / AREAS.BBS / AKA.PRO, list links (no passwords)
 *   pbxtoss dump <pkt>... show what is in packets (-v: message text too)
 *   pbxtoss toss          inbound -> message areas, forward echomail, route netmail
 *   pbxtoss scan [-all]   new local echomail/netmail -> outbound (-all: every echo,
 *                         not only the ones in ECHOTOSS.LOG)
 *   pbxtoss all           toss, then scan
 *   pbxtoss hatch <TAG> <file> [description] [-r <replaces>]   send a file into a file echo
 *
 * (toss, scan, areafix, tic: later steps - see docs/FTN.md)
 * Settings: DATA\FTN.INI, DATA\AREAS.BBS, AKA.PRO.  GPLv3, part of PB-X.
 */
#include "pbx_dbglog.hpp"
#include "pbx_version.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <string>
#include <vector>
#include <unistd.h>
#include "pbx_platform.h"
#include "ftncfg.hpp"
#include "ftnmsg.hpp"
#include "ftnarc.hpp"
#include "ftnout.hpp"
#include "tosser.hpp"
#include "scanner.hpp"
#include "tic.hpp"
#include "nodelists.hpp"
#include "netmailtool.hpp"
#include "proboard.hpp"
#include "session.hpp"
#include <cstdarg>
#include <ctime>

static const char *REVISION = PBX_VERSION;
#ifdef _WIN32
static const char PBX_SEP = '\\';
#else
static const char PBX_SEP = '/';
#endif

static std::string
lower(std::string s)
{
   for(char& c : s) c = char(tolower((unsigned char)c));
   return s;
}

static std::string g_log;

static void
say(const std::string& s)
{
   time_t t = time(NULL);
   char ts[32];
   strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", localtime(&t));
   printf("%s\n", s.c_str());
   pbx_logf(pbx_log_guess(s.c_str()), "%s", s.c_str());
   if(!g_log.empty())
      if(FILE *f = fopen(g_log.c_str(), "a")) { fprintf(f, "%s %s\n", ts, s.c_str()); fclose(f); }
}

class QuietConsole : public PbxConsole
{
public:
   void out(const std::string&) override {}
   void log(int, const char *) override {}
};

/* only one pbxtoss at a time: FTN\PBXTOSS.BSY */
static bool
busy(const FtnConfig& c, bool take)
{
   std::string b = c.workDir + "/PBXTOSS";
   if(take) return ftn_bso_lock(b);
   ftn_bso_unlock(b);
   return true;
}

static int
cmdToss(FtnConfig& c, const std::string& sysDos, bool doToss, bool doScan, bool scanAll)
{
   for(const std::string& d : { c.workDir, c.inbound, c.unsecure, c.outbound, c.fileBoxes, c.temp })
      ftn_mkdirs(d);
   g_log = c.logFile;
   if(!busy(c, true)) { say("pbxtoss is already running (" + c.workDir + "/PBXTOSS.bsy)"); return 3; }
   static QuietConsole console;
   pbx_session_console = &console;
   strcpy(syspath, sysDos.c_str());
   readconfig();
   pbx_own_msgtmp();
   pbx_session_start(sysDos.c_str());
   say(std::string("pbxtoss ") + REVISION + (doToss && doScan ? ": toss + scan" : doToss ? ": toss" : ": scan"));
   TossStats s;
   ScanStats sc;
   {
      FtnOutbound out(c);
      out.log = say;
      out.recover();
      if(doToss) s = ftn_toss(c, out, say);
      if(s.tics) ftn_nodelists(c, say);              // a new nodelist may have come in
      if(doScan) sc = ftn_scan(c, out, scanAll, say);
      out.flush();
   }
   char b[256];
   if(doToss)
   {
      snprintf(b, sizeof b, "tossed: %d packet(s) (%d bad), %d bundle(s); %d echomail, %d netmail; "
               "%d forwarded, %d routed, %d dupe(s), %d bad, %d AreaFix; %d TIC file(s), %d bad", s.packets, s.badPackets, s.bundles,
               s.echomail, s.netmail, s.forwarded, s.routed, s.dupes, s.bad, s.areafix, s.tics, s.badTics);
      say(b);
   }
   if(doScan)
   {
      snprintf(b, sizeof b, "scanned: %d echomail, %d netmail (%d file(s) attached) sent out; %d netmail without a route",
               sc.echomail, sc.netmail, sc.attaches, sc.noRoute);
      say(b);
   }
   busy(c, false);
   return s.badPackets || s.bad || s.badTics || sc.noRoute ? 1 : 0;
}

static int
cmdConfig(const FtnConfig& c)
{
   printf("FTN.INI   %s\nAREAS.BBS %s\n", c.iniPath.c_str(), c.areasFile.c_str());
   printf("Inbound   %s\nUnsecure  %s\nOutbound  %s\nFileBoxes %s\nTemp      %s\nLog       %s\n",
          c.inbound.c_str(), c.unsecure.c_str(), c.outbound.c_str(), c.fileBoxes.c_str(),
          c.temp.c_str(), c.logFile.c_str());
   printf("Netmail area %d, bad area %d, dupe area %d, dupes kept %d days, packer %s\n",
          c.netmailArea, c.badArea, c.dupeArea, c.dupeDays, c.defPacker.c_str());
   printf("\nAddresses (AKA.PRO):\n");
   for(size_t i = 0; i < c.akas.size(); i++)
      printf("  %2u  %s\n", unsigned(i), c.akas[i].str(false, true).c_str());
   printf("\nLinks:\n");
   for(const FtnLink& l : c.links)
   {
      int n = 0;
      for(const FtnEcho& e : c.echoes) for(const FtnAddr& a : e.links) if(a == l.addr) n++;
      printf("  %-24s %-28s %s\n", l.addr.str(false, true).c_str(), l.name.c_str(), l.active ? "" : "(inactive)");
      printf("      host %s, our aka %s, packer %s, CRAM-MD5 %s, filebox %s%s%s\n",
             l.host.empty() ? "(none: we don't call)" : l.host.c_str(),
             c.akaFor(l.addr).str(false, true).c_str(), l.packer.c_str(),
             l.md5 == MD5_REQUIRED ? "required" : l.md5 ? "yes" : "no",
             l.fileBox == FB_HOLD ? "hold" : l.fileBox == FB_CRASH ? "crash" : "no",
             l.fileBox ? " " : "", l.fileBox ? c.fileBoxOf(l).c_str() : "");
      std::string r;
      for(const std::string& x : l.routes) r += " " + x;
      printf("      passwords: session %s, packet %s, areafix %s, tic %s; uplink %s; echoes %d%s%s\n",
             l.sessionPw.empty() ? "-" : "set", l.pktPw.empty() ? "-" : "set",
             l.areafixPw.empty() ? "-" : "set", l.ticPw.empty() ? "-" : "set",
             l.uplink ? "yes" : "no", n, r.empty() ? "" : "; routes", r.c_str());
      std::string o = std::string("session ") + (l.session == SES_FTP ? "FTP " + l.ftpHost : l.session == SES_DIR ? "Directory" : "binkp");
      if(l.session == SES_FTP) o += std::string(" (ftp password ") + (l.ftpPass.empty() ? "-" : "set") + ")";
      if(l.session == SES_DIR) o += " in " + (l.dirIn.empty() ? std::string("-") : l.dirIn) + " out " + (l.dirOut.empty() ? std::string("-") : l.dirOut);
      if(l.hideAkas) o += ", hide AKAs";
      if(l.timeoutSec) o += ", timeout " + std::to_string(l.timeoutSec) + "s";
      if(l.blockSize) o += ", block " + std::to_string(l.blockSize);
      if(l.escape != "Auto") o += ", escape " + l.escape;
      if(l.ulLimitKB || l.dlLimitKB) o += ", limits up " + std::to_string(l.ulLimitKB) + " / down " + std::to_string(l.dlLimitKB) + " KB/s";
      if(l.crashLimitKB) o += ", crash limit " + std::to_string(l.crashLimitKB) + " KB";
      printf("      %s\n", o.c_str());
   }
   int local = 0;
   for(const FtnEcho& e : c.echoes) if(e.area) local++;
   printf("\nEchoes: %u (%d with a message area)\n", unsigned(c.echoes.size()), local);
   if(c.errors.empty()) printf("\nNo problems found.\n");
   else
   {
      printf("\nProblems:\n");
      for(const std::string& e : c.errors) printf("  %s\n", e.c_str());
   }
   return c.errors.empty() ? 0 : 1;
}

static int
cmdDump(const std::vector<std::string>& files, bool verbose)
{
   int rc = 0;
   for(const std::string& fn : files)
   {
      FtnPktReader r;
      if(!r.open(fn)) { printf("%s: %s\n", fn.c_str(), r.error().c_str()); rc = 1; continue; }
      const FtnPktHeader& h = r.header();
      printf("%s: type %s, from %s to %s, password %s, product %02X%02X %d.%d\n", fn.c_str(),
             h.type == 21 ? "2+" : h.type == 22 ? "2.2" : "2",
             h.orig.str(false, true).c_str(), h.dest.str(false, true).c_str(),
             h.password.empty() ? "none" : "set", h.prodHi, h.prodLo, h.revMaj, h.revMin);
      FtnMsg m;
      int n = 0, k;
      while((k = r.next(m)) == 1)
      {
         n++;
         printf("  #%d %s%s  %s -> %s  \"%s\"  %s\n", n, m.area.empty() ? "NETMAIL" : "AREA:",
                m.area.c_str(), m.from.c_str(), m.to.c_str(), m.subj.c_str(), m.date.c_str());
         printf("     orig %s dest %s attr %04X, %u kludges, %u lines, %u seen-by, %u path, origin %s\n",
                m.orig.str().c_str(), m.dest.str().c_str(), m.attr, unsigned(m.kludges.size()),
                unsigned(m.body.size()), unsigned(m.seenby.size()), unsigned(m.path.size()),
                m.originAddr().valid() ? m.originAddr().str().c_str() : "-");
         if(verbose)
         {
            for(const std::string& x : m.kludges) printf("     ^A%s\n", x.c_str());
            for(const std::string& x : m.body) printf("     |%s\n", x.c_str());
            for(const std::string& x : ftn_seenby_lines(m.seenby)) printf("     %s\n", x.c_str());
            for(const std::string& x : ftn_seenby_lines(m.path, "^APATH: ", false)) printf("     %s\n", x.c_str());
            for(const std::string& x : m.via) printf("     ^A%s\n", x.c_str());
         }
      }
      if(k < 0 || !r.error().empty()) { printf("  %s\n", r.error().c_str()); if(k < 0) rc = 1; }
      printf("  %d message(s)\n", n);
   }
   return rc;
}

int
main(int argc, char **argv)
{
   pbx_log_args(argc, argv);                          /* PB-X: --log=<level> */
   std::string sysDir, sysDos, command;
   std::vector<std::string> args;
   for(int i = 1; i < argc; i++)
   {
      std::string a = argv[i];
      if(a.size() > 2 && (a[0] == '-' || a[0] == '/') && toupper((unsigned char)a[1]) == 'D') sysDir = a.substr(2);
      else if(a.size() > 2 && a[0] == '-' && a[1] == 'S') sysDos = a.substr(2);
      else if(a.size() > 4 && a[0] == '-' && a[1] == 'M')
      {
         std::string m = a.substr(2);
         size_t eq = m.find('=');
         if(eq == 1 || (eq == 2 && m[1] == ':')) pbx_map_drive(m[0], m.substr(eq + 1).c_str());
         else if(eq != std::string::npos) pbx_map_dir(m.substr(0, eq).c_str(), m.substr(eq + 1).c_str());
      }
      else if(a == "-h" || a == "-?" || a == "/?")
      {
         printf("pbxtoss %s - PB-X FidoNet tosser/scanner\n"
                "usage: pbxtoss [-D<dir>] config | toss | scan [-all] | all | nodelists | hatch <TAG> <file> [desc] [-r old] | dump [-v] <pkt>...\n"
                "settings: DATA\\FTN.INI, AREAS.BBS, AKA.PRO; see docs/FTN.md\n", REVISION);
         return 0;
      }
      else if(command.empty()) command = lower(a);
      else args.push_back(a);
   }
   if(command == "dump" || command == "repack") sysDir = ".";
   if(sysDir.empty())
   {
      char cwd[1024];
      if(getcwd(cwd, sizeof cwd)) sysDir = cwd;
   }
   if(!sysDir.empty() && sysDir.back() != '/' && sysDir.back() != '\\') sysDir += PBX_SEP;
   if(chdir(sysDir.c_str()) != 0) { fprintf(stderr, "pbxtoss: can't change to %s\n", sysDir.c_str()); return 2; }
#ifdef _WIN32
   if(sysDos.empty()) sysDos = sysDir;
#else
   if(sysDos.empty()) { sysDos = "C:\\PB\\"; pbx_map_dir("C:\\PB", sysDir.c_str()); }
#endif
   if(sysDos.back() != '\\') sysDos += '\\';
   pbx_set_data_dir(sysDos.c_str());
   pbx_dbg_init(sysDos.c_str(), "PBXTOSS");
   pbx_logf(PBXL_NORMAL, "pbxtoss start: %s", command.c_str());

   if(command == "repack" && args.size() == 2)       // test aid: read a packet and write it again
   {
      FtnPktReader r;
      if(!r.open(args[0])) { fprintf(stderr, "%s\n", r.error().c_str()); return 2; }
      FtnPktWriter w;
      if(!w.open(args[1], r.header())) return 2;
      FtnMsg m;
      while(r.next(m) == 1) w.add(m);
      return w.close() ? 0 : 2;
   }
   if(command == "dump")
   {
      bool v = false;
      std::vector<std::string> f;
      for(const std::string& a : args) if(a == "-v") v = true; else f.push_back(a);
      return cmdDump(f, v);
   }
   FtnConfig cfg;
   bool ok = cfg.load(sysDos.c_str());
   if(command.empty() || command == "config")
   {
      if(!ok) { for(const std::string& e : cfg.errors) fprintf(stderr, "pbxtoss: %s\n", e.c_str()); return 2; }
      return cmdConfig(cfg);
   }
   if(!ok) { for(const std::string& e : cfg.errors) fprintf(stderr, "pbxtoss: %s\n", e.c_str()); return 2; }
   for(const std::string& e : cfg.errors) fprintf(stderr, "pbxtoss: warning: %s\n", e.c_str());
   bool all = false;
   for(const std::string& a : args) if(a == "-all") all = true;
   if(command == "toss") return cmdToss(cfg, sysDos, true, false, false);
   if(command == "scan") return cmdToss(cfg, sysDos, false, true, all);
   if(command == "all")  return cmdToss(cfg, sysDos, true, true, all);
   if(command == "netmail")                          // for pbxcfg
   {
      static QuietConsole console;
      pbx_session_console = &console;
      strcpy(syspath, sysDos.c_str());
      readconfig();
      pbx_own_msgtmp();
      pbx_session_start(sysDos.c_str());
      return ftn_netmail_tool(cfg, args);
   }
   if(command == "nodelists")
   {
      g_log = cfg.logFile;
      for(const std::string& d : { cfg.workDir, cfg.temp }) ftn_mkdirs(d);
      if(!busy(cfg, true)) { say("pbxtoss is already running (" + cfg.workDir + "/PBXTOSS.bsy)"); return 3; }
      static QuietConsole console;
      pbx_session_console = &console;
      strcpy(syspath, sysDos.c_str());
      readconfig();
      pbx_own_msgtmp();
      pbx_session_start(sysDos.c_str());
      int n = ftn_nodelists(cfg, say);
      if(n >= 0) say("nodelists: " + std::to_string(n) + " new");
      busy(cfg, false);
      return n < 0 ? 1 : 0;
   }
   if(command == "hatch" && args.size() >= 2)
   {
      std::string desc, rep;
      for(size_t i = 2; i < args.size(); i++)
      {
         if(args[i] == "-r" && i + 1 < args.size()) { rep = args[++i]; continue; }
         desc += (desc.empty() ? "" : " ") + args[i];
      }
      g_log = cfg.logFile;
      for(const std::string& d : { cfg.workDir, cfg.outbound, cfg.temp }) ftn_mkdirs(d);
      static QuietConsole console;
      pbx_session_console = &console;
      strcpy(syspath, sysDos.c_str());
      readconfig();
      pbx_own_msgtmp();
      pbx_session_start(sysDos.c_str());
      return ftn_tic_hatch(cfg, args[0], args[1], desc, rep, say) ? 0 : 1;
   }
   fprintf(stderr, "pbxtoss: unknown command %s\n", command.c_str());
   return 2;
}
