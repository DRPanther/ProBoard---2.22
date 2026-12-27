/*
 * pbx_arcpick.cpp - PB-X: menu function 34 (view an archive): the caller picks
 * the file from the file areas instead of typing a name he has to know.
 *
 *   34 [area]    the file areas (the bar starts on [area]), then the files
 *
 * Typing letters finds an area; / asks for a file name as ProBoard did (prompt
 * 222).  Callers without ANSI get numbered lists.  Prompts 814-820.
 *
 * Copyright (C) 2026 PB-X contributors.  GPL 3.
 */
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "proboard.hpp"
#include "pbx_areaorder.hpp"
#include "pbx_callerset.hpp"
#include "pbx_codes.hpp"
#include "pbx_msgc.hpp"
#include "pbx_browse.hpp"
#include "pbx_prompt.hpp"

void list_archive_name();                               /* zip.cpp */
bool pbx_file_list_plain(int area);

namespace
{
struct Area { int num; std::string name; };

std::string low(std::string s) { for(char& c : s) c = char(tolower((unsigned char)c)); return s; }

void by_number(const std::vector<Area>& v)
{
   for(bool show = true;;)
   {
      if(show)
      {
         io << "\r\n" << S_AV_HEAD << "\r\n";
         linecounter(4);
         for(size_t i = 0; i < v.size(); i++)
         {
            pbx_mc_info({ std::to_string(i + 1), v[i].name });
            pbx_show_fields(S_AV_AREA);
            io << "\r\n";
            if(linecounter()) break;
         }
         linecounter(0);
         stopped = 0;
      }
      show = false;
      std::string a = pbx_mc_ask(S_AV_ASK_AREA, 5, "");
      while(!a.empty() && a.back() == ' ') a.pop_back();
      if(a.empty()) return;
      if(a[0] == '?') { show = true; continue; }
      if(a[0] == '/') { list_archive_name(); continue; }
      int n = atoi(a.c_str());
      if(n > 0 && n <= int(v.size())) show = pbx_file_list_plain(v[size_t(n - 1)].num);
   }
}
}

void
list_archive(char *data)
{
   std::vector<Area> v;
   int sel = 0, top = 0;
   const int start = data ? atoi(data) : 0;
   for(int i : pbx_fileareas_by_name())
   {
      FileArea fa;
      if(!fa.read(i) || !fa.name[0] || !check_access(fa.level, fa.flags, fa.flagsNot)) continue;
      if(i == start) sel = int(v.size());
      v.push_back({ i, (char *)fa.name });
   }
   if(v.empty()) { list_archive_name(); return; }
   if(!ansi_mode || pbx_mc_cols() < 40) { by_number(v); return; }

   const int n = int(v.size()), y1 = 3, yq = pbx_mc_rows(), rows = std::max(1, yq - y1);
   std::string find;
   auto draw = [&](int i) {
      pbx_mc_goto(1, y1 + i - top);
      io << "\x1b[0m";
      if(i < n)
      {
         pbx_mc_info({ std::to_string(i + 1), v[size_t(i)].name.substr(0, size_t(pbx_mc_cols() - 8)) });
         pbx_show_fields(i == sel ? S_AV_AREA_BAR : S_AV_AREA);
         io << "\x1b[0m";
      }
      io.clreol();
   };
   auto foot = [&]() {
      pbx_mc_goto(1, yq);
      io << "\x1b[0m";
      pbx_mc_info({ find });
      io << S_AV_AREAS_FOOT << "\x1b[0m";
      io.clreol();
   };
   for(;;)
   {
      pbx_mc_cls();
      io << S_AV_HEAD;
      bool all = true;
      for(;;)
      {
         sel = std::max(0, std::min(sel, n - 1));
         if(sel < top) { top = sel; all = true; }
         if(sel >= top + rows) { top = sel - rows + 1; all = true; }
         if(all) for(int i = 0; i < rows; i++) draw(top + i);
         all = false;
         foot();
         const int k = pbx_mc_key(), old = sel;
         if(k < 0) return;
         if(k == MK_ESC)
         {
            if(find.empty()) { pbx_mc_cls(); return; }
            find.clear();
            continue;
         }
         if(k == 13 || k == '/')
         {
            find.clear();
            pbx_mc_cls();
            if(k == '/') list_archive_name(); else pbx_file_list(v[size_t(sel)].num, true);
            break;
         }
         if(k == MK_UP) sel--;
         else if(k == MK_DOWN) sel++;
         else if(k == MK_PGUP || k == MK_LEFT) sel -= rows;
         else if(k == MK_PGDN || k == MK_RIGHT) sel += rows;
         else if(k == MK_HOME) sel = 0;
         else if(k == MK_END) sel = n - 1;
         else if(k == 8 || k == 127) { if(!find.empty()) find.pop_back(); }
         else if(k >= 32 && k < 256 && find.size() < 16)
         {
            find += char(k);
            int hit = -1;
            for(int i = 0; i < n && hit < 0; i++) if(low(v[size_t(i)].name).compare(0, find.size(), low(find)) == 0) hit = i;
            for(int i = 0; i < n && hit < 0; i++) if(low(v[size_t(i)].name).find(low(find)) != std::string::npos) hit = i;
            if(hit >= 0) sel = hit; else find.pop_back();
         }
         if(k > 0x100) find.clear();
         sel = std::max(0, std::min(sel, n - 1));
         if(sel != old && sel >= top && sel < top + rows) { draw(old); draw(sel); }
      }
   }
}
