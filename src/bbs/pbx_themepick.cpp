/*
 * pbx_themepick.cpp - PB-X: the theme picker before login (menus plan spec B)
 *
 * PBX.INI [Themes] Picker = Built-in turns it on (Ask = Yes too).  The screen:
 *   - THEMEHDR (or [Themes] Header) from the current theme: the frame
 *   - a lightbar list of the themes ([Themes] Theme lines, in order; every
 *     theme when there are none) at ListRow / ListColumn, ListWidth wide,
 *     hotkeys 1-9 then A-Z, colours BarColor / BarHighColor
 *   - each theme's own preview screen (THEMEPRV, or [Themes] Preview, from
 *     that theme's TXTFILES; THEMEPRV.C132 for callers 132+ columns wide),
 *     shown again when the bar moves; 40-column callers get no preview
 * Up/Down move, a hotkey or Enter picks, Esc keeps the system default.
 * The choice is used for the rest of the call and saved in the user record
 * at login (pbx_picked_theme).  Not for rlogin (it gets no screens).
 */
#include "pbx_themes.hpp"
#include "pbx_settings.hpp"
#include "pbx_msgc.hpp"
#include "proboard.hpp"
#include "session.hpp"
#include "pbx_platform.h"
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>

char pbx_picked_theme[9] = "";

struct PickTheme { std::string file, name, txt; };

static void
put(const std::string& s)
{
   io << (char *)s.c_str();
}

static bool
file_exists(const std::string& dos)
{
   char host[1024];
   pbx_host_path(dos.c_str(), host, sizeof host);
#ifndef _WIN32
   pbx_resolve_case(host, sizeof host);
#endif
   FILE *f = fopen(host, "rb");
   if(f) fclose(f);
   return f != NULL;
}

/* the preview screen of one theme: NAME.C132.ANS / NAME.ANS / NAME.ASC */
static void
show_preview(const PickTheme& t, const std::string& name, int cols)
{
   if(t.txt.empty()) return;
   std::vector<std::string> tries;
   if(ansi_mode)
   {
      if(cols >= 132) tries.push_back(t.txt + name + ".C132.ANS");
      tries.push_back(t.txt + name + ".ANS");
   }
   tries.push_back(t.txt + name + ".ASC");
   for(const std::string& f : tries)
      if(file_exists(f)) { io.sendfile((char *)f.c_str()); return; }
}

static char
hotkey(int i)
{
   return i < 9 ? char('1' + i) : i < 35 ? char('A' + i - 9) : ' ';
}

bool                                                          /* false = not used, nothing was shown */
pbx_theme_picker()
{
   PbxSettings st;
   st.load(syspath);
   if(!st.themeAsk || !st.themePicker) return false;

   std::vector<std::string> names = st.themes;
   if(names.empty()) names = pbx_lang_names(syspath);
   std::vector<PickTheme> list;
   for(const std::string& nm : names)
   {
      if(nm == "_DEFAULT" || list.size() >= 35) continue;
      File f(pbx_lang_pbl(syspath, nm.c_str()).c_str());
      if(!f.opened()) continue;
      LanguageFile lf;
      if(f.read(&lf, sizeof lf) != sizeof lf || !lf.avail) continue;
      PickTheme t;
      t.file = nm;
      t.name = lf.name[0] ? lf.name : nm;
      t.txt = pbx_theme_path(syspath, nm.c_str(), lf.txtPath, "TXTFILES");
      list.push_back(t);
   }
   if(list.size() < 2) return false;

   int cols = pbx_mc_cols();
   bool preview = ansi_mode && cols >= 80;
   int sel = 0;
   for(size_t i = 0; i < list.size(); i++)
      if(!stricmp(list[i].file.c_str(), cfg.defaultLanguage)) sel = int(i);

   int row = st.themeListRow > 0 ? st.themeListRow : 5;
   int col = st.themeListCol > 0 ? st.themeListCol : 3;
   int width = st.themeListWidth > 6 ? st.themeListWidth : 34;
   if(!preview && width > cols - col) width = cols - col;
   std::string header = st.themeHeader.empty() ? "THEMEHDR" : st.themeHeader;
   std::string prvName = st.themePreview.empty() ? "THEMEPRV" : st.themePreview;

   auto drawLine = [&](int i)
   {
      std::string t = std::string(" ") + hotkey(i) + "  " + list[size_t(i)].name;
      if((int)t.size() > width) t.resize(size_t(width));
      while((int)t.size() < width) t += ' ';
      if(ansi_mode) put(form("\x1b[%d;%dH", row + i, col));
      io.fullcolor(byte(i == sel && ansi_mode ? st.themeBarHigh : st.themeBar));
      put(t);
      io.fullcolor(byte(st.themeBar));
      if(!ansi_mode) io << "\n";
   };
   auto drawAll = [&]()
   {
      if(preview) show_preview(list[size_t(sel)], prvName, cols);
      for(int i = 0; i < (int)list.size(); i++) drawLine(i);
      if(!st.themePrompt.empty())
      {
         if(ansi_mode) put(form("\x1b[%d;%dH", row + int(list.size()) + 1, col));
         else io << "\n";
         io << (char *)st.themePrompt.c_str();
      }
      io.flush();
   };

   io.cls();
   showansascrip((char *)header.c_str());
   drawAll();

   int chosen = -1;
   for(;;)
   {
      io.flush();
      int k = pbx_mc_key();
      if(k < 0) break;                                      /* hung up */
      if((k == MK_UP || k == MK_DOWN) && ansi_mode)        /* no lightbar without ANSI: hotkeys only */
      {
         int old = sel;
         sel = (sel + (k == MK_UP ? -1 : 1) + int(list.size())) % int(list.size());
         if(preview) { io.cls(); showansascrip((char *)header.c_str()); drawAll(); }   /* the old preview goes */
         else { drawLine(old); drawLine(sel); }
         continue;
      }
      if(k == 13 && ansi_mode) { chosen = sel; break; }
      if(k == 13) break;                                    /* plain text: Enter = the system default */
      if(k == MK_ESC) break;
      if(k > 0 && k < 256)
      {
         char c = char(toupper(k));
         for(int i = 0; i < (int)list.size(); i++) if(hotkey(i) == c) chosen = i;
         if(chosen >= 0) break;
      }
   }
   io.fullcolor(7);
   io.cls();
   if(chosen < 0) return true;                                    /* Esc: the system default */
   if(!ReadLanguage((char *)list[size_t(chosen)].file.c_str()))
   {
      LOG(1, "Theme %s not found", list[size_t(chosen)].file.c_str());
      if(!ReadLanguage(cfg.defaultLanguage)) fatalerror("Error reading default language file");
      return true;
   }
   readconfig();
   snprintf(pbx_picked_theme, sizeof pbx_picked_theme, "%s", list[size_t(chosen)].file.c_str());
   LOG(2, "Theme picked before login: %s", pbx_picked_theme);
   return true;
}
