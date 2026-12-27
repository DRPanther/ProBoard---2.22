#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include "pbx_platform.h"
#define Use_MsgBase
#define INCLUDE_REGIS

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <dos.h>
#include <stdlib.h>
#include "proboard.hpp"
#include "pbx_msgc.hpp"
#include "pbx_rlogin.hpp"
#include "pbx_browse.hpp"
void pbx_run_key(char *data);
static int pbx_run_menu_key(const char *menu, const std::string& key);
#include "pbx_codes.hpp"
#include "pbx_lang.hpp"
#include "pbx_settings.hpp"
#include "extprog.hpp"
#include "pbx_callerset.hpp"
#include "pbx_matrix.hpp"
#include "session.hpp"
#include "pbx_prompt.hpp"
#include "pbx_msgc.hpp"


/* PB-X: the answer to the last Yes/No question (function 79, like Mystic's
   -Y/-N); items can depend on it (PBX_ITEM_OK in extra[0]: 1 = only after a
   Yes, 2 = only after a No) */
bool pbx_menu_ok = false;
enum { PBX_ITEM_OK = 0 };

static void ask_yesno(char *data)
{
   const char *t = data ? data : "";
   int def = 1;
   while(*t == ' ' && t[1] == '/') t++;
   if(t[0] == '/' && (t[1] == 'N' || t[1] == 'n') && (t[2] == ' ' || !t[2])) { def = 0; t += 2; if(*t) t++; }
   else if(t[0] == '/' && (t[1] == 'Y' || t[1] == 'y') && (t[2] == ' ' || !t[2])) { t += 2; if(*t) t++; }
   pbx_trust_text(t);
   io << t;
   pbx_menu_ok = io.ask(def) ? true : false;
}


/* PB-X: function 80 - the ANSI editor (pbxdraw), for the sysop only.
   Data: a file name to open (optional).  PBX.INI [Draw] ArtDir (blank =
   the text files folder) and FontDir (TheDraw .TDF fonts). */
static void ansi_editor(char *data)
{
   if(stricmp(user.name, cfg.sysopname) && stricmp(user.alias, cfg.sysopname))
   {
      LOG(1, "ANSI editor: not the sysop");
      io << S_SYSOP_ONLY;
      return;
   }
   if(!ansi_mode || pbx_petscii)
   {
      io << S_DRAW_NO_ANSI;
      return;
   }
   PbxSettings st;
   st.load(syspath);
   std::string art = st.get("Draw", "ArtDir"), fonts = st.get("Draw", "FontDir");
   if(art.empty()) art = (char *)cfg.txtpath;
   char host[1024], prog[1024];
   pbx_host_path(syspath, host, sizeof host);
#ifdef _WIN32
   snprintf(prog, sizeof prog, "%spbxdraw.exe", host);
#else
   snprintf(prog, sizeof prog, "%spbxdraw", host);
#endif
   std::string cmd = std::string("\"") + prog + "\" -8 -r " + std::to_string(user.screenLength > 5 ? user.screenLength : 24);
   if(!art.empty())   { pbx_host_path(art.c_str(), host, sizeof host);   cmd += std::string(" -d \"") + host + "\""; }
   if(!fonts.empty()) { pbx_host_path(fonts.c_str(), host, sizeof host); cmd += std::string(" -t \"") + host + "\""; }
   std::string file = data ? data : "";
   while(!file.empty() && file[0] == ' ') file.erase(0, 1);
   while(!file.empty() && file.back() == ' ') file.pop_back();
   if(!file.empty()) cmd += " \"" + file + "\"";
#ifdef _WIN32
   cmd = "\"" + cmd + "\"";                 /* cmd.exe /C takes the outer quotes off */
#endif
   LOG(1, "ANSI editor %.120s", file.c_str());
   io.flush();
   if(pbx_run_program(cmd.c_str(), PBX_RUN_STDIO, NULL) < 0)
      io << S_DRAW_FAILED;
   io << "\x1b[0m\f";
}

/* PB-X: function 81 - run a JavaScript module (Synchronet-style API,
   pbx_js.cpp).  Data: script and arguments, e.g. "lord.js" or
   "C:\PB\JS\mods\game.js /nodeinfo". */
static void run_js_module(char *data)
{
   if(!data || !*data) return;
   LOG(2, "JavaScript %.120s", data);
   pbx_js_run(data);
}

struct MenuItem : public _MenuItem
   {
      bool checkAccess() const;
   };

bool
MenuItem::checkAccess() const
{
   if(extra[PBX_ITEM_OK] == 1 && !pbx_menu_ok) return FALSE;     // PB-X: only after a Yes
   if(extra[PBX_ITEM_OK] == 2 &&  pbx_menu_ok) return FALSE;     // PB-X: only after a No

   if(!check_access(access.minLevel , access.flags , access.flagsNot))
      return FALSE;

   if(access.maxLevel && user.level > access.maxLevel)
      return FALSE;

   int age = -1;

   if(user.birthDate.ok())
      age = Date(TODAY).age(user.birthDate);

   if(access.minAge || access.maxAge)
   {
      if(age < 0)
         return FALSE;

      if((access.minAge && age < access.minAge) || (access.maxAge && age > access.maxAge))
         return FALSE;
   }

   if(access.minTimeLeft && timer.left() < access.minTimeLeft)
      return FALSE;

   if(access.minTimeOnline && timer.online() < access.minTimeOnline)
      return FALSE;

   if(!access.timeFrame.enabled())
      return FALSE;

   if(access.sex)
   {
      if(!user.sex)
         return FALSE;

      if(user.sex == SEX_MALE)
      {
         if(access.sex == 2)
            return FALSE;
      }

      if(user.sex == SEX_FEMALE)
      {
         if(access.sex == 1)
            return FALSE;
      }
   }

   dword speed = io.baud;

   if(speed < 1)
      speed = 38400L;

   if(access.minSpeed && speed < access.minSpeed)
      return FALSE;

   if(access.maxSpeed && speed > access.maxSpeed)
      return FALSE;

   if(access.nodes[(node_number-1)/8] & (1 << ((node_number-1) & 7)))
      return FALSE;

   return TRUE;
}


