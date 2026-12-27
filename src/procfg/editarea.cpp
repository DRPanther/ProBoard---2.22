#define Use_DynamicArrayFile

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include <tswin.hpp>
#include "procfg.hpp"
#include "area.hpp"
#include "netmail.hpp"
#include "../bbs/include/pbx_orderfile.hpp"

static void list_func(int i,int x,int y);

Area *area;

/* PB-X: the list is a view: the areas the filter lets through, in the chosen
   order.  g_view[row] = area number - 1.  Marking, inserting, moving and
   sorting work in the whole list in our own order, and change that order only
   (pbx_orderfile.hpp): an area keeps its number for good. */
enum { ORD_OWN, ORD_NUMBER, ORD_NAME, ORD_GROUP, ORD_TAG, ORD_KIND, ORDERS };
static const char *g_orders[ORDERS] = { "own order", "number", "name", "group, name", "data name", "kind, name" };
static std::vector<int> g_view;
static bool        g_plain = true;       /* every area, in our own order */
static int         g_row;                /* the row list_func() draws, -9: no marks in this view */
static int         g_order[2];           /* message, file: kept while pbxcfg runs */
static std::string g_filter[2];

static bool
hasText(const std::string& s, const std::string& what)
{
   for(size_t i = 0; i + what.size() <= s.size(); i++) if(!strnicmp((char *)s.c_str() + i, (char *)what.c_str(), what.size())) return true;
   return false;
}

static std::vector<std::string>
groupNames(int fa)
{
   std::vector<std::string> v(1);
   File f;
   if(f.open(FileName(syspath, fa ? "FGROUPS.PB" : "MGROUPS.PB")))
   {
      _AreaGroup g;
      while(f.read(&g, sizeof g) == sizeof g) v.push_back(g.name);
      f.close();
   }
   return v;
}

static std::string
areaName(int fa, int num)
{
   return area->read(num) ? (fa ? ((FileArea *)area)->name : ((MsgArea *)area)->name) : "";
}

/* the numbers of the areas, in our own order */
static std::vector<int>
ownOrder(int fa)
{
   std::vector<int> v;
   for(int i = 1; i <= area->numAreas(); i++) if(!areaName(fa, i).empty()) v.push_back(i);
   return pbx_order_apply(syspath, fa != 0, v);
}

static void
saveOrder(int fa, const std::vector<int>& nums)
{
   std::vector<std::string> names;
   for(int n : nums) names.push_back(areaName(fa, n));
   if(pbx_order_save(syspath, fa != 0, nums, names)) return;
   tsw_showfooter("The order can't be saved (DATA folder) - press a key", BAR_COLOR);
   KB.get();
}

static void
makeView(int fa)
{
   static const char *kinds[] = { "Local", "NetMail", "EchoMail", "Pvt EchoMail", "QWK", "Newsgroup" };
   const std::string& flt = g_filter[fa];
   int order = g_order[fa], n = area->numAreas();
   g_plain = flt.empty() && order == ORD_OWN;
   g_view.clear();
   std::vector<int> nums;
   if(order == ORD_OWN) nums = ownOrder(fa); else for(int i = 1; i <= n; i++) nums.push_back(i);
   if(g_plain) { for(int a : nums) g_view.push_back(a - 1); return; }
   std::vector<std::string> gr = groupNames(fa);
   struct K { std::string a, b; int i; };
   std::vector<K> v;
   for(int num : nums)
   {
      const int i = num - 1;
      if(!area->read(num)) continue;
      std::string name, tag, kind;
      int g;
      if(fa) { FileArea *a = (FileArea *)area; name = a->name; tag = a->filepath; g = a->allGroups ? 0 : a->groups[0]; }
      else
      {
         MsgArea *a = (MsgArea *)area;
         name = a->name; tag = a->tag; g = a->allGroups ? 0 : a->groups[0];
         kind = a->msgKind >= 0 && a->msgKind < 6 ? kinds[a->msgKind] : "";
      }
      if(name.empty()) continue;                                /* the number of a deleted area */
      std::string gn = g > 0 && g < (int)gr.size() ? gr[g] : "";
      if(!flt.empty() && !hasText(name, flt) && !hasText(tag, flt) && !hasText(gn, flt) && !hasText(kind, flt) && flt != std::to_string(i + 1)) continue;
      K k;
      k.i = i;
      k.b = name;
      if(order == ORD_GROUP) k.a = gn.empty() ? "\xff" : gn;
      if(order == ORD_TAG)   k.a = tag.empty() ? "\xff" : tag;
      if(order == ORD_KIND)  k.a = kind;
      v.push_back(k);
   }
   if(order != ORD_NUMBER && order != ORD_OWN)
      std::stable_sort(v.begin(), v.end(), [](const K& x, const K& y) {
         int c = stricmp((char *)x.a.c_str(), (char *)y.a.c_str());
         return c ? c < 0 : stricmp((char *)x.b.c_str(), (char *)y.b.c_str()) < 0; });
   for(const K& k : v) g_view.push_back(k.i);
}

