/* smoke_order.cpp - the areas' own order: numbers stay, the order is a list of them */
#include "pbx_orderfile.hpp"
#include <cassert>
typedef std::vector<int> V;
int main(int, char **argv)
{
   std::string d = std::string(argv[1]) + "/";
   for(bool f : { false, true }) remove(pbx_order_path(d.c_str(), f).c_str());
   assert(pbx_order_apply(d.c_str(), false, V{ 1, 2, 5 }) == (V{ 1, 2, 5 }));                  /* no file: by number */
   assert(pbx_order_save(d.c_str(), false, V{ 5, 1, 2 }, { "Five", "One ; x", "Two" }));
   assert(pbx_order_apply(d.c_str(), false, V{ 1, 2, 5 }) == (V{ 5, 1, 2 }));
   assert(pbx_order_apply(d.c_str(), true,  V{ 1, 2, 5 }) == (V{ 1, 2, 5 }));                  /* file areas have their own */
   assert(pbx_order_apply(d.c_str(), false, V{ 1, 5, 7, 9 }) == (V{ 5, 1, 7, 9 }));            /* one gone, new ones last */
   FILE *f = fopen(pbx_order_path(d.c_str(), false).c_str(), "ab"); fputs("; note\r\n\r\n2\r\n99\r\n-3\r\n", f); fclose(f);
   assert(pbx_order_apply(d.c_str(), false, V{ 1, 2, 5 }) == (V{ 5, 1, 2 }));                  /* twice, unknown, rubbish */
   puts("order ok");
}