typedef char *str;

#define MAX_MENUSTACK 100

static
 class menu_stack
  {
 public:
   str *menus;
   int sp;
   menu_stack()
     {
      menus = new str[MAX_MENUSTACK];
      for(int i=0;i<MAX_MENUSTACK;i++) menus[i] = new char[9];
      sp=0;
     }
  ~menu_stack()
     {
      for(int i=0;i<MAX_MENUSTACK;i++) delete [] menus[i];
      delete [] menus;
     }
   void clear()       { sp=0; }
   void push(char *m) { if(sp<MAX_MENUSTACK) strcpy(menus[sp++],m); }
   void pop(char *m)  { if(sp>0) strcpy(m,menus[--sp]); }
  } mstack;

void
logoff(char *data)
{
 if(data==NULL || data[0]!='/') io.cls();

 run_sdkfile("/I GOODBYE");
 showansascrip("GOODBYE");
 run_sdkfile("/I GOODBYE2");

 LOG("User logged off");

 if(io.baud) sleep(2);                      // time to read the goodbye screen

 exit_proboard();
}

static void
gotomenu(char *data)
{
 String param[4];
 char newmenu[20];

 int n=parse_data(data,param);

 for(int i=0;i<n;i++)
   {
    if(param[i][0]=='/')
      {
       switch(toupper(param[i][1]))
         {
          case 'M': {
                     MsgArea ma;

                     if(param[i][3]=='+')
                       {
                        for(int i=user.msgArea+1;i<=user.msgArea+MsgArea::highAreaNum();i++)
                          {
                           int area = ((i-1)%MsgArea::highAreaNum())+1;
                           if(!ma.read(area) || !check_access(ma.readLevel,ma.readFlags,ma.readFlagsNot)) continue;
                           user.msgArea = area;
                           break;
                          }
                        break;
                       }

                     if(param[i][3]=='-')
                       {
                        for(int i=user.msgArea+MsgArea::highAreaNum()-1;i>=user.msgArea;i--)
                          {
                           int area = ((i-1)%MsgArea::highAreaNum())+1;
                           if(!ma.read(area) || !check_access(ma.readLevel,ma.readFlags,ma.readFlagsNot)) continue;
                           user.msgArea = area;
                           break;
                          }
                        break;
                       }

                     user.msgArea =atoi(&(param[i][3]));
                     break;
                    }
          case 'F': {
                     FileArea fa;

                     if(param[i][3]=='+')
                       {
                        for(int i=user.fileArea+1;i<=user.fileArea+FileArea::highAreaNum();i++)
                          {
                           int area = ((i-1)%FileArea::highAreaNum())+1;
                           if(!fa.read(area) || !check_access(fa.level,fa.flags,fa.flagsNot)) continue;
                           user.fileArea = area;
                           break;
                          }
                        break;
                       }

                     if(param[i][3]=='-')
                       {
                        for(int i=user.fileArea+FileArea::highAreaNum()-1;i>=user.fileArea;i--)
                          {
                           int area = ((i-1)%FileArea::highAreaNum())+1;
                           if(!fa.read(area) || !check_access(fa.level,fa.flags,fa.flagsNot)) continue;
                           user.fileArea = area;
                           break;
                          }
                        break;
                       }

                     user.fileArea=atoi(&(param[i][3]));
                     break;
                    }
          case 'P': {
                     char s[20];

                     io << '\n' << S_ENTER_MENU_PASSWORD;
                     io.read(s,15,READMODE_PWD);
                     io << "\n\xFF";

                     if(!s[0]) return;

                     if(strcmpl(&(param[i][3]),s))
                       {
                        LOG(1,"Wrong password for menu <%s>",newmenu);
                        io << '\n' << S_ACCESS_DENIED << "\n\n" << S_PRESS_ENTER_TO_CONTINUE;
                        return;
                       }
                    }
                    break;
         }
      }
     else strcpy(newmenu,param[i]);
   }

 strcpy(curmenu,newmenu);

 menuchanged = TRUE;
}

static void
gosubmenu(char *data)
{
 mstack.push(curmenu);
 gotomenu(data);
 if(!menuchanged) mstack.pop(curmenu);
}

static void
prevmenu(char *)
{
 mstack.pop(curmenu);

 menuchanged = TRUE;
}

static void
gotomenu_clear(char *data)
{
 mstack.clear();
 gotomenu(data);
}

#define MAX_ITEMS 255

std::string item_key(const MenuItem *it);    // PB-X: below
bool is_timer(const MenuItem *it);

struct menu_item
  {
   union {
          char type;
          char highlight;
         };
   unsigned level;
   AccessFlags flags;
   char string[76];
   char key;
   char data[81];
   byte color;
   byte attr;
  };

const byte MNU_RIP_SHOW_REMOTE = 1;
const byte MNU_RIP_HIDE_LOCAL  = 2;
const byte MNU_RIP_NO_RESET    = 4;

// PB-X: a menu file, from the caller's language or the one it falls back to
static String
menu_path(const char *name)
{
   std::string dir = cfg.mnupath;
   if(!dir.empty() && dir.back() != '\\') dir += '\\';
   return String(pbx_menu_file(dir.c_str(), name).c_str());
}

// PB-X: is there a menu with this name (the matrix login)
bool
pbx_menu_exists(const char *name)
{
   File f;
   return f.open(menu_path(name)) ? true : false;
}

static void nofunction(char *) {}