static std::string
askFilter(const std::string& now)
{
   char v[31];
   snprintf(v, sizeof v, "%s", now.c_str());
   Field f[1];
   memset((void *)f, 0, sizeof f);
   f[0].type = FRM_STRING; f[0].value = v; f[0].len = 30; f[0].width = 31; f[0].x = 17; f[0].y = 2;
   KEY keys[] = { KEY_ENT, 0 };
   FormWindow w(15, 9, 66, 12, 0x3F, SHADOW | BRACKETS, CHISEL_BORDER, 0x3B, NULL, 0x31);
   w.define(f, 1, 0x3E, 0x4E, keys);
   w.open();
   w.attrib(0x3F);
   w.title("Show only", 0x3E);
   w << "\n  Areas with:";
   tsw_showfooter("Part of the name, data name, group or kind; empty = every area", BAR_COLOR);
   tsw_cursoron();
   int r = w.process();
   tsw_cursoroff();
   if(r == ED_ESC) return now;
   std::string s = v;
   while(!s.empty() && s.back() == ' ') s.pop_back();
   return s;
}

/* what the title says */
static std::string
viewTitle(int fa)
{
   std::string t = fa ? "Select file area" : "Select Message Area";
   if(g_order[fa]) t += std::string(" - by ") + g_orders[g_order[fa]];
   if(!g_filter[fa].empty()) t += " - only \"" + g_filter[fa] + "\"";
   return t;
}

/* 1 yes, 0 no, -1 Esc */
static int
yesNoEsc(const char *title)
{
   menu_item it[] = { { 'Y', 6, 6, "     Yes" }, { 'N', 6, 6, "     No" }, { 0, 0, 0, NULL } };
   int w = int(strlen(title)) + 6;
   if(w < 30) w = 30;
   if(w > 76) w = 76;
   PopMenu m(it, 0x70, 0x5E);
   m.open((80 - w) / 2, 10, (80 - w) / 2 + w, 13, 0x5F, SHADOW | BRACKETS, CHISEL_BORDER, 0x5D, NULL, 0x51);
   m.title(title, 0x5E);
   int c = m.process();
   return c < 1 ? -1 : c == 1 ? 1 : 0;
}

/* before an area goes: 1 = go on, 0 = no.  Its echo: unsubscribe, and out of AREAS.BBS. */
static int
areaLeaves(int fa, int num)
{
   if(!fa && area->read(num) && net_is_echo(num))
   {
      std::string n = ((MsgArea *)area)->name;
      int a = yesNoEsc(("Unsubscribe from " + n + " too?").c_str());
      if(a < 0) return 0;
      if(a == 1 && net_unsubscribe(num, n, true) < 0) return 0;
   }
   net_area_gone(num, fa != 0);
   return 1;
}

/* An area that goes leaves an empty record, also the last one: no other area
   gets its number (callers' selections, tagged files and menus go by it). */
static void
removeArea(int num)
{
   area->clear(num);
}

