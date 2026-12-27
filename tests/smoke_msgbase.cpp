/*
 * smoke_msgbase - post and read back messages in Hudson, JAM, Squish and
 *                 *.MSG areas with the ported ProBoard 2.22 code
 *
 *   smoke_msgbase SCRATCHDIR      (the directory is created/emptied by ctest)
 */
#define Use_MsgBase

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <set>
#include <vector>
#include <unistd.h>
#ifndef _WIN32
#include <sys/wait.h>
#include <sys/stat.h>
#endif

#include "proboard.hpp"
#include "session.hpp"
#include "pbx_areaorder.hpp"
#include "pbx_orderfile.hpp"
#include <vector>

long post_message(char *from, char *to, char *subj, int area, int pvt);

static int failures = 0;

#define CHECK(cond) do { if(!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

class TestConsole : public PbxConsole
{
public:
   void out(const std::string&) override {}
   void log(int level, const char *text) override { printf("  [log %d] %s\n", level, text); }
};

static void
writeArea(FILE *f, int num, uint8_t baseType, const char *path, const char *name)
{
   _MsgArea a;
   memset(&a, 0, sizeof a);
   a.areaNum     = num;
   a.hudsonBase  = num;
   strcpy(a.name, name);
   a.msgType     = MSG_LOCAL;
   a.msgKind     = 0;
   a.msgBaseType = baseType;
   strcpy(a.path, path);
   fwrite(&a, sizeof a, 1, f);
}

static void
writeText(const char *text)
{
   FILE *f = fopen("MSGTMP", "wb");
   fputs(text, f);
   fclose(f);
}