void (*menufunctions[])(char *) =
    {
     (void (*)(char *)) nofunction,       // function  0 -> niets!! raar maar waar
     (void (*)(char *)) gotomenu,         // function  1 -> goto menu
     (void (*)(char *)) gosubmenu,        // function  2 -> gosub menu
     (void (*)(char *)) prevmenu,         // function  3 -> previous menu
     (void (*)(char *)) gotomenu_clear,   // function  4 -> clear stack and goto menu
     showansasc,       // function  5 -> show ans/asc file
     (void (*)(char *)) change_state,     // function  6 -> change state (!!)
     (void (*)(char *)) shell,            // function  7 -> shell
     (void (*)(char *)) version_info,     // function  8 -> version information
     (void (*)(char *)) logoff,           // function  9 -> logoff
     (void (*)(char *)) usage_graph,      // function 10 -> system usage graph by hour
     (void (*)(char *)) pagesysop,        // function 11 -> Chat request
     (void (*)(char *)) questionnaire,    // function 12 -> questionnaire
     (void (*)(char *)) user_list,        // function 13 -> user list
     (void (*)(char *)) time_stat,        // function 14 -> time info
     (void (*)(char *)) view_ans_wait,    // function 15 -> View ans/asc and wait
     (void (*)(char *)) city_change,      // function 16 -> change city
     (void (*)(char *)) password_change,  // function 17 -> change password
     (void (*)(char *)) lines_change,     // function 18 -> change screen size
     (void (*)(char *)) cls_toggle,       // function 19 -> toggle clearscreen
     (void (*)(char *)) pause_toggle,     // function 20 -> toggle more prompt
     (void (*)(char *)) ansi_toggle,      // function 21 -> toggle ANSI graphics
     (void (*)(char *)) mailcheck,        // function 22 -> check for mail
     (void (*)(char *)) readmsg,          // function 23 -> read messages
     (void (*)(char *)) scan_msg,         // function 24 -> scan messages
     (void (*)(char *)) qscan_msg,        // function 25 -> qscan messages
     (void (*)(char *)) days_graph,       // function 26 -> usage graph by day
     (void (*)(char *)) writemsg,         // function 27 -> write a message
     (void (*)(char *)) combined_select,  // function 28 -> combined boards select
     (void (*)(char *)) weeks_graph,      // function 29 -> usage graph per week
     (void (*)(char *)) raw_dir,          // function 30 -> show directory
     (void (*)(char *)) list_files,       // function 31 -> list files
     (void (*)(char *)) download,         // function 32 -> download a file
     (void (*)(char *)) upload,           // function 33 -> upload a file
     (void (*)(char *)) list_archive,     // function 34 -> view archive
     (void (*)(char *)) keyword_search,   // function 35 -> keyword search
     (void (*)(char *)) filename_search,  // function 36 -> filename search
     (void (*)(char *)) new_files,        // function 37 -> show new files
     (void (*)(char *)) view_file,        // function 38 -> view a file
     (void (*)(char *)) view_named_file,  // function 39 -> display named file
     (void (*)(char *)) nofunction,       // function 40 -> display ans/asc w/hotkeys
     (void (*)(char *)) fsed_toggle,      // function 41 -> toggle fs-editor
     (void (*)(char *)) hotkey_toggle,    // function 42 -> toggle hotkeys
     (void (*)(char *)) clearmarked,      // function 43 -> clear marked messages
     (void (*)(char *)) combined_clear,   // function 44 -> reset combined boards
     (void (*)(char *)) view_file_wait,   // function 45 -> display textfile and wait
     (void (*)(char *)) change_access,    // function 46 -> Change Access (flags/level)
     (void (*)(char *)) logentry,         // function 47 -> make a log entry
     (void (*)(char *)) tops,             // function 48 -> Tops
     (void (*)(char *)) set_msgarea,      // function 49 -> Set msg-area
     (void (*)(char *)) show_users_online,// function 50 -> show users online
     (void (*)(char *)) lastcallers,      // function 51 -> list last callers
     (void (*)(char *)) usereditor,       // function 52 -> toggle no-disturb
     (void (*)(char *)) multichat,        // function 53 -> multi-line chat
     (void (*)(char *)) set_filearea,     // function 54 -> Set File Area
     (void (*)(char *)) nofunction,       // function 55 -> was View GIF type
     (void (*)(char *)) ibm_toggle,       // function 56 -> Toggle IBM chars
     (void (*)(char *)) phone_change,     // function 57 -> Change phone #
     (void (*)(char *)) dataphone_change, // function 58 -> Change data phone #
     (void (*)(char *)) handle_change,    // function 59 -> Change handle
     (void (*)(char *)) run_sdkfile,      // function 60 -> Load a ProBoard SDK File
     (void (*)(char *)) bulletin,         // function 61 -> Show bulletin
     (void (*)(char *)) toggle_avatar,    // function 62 -> Toggle AVT/0
     (void (*)(char *)) toggle_avtplus,   // function 63 -> Toggle AVT/0+
     (void (*)(char *)) show_graph,       // function 64 -> Show general usage graph
     (void (*)(char *)) showansascrip,    // function 65 -> Show ANS/ASC/RIP w/hotkeys
     (void (*)(char *)) ripfont_change,   // function 66 -> Change RIP font
     (void (*)(char *)) rip_toggle,       // function 67 -> Toggle RIP graphics
     (void (*)(char *)) edit_taglist,     // function 68 -> Edit file tags
     (void (*)(char *)) select_language,  // function 69 -> Select a language
     (void (*)(char *)) change_dateformat,// function 70 -> Change date format
     (void (*)(char *)) change_address,   // function 71 -> Change address
     (void (*)(char *)) change_faxphone,  // function 72 -> Change fax phone
     (void (*)(char *)) change_country,   // function 73 -> Change country
     (void (*)(char *)) change_default_protocol, // function 74 -> Change default protocol
     (void (*)(char *)) select_msggroup,  // function 75 -> Select message area group
     (void (*)(char *)) select_filegroup, // function 76 -> Select file area group
     (void (*)(char *)) telnet_out,       // function 77 -> PB-X: telnet to another system
     (void (*)(char *)) rlogin_out,       // function 78 -> PB-X: rlogin to another system
     (void (*)(char *)) ask_yesno,        // function 79 -> PB-X: Yes/No question (sets OK)
     (void (*)(char *)) ansi_editor,      // function 80 -> PB-X: ANSI editor (sysop only)
     (void (*)(char *)) run_js_module,    // function 81 -> PB-X: run a JavaScript module
     (void (*)(char *)) pbx_msgcenter,    // function 82 -> PB-X: Message center (Mystic style)
     (void (*)(char *)) pbx_node_message, // function 83 -> PB-X: node message (Mystic NS)
     (void (*)(char *)) pbx_validate_email,// function 84 -> PB-X: e-mail validation (Mystic -V)
     (void (*)(char *)) pbx_2fa_menu,     // function 85 -> PB-X: two-factor login set up / off
     (void (*)(char *)) pbx_bbslink,      // function 86 -> PB-X: BBSLink door
     (void (*)(char *)) pbx_doorparty,    // function 87 -> PB-X: DoorParty
     (void (*)(char *)) pbx_gallery,      // function 88 -> PB-X: art gallery (Mystic GA)
     (void (*)(char *)) pbx_bbslist,      // function 89 -> PB-X: BBS list (Mystic BA / BS / BL)
     (void (*)(char *)) pbx_textfiles,    // function 90 -> PB-X: text files library (gfiles)
     (void (*)(char *)) pbx_run_key,      // function 91 -> PB-X: run a key of another menu (door lists)
     (void (*)(char *)) pbx_mrc,          // function 92 -> PB-X: Multi Relay Chat
     (void (*)(char *)) pbx_msp,          // function 93 -> PB-X: message to someone on another BBS
     (void (*)(char *)) pbx_caller_setting, // function 94 -> PB-X: a caller's setting on / off (Mystic GE)
     (void (*)(char *)) pbx_matrix_apply, // function 95 -> PB-X: matrix login: apply (Mystic XA)
     (void (*)(char *)) pbx_matrix_check, // function 96 -> PB-X: matrix login: password check (Mystic XC)
     (void (*)(char *)) pbx_matrix_enter, // function 97 -> PB-X: matrix login: log in (Mystic XL)
     (void (*)(char *)) pbx_qwk_mail,     // function 98 -> PB-X: QWK / QWKE mail packets
     (void (*)(char *)) pbx_rss,          // function 99 -> PB-X: news reader (RSS)
     (void (*)(char *)) pbx_ai,           // function 100 -> PB-X: AI chat
     (void (*)(char *)) pbx_approve       // function 101 -> PB-X: approve uploads
    };

