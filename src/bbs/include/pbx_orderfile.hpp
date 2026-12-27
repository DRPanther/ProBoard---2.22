/* pbx_orderfile.hpp - PB-X: the sysop's own order of the areas, apart from their numbers
 *
 * An area keeps its number as long as it exists: callers' selections, tagged
 * files, menus, echo lists and settings go by it.  Its place in the list is in
 * MSGORDER.PBX / FILORDER.PBX in the DATA folder: a number on each line, in
 * order, "; name" after it for people.  No file: by number.  Areas that aren't
 * in it come last.
 */
#ifndef PBX_ORDERFILE_HPP
#define PBX_ORDERFILE_HPP

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>
#include "pbx_platform.h"

inline std::string
pbx_order_path(const char *syspath, bool files)
{
   char h[1024];
   pbx_host_path((std::string(syspath) + (files ? "FILORDER.PBX" : "MSGORDER.PBX")).c_str(), h, sizeof h);
#ifndef _WIN32
   pbx_resolve_case(h, sizeof h);
#endif
   return h;
}

/* there: the numbers that exist, lowest first -> the same numbers, in order */
inline std::vector<int>
pbx_order_apply(const char *syspath, bool files, const std::vector<int>& there)
{
   std::set<int> left(there.begin(), there.end());
   std::vector<int> r;
   if(FILE *f = fopen(pbx_order_path(syspath, files).c_str(), "rt"))
   {
      char b[256];
      while(fgets(b, sizeof b, f)) { int n = atoi(b); if(left.erase(n)) r.push_back(n); }
      fclose(f);
   }
   for(int n : there) if(left.count(n)) r.push_back(n);
   return r;
}

inline bool
pbx_order_save(const char *syspath, bool files, const std::vector<int>& nums, const std::vector<std::string>& names)
{
   std::string p = pbx_order_path(syspath, files), t = p + ".new";
   FILE *f = fopen(t.c_str(), "wb");
   if(!f) return false;
   bool ok = true;
   for(size_t i = 0; i < nums.size(); i++) if(fprintf(f, "%d ; %s\r\n", nums[i], i < names.size() ? names[i].c_str() : "") < 0) ok = false;
   if(fclose(f) != 0) ok = false;
   if(!ok) { remove(t.c_str()); return false; }
   remove(p.c_str());
   return rename(t.c_str(), p.c_str()) == 0;
}
#endif