void
edit_areas(int fa)
{
   if(fa)
      area = new FileArea;
   else
      area = new MsgArea;

   int num_areas = area->numAreas();
   fa = fa ? 1 : 0;
   makeView(fa);

   KEY hotkeys[]={ ' ','1','2','3','4','5','6','7','8','9',KEY_INS, KEY_DEL , KEY_ALTC, KEY_ALTA, KEY_ALTD, KEY_ALTS, KEY_ALTM, KEY_ALTU, KEY_ALTF, KEY_ALTO, KEY_ALTN, NULL };

   SelectWindow sw;

   sw.open( 1,
            1,
            tsw_hsize,
            tsw_vsize - 3,
            0x70,
            BRACKETS,
            CHISEL_BORDER,
            0x7F,
            NULL,
            0x78 );

   sw.define( int(g_view.size()) + (g_plain ? 1 : 0),
              0x1E,
              list_func,
              0,
              NULL,
              hotkeys );

   if(fa)
   {
      sw.title( viewTitle(fa).c_str(), 0x70);

      sw.direct( 10, 0,             0x7F, 'ֲ' );
      sw.direct( 10, tsw_vsize - 6, 0x78, 'ֱ' );
   }
   else
   {
      sw.title( viewTitle(fa).c_str(), 0x70 );

      sw.direct( 10, 0,           0x7F, 'ֲ' );
      sw.direct( 29, tsw_vsize-6, 0x78, 'ֱ' );
      sw.direct( 10, tsw_vsize-6, 0x78, 'ֱ' );
   }

   int choice = 0;
   int freshNum = 0, freshRow = -1, had = 0;              /* PB-X: a new area: its number, its row (-1 = last), how many there were */

   bool reselect = TRUE;

   for(;;)
   {
      if(reselect)
      {
         Window footwin;

         footwin.open( 1,
                       tsw_vsize - 2,
                       tsw_hsize,
                       tsw_vsize,
                       BAR_COLOR,
                       NOBORDER );

         static const struct { int x, y; const char *key, *what; } foot[] = {
            { 10, 1, "<Enter>", "Edit" },        { 10, 2, "<Ins>", "Insert" },       { 10, 3, "<AltA>", "Add" },
            { 28, 1, "<Del>", "Delete" },        { 28, 2, "<AltC>", "Clear" },       { 28, 3, "<Space>", "Mark" },
            { 46, 1, "<AltF>", "Filter" },       { 46, 2, "<AltO>", "Order" },       { 46, 3, "<AltU>", "Unmark" },
            { 64, 1, "<AltN>", "Unsubscribe" },  { 64, 2, "<AltM>", "Move marked" }, { 64, 3, "<AltS>", "Sort marked" } };
         for(auto& k : foot)
         {
            if(fa && !strcmp(k.key, "<AltN>")) continue;
            KeyItem( footwin, k.x, k.y, 0x4E, (char *)k.key, 0x4F, (char *)k.what );
         }

         sw.title( viewTitle(fa).c_str(), 0x70 );
         choice=sw.process();

         if(choice==SL_ESC) break;

         int row = sw.current;                              // PB-X: the row; from here on the area
         int cur = row >= 0 && row < (int)g_view.size() ? g_view[row] : num_areas;
         if(choice >= 0) choice = cur;

         if(choice==SL_HOTKEY)
         {
            if(!g_plain && (sw.hotkey == ' ' || sw.hotkey == KEY_INS || sw.hotkey == KEY_ALTM || sw.hotkey == KEY_ALTS))
            {
               tsw_showfooter("Only in the whole list in own order (AltF: no filter, AltO: own order) - press a key", BAR_COLOR);
               KB.get();
               continue;
            }

            if(sw.hotkey == KEY_ALTF)
            {
               g_filter[fa] = askFilter(g_filter[fa]);
               makeView(fa);
               sw.redefine(int(g_view.size()) + (g_plain ? 1 : 0));
               sw.current = 0;
               continue;
            }

            if(sw.hotkey == KEY_ALTO)
            {
               do g_order[fa] = (g_order[fa] + 1) % ORDERS; while(fa && g_order[fa] == ORD_KIND);
               makeView(fa);
               sw.redefine(int(g_view.size()) + (g_plain ? 1 : 0));
               sw.current = 0;
               for(int i = 0; i < (int)g_view.size(); i++) if(g_view[i] == cur) sw.current = i;
               continue;
            }

            if(sw.hotkey == KEY_ALTN)
            {
               if(!fa && cur < num_areas && area->read(cur + 1)) net_unsubscribe(cur + 1, ((MsgArea *)area)->name, false);
               continue;
            }

            switch(sw.hotkey)
            {
               case ' ':
                  {
                     if(row >= (int)g_view.size())
                        continue;

                     if(area->selStart() < 0)
                     {
                        area->selStart(row);
                        area->selEnd  (row);
                     }
                     else
                     {
                        if(row == area->selStart()-1)
                        {
                           area->selStart(row);
                        }
                        else
                        if(row == area->selEnd()+1)
                        {
                           area->selEnd(row);
                        }
                        else
                        if(row < area->selStart() || row > area->selEnd())
                        {
                           area->selStart(row);
                           area->selEnd  (row);
                        }
                     }

                     if(row < (int)g_view.size()-1)
                        KB.push(KEY_DN);

                     continue;
                  }

               case KEY_ALTU:
                  {
                     area->selStart(-1);
                     area->selEnd(-1);

                     continue;
                  }

               case KEY_INS:                                    // PB-X: a new area here in the list, with a number of its own
                  {
                     freshNum = newAreaNumber(*area, fa != 0);
                     if(!freshNum) { tsw_beep(); continue; }
                     freshRow = row;
                     had = num_areas;
                     area->clear(freshNum);
                     num_areas = area->numAreas();
                     choice = freshNum - 1;
                     break;
                  }

               case KEY_DEL:
                  {
                     if(area->selStart() >= 0)
                     {
                        if(!ask_confirm("Delete all marked areas?"))
                           continue;

                        for(int i = area->selStart(); i <= area->selEnd() && i < (int)g_view.size(); i++)
                        {
                           if(!areaLeaves(fa, g_view[i] + 1)) break;
                           removeArea(g_view[i] + 1);
                        }

                        area->selStart(-1);
                        area->selEnd(-1);
                     }
                     else
                     {
                        if(cur >= num_areas)
                        {
                           tsw_beep();
                           continue;
                        }

                        if(ask_confirm("Delete current area?") && areaLeaves(fa, cur + 1))
                           removeArea(cur + 1);
                     }

                     num_areas = area->numAreas();
                     (makeView(fa), sw.redefine(int(g_view.size()) + (g_plain ? 1 : 0)));

                     continue;
                  }

               case KEY_ALTC:
               {
                  if(area->selStart() >= 0)
                  {
                     if(!ask_confirm("Clear all marked areas?"))
                        continue;

                     for(int i=area->selStart();i<=area->selEnd() && i < (int)g_view.size();i++)
                        area->clear(g_view[i]+1);
                     area->selStart(-1);
                     area->selEnd(-1);
                  }
                  else
                  {
                     if(cur >= num_areas || !area->read(cur+1))
                     {
                        tsw_beep();
                        continue;
                     }

                     if(ask_confirm("Clear this area?") > 0)
                        area->clear(cur+1);
                  }

                  continue;
               }

               case KEY_ALTS:                                   // PB-X: only the order changes, never a number
               {
                  if(area->selStart() >= 0 && area->selEnd() > area->selStart() && area->selEnd() < (int)g_view.size())
                  {
                     std::vector<int> v = ownOrder(fa);
                     std::stable_sort(v.begin() + area->selStart(), v.begin() + area->selEnd() + 1, [fa](int x, int y) {
                        return stricmp((char *)areaName(fa, x).c_str(), (char *)areaName(fa, y).c_str()) < 0; });
                     saveOrder(fa, v);
                     makeView(fa);
                     sw.redefine(int(g_view.size()) + 1);
                  }
                  else tsw_beep();

                  continue;
               }

               case KEY_ALTM:
               {
                  const int from = area->selStart(), to = area->selEnd();
                  if(from >= 0 && to < (int)g_view.size() && (row < from || row > to))
                  {
                     std::vector<int> v = ownOrder(fa), m(v.begin() + from, v.begin() + to + 1);
                     v.erase(v.begin() + from, v.begin() + to + 1);
                     const int at = std::min(row > to ? row - int(m.size()) : row, int(v.size()));
                     v.insert(v.begin() + at, m.begin(), m.end());
                     saveOrder(fa, v);
                     makeView(fa);
                     sw.redefine(int(g_view.size()) + 1);
                     sw.current = at;
                  }
                  else tsw_beep();

                  area->selStart(-1);
                  area->selEnd  (-1);

                  continue;
               }


               case '1':
               case '2':
               case '3':
               case '4':
               case '5':
               case '6':
               case '7':
               case '8':
               case '9': KB.push((KEY)(char)sw.hotkey);
               case KEY_ALTA:
                  {
                     int newareanum = newAreaNumber(*area, fa != 0);     // PB-X: a number no area had

                     Window w( 10,
                               5,
                               40,
                               7,
                               0x3F,
                               SHADOW,
                               CHISEL_BORDER,
                               0x3B,
                               NULL,
                               0x31 );

                     w.open();

                     w << " New area number: ";

                     tsw_cursoron();

                     w.attrib(0x3E);
                     w.scan(newareanum,5,6);
                     tsw_cursoroff();

                     if(newareanum > MAX_MSGAREA || newareanum < 1) continue;

                     if(areaName(fa, newareanum).empty())
                     {
                        freshNum = newareanum;
                        freshRow = -1;
                        had = num_areas;
                        if(newareanum > num_areas) area->clear(newareanum);
                        num_areas = area->numAreas();
                     }

                     choice = newareanum - 1;

                     g_filter[fa].clear();                      // PB-X: a new area is seen in the whole list
                     g_order[fa] = ORD_OWN;
                     makeView(fa);
                     sw.redefine(int(g_view.size()) + 1);
                  }
            }
         }
      }

      if(g_plain && reselect && !freshNum && choice == num_areas)     /* Enter on <end> */
      {
         freshNum = newAreaNumber(*area, fa != 0);
         if(!freshNum) { tsw_beep(); continue; }
         freshRow = -1;
         had = num_areas;
         area->clear(freshNum);
         num_areas = area->numAreas();
         choice = freshNum - 1;
      }

      if(!area->read(choice+1))
      {
         tsw_beep();
         choice = -1;
         continue;
      }

      dword crcvalue = area->crc();

      KEY retval = area->edit();

      if(crcvalue != area->crc() && !(freshNum && !(fa ? ((FileArea *)area)->name[0] : ((MsgArea *)area)->name[0])))
      {
         if(ask_save() == 0)
            area->write(choice+1);
      }

      if(freshNum)                                          // PB-X: no name, no area; else its place in the list
      {
         if(areaName(fa, freshNum).empty()) { while(area->numAreas() > had) area->remove(area->numAreas()); num_areas = area->numAreas(); }
         else if(freshRow >= 0)
         {
            std::vector<int> v = ownOrder(fa);
            v.erase(std::remove(v.begin(), v.end(), freshNum), v.end());
            v.insert(v.begin() + std::min(freshRow, int(v.size())), freshNum);
            saveOrder(fa, v);
         }
         freshNum = 0;
         makeView(fa);
         sw.redefine(int(g_view.size()) + (g_plain ? 1 : 0));
      }

      int row = 0;                                          // PB-X: up and down in the order of the list
      while(row < (int)g_view.size() && g_view[row] != choice) row++;
      if(retval == KEY_PGUP && row > 0 && row < (int)g_view.size())
      {
         choice = g_view[row - 1];
         reselect = FALSE;
      }
      if(retval == KEY_PGDN && row < (int)g_view.size() - 1)
      {
         choice = g_view[row + 1];
         reselect = FALSE;
      }
      if(retval == KEY_ESC)
      {
         makeView(fa);                                      // the name may have changed
         sw.redefine(int(g_view.size()) + (g_plain ? 1 : 0));
         for(int i = 0; i < (int)g_view.size(); i++) if(g_view[i] == choice) sw.current = i;
      }
      if(retval == KEY_ESC)
         reselect = TRUE;
   }

   delete area;
}