// PB-X: the table size, for callers outside menus (PEX MenuFunction)
int num_menufunctions = int(sizeof menufunctions / sizeof menufunctions[0]);


// PB-X: usage tracking - one line per menu choice in <DATA>\USAGE.LOG
//       (tab separated: date, time, node, user, menu, function, data).
//       tools/pbxusage.py makes a report from it.
static void
pbx_usage_log(const char *menu, int function, const char *data)
{
   if(function <= 0) return;
   char path[1100];
   const char *dd = pbx_data_dir();
   if(dd) snprintf(path, sizeof path, "%sUSAGE.LOG", dd);
   else
   {
      char host[1024];
      pbx_host_path(FileName(syspath, "USAGE.LOG"), host, sizeof host);
      snprintf(path, sizeof path, "%s", host);
   }
   FILE *f = fopen(path, "at");
   if(!f) return;
   Date d(TODAY);
   Time t(NOW);
   std::string dat = data ? data : "";
   for(char& c : dat) if(c == '\t' || c == '\r' || c == '\n') c = ' ';
   fprintf(f, "%04d-%02d-%02d\t%02d:%02d:%02d\t%d\t%s\t%s\t%d\t%s\n",
           d.year(), d.month(), d.day(), t.hour(), t.minute(), t.seconds(),
           node_number, (char *)user.name, menu, function, dat.c_str());
   fclose(f);
}

// PB-X: a menu item's data for the logs, without the passwords in it (/pass=.. of the door
//       servers, /P=.. of goto menu)
static std::string
without_passwords(const char *d)
{
   std::string s = d ? d : "";
   for(size_t i = 0; i + 2 < s.size(); i++)
   {
      if(s[i] != '/' && s[i] != '-') continue;
      size_t n = !strnicmp(s.c_str() + i + 1, "pass=", 5) ? 6 : !strnicmp(s.c_str() + i + 1, "password=", 9) ? 10 : !strnicmp(s.c_str() + i + 1, "p=", 2) ? 3 : 0;
      if(!n) continue;
      size_t b = i + n, e = b;
      if(e < s.size() && s[e] == '"') { e = s.find('"', e + 1); e = e == std::string::npos ? s.size() : e + 1; }
      else e = std::min(s.find(' ', b), s.size());
      s.replace(b, e - b, "***");
   }
   return s;
}

/* PB-X: does this item need 80 columns?  cols=40 / cols=80 in the .MNU, else
   by its function: doors and calls to other systems do, unless nothing of
   them is seen (*=) */
static bool
needs_80(MenuItem *item)
{
   byte c = item->extra[PBX_ITEM_COLS];
   if(c) return c >= 80;
   switch(item->function)
   {
      case 7:  return !strstr(item->data, "*=");
      case 77: case 78: case 81: case 86: case 87: return true;
   }
   return false;
}