int
main(int argc, char **argv)
{
   if(argc < 2) { printf("usage: smoke_msgbase SCRATCHDIR\n"); return 2; }

   std::string dir = argv[1];
   if(chdir(dir.c_str())) { perror(dir.c_str()); return 2; }

   /* Use DOS paths, as a real 2.x CONFIG.PRO / MESSAGES.PB has them, with
      drive X: mapped to the scratch directory */
   pbx_map_drive('X', dir.c_str());
   std::string sys = "X:\\";
   std::string jam = sys + "JAM\\";      /* JAM:    path + base name */
   std::string sq  = sys + "SQUISH\\";
   std::string sdm = sys + "SDM\\";
   for(const std::string& d : { jam, sq, sdm }) CHECK(pbx_mkdir(d.c_str()) == 0);

   /* system: config + 4 areas (1 Hudson, 2 JAM, 3 Squish, 4 *.MSG) */
   memset((void *)&cfg, 0, sizeof cfg);
   strcpy(cfg.msgpath, sys.c_str());
   strcpy(cfg.sysopname, "Joe Sysop");

   FILE *f = fopen("MESSAGES.PB", "wb");
   writeArea(f, 1, MSGBASE_HUDSON, "",                          "Hudson area");
   writeArea(f, 2, MSGBASE_JAM,    (jam + "GENERAL").c_str(),   "JAM area");
   writeArea(f, 3, MSGBASE_SQUISH, (sq  + "GENERAL").c_str(),   "Squish area");
   writeArea(f, 4, MSGBASE_SDM,    sdm.c_str(),                 "MSG area");
   fclose(f);

   /* the Hudson base files must exist */
   for(const char *n : { "MSGHDR.BBS", "MSGTXT.BBS", "MSGTOIDX.BBS", "MSGIDX.BBS", "MSGINFO.BBS" })
      fclose(fopen((dir + "/" + n).c_str(), "wb"));

   TestConsole console;
   pbx_session_console = &console;
   pbx_session_start(sys.c_str());

   strcpy(user.name, "Test User");
   user_recnr = 0;

   for(int area = 1; area <= 4; area++)
   {
      printf("area %d\n", area);
      for(int i = 1; i <= 3; i++)
      {
         char subj[40], text[100];
         snprintf(subj, sizeof subj, "Subject %d/%d", area, i);
         snprintf(text, sizeof text, "Line one of message %d\nLine two\n", i);
         writeText(text);
         long n = post_message((char *)"Test User", (char *)"All", subj, area, FALSE);
         CHECK(n > 0);
      }

      MsgArea ma;
      CHECK(ma.read(area));
      CHECK(ma.numMsgs() == 3);
      printf("  numMsgs=%ld low=%ld high=%ld\n", ma.numMsgs(), ma.lowMsg(), ma.highMsg());

      Message msg;
      msg.setArea(area);
      int count = 0;
      bool ok = msg.readFirst(READMSG_ALL, 1, 1, (char *)"");
      while(ok)
      {
         count++;
         char want[40];
         snprintf(want, sizeof want, "Subject %d/%d", area, count);
         CHECK(!strcmp(msg.subj, want));
         CHECK(!strcmp(msg.from, "Test User"));
         CHECK(!strcmp(msg.to, "All"));
         {                                    /* PB-X date sweep: posted today, in every base */
            Date today(TODAY);
            if(msg.postDate[0] != today[0] || msg.postDate[1] != today[1] || msg.postDate[2] != today[2])
               printf("  date %d-%d-%d, want %d-%d-%d\n", msg.postDate[1], msg.postDate[0], msg.postDate[2] + 1900,
                      today[1], today[0], today[2] + 1900);
            CHECK(msg.postDate[0] == today[0] && msg.postDate[1] == today[1] && msg.postDate[2] == today[2]);
         }

         char text[1000];
         msg.createMsgTextString(text, sizeof text);
         CHECK(strstr(text, "Line one of message") != NULL);
         CHECK(strstr(text, "Line two") != NULL);
         if(count == 1) printf("  first: %s / %s -> %s, text %zu bytes\n", msg.subj, msg.from, msg.to, strlen(text));

         ok = msg.readNext(READMSG_ALL, 1, (char *)"");
      }
      CHECK(count == 3);

      /* PB-X: mail written in a local area isn't sent until pbxmail says so
         (Hudson called it sent at once: email never went out) */
      CHECK(msg.read(1, area));
      CHECK(msg.attr & MSGATTR_LOCAL);
      CHECK(!(msg.attr & MSGATTR_SENT));
      msg.setFlag(MSGATTR_SENT);
      Message again;
      again.setArea(area);
      CHECK(again.read(1, area));
      CHECK(again.attr & MSGATTR_SENT);

      ma.setLastRead(0, ma.highMsg());
      CHECK(ma.lastRead(0) == ma.highMsg());
   }

#ifndef _WIN32
   /* six nodes post at the same time in every kind of area: nothing may get lost
      or end up with another message's text */
   {
      msgbase.close();
      cfg.multiline = TRUE;
      const int nodes = 6, each = 40;
      std::vector<long> before;
      msgbase.open();
      for(int a = 1; a <= 4; a++) { MsgArea ma; ma.read(a); before.push_back(ma.numMsgs()); }
      msgbase.close();
      std::vector<pid_t> kids;
      for(int n = 0; n < nodes; n++)
      {
         pid_t k = fork();
         if(!k)
         {
            std::string own = dir + "/node" + std::to_string(n);
            mkdir(own.c_str(), 0755);
            if(chdir(own.c_str())) _exit(3);
            msgbase.open();
            int bad = 0;
            for(int i = 0; i < each; i++)
               for(int a = 1; a <= 4; a++)
               {
                  char t[80]; snprintf(t, sizeof t, "Race %d %d %d", a, n, i);
                  writeText((std::string("Text of ") + t + "\r\n" + std::string(size_t(i % 7) * 40, 'x') + "\r\n").c_str());
                  if(post_message((char *)"Joe Sysop", (char *)"All", t, a, 0) < 1) bad++;
               }
            msgbase.close();
            _exit(bad ? 1 : 0);
         }
         kids.push_back(k);
      }
      for(pid_t k : kids) { int st = 0; waitpid(k, &st, 0); if(st) printf("node ended with %x\n", st); CHECK(st == 0); }
      msgbase.open();
      for(int a = 1; a <= 4; a++)
      {
         MsgArea ma; ma.read(a);
         long now = ma.numMsgs();
         if(now - before[size_t(a - 1)] != nodes * each) { printf("area %d: %ld of %d messages\n", a, now - before[size_t(a - 1)], nodes * each); failures++; }
         std::set<std::string> seen;
         Message m;
         m.setArea(a);
         for(bool ok = m.readFirst(READMSG_ALL, 1, 1, (char *)""); ok; ok = m.readNext(READMSG_ALL, 1, (char *)""))
         {
            if(strncmp(m.subj, "Race ", 5)) continue;
            seen.insert(m.subj);
            char b[1000] = "";
            m.createMsgTextString(b, sizeof b);
            if(std::string(b).find(std::string("Text of ") + m.subj) == std::string::npos) { printf("area %d: \"%s\" has the text of another message\n", a, m.subj); failures++; break; }
         }
         if(int(seen.size()) != nodes * each) { printf("area %d: %d of %d subjects\n", a, int(seen.size()), nodes * each); failures++; }
      }
   }
#endif

   pbx_session_end();

   /* everything must have landed in the scratch directory */
   for(const char *n : { "/JAM/GENERAL.JHR", "/SQUISH/GENERAL.SQD", "/MSGTXT.BBS" })
   {
      char path[4096];
      snprintf(path, sizeof path, "%s%s", dir.c_str(), n);
#ifndef _WIN32
      pbx_resolve_case(path, sizeof path);   /* MSGAPI writes ".sqd" */
#endif
      FILE *t = fopen(path, "rb");
      CHECK(t != NULL);
      if(t) fclose(t);
   }

   /* the areas in the sysop's own order (pbxcfg): the numbers stay, scans and "next area" follow it */
   CHECK(pbx_areas_in_order(false) == (std::vector<int>{ 1, 2, 3, 4 }) && pbx_area_next(false, 2, 1) == 3);
   CHECK(pbx_order_save(sys.c_str(), false, { 3, 1, 4 }, {}));
   CHECK(pbx_areas_in_order(false) == (std::vector<int>{ 3, 1, 4, 2 }));
   CHECK(pbx_area_next(false, 1, 1) == 4 && pbx_area_next(false, 2, 1) == 3 && pbx_area_next(false, 3, -1) == 2 && pbx_area_next(false, 77, 1) == 3);

   printf(failures ? "smoke_msgbase: %d FAILED\n" : "smoke_msgbase: PASSED\n", failures);
   return failures ? 1 : 0;
}
