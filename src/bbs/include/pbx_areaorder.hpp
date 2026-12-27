/* pbx_areaorder.hpp - area and group numbers in the order of their names (pbx_areaorder.cpp) */
#ifndef PBX_AREAORDER_HPP
#define PBX_AREAORDER_HPP
#include <vector>
std::vector<int> pbx_msgareas_by_name();
std::vector<int> pbx_fileareas_by_name();
std::vector<int> pbx_areas_in_order(bool files);          /* the sysop's own order (pbx_orderfile.hpp) */
int pbx_area_next(bool files, int from, int step);          /* the area after (1) or before (-1) it, round and round */
std::vector<int> pbx_groups_by_name(bool files);
#endif