static void _near
execute_function(MenuItem *item)
{
   rip_reset();

   if(   item->function>4
      && item->function != 23
      && item->function != 32
      && item->function != 33
      && !(item->attr & MNU_RIP_NO_RESET))
   {
      rip_textmode();
   }

   if(pbx_petscii && pbx_mc_cols() < 80 && needs_80(item))   // PB-X: a 40 column Commodore
   {
      if((byte)item->hotKey < ' ') return;    // an automatic item: nothing to tell
      LOG(1, "Menu <%s>: the caller has 40 columns, this needs 80", (char *)curmenu);
      PbxSettings st;
      st.load(syspath);
      io << "\n\f";
      pbx_say((char *)S_NEEDS_80_COLUMNS, { st.get("PETSCII", "Port80", "6401") });
      io << '\n' << S_PRESS_ENTER_TO_CONTINUE;
      return;
   }

   if(item->attr & MENU_PASSWORD)
   {
      char s[20];

      io << '\n' << S_ENTER_SELECTION_PASSWORD;
      io.read(s,15,READMODE_PWD);
      io << "\n\xFF";

      if(!s[0]) return;

      if(stricmp(item->password,s))
      {
         LOG(1,"Wrong password in menu <%s>",(char *)curmenu);
         io << '\n' << S_ACCESS_DENIED << "\n\n" << S_PRESS_ENTER_TO_CONTINUE;
         return;
      }
   }

   pbx_vars_for_shell = item->function == 7;      // PB-X: a command line: names can't add to it
   String data = replace_stringvars(item->data);
   pbx_vars_for_shell = false;
   if(pbx_debug_on())
   {
      char k[8];
      if((byte)item->hotKey >= ' ') sprintf(k, "%c", item->hotKey); else sprintf(k, "#%d", int((byte)item->hotKey));
      pbx_debug("menu %s key %s func %d data \"%s\" (user \"%s\" level %u)", (char *)curmenu, k,
                int(item->function), without_passwords(data).c_str(), user.name, unsigned(user.level));
   }
   if((byte)item->hotKey >= ' ')                  // not the menu's automatic items
      pbx_usage_log(curmenu, item->function, without_passwords(data).c_str());
   if(item->function >= num_menufunctions)        // PB-X: a function this version doesn't have
   {
      LOG(1,"Menu <%s>: unknown function %d",(char *)curmenu,int(item->function));
      return;
   }
   (*menufunctions[item->function])(data);
   timer.clearinactivity();                       // PB-X: back from another system, a door ...: the caller wasn't idle
}


/* PB-X: an rlogin caller with xtrn=<MENU>_<KEY> (pbx_rlogin.cpp): every item
   with that key in that menu, one after another, as if the key was pressed
   there (most door keys have a "DOES ..." status item before the door).
   0 = no such key, 1 = no access, 2 = ran (the call ends now), 3 = the key
   opened another menu (LORD's "play / instructions" menu): menu_processor
   goes on there, and the call ends when the caller leaves it. */
static std::string rl_origin;                /* that menu, while a door's own menu is open */
static int list_run = 0;                     /* inside function 91: leaving that menu returns to the list */

int
pbx_run_menu_key(const char *menu, int key)
{
   return pbx_run_menu_key(menu, std::string(1, char(toupper(key))));
}

static int
pbx_run_menu_key(const char *menu, const std::string& key)
{
   File f;
   if(!f.open(menu_path(menu))) return 0;
   _MenuFile mf;
   if(f.read(&mf, sizeof mf) != sizeof mf) return 0;
   std::vector<MenuItem> todo;
   MenuItem it;
   while(f.read(&it, sizeof it) == sizeof it)
      if(it.function && !is_timer(&it) && item_key(&it) == key) todo.push_back(it);
   f.close();
   if(todo.empty()) return 0;

   strncpy(curmenu, menu, 8);
   curmenu[8] = 0;
   for(char *p = curmenu; *p; p++) *p = char(toupper((unsigned char)*p));
   std::string origin = curmenu;
   mstack.clear();
   menuchanged = FALSE;
   bool ran = false;
   for(MenuItem& m : todo)
   {
      if(!m.checkAccess()) continue;
      ran = true;
      execute_function(&m);
      if(menuchanged)
      {
         if(!strcmpl(curmenu, origin.c_str())) return 2;
         rl_origin = origin;
         return 3;
      }
   }
   return ran ? 2 : 1;
}

/* PB-X: menu function 91, data "<menu> <key>": what that key does in that
   menu (all its items, with the caller's access), then back here.  For door
   lists (DOORLIST.PEX) that start doors by their place in the door menus.
   #n = a key by its code (#91 = [).  A door with a menu of its own: that
   menu runs until the caller leaves it. */
void
pbx_run_key(char *data)
{
   std::string d = data ? data : "";
   size_t a = d.find_first_not_of(' '), b = d.find(' ', a == std::string::npos ? 0 : a);
   if(a == std::string::npos || b == std::string::npos || b - a > 8) { LOG(1, "Function 91: \"%.60s\" is not <menu> <key>", d.c_str()); return; }
   std::string menu = d.substr(a, b - a), key = d.substr(d.find_first_not_of(' ', b) == std::string::npos ? b : d.find_first_not_of(' ', b));
   while(!key.empty() && key.back() == ' ') key.pop_back();
   if(key.size() > 1 && key[0] == '#' && isdigit((unsigned char)key[1])) key = std::string(1, char(atoi(key.c_str() + 1)));
   for(char& c : key) c = char(toupper((unsigned char)c));
   if(list_run >= 4) return;

   std::string saved = curmenu;
   std::vector<std::string> stack;
   for(int i = 0; i < mstack.sp; i++) stack.push_back(mstack.menus[i]);
   std::string origin = rl_origin;
   list_run++;
   int r = pbx_run_menu_key(menu.c_str(), key);
   if(r == 3) menu_processor();                       /* returns when the caller leaves that menu */
   list_run--;
   rl_origin = origin;
   strcpy(curmenu, saved.c_str());
   mstack.clear();
   for(std::string& m : stack) mstack.push((char *)m.c_str());
   menuchanged = FALSE;
   updatemenu = TRUE;
   if(r == 0) LOG(1, "Function 91: no key %.8s in menu %.8s", key.c_str(), menu.c_str());
   if(r < 2) io << S_ITEM_NOT_AVAILABLE;
}

/* PB-X: keys longer than one character (/SYSOP) and Mystic's TIMER item
   (pb_lib.hpp PBX_ITEM_KEY / PBX_ITEM_TIMER).  A menu's [Menu] Keys says
   how they are typed: Hotkeys (a key acts at once, unless it starts a
   longer key: then the rest is typed, as Mystic's mixed mode), Typed (key
   + Enter) or Fixed n (acts after n keys, or Enter). */