static void
ma_help(int i)
{
   char *txt[]=
      {
      "Name to use for this message area",
      "Squish: Full filename of message area ִִִ *.MSG: directory for .MSG files",
      "Kind of message area (Local/NetMail/EchoMail/Pvt EchoMail/QWK/Newsgroup)",
      "Type of messages allowed (Private and/or Public)",
      "Can users write messages using an alias name?",
      "Type of message base (Squish/Hudson/*.MSG)",
      "Level needed to read messages in this area",
      "Flags needed to read messages in this area",
      "Level needed to write messages in this area",
      "Flags needed to write messages in this area",
      "Level needed to be allowed all operations on messages in this area",
      "Flags needed to be allowed all operations on messages in this area",
      "Origin line to use for this area (leave blank for default origin line)",
      "Press [Enter] to select an AKA address to use for this area",
      "Data name: echomail tag or newsgroup name (QWK/Newsgroup/Echomail areas)",
      "QWK Area Name (limited to 12 characters)",
      "Area number where replies will be posted",
      "Sysop name for this area",
      "Group #1 this area belongs to",
      "Group #2 this area belongs to",
      "Group #3 this area belongs to",
      "Group #4 this area belongs to",
      "Does this message area belong to all groups?",
      "Messages will be killed after specified number of days",
      "Messages will be killed when received for specified number of days",
      "Maximum number of messages allowed in this area",
      "Callers must read new messages here (function 82 mandatory)"
      };

   tsw_showfooter(txt[i], BAR_COLOR);
}

