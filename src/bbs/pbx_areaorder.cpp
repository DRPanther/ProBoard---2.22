/*
 * pbx_areaorder.cpp - PB-X: the order areas and groups are listed in: by name
 */
#define Use_MsgBase

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include "proboard.hpp"
#include "pbx_areaorder.hpp"
#include "pbx_orderfile.hpp"

typedef std::vector<std::pair<std::string, int>> Rows;

static std::vector<int>
by_name(Rows& v)
{
   std::stable_sort(v.begin(), v.end(), [](const Rows::value_type& a, const Rows::value_type& b) { return stricmp(a.first.c_str(), b.first.c_str()) < 0; });
   std::vector<int> r;
   for(auto& x : v) r.push_back(x.second);
   return r;
}

std::vector<int>
pbx_msgareas_by_name()
{
   Rows v;
   MsgArea ma;
   for(int i = 1; i <= MsgArea::highAreaNum(); i++) if(ma.read(i)) v.push_back({ ma.name, i });
   return by_name(v);
}

std::vector<int>
pbx_fileareas_by_name()
{
   Rows v;
   FileArea fa;
   for(int i = 1; i <= FileArea::highAreaNum(); i++) if(fa.read(i)) v.push_back({ fa.name, i });
   return by_name(v);
}

std::vector<int>
pbx_areas_in_order(bool files)
{
   std::vector<int> v;
   MsgArea ma;
   FileArea fa;
   if(files) { for(int i = 1; i <= FileArea::highAreaNum(); i++) if(fa.read(i)) v.push_back(i); }
   else      { for(int i = 1; i <= MsgArea::highAreaNum(); i++) if(ma.read(i)) v.push_back(i); }
   return pbx_order_apply(syspath, files, v);
}

int
pbx_area_next(bool files, int from, int step)
{
   std::vector<int> v = pbx_areas_in_order(files);
   const int n = int(v.size());
   if(!n) return 0;
   int at = int(std::find(v.begin(), v.end(), from) - v.begin());
   if(at == n) at = step > 0 ? -1 : n;                  /* not there: the first or the last one */
   for(int i = 1; i <= n; i++)
   {
      int a = v[size_t(((at + i * step) % n + n) % n)];
      MsgArea ma;
      FileArea fa;
      if(files ? fa.read(a) && check_access(fa.level, fa.flags, fa.flagsNot) : ma.read(a) && check_access(ma.readLevel, ma.readFlags, ma.readFlagsNot)) return a;
   }
   return 0;
}

std::vector<int>
pbx_groups_by_name(bool files)
{
   Rows v;
   File f;
   AreaGroup g;
   if(f.open(FileName(syspath, files ? "FGROUPS.PB" : "MGROUPS.PB")))
      for(int i = 1; f.read(&g, sizeof g) == sizeof g; i++) if(g.name[0]) v.push_back({ g.name, i });
   return by_name(v);
}