std::string
item_key(const MenuItem *it)
{
   char k[9];
   pbx_item_key(*it, k);
   return k;
}

bool
is_timer(const MenuItem *it)
{
   return it->function && item_key(it) == "TIMER";
}

/* type the rest of a key that starts with `first`; "" = cancelled.
   echoed = the typed characters are on the screen */
static std::string
menu_collect(char first, int mode, int fixedLen, MenuItem **items, int numitems, bool& echoed)
{
   echoed = false;
   std::string buf(1, char(toupper((unsigned char)first)));
   auto longer = [&](const std::string& b) {
      for(int i = 0; i < numitems; i++)
      {
         if(!items[i]->function || is_timer(items[i]) || !items[i]->checkAccess()) continue;
         std::string k = item_key(items[i]);
         if(k.size() > b.size() && k.compare(0, b.size(), b) == 0) return true;
      }
      return false;
   };
   if(mode == PBX_MKEYS_HOT && !longer(buf)) return buf;
   if(mode == PBX_MKEYS_FIXED && fixedLen <= 1) return buf;
   /* keys stacked with ';' come from the command stack, not the keyboard */
   if(comstack.pollnext())
   {
      while(buf.size() < 8 && comstack.pollnext() && comstack.pollnext() > ' ')
      {
         if(mode == PBX_MKEYS_HOT && !longer(buf)) break;
         if(mode == PBX_MKEYS_FIXED && int(buf.size()) >= fixedLen) break;
         buf += char(toupper((unsigned char)comstack.getnext()));
      }
      return buf;
   }
   io << buf.c_str();
   echoed = true;
   for(;;)
   {
      if(mode == PBX_MKEYS_FIXED && int(buf.size()) >= fixedLen) break;
      if(mode == PBX_MKEYS_HOT && !longer(buf)) break;
      int c = toupper(io.wait());
      if(c == '\r') break;
      if(c == 8 || c == 127)
      {
         buf.pop_back();
         io << "\b \b";
         if(buf.empty()) { echoed = false; return ""; }
         continue;
      }
      if(c == 27)
      {
         for(size_t i = 0; i < buf.size(); i++) io << "\b \b";
         echoed = false;
         return "";
      }
      if(c < ' ' || buf.size() >= 8) continue;
      buf += char(c);
      io << char(c);
   }
   return buf;
}

/* wait for a key for up to ms (-1 = none came) */
static int
menu_key_within(long ms)
{
   if(comstack.pollnext()) return comstack.getnext();
   if(int c = (unsigned char)io.inputbuffer.getnext()) return c;
   dword start = clockticks();
   for(;;)
   {
      io.flush();
      byte k = io.readkey();
      if(k) return k;
      if(long(clockdiff(start)) * 1000L / 18L >= ms) return -1;
      timer.checkinactivity();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
   }
}

static char * near
colorstring(char col)
{
 char cols[] = { 0,4,2,6,1,5,3,7 };
 String s;
 static char str[30];

 str[0]=0;

 char fg=col&7;
 char bg=(col&0x70)>>4;
 char bright=!(col&8);

 if(avatar)
   {
    fg = cols[fg];
    bg = cols[bg];
    s << char(22) << char(1) << char(fg|(bg<<4)|(bright?8:0));
    strcpy(str,s);

    return str;
   }

 if(!ansi_mode) return str;

 s="[";
 if(bright) s << "1;";
       else s << "0;";

 s << form("3%d;4%dm",fg,bg);

 strcpy(str,s);

 return str;
}

static String near
translate_menutext(char *s,byte color,byte highlight,bool prompt)
{
 String str;
 bool high = FALSE;

 if(*s == ';')  return "";
 if(*s == '\0') return "\n";

 pbx_trust_text(s);                  // PB-X: the menu's own program codes

 str << colorstring(color);

 for(;*s;s++)
   {
    char c = *s;

    switch(c)
      {
       case '^': high = !high;
                 if(high)
                  str << colorstring(highlight);
                 else
                  str << colorstring(color);
                 break;
       case '~': str << "@<TMLEFT>@";
                 break;
       case '`': str << "@<CURMSGAREA>@";
                 break;
       case '@': if(*(s+1)=='<' || (*(s-1))=='>')
                     str << '@';
                 else
                     str << "@<CURFILEAREA>@";
                 break;
       case '\\': c = *(s+1);
                  if(c>='1' && c<='7')
                    {
                     str << char(c - '0');
                     s++;
                     continue;
                    }
                  if(c=='0')
                    {
                     str << colorstring(color);
                     s++;
                     continue;
                    }
                 c = '\\';
       default : str << c;
       }
    }

 if(!prompt)
   {
    if(str[str.len()-1] == ';') str[str.len()-1] = '\0';
                           else str << '\n';
   }

 return replace_stringvars(str);
}


static bool
menu_show_at_all(MenuItem *item , _MenuFile *prompt)
{
   return
          (    (item->attr & MNU_RIP_SHOW_REMOTE)
           || !(item->attr & MNU_RIP_HIDE_LOCAL)
           || !rip_mode
           || !prompt->attr
          );
}

static bool
menu_show_local(MenuItem *item , _MenuFile *prompt)
{
   return
          (
               !(item->attr & MNU_RIP_HIDE_LOCAL)
            || !rip_mode
            || !prompt->attr
           );
}

static bool
menu_show_remote(MenuItem *item , _MenuFile *prompt)
{
   return (
               (item->attr & MNU_RIP_SHOW_REMOTE)
            || !rip_mode
            || !prompt->attr
          );
}