static void
fa_help(int i)
{
   char *txt[]=
   {
      "Name/description of this file area",
      "Directory where files are located",
      "Full path and filename of file listing for this area",
      "Flags needed to download from this area (<Enter>=Edit)",
      "Level needed to download from this area",
      "Use CD-ROM specific listing format?",
      "Include files from this area in TOPFILES.A??",
      "Free area?",
      "Group #1 this area belongs to",
      "Group #2 this area belongs to",
      "Group #3 this area belongs to",
      "Group #4 this area belongs to",
      "Does this area belong to all groups?",
      "Maximum number of downloaded files per day for this area (0=unlimited)",
      "Maximum number of downloaded Kbytes per day for this area (0=unlimited)",
      "The date format that is used in FILES.BBS for this area (if listed)"
   };

   tsw_showfooter(txt[i], BAR_COLOR);
}



KEY
MsgArea::edit()
{
   static char *msgkind[]     = { "Local" , "NetMail" , "EchoMail" , "Pvt EchoMail", "QWK", "Newsgroup", NULL};
   static char *msgtype[]     = { "Private/Public" , "Private Only" , "Public Only" , "To-All" , NULL };
   static char *msgaccess[]   = { "Real Names Only" , "Free Alias" , "Fixed Alias (or real name)" ,"Fixed Alias (enforced)",NULL};
   static char *msgbasetype[] = { "Hudson" , "Squish" , "Fido *.MSG", "JAM", NULL};

   Field frm[]=
      {
         { FRM_STRING  , 0 , 0,0 , 0         , 80 ,32 , 17,2  },
         { FRM_STRING  , 0 , 0,0 , FRM_UPPER , 80 ,32 , 17,3  },
         { FRM_CHOICE  , 0 , msgkind,0 , 0   , 12, 12,  17,4  },
         { FRM_CHOICE  , 0 , msgtype,0 , 0   , 14, 14,  17,5  },
         { FRM_CHOICE  , 0 , msgaccess,0 , 0 , 26, 26,  17,6  },
         { FRM_CHOICE  , 0 , msgbasetype,0,0 , 10, 10,  17,7  },
         { FRM_UNSIGNED, 0 , 0,0 , 0         , 5,  6,   17,9  },
         { FRM_FUNCTION, 0 , 0,flagonoff_select,0 , 26, 26,  38,9 },
         { FRM_UNSIGNED, 0 , 0,0 , 0         , 5,  6,   17,10 },
         { FRM_FUNCTION, 0 , 0,flagonoff_select,0 , 26, 26,  38,10 },
         { FRM_UNSIGNED, 0 , 0,0 , 0         , 5,  6,   17,11 },
         { FRM_FUNCTION, 0 , 0,flagonoff_select,0 , 26, 26,  38,11 },
         { FRM_STRING  , 0 , 0,0,0           , 61, 54,  17,13 },
         { FRM_FUNCTION, 0 , 0,aka_select ,0 , 20, 20,  17,14 },
         { FRM_STRING  , 0 , 0,0 , FRM_UPPER , 60, 25,  17,15 },
         { FRM_STRING  , 0 , 0,0 , FRM_UPPER , 12, 13,  17,16 },
         { FRM_INT     , 0 , 0,0 , 0         , 3,  4,   17,17 },
         { FRM_STRING  , 0 , 0,0 , 0         , 35 ,36 , 17,18 },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3,  4,   61,2  },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3,  4,   61,3  },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3,  4,   61,4  },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3,  4,   61,5  },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3,  3,   61,7  },
         { FRM_INT     , 0 , 0,0 , 0         , 3 , 4 ,  60,15 },
         { FRM_INT     , 0 , 0,0 , 0         , 3 , 4 ,  60,16 },
         { FRM_INT     , 0 , 0,0 , 0         , 4 , 5 ,  60,17 },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3,  3,   61,8  }    // PB-X: mandatory read
      };


   if(!name[0])
   {
      readLevel   = 1;
      writeLevel  = 1;
      sysopLevel  = 32000;
      msgKillDays = 30;
      rcvKillDays = 14;
      maxMsgs     = 500;
   }


   AccessFlags *readflags[2];
   AccessFlags *writeflags[2];
   AccessFlags *sysopflags[2];

   readflags[0] = &readFlags;
   readflags[1] = &readFlagsNot;
   writeflags[0] = &writeFlags;
   writeflags[1] = &writeFlagsNot;
   sysopflags[0] = &sysopFlags;
   sysopflags[1] = &sysopFlagsNot;

   frm[0].value  = name;
   frm[1].value  = path;
   frm[2].value  = &msgKind;
   frm[3].value  = &msgType;
   frm[4].value  = &flags;
   frm[5].value  = &msgBaseType;
   frm[6].value  = &readLevel;
   frm[7].value  = readflags;
   frm[8].value  = &writeLevel;
   frm[9].value  = writeflags;
   frm[10].value = &sysopLevel;
   frm[11].value = sysopflags;
   frm[12].value =  origin;
   frm[13].value = &aka;
   frm[14].value =  tag;
   frm[15].value =  qwkname;
   frm[16].value = &replyBoard;
   frm[17].value =  sysop;
   frm[18].value = &groups[0];
   frm[19].value = &groups[1];
   frm[20].value = &groups[2];
   frm[21].value = &groups[3];
   frm[22].value = &allGroups;
   frm[23].value = &msgKillDays;
   frm[24].value = &rcvKillDays;
   frm[25].value = &maxMsgs;
   pbbool mandatory = (extra[sizeof extra - 1] & 1) ? TRUE : FALSE;   // PB-X: last spare byte, bit 0
   frm[26].value = &mandatory;

   KEY form_keys[] = { KEY_PGUP , KEY_PGDN, 0 };

   FormWindow w( 2,
                 3,
                 77,
                 23,
                 0x1F,
                 SHADOW | BRACKETS,
                 CHISEL_BORDER,
                 0x19,
                 NULL,
                 0x10 );

   w.define( frm,
             27,
             0x1B,
             0x4E,
             form_keys,
             ma_help );

   w.open();
   w.title(form( "Message Area #%d", areaNum ), 0x1E );

   w.attrib( 0x1F );
   w << "\n          Name:                                   Group #1:\n"
          "          Path:                                   Group #2:\n"
          "  Message Kind:                                   Group #3:\n"
          "  Message Type:                                   Group #4:\n"
          "  Name Options:\n"
          "  Message Base:                                 All groups:\n"
          "                                            Mandatory read:\n"
          "    Read Level:          Read Flags:\n"
          "   Write Level:         Write Flags:\n"
          "   Sysop Level:         Sysop Flags:\n\n"
          "   Origin Line:\n"
          "       Use AKA:\n"
          "     Data name:                                 Kill after       days\n"
          " QWK Area Name:                            Kill rcvd after       days\n"
          "    Reply Area:                                        Max       msgs\n"
          "         Sysop:\n";

   w.direct( 3,20,0x1E," <PgUp> Previous Area ");
   w.direct(53,20,0x1E," <PgDn> Next Area ");

   tsw_cursoron();
   int retval = w.process();
   tsw_cursoroff();
   if(mandatory) extra[sizeof extra - 1] |= 1; else extra[sizeof extra - 1] &= uint8_t(~1);

   if(retval == ED_HOT)
      return w.scanHotKey;
   else
      return KEY_ESC;
}

