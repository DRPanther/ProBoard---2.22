/*
 * areanet.cpp - PB-X: message / file areas and the echo lists (AREAS.BBS,
 * FILEECHO.BBS): unsubscribe from an echo by a netmail to the uplink's area
 * manager, and area numbers that change.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <tswin.hpp>
#include "procfg.hpp"
#include "area.hpp"
#include "pbx_platform.h"
#include "ftncfg.hpp"
#include "netmail.hpp"

typedef std::string S;

static S
trim(S s)
{
   while(!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
   while(!s.empty() && isspace((unsigned char)s[0])) s.erase(0, 1);
   return s;
}

static FtnEcho *
echo_of(FtnConfig& c, int area)
{
   for(FtnEcho& e : c.echoes) if(area > 0 && e.area == area) return &e;
   return NULL;
}

bool
net_is_echo(int area)
{
   FtnConfig c;
   if(!c.load(syspath)) return false;
   FtnEcho *e = echo_of(c, area);
   return e && !e->links.empty();
}

static void
command_help()
{
   note("Commands for area managers",
        "One command on a line, in a netmail to the area manager (AreaFix,\n"
        "AreaMgr, SBBSecho ...) with your password as the subject.\n"
        "\n"
        "-ECHO          unsubscribe           +ECHO or ECHO   subscribe\n"
        "%HELP          its own help: what this manager really knows\n"
        "%LIST          every echo there      %QUERY   the ones you have\n"
        "%UNLINKED      the ones you don't have\n"
        "%RESCAN        old messages again; often %RESCAN 100 or, with an\n"
        "               echo,  ECHO R=100     (the last 100)\n"
        "%PAUSE         no mail for a while   %RESUME  mail again\n"
        "%-ALL          unsubscribe from everything (not everywhere)\n"
        "\n"
        "For files the manager is FileFix, with the same commands.");
}

int
net_unsubscribe(int area, const S& name, bool del)
{
   FtnConfig c;
   if(!c.load(syspath)) { if(!del) note("Unsubscribe", "There is no FTN.INI: this board isn't in a network"); return 0; }
   FtnEcho *e = echo_of(c, area);
   if(!e || e->links.empty()) { if(!del) note("Unsubscribe", name + ": this area has no link to unsubscribe from (AREAS.BBS)"); return 0; }

   std::vector<S> up;
   byte which = 0;
   for(size_t i = 0; i < e->links.size() && i < 50; i++)
   {
      const FtnLink *l = c.link(e->links[i]);
      if(l && l->uplink && !which) which = byte(i);
      up.push_back(e->links[i].str() + (l && !l->name.empty() ? " " + l->name : S()));
      if(up.back().size() > 45) up.back().resize(45);
   }
   std::vector<const char *> upc;
   for(auto& s : up) upc.push_back(s.c_str());
   upc.push_back(NULL);
   static const char *when[] = { "Now", "On schedule", NULL };
   char to[36], pw[66], cmd[4][71];
   memset(cmd, 0, sizeof cmd);
   byte send = 0, unlink = 1, shown = 255;
   snprintf(cmd[0], sizeof cmd[0], "-%s", e->tag.c_str());
   Field f[9];
   memset((void *)f, 0, sizeof f);
   for(int i = 0; i < 9; i++) { f[i].x = 18; f[i].y = 2 + i; }
   f[0].type = FRM_CHOICE; f[0].value = &which;  f[0].data = (void *)upc.data(); f[0].len = 3; f[0].width = 46;
   f[1].type = FRM_STRING; f[1].value = to;      f[1].len = 35; f[1].width = 36;
   f[2].type = FRM_STRING; f[2].value = pw;      f[2].len = 65; f[2].width = 46; f[2].flags = FRM_MASK;
   for(int i = 0; i < 4; i++) { f[3 + i].type = FRM_STRING; f[3 + i].value = cmd[i]; f[3 + i].len = 70; f[3 + i].width = 46; }
   f[7].type = FRM_YESNO;  f[7].value = &unlink; f[7].len = 3; f[7].width = 3;
   f[8].type = FRM_CHOICE; f[8].value = &send;   f[8].data = (void *)when; f[8].len = 3; f[8].width = 12;
   static void (*help)(int) = [](int i) {
      static const char *t[] = { "The system you get this echo from", "The area manager there: AreaFix, AreaMgr ...",
                                 "The subject of the netmail: your AreaFix password", "What it is asked to do", "One more command, e.g. %QUERY",
                                 "One more command", "One more command", "Yes: PB-X sends nothing of this area to it any more", "Call it now, or with the next call" };
      tsw_showfooter((S(t[i]) + "   \x1<F2>\x1 Send  \x1<?>\x1 Commands").c_str(), BAR_NORM, BAR_HIGH);
   };
   KEY keys[] = { KEY_F2, '?', 0 };
   FormWindow w(6, 6, 75, 18, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.define(f, del ? 9 : 9, 0x3E, 0x4E, keys, help);
   w.open();
   w.attrib(0x3F);
   w.title(("Unsubscribe " + e->tag).c_str(), 0x3E);
   w << "\n  Uplink       :\n  Area manager :\n  Password     :\n  Commands     :\n               :\n               :\n               :\n"
        "  Unlink here  :\n  Send         :";
   for(;;)
   {
      if(shown != which)
      {
         /* what this link's settings say */
         const FtnAddr& a = e->links[which];
         const FtnLink *l = c.link(a);
         snprintf(pw, sizeof pw, "%s", l ? l->areafixPw.c_str() : "");
         snprintf(to, sizeof to, "%s", l && !l->areaMgr.empty() ? l->areaMgr.c_str() : "AreaFix");
         shown = which;
      }
      tsw_cursoron();
      int r = w.process();
      tsw_cursoroff();
      if(r == ED_HOT && w.scanHotKey == '?') { command_help(); continue; }
      if(r == ED_ESC) return -1;
      if(shown != which) continue;                            /* another uplink: its name and password first */
      if(trim(to).empty() || trim(cmd[0]).empty()) { tsw_beep(); continue; }
      break;
   }
   NetMail m;
   FtnAddr a = e->links[which];
   m.to = trim(to); m.addr = a.str(); m.from = cfg.sysopname; m.subj = trim(pw);
   for(auto& x : cmd) if(!trim(x).empty()) m.text += trim(x) + "\n";
   S err;
   if(!netmail_post(m, err)) { note("Unsubscribe", "The netmail isn't written:\n" + err); return -1; }
   if(unlink)
   {
      e->links.erase(e->links.begin() + which);
      if(!c.saveAreas()) note("Unsubscribe", "AREAS.BBS can't be saved: the area is still linked here");
   }
   if(send == 0) netmail_send(a.str());
   else note("Unsubscribe", "The netmail to " + m.to + " at " + a.str() + " goes with the next call.");
   return 1;
}

void
net_area_gone(int area, bool file)
{
   FtnConfig c;
   if(!c.load(syspath)) return;
   std::vector<FtnEcho>& v = file ? c.fileEchoes : c.echoes;
   size_t n = v.size();
   for(size_t i = 0; i < v.size();) if(v[i].area == area) v.erase(v.begin() + i); else i++;
   if(v.size() != n) file ? c.saveFileEchoes() : c.saveAreas();
}