void
menu_processor()
{
 int i,j;
 char hotkeys[MAX_ITEMS];
 File f;
 _MenuFile *menufile = NULL;
 MenuItem **items  = NULL;
 int numallocated  = 0;
 int numitems      = 0;
 int glob_numitems = 0;

 menufile = new _MenuFile;
 PbxMenuPrompts sized;                       // PB-X: Prompt.C40 / Prompt.C132

 if(rl_origin.empty())                       // PB-X: else the menu a door code opened
    strcpy(curmenu,pbx_matrix_on ? pbx_matrix_menu().c_str() : pbx_rlogin_start_menu());  // PB-X: [RLogin] Menu for rlogin callers

 for(;;)
   {
    if(!rl_origin.empty() && (!strcmpl(curmenu, rl_origin.c_str()) || !strcmpl(curmenu, "TOP") || !strcmpl(curmenu, "MAIN")))
    {                                        // PB-X: left the door's menu: back to the caller's own BBS
       if(list_run)                          // PB-X: back to the list (function 91)
       {
          if(items) { for(i=0;i<numallocated;i++) delete items[i]; delete [] items; }
          delete menufile;
          return;
       }
       LOG(1, "rlogin: door finished - call ended");
       exit_proboard();
    }
    if(pbx_matrix_on && pbx_matrix_done)      // PB-X: matrix login: on to the name and password
    {
       if(items) { for(i=0;i<numallocated;i++) delete items[i]; delete [] items; }
       delete menufile;
       mstack.clear();
       return;
    }
    LOG(3,"Menu: %s",curmenu);
    {                                        // PB-X: TAP+ stopall on a menu change
       static char lastmenu[80] = "";
       if(lastmenu[0] && strcmpl(lastmenu, curmenu)) pbx_tapplus_event(PBX_TAP_MENU);
       strncpy(lastmenu, curmenu, sizeof lastmenu - 1);
    }
    menuchanged = FALSE;
    updatemenu  = FALSE;

    glob_numitems = 0;                       // PB-X: none if there is no GLOBAL.PBM
    if(!pbx_matrix_on && f.open(menu_path("GLOBAL")))   // PB-X: no global keys before the login
    {
       glob_numitems = int((f.len() - sizeof(_MenuFile)) / sizeof(MenuItem));
       f.close();
    }

    if(!f.open(menu_path(curmenu)))
      {
       if(!strcmpl(curmenu,"TOP")) fatalerror("NO TOP MENU");
       mstack.clear();
       LOG("ERROR: Menu %s not found!",curmenu);
       strcpy(curmenu,pbx_matrix_on ? pbx_matrix_menu().c_str() : "TOP");
       if(pbx_matrix_on && !pbx_menu_exists(curmenu)) pbx_matrix_done = true;
       continue;
     }

   if(items    != NULL)
   {
      for(i=0;i<numallocated;i++)
         delete items[i];

      delete [] items;
   }

   numitems=int((f.len() - sizeof(_MenuFile)) / sizeof(MenuItem));

   items = new MenuItem *[numitems + glob_numitems];
   for(i=0;i<numitems+glob_numitems;i++)
      items[i] = new MenuItem;

   numallocated = i;

   f.read(menufile,sizeof(_MenuFile));
   for(i=0;i<numitems;i++)
      f.read(items[i],sizeof(MenuItem));
   {                                         // PB-X: the prompts per width, after the items
      char tail[sizeof(PbxMenuPrompts)];
      int got = f.read(tail, sizeof tail);
      sized.load(tail, got > 0 ? size_t(got) : 0);
   }
   f.close();

   if(glob_numitems && f.open(menu_path("GLOBAL")))
   {
      f.seek(sizeof(_MenuFile));
      for(i=numitems;i<numitems+glob_numitems;i++)
         f.read(items[i],sizeof(MenuItem));
      f.close();

      numitems += glob_numitems;
   }

   /* PB-X: the first key of every key (keys can be up to 8 characters) */
   hotkeys[0] = 0;                           // (was left from the last menu: a menu loaded again had no keys)
   for(i=0,j=0;i<numitems;i++)
      if(items[i]->checkAccess())
         if(items[i]->hotKey>13 && items[i]->function && !is_timer(items[i])
            && !strchr(hotkeys, toupper(items[i]->hotKey)) && j < MAX_ITEMS - 3)
         {
            hotkeys[j++] = toupper(items[i]->hotKey);
            hotkeys[j] = 0;
         }

   hotkeys[j++]='\r';
   hotkeys[j++]=';';
   hotkeys[j]=0;

   const int keymode  = menufile->extra[0] <= PBX_MKEYS_FIXED ? menufile->extra[0] : PBX_MKEYS_HOT;
   const int fixedlen = menufile->extra[1] ? menufile->extra[1] : 1;
   bool timer_done = false;                  // PB-X: TIMER type "once": once per visit

   /* PB-X: run every item with this key (several with one key run one
      after another, as before); each = echo the key first unless typed */
   auto run_key = [&](const std::string& cmd, bool echoed, bool echoEach) {
      bool any = false;
      for(int x=0;x<numitems;x++)
         if(items[x]->function && !is_timer(items[x]) && items[x]->checkAccess()
            && (cmd.size() == 1 && (byte)cmd[0] <= 13 ? items[x]->hotKey == (byte)cmd[0] : item_key(items[x]) == cmd))
         {
            if(echoEach && !stack_mode) { if(!echoed) io << cmd.c_str(); io << "\n\xFF"; }
            else if(!any && echoed) io << "\n\xFF";
            any = true;
            execute_function(items[x]);
            if(menuchanged) break;
         }
      return any;
   };

  for(;;)
    {
    char k;

   again:

    if(updatemenu) break;

    rip_reset();

    k=toupper(comstack.pollnext());
    if(strchr(hotkeys,k) && k!=13 && k)
       {
        k=toupper(comstack.getnext());
        bool echoed;
        std::string cmd = menu_collect(k, keymode, fixedlen, items, numitems, echoed);
        if(!cmd.empty()) run_key(cmd, echoed, true);
        if(menuchanged) break;

        io << "\n\xFF";
        continue;
       }

    if(!pbx_matrix_on) pbx_mail_notify();    // PB-X: "You've got mail" (pbx_mailbox.cpp)
    if(!pbx_matrix_on) pbx_node_message_check();                // PB-X: node messages (pbx_nodemsg.cpp)
    io.disablestop();
    {
       /* PB-X: a menu with a picture (function 40) always starts on a clear
          screen, as on Mystic, whatever the caller's "screen clearing"
          setting; other menus clear only when that setting is on */
       bool picture = false;
       for(i=0;i<numitems && !picture;i++)
          if(items[i]->function==40 && items[i]->checkAccess() && menu_show_at_all(items[i],menufile)) picture = true;
       auto savedFlags = user.uFlags;
       if(picture) user.uFlags |= UFLAG_CLEAR;
       io << "\n\f\xFF";
       user.uFlags = savedFlags;
    }

    if(menufile->attr)
      show_rip(menufile->RIPname,FALSE);

    for(i=0;i<numitems;i++)
      {
      if(!items[i]->checkAccess())
         continue;

      if(is_timer(items[i]) && !items[i]->text[0])   // PB-X: a TIMER item shows nothing
         continue;

      if(items[i]->function==40)
          {
           if(menu_show_at_all(items[i],menufile))
              {
               if(!menu_show_local(items[i],menufile))  io.show_local  = FALSE;
               if(!menu_show_remote(items[i],menufile)) io.show_remote = FALSE;

               k=showansasc(replace_stringvars(items[i]->data),hotkeys);

               io.show_local  = TRUE;
               io.show_remote = TRUE;

               if(k>2)
                   {
                   io << " \7";
                   bool echoed;
                   std::string cmd = menu_collect(k, keymode, fixedlen, items, numitems, echoed);
                   if(!echoed) io << cmd.c_str();
                   io << "\n\xFF";
                   if(!cmd.empty()) run_key(cmd, true, false);

                   if(menuchanged) break;
                   goto again;
                   }
              }
          }
        else if(items[i]->hotKey==1)
               {
                if(items[i]->function == 5 || items[i]->function == 38)
                {
                   if(menu_show_at_all(items[i],menufile))
                   {
                     if(!menu_show_local(items[i],menufile))  io.show_local  = FALSE;
                     if(!menu_show_remote(items[i],menufile)) io.show_remote = FALSE;

                     execute_function(items[i]);

                     io.show_local  = TRUE;
                     io.show_remote = TRUE;
                   }
                }
                else
                {
                  execute_function(items[i]);
                }
               if(menuchanged) break;
               }

      k=0;

      if(menu_show_at_all(items[i],menufile))
      {
         if(!menu_show_local(items[i],menufile))  io.show_local  = FALSE;
         if(!menu_show_remote(items[i],menufile)) io.show_remote = FALSE;

         k = io.send(translate_menutext(items[i]->text,
                                        items[i]->color,
                                        menufile->highlight,
                                        FALSE),
                    hotkeys);

         io.show_local  = TRUE;
         io.show_remote = TRUE;
      }

      if(k==1) break;

      if(k>1)
        {
        io << " \7";
        bool echoed;
        std::string cmd = menu_collect(k, keymode, fixedlen, items, numitems, echoed);
        if(!echoed) io << cmd.c_str();
        io << "\n\xFF";
        if(!cmd.empty()) run_key(cmd, true, false);

        if(menuchanged) break;

        goto again;
        }
      }

    if(menuchanged) break;

    io << '\n' << translate_menutext(const_cast<char *>(sized.pick(menufile->prompt,   // hidden constructor
                                         pbx_session_console ? pbx_session_console->termCols() : 80)),
                                     menufile->color,
                                     menufile->highlight,
                                     TRUE);

    /* PB-X: Mystic's TIMER item: nothing typed for its seconds = it runs
       (then the menu is shown again) */
    int prekey = -1;                         // PB-X: a key typed while the TIMER waited
    if(!stack_mode && !comstack.pollnext())
    {
       long secs = 0;
       for(i=0;i<numitems;i++)
          if(is_timer(items[i]) && items[i]->checkAccess() && pbx_item_timer(*items[i])
             && !(timer_done && items[i]->extra[PBX_ITEM_TIMERTYPE] == PBX_TIMER_ONCE))
             if(!secs || long(pbx_item_timer(*items[i])) < secs) secs = long(pbx_item_timer(*items[i]));
       if(secs)
       {
          int c;
          for(;;)
          {
             c = menu_key_within(secs * 1000L);
             if(c < 0 || strchr(hotkeys, toupper(c))) break;
          }
          if(c < 0)
          {
             io << "\n\xFF";
             for(i=0;i<numitems;i++)
                if(is_timer(items[i]) && items[i]->checkAccess() && long(pbx_item_timer(*items[i])) == secs
                   && !(timer_done && items[i]->extra[PBX_ITEM_TIMERTYPE] == PBX_TIMER_ONCE))
                {
                   execute_function(items[i]);
                   if(menuchanged) break;
                }
             timer_done = true;
             if(menuchanged) break;
             continue;
          }
          prekey = toupper(c);
       }
    }

    if(!stack_mode) k = prekey >= 0 ? char(prekey) : io.wait(hotkeys);

    if(k==';') io << "> ";

    std::string cmd;
    bool echoed = false;

    if(k==';' || stack_mode)
      {
      if(k==';' || !strchr(hotkeys,k) || !k)
         {
         comstack.clear();

         char command[60];
         io.read(command,59,READMODE_NOFIELD);
         if(!command[0]) { command[0]='\r'; command[1]=0; }
         io << "\n\xFF";
         k=toupper(command[0]);
         if(!strchr(hotkeys,k)) k='\r';
            else comstack.parse(&command[1]);
         }
      }

    if(k && k != '\r') cmd = menu_collect(k, keymode, fixedlen, items, numitems, echoed);
    else cmd = std::string(1, k);

    if(!cmd.empty()) run_key(cmd, echoed, true);

     if(menuchanged) break;

     io << "\n\xFF";
    }
  }
}