KEY
FileArea::edit()
{
   char *dateFormats[] =
   {
      "MM/DD/YY", "YY/MM/DD", "DD/MM/YY",
      NULL
   };

   Field frm[]=
      {
         { FRM_STRING  , 0 , 0,0 , 0         , 79 , 45, 17,2  },
         { FRM_STRING  , 0 , 0,0 , FRM_UPPER , 79 , 45, 17,4  },
         { FRM_STRING  , 0 , 0,0 , FRM_UPPER , 79 , 45, 17,5  },
         { FRM_FUNCTION, 0 , 0,flagonoff_select ,0, 26 , 26, 17,7 },
         { FRM_UNSIGNED, 0 , 0,0 , 0         , 5  , 6 , 17,8  },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3  , 3 , 17,10 },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3  , 3 , 17,11 },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3  , 3 , 17,12 },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3  , 4 , 17,14 },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3  , 4 , 17,15 },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3  , 4 , 17,16 },
         { FRM_SHORT   , 0 , 0,0 , 0         , 3  , 4 , 17,17 },
         { FRM_YESNO   , 0 , 0,0 , 0         , 3  , 3 , 17,18 },
         { FRM_INT     , 0 , 0,0 , 0         , 5  , 6 , 54,10 },
         { FRM_INT     , 0 , 0,0 , 0         , 5  , 6 , 54,11 },
         { FRM_CHOICE  , 0 ,dateFormats,0,0  , 8  , 8 , 54,13 }
      };

   AccessFlags *fl[2];

   fl[0] = &flags;
   fl[1] = &flagsNot;

   int tops = (notops) ? 0 : 1;

   frm[0].value = name;
   frm[1].value = filepath;
   frm[2].value = listpath;
   frm[3].value = fl;
   frm[4].value = &level;
   frm[5].value = &cdrom;
   frm[6].value = &tops;
   frm[7].value = &free;
   frm[8].value = &groups[0];
   frm[9].value = &groups[1];
   frm[10].value = &groups[2];
   frm[11].value = &groups[3];
   frm[12].value = &allGroups;
   frm[13].value = &maxfiles;
   frm[14].value = &maxkb;
   frm[15].value = &dateFormat;

   KEY form_keys[] = { KEY_PGUP , KEY_PGDN, 0 };

   FormWindow w( 6,
                 3,
                 71,
                 23,
                 0x1F,
                 SHADOW | BRACKETS,
                 CHISEL_BORDER,
                 0x19,
                 NULL,
                 0x10 );

   w.define( frm,
             16,
             0x1B,
             0x4E,
             form_keys,
             fa_help );

   w.open();

   w.title( form( "File Area #%d", areaNum ), 0x1E );

   w.attrib(0x1F);

   w << "\n     Area name:\n\n"
          " File Location:\n"
          "  Listing file:\n\n"
          "  Access Flags:\n"
          "  Access Level:\n\n"
          "    Copy local:                           Max files:\n"
          "   In TOPFILES:                              Max Kb:\n"
          "     Free Area:\n"
          "                              FILES.BBS Date Format:\n"
          "      Group #1:\n"
          "      Group #2:\n"
          "      Group #3:\n"
          "      Group #4:\n"
          "    All Groups:";

   w.direct( 2,20,0x1E," <PgUp> Previous Area ");
   w.direct(44,20,0x1E," <PgDn> Next Area ");

   CursorState _cursor(TRUE);

   int retval = w.process();

   notops = (tops) ? 0 : 1;

   if(!listpath[0] && filepath[0])
   {
      strcpy(listpath , filepath);
      append_backspace(listpath);
      strcat(listpath , "FILES.BBS");
   }

   if(retval == ED_HOT)
      return w.scanHotKey;
   else
      return KEY_ESC;
}

static void
list_func(int i,int x,int y)
{
   g_row = g_plain ? i : -9;
   area->listFunc(i < (int)g_view.size() ? g_view[i] : area->numAreas(),x,y);
}

void
MsgArea::listFunc(int i,int x,int y)
{
   MsgArea ma;
   char *ptr;

   if(!ma.read(i+1))
      ptr = form("   <end> ³                  ³");
   else
   if(!ma.name[0])
      ptr = form("   %5d ³ תתתתתתתתתתתתתתתת ³ תתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתת",i+1);
   else
      ptr = form("   %5d ³ %-16.16s ³ %s",i+1,ma.tag,ma.name);

   if(strlen(ptr)>62) ptr[62]=0;

   tsw_maputs(x,y,0x7F,ptr);

   if(g_row == ma.selStart())
      tsw_maputs(x,y,0x7E,"Ú>");

   if(g_row == ma.selEnd())
      tsw_maputs(x,y,0x7E,"ְ>");

   if(g_row == ma.selEnd() && g_row == ma.selStart())
      tsw_maputs(x,y,0x7E,"ִ>");

   if(g_row > ma.selStart() && g_row < ma.selEnd())
      tsw_maputs(x,y,0x7F,"³");

   tsw_maputc(x+9,y,0x7F,'³');
   tsw_maputc(x+28,y,0x7F,'³');
}

void
FileArea::listFunc(int i,int x,int y)
{
   FileArea fa;
   char *ptr;

   if(!fa.read(i+1))
      ptr = form("   <end> ³                                  ³                                       ");
   else
   if(!fa.name[0])
      ptr = form("   %5d ³ תתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתת ³ תתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתתת",i+1);
   else
      ptr = form("   %5d ³ %-32.32s ³ %s",i+1,fa.name,fa.filepath);

   if(strlen(ptr)>75) ptr[75]=0;

   tsw_maputs(x,y,0x7F,ptr);

   if(g_row == fa.selStart())
      tsw_maputs(x,y,0x7E,"Ú>");

   if(g_row == fa.selEnd())
      tsw_maputs(x,y,0x7E,"ְ>");

   if(g_row == fa.selEnd() && g_row == fa.selStart())
      tsw_maputs(x,y,0x7E,"ִ>");

   if(g_row > fa.selStart() && g_row < fa.selEnd())
      tsw_maputs(x,y,0x7E,"³");

   tsw_maputc(x+9,y,0x7F,'³');
   tsw_maputc(x+44,y,0x7F,'³');
}

