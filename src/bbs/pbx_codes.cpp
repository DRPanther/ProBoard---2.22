/*
 * pbx_codes.cpp - PB-X: Mystic and Renegade display codes, and codes that
 * run programs, in display files and in every prompt / text PB-X shows.
 *
 *   |XX         Mystic information and action codes (docs/DISPLAY-CODES.md)
 *   |$..        Mystic formatting of the next code's value
 *   |PX<pex args>|  |JS<name>|  |PY<name>|  |MX<mpl>|  |DX<dll args>|
 *               run a PEX, JavaScript, Python, Mystic MPL or add-on (DLL)
 *   %XX         Renegade MCI codes
 *   ^0 - ^9     Renegade colours (display files only: in language prompts
 *               ProBoard's ^ is the highlight switch)
 *
 * ProBoard's own codes come first and are not touched here: ^A ^B ^C ^D
 * ^E ^F ^G ^K ^L ^W (control characters), @<..>@ macros, the @ # % fill
 * characters after ^F / ^K, and the * codes of command lines.
 */
#define Use_MsgBase

#include <string>
#include <set>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>
#include <tswin.hpp>
#include "proboard.hpp"
#include "session.hpp"
#include "pbx_settings.hpp"
#include "pbx_version.h"
#include "pbx_codes.hpp"
#include "pbx_anim.hpp"
#include "pbx_callerset.hpp"
#include "pbx_msgc.hpp"

/* ------------------------------------------------- input-field codes */
int pbx_ask_default = -1;           /* |-Y / |-N: the next Yes/No question's default */
int pbx_read_max    = 0;            /* |IS##: the next text input's longest answer   */

/* --------------------------------------------- Mystic template codes */
std::string   pbx_prompt_info[15];
PbxScreenInfo pbx_screen_info[10];
void pbx_clear_screen_info() { for(auto& s : pbx_screen_info) s = PbxScreenInfo(); }

/* --------------------------------------------- pending value format */
static struct
{
   char type = 0;                   /* C L R T c l r, or 0 */
   int  width = 0;
   char fill = ' ';
   bool pad = false;                /* |PD */
} fmt;

static std::string
formatted(std::string v)
{
   if(fmt.pad) v = " " + v + " ";
   int w = fmt.width, n = int(v.size());
   switch(fmt.type)
   {
      case 'T': if(n > w) v.resize(size_t(w)); break;
      case 'R': case 'r': if(n < w) v += std::string(size_t(w - n), fmt.fill); break;
      case 'L': case 'l': if(n < w) v = std::string(size_t(w - n), fmt.fill) + v; break;
      case 'C': case 'c':
         if(n < w) { int l = (w - n) / 2; v = std::string(size_t(l), fmt.fill) + v + std::string(size_t(w - n - l), fmt.fill); }
         break;
   }
   fmt.type = 0; fmt.width = 0; fmt.fill = ' '; fmt.pad = false;
   return v;
}

static void
put(const std::string& s)                  /* raw: codes in a value are not read again */
{
   for(char c : s) io << c;
}

static void
value(const std::string& v)
{
   put(formatted(v));
}

static std::string num(long n)            { return std::to_string(n); }
static std::string onoff(bool b)          { return b ? "On" : "Off"; }

static std::string
datestr(const Date& d)
{
   Date x = d;
   return (char *)x.format(date_formats[user.dateFormat]);
}

static int
age()
{
   if(!user.birthDate.ok()) return 0;
   Date t(TODAY);
   int y = t.year() - user.birthDate.year();
   if(t.month() < user.birthDate.month() || (t.month() == user.birthDate.month() && t.day() < user.birthDate.day())) y--;
   return y < 0 ? 0 : y;
}

static std::string
groupName(const char *file, int n)
{
   AreaGroup g;
   File f(FileName(syspath, (char *)file));
   if(n < 1 || !f.opened()) return "";
   f.seek(long(n - 1) * long(sizeof(AreaGroup)));
   if(f.read(&g, sizeof(AreaGroup)) != sizeof(AreaGroup)) return "";
   return g.name;
}

static limits *
myLimit()
{
   for(int i = num_limits - 1; i >= 0; i--) if(user.level >= limit[i].level) return &limit[i];
   return num_limits ? &limit[0] : NULL;
}

static int
activeUsers()
{
   File f(FileName(syspath, "ONLINE.PRO"));
   if(!f.opened()) return 1;
   user_online u;
   int n = 0;
   while(f.read(&u, sizeof u) == sizeof u) if(u.name[0]) n++;
   return n ? n : 1;
}

static std::string
peer()
{
   return pbx_session_console ? pbx_session_console->peerAddress() : std::string("");
}

static std::string
quote()                                   /* |QO: a random line of QUOTES.TXT */
{
   char host[1024];
   pbx_host_path(FileName(cfg.txtpath, "QUOTES.TXT"), host, sizeof host);
   FILE *f = fopen(host, "rb");
   if(!f) return "";
   std::vector<std::string> l;
   char b[512];
   while(fgets(b, sizeof b, f))
   {
      std::string s = b;
      while(!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
      if(!s.empty()) l.push_back(s);
   }
   fclose(f);
   return l.empty() ? "" : l[size_t(rand()) % l.size()];
}

/* ------------------------------------------------- Mystic |XX values */
/* true when XX is a value code; v = its text */
static bool
mysticValue(int a, int b, std::string& v)
{
   Date dd(TODAY);
   Time tt(NOW);
   limits *lm = myLimit();
   switch(a * 256 + b)
   {
      case 'A'*256+'G': v = num(age()); break;
      case 'A'*256+'S': v = pbx_caller_set_text(PBX_SET_AUTOSIG); break;
      case 'A'*256+'V': v = pbx_caller_set(PBX_SET_AVAILABLE) ? "Yes" : "No"; break;
      case 'B'*256+'D': v = io.baud ? "TELNET" : "LOCAL"; break;
      case 'B'*256+'I': v = datestr(user.birthDate); break;
      case 'B'*256+'L': v = cfg.location; break;
      case 'B'*256+'N': v = cfg.bbsname; break;
      case 'C'*256+'M': v = "Off"; break;
      case 'C'*256+'S': v = num(long(user.timesCalled)); break;
      case 'C'*256+'T': v = "1"; break;                                       /* PB-X keeps no calls-today count: this call */
      case 'D'*256+'A': v = datestr(dd); break;
      case 'D'*256+'K': v = num(long(user.kbDownloaded)); break;
      case 'D'*256+'L': v = num(long(user.numDownloads)); break;
      case 'D'*256+'N': { PbxSettings st; st.load(syspath); v = st.get("Email", "Domain"); } break;
      case 'D'*256+'T': v = "0"; break;                                     /* files today: not kept (KB today is |KT) */
      case 'F'*256+'B': { FileArea fa; v = fa.read(user.fileArea) ? (char *)fa.name : (char *)S_AREA_NONE; } break;
      case 'F'*256+'G': case 'F'*256+'S': v = groupName("FGROUPS.PB", user.fileGroup); break;
      case 'F'*256+'K': v = num(long(user.kbUploaded)); break;
      case 'F'*256+'O': v = datestr(user.firstDate); break;
      case 'F'*256+'U': v = num(long(user.numUploads)); break;
      case 'H'*256+'K': v = onoff(user.uFlags & UFLAG_HOTKEYS); break;
      case 'I'*256+'L': v = onoff(user.uFlags & UFLAG_HIDDEN); break;
      case 'K'*256+'T': v = num(long(user.kbToday)); break;
      case 'L'*256+'O': v = datestr(user.lastDate); break;
      case 'M'*256+'B': { MsgArea ma; v = ma.read(pbx_msg_area()) ? (char *)ma.name : (char *)S_AREA_NONE; } break;
      case 'M'*256+'D': v = curmenu; break;
      case 'M'*256+'E': v = "0"; break;
      case 'M'*256+'F': v = "0"; break;
      case 'M'*256+'G': case 'M'*256+'S': v = groupName("MGROUPS.PB", user.msgGroup); break;
      case 'M'*256+'L': case 'U'*256+'M': v = "Off"; break;
      case 'M'*256+'N': { MsgArea ma; v = ma.read(pbx_msg_area()) && ma.msgKind != MSG_LOCAL ? (char *)ma.tag : ""; } break;
      case 'M'*256+'P': v = num(long(user.msgsPosted)); break;
      case 'M'*256+'T': { MsgArea ma; v = ma.read(pbx_msg_area()) ? num(ma.numMsgs()) : "0"; } break;
      case 'M'*256+'U': case 'M'*256+'W': v = "0"; break;
      case 'N'*256+'A': v = num(activeUsers()); break;
      case 'N'*256+'D': v = num(node_number); break;
      case 'N'*256+'E': v = num(nextevent.minutesleft()); break;
      case 'N'*256+'T': v = num(cfg.numnodes); break;
#ifdef _WIN32
      case 'O'*256+'S': v = "Windows"; break;
#else
      case 'O'*256+'S': v = "Linux"; break;
#endif
      case 'P'*256+'C': v = user.timesCalled ? num(long(user.msgsPosted * 100 / user.timesCalled)) + "%" : "0%"; break;
      case 'P'*256+'W': v = "0"; break;                                     /* no forced password change in PB-X */
      case 'Q'*256+'A': v = "ZIP"; break;
      case 'Q'*256+'E': v = pbx_caller_set(PBX_SET_QWKE) ? "Yes" : "No"; break;
      case 'Q'*256+'L': v = "No"; break;
      case 'Q'*256+'O': v = quote(); break;
      case 'R'*256+'D': case 'R'*256+'K': v = lm ? num(lm->factor) : "0"; break;
      case 'S'*256+'B': v = "0"; break;
      case 'S'*256+'C': v = "0"; break;
      case 'S'*256+'D': v = lm ? std::string(lm->id) : ""; break;
      case 'S'*256+'I': v = pbx_session_console ? pbx_session_console->protocol() : "local"; break;
      case 'S'*256+'K': v = lm ? num(lm->daily_klimit) : "0"; break;
      case 'S'*256+'L': v = num(user.level); break;
      case 'S'*256+'N': v = cfg.sysopname; break;
      case 'S'*256+'P': v = lm ? num(lm->msgfactor) : "0"; break;
      case 'S'*256+'T': v = lm ? num(lm->timelimit) : "0"; break;
      case 'S'*256+'X': v = lm ? num(lm->max_download) : "0"; break;
      case 'T'*256+'B': v = num(user.tbTimeBalance); break;
      case 'T'*256+'C': v = num(totalcalls); break;
      case 'T'*256+'E': v = ansi_mode ? "Ansi" : "Ascii"; break;
      case 'T'*256+'I': { int h = tt[0] % 12; v = form("%02d:%02d%s", h ? h : 12, tt[1], tt[0] < 12 ? "am" : "pm"); } break;
      case 'T'*256+'L': v = num(timer.left()); break;
      case 'T'*256+'M': v = form("%02d:%02d", tt[0], tt[1]); break;
      case 'T'*256+'O': v = num(timer.online()); break;
      case 'T'*256+'S': v = form("%02d:%02d:%02d", tt[0], tt[1], tt[2]); break;
      case 'U'*256+'#': v = num(user_recnr + 1); break;
      case 'U'*256+'1': case 'U'*256+'2': case 'U'*256+'3': v = ""; break;
      case 'U'*256+'A': v = user.address1; break;
      case 'U'*256+'B': case 'U'*256+'J': v = "Normal"; break;
      case 'U'*256+'C': v = user.city; break;
      case 'U'*256+'D': v = user.dataPhone; break;
      case 'U'*256+'E': v = (user.uFlags & UFLAG_FSED) ? "Full" : "Line"; break;
      case 'U'*256+'F': v = date_formats[user.dateFormat]; break;
      case 'U'*256+'G': v = user.sex == 2 ? "Female" : "Male"; break;
      case 'U'*256+'H': v = user.alias[0] ? user.alias : user.name; break;
      case 'U'*256+'I': v = user.comment; break;
      case 'U'*256+'K': v = ""; break;
      case 'U'*256+'L': v = user.language; break;
      case 'U'*256+'N': v = user.name; break;
      case 'U'*256+'O': v = user.country; break;
      case 'U'*256+'P': v = user.voicePhone; break;
      case 'U'*256+'Q': v = "Standard"; break;
      case 'U'*256+'S': v = num(user.screenLength); break;
      case 'U'*256+'X': case 'U'*256+'Y': v = peer(); break;
      case 'U'*256+'Z': v = user.address3; break;
      case 'V'*256+'R': v = PBX_VERSION; break;
      case 'X'*256+'D': { Date e = user.expDate; v = e.ok() ? num(long(e - dd) > 0 ? long(e - dd) : 0) : "0"; } break;
      case 'X'*256+'S': v = num(user.expLevel); break;
      /* PB-X's own (before Mystic had them) */
      case 'F'*256+'N': v = user_firstname; break;
      case 'P'*256+'S': v = num(long(user.msgsPosted)); break;
      default: return false;
   }
   return true;
}

/* Mystic |FLxy / |FDxy: flag y (A-Z, 1-6) of set x (1-4) */
static bool
flagCode(int a, const char *s, std::string& v)
{
   if(!s[0] || !s[1]) return false;
   int set = s[0] - '1';
   char f = char(toupper((unsigned char)s[1]));
   if(set < 0 || set > 3 || !(isalpha((unsigned char)f) || (f >= '1' && f <= '6'))) return false;
   int bit = isalpha((unsigned char)f) ? f - 'A' : 26 + f - '1';
   if(bit >= 32) return false;
   char fl[33];
   user.aFlags.flagstostr(fl);
   bool on = (int)strlen(fl) > bit && fl[bit] != '-';
   v = a == 'L' ? onoff(on) : std::string(1, f);
   return true;
}

/* ----------------------------------------- running programs from text */
static std::string
setting(const char *key, const char *def)
{
   PbxSettings st;
   st.load(syspath);
   std::string v = st.get("Codes", key);
   return v.empty() ? def : v;
}

static std::string
fill(std::string cmd, const std::string& arg)
{
   size_t p = cmd.find("%s");
   if(p == std::string::npos) return cmd + " " + arg;
   return cmd.replace(p, 2, arg);
}

static void
runCode(int a, int b, const std::string& arg)
{
   if(arg.empty()) return;
   io.flush();
   if(a == 'P' && b == 'X') { run_sdkfile((char *)arg.c_str()); return; }
   if(a == 'D' && b == 'X')
   {
      std::string n = arg, args;
      size_t sp = n.find(' ');
      if(sp != std::string::npos) { args = n.substr(sp + 1); n.resize(sp); }
      if(pbx_addon_run(n.c_str(), args.c_str()) < 0) LOG("|DX%s|: no add-on %s", arg.c_str(), n.c_str());
      return;
   }
   if(a == 'J' && b == 'S')
   {
      if(pbx_run_js && pbx_run_js(arg.c_str()) >= 0) return;
      LOG("|JS%s|: no JavaScript engine", arg.c_str());
      return;
   }
   std::string cmd = a == 'P' ? fill(setting("Python", "python *SSCRIPTS\\pbxmpy.py *U %s"), arg)
                              : fill(setting("MPL", "*SBATS\\PBXMPL.BAT *# *K %s *$"), arg);
   shell((char *)cmd.c_str());
}

int pbx_js_hook(const char *args);                  /* pbx_js.cpp (task 17) */
int (*pbx_run_js)(const char *args) = pbx_js_hook;

/* ------------------------------------------------------------ TAP+ */
/* TERMinator's TAP+ (OSC 800).  As TERMinator 1.17 reads it: the
   "ESC ] 800 ;" prefix has to arrive in one piece and a command is at most
   4096 characters, so each command goes out alone, raw, and flushed.
   PBX.INI [TAP+]: MediaUrl (put in front of a cache file that isn't a
   full URL), Cache = ... lines sent at login, StopAllDoor / StopAllMenu /
   StopAllLogoff (send stopall when a door ends, the menu changes, the
   caller logs off; default Yes). */
static std::string
tapSetting(const char *key, const char *def)
{
   PbxSettings st;
   st.load(syspath);
   std::string v = st.get("TAP+", key);
   return v.empty() ? def : v;
}

/* "cache;<file>[;<alias>]": a file without :// gets MediaUrl in front,
   and a missing alias is the file's own name */
static std::string
tapExpand(std::string cmd)
{
   std::string low = cmd.substr(0, 6);
   for(char& c : low) c = char(tolower((unsigned char)c));
   if(low != "cache;") return cmd;
   std::string rest = cmd.substr(6), url = rest, alias;
   size_t sc = rest.find(';');
   if(sc != std::string::npos) { url = rest.substr(0, sc); alias = rest.substr(sc + 1); }
   if(url.find("://") == std::string::npos)
   {
      std::string base = tapSetting("MediaUrl", "");
      if(!base.empty() && base.back() != '/') base += '/';
      url = base + url;
   }
   if(alias.empty())
   {
      alias = url.substr(url.find_last_of('/') + 1);
      size_t q = alias.find_first_of("?#");
      if(q != std::string::npos) alias.resize(q);
   }
   return "cache;" + url + ";" + alias;
}

/* PB-X: what the caller's terminal can take, found at login (login.cpp
   show_intro): -1 not known, 0 no, 1 yes.  CTerm = SyncTERM's engine
   (SyncTERM, TERMinator, ...): it answers ESC[c with ESC[=67;84;101;114;109
   and takes SyncTERM APCs.  TAP+ = it answered "tapquery" (TERMinator).
   Terminal-specific codes go only to terminals that can take them (sysop
   2026-12-23: RGTERM showed CP437 as Latin-1 after a TAP+ stopall).
   PBX.INI [TAP+] Detect = Yes (default: ask CTerm terminals), Always
   (send TAP+ to every ANSI caller, as before), No (never send TAP+). */
int pbx_term_cterm = -1;
int pbx_term_tapplus = -1;

std::string
pbx_tap_detect_mode()
{
   std::string v = tapSetting("Detect", "Yes");
   char c = char(toupper((unsigned char)(v.empty() ? 'Y' : v[0])));
   return c == 'A' ? "Always" : c == 'N' ? "No" : "Yes";
}

static bool
tapAllowed()
{
   std::string m = pbx_tap_detect_mode();
   if(m == "Always") return true;
   if(m == "No") return false;
   return pbx_term_tapplus == 1;
}

void
pbx_tapplus(const std::string& cmd)
{
   if(!ansi_mode || pbx_petscii || !pbx_session_console || cmd.empty() || cmd.size() > 4000) return;
   if(cmd != "tapquery" && !tapAllowed()) return;
   io.flush();
   pbx_session_console->flush();
   pbx_session_console->outRaw("\x1b]800;" + tapExpand(cmd) + "\x1b\\");
   pbx_session_console->flush();
}

void
pbx_tapplus_event(int what)
{
   if(what == PBX_TAP_LOGIN)
   {
      PbxSettings st;
      st.load(syspath);
      for(const std::string& c : st.getAll("TAP+", "Cache")) pbx_tapplus("cache;" + c);
      return;
   }
   const char *key = what == PBX_TAP_DOOR ? "StopAllDoor" : what == PBX_TAP_MENU ? "StopAllMenu" : "StopAllLogoff";
   std::string v = tapSetting(key, "Yes");
   if(!v.empty() && strchr("YyTt1", v[0])) pbx_tapplus("stopall");
}

/* ------------------------------------------------------------ sound */
/* |AU<file>|  : a sound file (SOUNDS\, .wav if no extension) through
                 SyncTERM's audio APCs (store, load, queue) - as play_wav.mpy:
                 RGTerm, IcyTerm, SyncTERM, BBSTerm and web terminals play it
   |AU<url>|   : an http(s) URL through TAP+ (TERMinator's OSC 800):
                 cache it, then play it on TAP+ channel 0
   |AUSTOP|    : stop (both)
   |AM<music>| : ANSI music (ESC [ M <music> ^N) */
static std::string
base64(const std::string& in)
{
   static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
   std::string o;
   size_t i = 0;
   for(; i + 2 < in.size(); i += 3)
   {
      unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2];
      o += t[v >> 18]; o += t[(v >> 12) & 63]; o += t[(v >> 6) & 63]; o += t[v & 63];
   }
   if(i < in.size())
   {
      unsigned v = (unsigned char)in[i] << 16;
      if(i + 1 < in.size()) v |= (unsigned char)in[i + 1] << 8;
      o += t[v >> 18]; o += t[(v >> 12) & 63];
      o += i + 1 < in.size() ? t[(v >> 6) & 63] : '=';
      o += '=';
   }
   return o;
}

static void
sound(const std::string& arg)
{
   const std::string ST = "\x1b\\";
   if(!ansi_mode || pbx_petscii) return;
   std::string a = arg;
   for(char& c : a) if(c == ';') c = ' ';
   std::string up = arg;
   for(char& c : up) c = char(toupper((unsigned char)c));
   if(up == "STOP")
   {
      if(pbx_term_cterm == 1) put("\x1b_SyncTERM:A;Flush;C=2" + ST);   /* PB-X: SyncTERM-type terminals only */
      pbx_tapplus("stopall");
      return;
   }
   if(up.compare(0, 7, "HTTP://") == 0 || up.compare(0, 8, "HTTPS://") == 0)
   {
      std::string name = arg.substr(arg.find_last_of('/') + 1);
      size_t q = name.find_first_of("?#");
      if(q != std::string::npos) name.resize(q);
      if(name.empty()) return;
      pbx_tapplus("cache;" + arg + ";" + name);
      pbx_tapplus("play;" + name + ";0;0");
      return;
   }
   std::string dir = setting("SoundDir", "");
   if(dir.empty()) dir = std::string(syspath) + "SOUNDS\\";
   if(dir.back() != '\\' && dir.back() != '/') dir += '\\';
   std::string fn = (arg.find(':') != std::string::npos || arg[0] == '\\') ? arg : dir + arg;
   if(fn.find('.', fn.find_last_of("\\/") + 1) == std::string::npos) fn += ".wav";
   char host[1024];
   pbx_host_path(fn.c_str(), host, sizeof host);
#ifndef _WIN32
   pbx_resolve_case(host, sizeof host);
#endif
   FILE *f = fopen(host, "rb");
   if(!f) { LOG("|AU%s|: no sound file %s", arg.c_str(), fn.c_str()); return; }
   std::string data;
   char b[8192];
   size_t n;
   while((n = fread(b, 1, sizeof b, f)) > 0) data.append(b, n);
   fclose(f);
   std::string base = fn.substr(fn.find_last_of("\\/") + 1), cname = "snd_";
   for(char c : base) cname += isalnum((unsigned char)c) || strchr("._-", c) ? c : '_';
   io.flush();
   if(pbx_term_cterm != 1) { LOG(3, "|AU%s|: not a SyncTERM-type terminal - no sound", arg.c_str()); return; }
   std::string apc = "\x1b_SyncTERM:C;S;" + cname + ";" + base64(data) + ST
                   + "\x1b_SyncTERM:A;Load;S=250;" + cname + ST
                   + "\x1b_SyncTERM:A;Queue;C=2;S=250" + ST;
   if(pbx_session_console) { pbx_session_console->outRaw(apc); pbx_session_console->flush(); }
}

/* |IG<file>| : a Sixel picture (NAME.SIX in the text files folder, or a
   full path) sent as it is - SyncTERM, IcyTerm, BBSTerm and xterm-style
   terminals show it; ANSI callers only */
static void
picture(const std::string& arg)
{
   if(!ansi_mode || pbx_petscii) return;
   std::string fn = (arg.find(':') != std::string::npos || arg[0] == '\\') ? arg : std::string((char *)FileName(cfg.txtpath, (char *)arg.c_str()));
   if(fn.find('.', fn.find_last_of("\\/") + 1) == std::string::npos) fn += ".SIX";
   char host[1024];
   pbx_host_path(fn.c_str(), host, sizeof host);
#ifndef _WIN32
   pbx_resolve_case(host, sizeof host);
#endif
   FILE *f = fopen(host, "rb");
   if(!f) { LOG("|IG%s|: no picture %s", arg.c_str(), fn.c_str()); return; }
   std::string data;
   char b[8192];
   size_t n;
   while((n = fread(b, 1, sizeof b, f)) > 0) data.append(b, n);
   fclose(f);
   io.flush();
   if(pbx_session_console) { pbx_session_console->outRaw(data); pbx_session_console->flush(); }
}

/* ------------------------------------------------------ text boxes */
PbxBox::PbxBox(int style)
{
   std::string s = (char *)(style <= 1 ? S_BOX1 : style == 2 ? S_BOX2 : S_BOX3);
   auto num = [&](const char *key, std::initializer_list<int *> to)
   {
      size_t p = s.find(std::string(key) + "=");
      if(p == std::string::npos) return;
      const char *c = s.c_str() + p + strlen(key) + 1;
      for(int *t : to)
      {
         if(!isdigit((unsigned char)*c)) break;
         *t = atoi(c) & 0xFF;
         while(isdigit((unsigned char)*c)) c++;
         if(*c == ',') c++;
      }
   };
   num("Frame", { &frame });
   num("Edge", { &edge[0], &edge[1], &edge[2], &edge[3] });
   num("Shadow", { &shadow });
   num("Header", { &header });
   num("Text", { &text });
   num("Low", { &low, &lowKey });
   num("High", { &high, &highKey });
}

/* Mystic's eight frames, in its order: top left, top, top right, left, right,
   bottom left, bottom, bottom right.  Edge 1 = top and left, 2 = right and
   bottom, 3 = the bottom left corner, 4 = the top right one. */
void
PbxBox::draw(int x1, int y1, int x2, int y2, const std::string& head, const PbxBox *behind)
{
   static const char frames[8][9] = { "\xDA\xC4\xBF\xB3\xB3\xC0\xC4\xD9", "\xC9\xCD\xBB\xBA\xBA\xC8\xCD\xBC", "\xD6\xC4\xB7\xBA\xBA\xD3\xC4\xBD",
      "\xD5\xCD\xB8\xB3\xB3\xD4\xCD\xBE", "\xDB\xDF\xDB\xDB\xDB\xDB\xDC\xDB", "\xDB\xDF\xDC\xDB\xDB\xDF\xDC\xDB", "        ", ".-.||`-'" };
   if(!ansi_mode || x2 <= x1 + 1 || y2 <= y1) return;
   const char *f = frames[(user.uFlags & UFLAG_NOIBM) || frame < 1 || frame > 8 ? ((user.uFlags & UFLAG_NOIBM) ? 7 : 0) : frame - 1];
   size_t w = size_t(x2 - x1 - 1);
   auto at = [&](int x, int y, int a) { put(form("\x1b[%d;%dH", y, x)); io.fullcolor(byte(a)); };
   at(x1, y1, edge[0]); put(std::string(1, f[0]) + std::string(w, f[1]));
   io.fullcolor(byte(edge[3])); put(std::string(1, f[2]));
   for(int y = y1 + 1; y < y2; y++)
   {
      at(x1, y, edge[0]); put(std::string(1, f[3]));
      io.fullcolor(byte(text)); put(std::string(w, ' '));
      io.fullcolor(byte(edge[1])); put(std::string(1, f[4]));
   }
   at(x1, y2, edge[2]); put(std::string(1, f[5]));
   io.fullcolor(byte(edge[1])); put(std::string(w, f[6]) + std::string(1, f[7]));
   if(!head.empty() && head.size() <= w) { at(x1 + 1 + int(w - head.size()) / 2, y1, header); put(head); }
   if(shadow && behind && !behind->saved.empty())
   {
      auto cell = [&](int x, int y)
      {
         if(x > behind->sx2 || y > behind->sy2) return;
         unsigned char c = (unsigned char)(behind->saved[size_t(y - behind->sy1)][size_t(x - behind->sx1)] & 0xFF);
         at(x, y, shadow); put(std::string(1, c < 32 ? ' ' : char(c)));
      };
      for(int y = y1 + 1; y <= y2 + 1; y++) { cell(x2 + 1, y); cell(x2 + 2, y); }
      for(int x = x1 + 2; x <= x2; x++) cell(x, y2 + 1);
   }
   io.fullcolor(byte(text));
}

void
PbxBox::open(int x1, int y1, int x2, int y2, const std::string& head)
{
   keep = SCREEN.attrib();
   int cols = pbx_mc_cols(), rows = pbx_mc_rows();
   sx1 = x1; sy1 = y1;
   sx2 = std::min(cols, x2 + (shadow ? 2 : 0));
   sy2 = std::min(rows, y2 + (shadow ? 1 : 0));
   saved.clear();
   for(int y = sy1; y <= sy2; y++)
   {
      std::vector<unsigned short> r;
      const word *c = tsw_cells(y + SCREEN.minY - 1);
      for(int x = sx1; x <= sx2; x++) r.push_back(c ? c[x + SCREEN.minX - 2] : word(0x0720));
      saved.push_back(r);
   }
   draw(x1, y1, x2, y2, head, this);
}

void
PbxBox::close()
{
   if(!ansi_mode) return;
   int last = -1;
   for(int y = sy1; y <= sy2 && !saved.empty(); y++)
   {
      put(form("\x1b[%d;%dH", y, sx1));
      std::string run;
      for(unsigned short w : saved[size_t(y - sy1)])
      {
         if((w >> 8) != last) { put(run); run.clear(); last = w >> 8; io.fullcolor(byte(last)); }
         run += (w & 0xFF) < 32 ? ' ' : char(w & 0xFF);
      }
      put(run);
   }
   saved.clear();
   io.fullcolor(keep);
}

/* |#B#style#y#header#text#  |#I#...  (also the old |#B<header>#<text>#)  |#X#style#header#x1#y1#x2#y2# */
static int
boxCode(const char *s)
{
   char k = s[1];
   const char *p = s + 2;
   std::vector<std::string> f;
   if(*p == '#') p++;
   int need = k == 'X' ? 6 : (s[2] == '#' ? 4 : 2);
   const char *q = p;
   while((int)f.size() < need)
   {
      const char *e = strchr(q, '#');
      if(!e || e - q > 200) return 0;
      f.push_back(std::string(q, size_t(e - q)));
      q = e + 1;
   }
   if(k == 'X')
      PbxBox(atoi(f[0].c_str())).draw(atoi(f[2].c_str()), atoi(f[3].c_str()), atoi(f[4].c_str()), atoi(f[5].c_str()), f[1]);
   else
   {
      std::string head = need == 4 ? f[2] : f[0], text = need == 4 ? f[3] : f[1];
      int y = need == 4 ? atoi(f[1].c_str()) : 0;
      int w = int(std::max(head.size(), text.size())) + 6;
      if(w > 78) w = 78;
      int x1 = (80 - w) / 2 + 1, y1 = y > 0 ? y : 10;
      PbxBox bx(need == 4 ? atoi(f[0].c_str()) : 1);
      if(!ansi_mode) { io << "\r\n"; put(head); io << "\r\n"; put(text); io << "\r\n"; }
      else
      {
         put("\x1b[s");
         if(k == 'B') bx.open(x1, y1, x1 + w - 1, y1 + 4, head); else bx.draw(x1, y1, x1 + w - 1, y1 + 4, head);
         put(form("\x1b[%d;%dH", y1 + 2, x1 + 3));
         io << (char *)text.c_str();
      }
      if(k == 'B') { io.wait(); if(ansi_mode) bx.close(); }
      if(ansi_mode) put("\x1b[u");
   }
   return int(q - s);
}

/* ------------------------------------------- pop-ups: |#Y |#V |#H */
static std::vector<std::string> hashFields(const char *q, int n, const char **end)
{
   std::vector<std::string> f;
   while((int)f.size() < n)
   {
      const char *e = strchr(q, '#');
      if(!e || e - q > 400) { *end = NULL; return f; }
      f.push_back(std::string(q, size_t(e - q)));
      q = e + 1;
   }
   *end = q;
   return f;
}
static std::vector<std::pair<char, std::string>> commands(const std::string& list)
{
   std::vector<std::pair<char, std::string>> v;
   size_t a = 0;
   while(a <= list.size())
   {
      size_t b = list.find(',', a);
      std::string it = list.substr(a, b == std::string::npos ? std::string::npos : b - a);
      a = b == std::string::npos ? list.size() + 1 : b + 1;
      if(it.empty()) { v.push_back({ 0, "" }); continue; }           /* a blank line */
      char k = it[0];
      std::string t = it.size() > 1 && it[1] == '-' ? it.substr(2) : it.size() > 1 ? it.substr(1) : "";
      v.push_back({ k, t });
   }
   return v;
}
static void pushKey(char k)
{
   if(!k) return;
   char b[2] = { k, 0 };
   io.inputbuffer.parse(b);
}

int pbx_yn_answer = -1;
int pbx_shown_area = 0;                    /* the message area being read, listed or written in (0 = the caller's own) */
int pbx_msg_area() { return pbx_shown_area > 0 ? pbx_shown_area : user.msgArea; }
bool pbx_paused = false;                   /* a |PA pause ran (a help screen that waits by itself) */                      /* |#Y: the next Yes/No question's answer */

/* |#V#style#x#y#header#K-text,K-text,...#  pop-up lightbar list; the hotkey goes to the input */
static int popupV(const char *s)
{
   const char *end;
   std::vector<std::string> f = hashFields(s + 4, 5, &end);
   if(!end) return 0;
   auto cmds = commands(f[4]);
   if(!ansi_mode)
   {
      for(auto& c : cmds) if(c.first && !c.second.empty()) { io << "\r\n "; put(std::string(1, c.first)); io << " "; io << (char *)c.second.c_str(); }
      io << "\r\n";
      return int(end - s);
   }
   std::vector<int> shown;
   size_t w = f[3].size();
   for(size_t i = 0; i < cmds.size(); i++)
      if(!cmds[i].first || !cmds[i].second.empty()) { shown.push_back(int(i)); w = std::max(w, cmds[i].second.size() + 4); }
   int x1 = std::max(1, atoi(f[1].c_str())), y1 = std::max(1, atoi(f[2].c_str()));
   int x2 = x1 + int(w) + 1, y2 = y1 + int(shown.size()) + 1;
   PbxBox bx(atoi(f[0].c_str()));
   bx.open(x1, y1, x2, y2, f[3]);
   int sel = 0;
   while(sel < int(shown.size()) && !cmds[size_t(shown[size_t(sel)])].first) sel++;
   char chosen = 0;
   for(;;)
   {
      for(size_t r = 0; r < shown.size(); r++)
      {
         auto& c = cmds[size_t(shown[r])];
         put(form("\x1b[%d;%dH", y1 + 1 + int(r), x1 + 1));
         bool on = int(r) == sel;
         std::string t = c.first ? std::string(" ") + c.first + " " + c.second : "";
         t.resize(w, ' ');
         io.fullcolor(byte(on ? bx.high : bx.low));
         if(c.first) { put(" "); io.fullcolor(byte(on ? bx.highKey : bx.lowKey)); put(std::string(1, c.first)); io.fullcolor(byte(on ? bx.high : bx.low)); put(t.substr(2)); }
         else put(t);
      }
      io.flush();
      int k = pbx_mc_key();
      if(k == MK_UP || k == MK_DOWN)
      {
         int d = k == MK_UP ? -1 : 1, n = sel;
         for(size_t t = 0; t < shown.size(); t++) { n = (n + d + int(shown.size())) % int(shown.size()); if(cmds[size_t(shown[size_t(n)])].first) break; }
         sel = n;
         continue;
      }
      if(k == 13 && sel < int(shown.size())) { chosen = cmds[size_t(shown[size_t(sel)])].first; break; }
      if(k == MK_ESC) break;
      bool hit = false;
      for(auto& c : cmds) if(c.first && k < 256 && toupper(k) == toupper((unsigned char)c.first)) { chosen = c.first; hit = true; break; }
      if(hit) break;
   }
   bx.close();
   pushKey(chosen);
   return int(end - s);
}

/* |#Y#style#y#header#text#  pop-up Yes/No box; the answer is the next Yes/No question's */
static int popupY(const char *s)
{
   const char *end;
   std::vector<std::string> f = hashFields(s + 4, 4, &end);
   if(!end) return 0;
   if(!ansi_mode) { io << "\r\n"; io << (char *)f[3].c_str(); io << " "; return int(end - s); }
   int w = int(std::max(f[2].size() + 4, f[3].size() + 6));
   if(w < 24) w = 24;
   if(w > 78) w = 78;
   int x1 = (80 - w) / 2 + 1, y1 = std::max(1, atoi(f[1].c_str())), x2 = x1 + w - 1, y2 = y1 + 5;
   PbxBox bx(atoi(f[0].c_str()));
   bx.open(x1, y1, x2, y2, f[2]);
   put(form("\x1b[%d;%dH", y1 + 2, x1 + 3));
   io << (char *)f[3].c_str();
   int yes = pbx_ask_default == 0 ? 0 : 1;
   for(;;)
   {
      put(form("\x1b[%d;%dH", y1 + 4, x1 + w / 2 - 6));
      io.fullcolor(byte(yes ? bx.high : bx.low)); put((char *)S_POPUP_YES);
      io.fullcolor(byte(bx.text)); put("  ");
      io.fullcolor(byte(!yes ? bx.high : bx.low)); put((char *)S_POPUP_NO);
      io.flush();
      int k = pbx_mc_key();
      if(k == MK_LEFT || k == MK_RIGHT || k == 9) { yes = !yes; continue; }
      if(k == 13) break;
      if(k < 256 && toupper(k) == 'Y') { yes = 1; break; }
      if(k < 256 && toupper(k) == 'N') { yes = 0; break; }
      if(k == MK_ESC) { yes = 0; break; }
   }
   bx.close();
   pbx_yn_answer = yes;
   return int(end - s);
}

/* |#H#colour#highlight#desccolour#selected#K-text,K-text#  horizontal lightbar at the cursor
   (Mystic's example writes the selected number and the list without a # between) */
static int popupH(const char *s)
{
   const char *end;
   std::vector<std::string> f = hashFields(s + 4, 3, &end);
   if(!end) return 0;
   const char *e = strchr(end, '#');
   if(!e) return 0;
   std::string rest(end, size_t(e - end));
   size_t d = 0;
   while(d < rest.size() && isdigit((unsigned char)rest[d])) d++;
   int sel = d ? atoi(rest.substr(0, d).c_str()) - 1 : 0;
   std::string list = rest.substr(d);
   if(!list.empty() && list[0] == '#') list.erase(0, 1);
   if(list.empty())                                   /* the form with a # after the number */
   {
      const char *e2 = strchr(e + 1, '#');
      if(e2) { list = std::string(e + 1, size_t(e2 - e - 1)); e = e2; }
   }
   auto cmds = commands(list);
   std::vector<std::pair<char, std::string>> opt;
   for(auto& c : cmds) if(c.first) opt.push_back(c);
   int n = int(end - s) + int(e - end) + 1;
   if(opt.empty()) return n;
   byte norm = byte(atoi(f[0].c_str())), high = byte(atoi(f[1].c_str()));
   if(sel < 0 || sel >= int(opt.size())) sel = 0;
   int sx = SCREEN.getX(), sy = SCREEN.getY();
   char chosen = 0;
   for(;;)
   {
      if(ansi_mode) put(form("\x1b[%d;%dH", sy, sx));
      for(size_t i = 0; i < opt.size(); i++)
      {
         io.fullcolor(int(i) == sel ? high : norm);
         put(" " + opt[i].second + " ");
         io.fullcolor(norm);
         if(i + 1 < opt.size()) put(" ");
      }
      io.flush();
      int k = pbx_mc_key();
      if(k == MK_LEFT) { sel = (sel + int(opt.size()) - 1) % int(opt.size()); continue; }
      if(k == MK_RIGHT || k == ' ') { sel = (sel + 1) % int(opt.size()); continue; }
      if(k == 13) { chosen = opt[size_t(sel)].first; break; }
      if(k == MK_ESC) break;
      bool hit = false;
      for(auto& c : cmds) if(c.first && k < 256 && toupper(k) == toupper((unsigned char)c.first)) { chosen = c.first; hit = true; break; }
      if(hit) break;
   }
   pushKey(chosen);
   return n;
}

/* ---------------------------------------- which text may run programs */
/* Text goes to the caller from everywhere: prompts, menus and screens the
   sysop wrote, but also names, subjects, messages and chat other people
   typed.  A code that runs or opens something (|PX |JS |PY |MX |DX |TP |AU
   |AM |IG, the |#V |#Y |#H pop-ups, |DF with a path, ProBoard's @pNAME@)
   only works when that very code is in text the sysop wrote: language
   prompts, menus, theme .INI files, PBX.INI ... register theirs here when
   they are read.  Anywhere else it is shown as it is.  Colours, information
   codes and |DFname| (a screen of the theme) work in all text.  Display
   files (sendfile) are the sysop's own. */
static std::set<std::string> g_trusted;
bool pbx_caller_text = false;

/* the length of a code that needs trust, at s; 0: something else */
static size_t
needsTrust(const char *s)
{
   if(s[0] == 24 || s[0] == 25)                       /* what the language loader makes of @pNAME@ @aNAME@ @file */
   {
      size_t l = (unsigned char)s[1];
      return l && strlen(s + 2) >= l ? l + 2 : 1;
   }
   char end = s[0];
   if((end != '|' && end != '%') || !s[1] || !s[2]) return 0;
   char a = end == '%' ? char(toupper((unsigned char)s[1])) : s[1], b = end == '%' ? char(toupper((unsigned char)s[2])) : s[2];
   if(end == '|' && a == '#' && (b == 'V' || b == 'Y' || b == 'H') && s[3] == '#')
   {
      size_t n = strcspn(s, "\r\n");
      return n;
   }
   static const char *codes[] = { "PX", "JS", "PY", "MX", "DX", "TP", "AU", "AM", "IG", "DF" };
   bool hit = false;
   for(const char *k : codes) if(a == k[0] && b == k[1] && (end == '|' || !strcmp(k, "DF"))) hit = true;
   if(!hit) return 0;
   const char *e = strchr(s + 3, end);
   if(!e || e == s + 3) return 0;
   if(a == 'D' && b == 'F')                           /* a plain screen name: always */
   {
      std::string n(s + 3, size_t(e - (s + 3)));
      if(n.find_first_of("\\/:") == std::string::npos && n.find("..") == std::string::npos) return 0;
   }
   return size_t(e - s) + 1;
}

void
pbx_trust_text(const char *s)
{
   if(!s) return;
   for(; *s; s++)
      if(size_t n = needsTrust(s)) if(n > 1) g_trusted.insert(std::string(s, n));
}

bool
pbx_code_allowed(const char *s)
{
   if(pbx_caller_text) return false;
   size_t n = needsTrust(s);
   if(!n) return true;
   if(n > 1 && g_trusted.count(std::string(s, n))) return true;
   if(pbx_debug_on()) pbx_debug("code not run (not in the sysop's own text): %.40s", s[0] < 32 ? s + 2 : s);
   return false;
}

/* ------------------------------------------------------- the engine */
int
pbx_mci(const char *s, bool file)
{
   char c = s[0];
   if(!c || !s[1]) return 0;
   if(!file && !pbx_code_allowed(s)) return 0;

   /* Renegade ^0-^9 (display files) */
   if(c == '^')
   {
      static const byte rg[10] = { 15, 3, 13, 11, 9, 14, 31, 12, 140, 10 };
      if(!file || s[1] < '0' || s[1] > '9') return 0;
      if(ansi_mode || avatar) io.fullcolor(rg[s[1] - '0']);
      return 2;
   }

   /* Renegade %XX */
   if(c == '%')
   {
      if(!s[2]) return 0;
      int a = toupper((unsigned char)s[1]), b = toupper((unsigned char)s[2]);
      std::string v;
      Date dd(TODAY);
      Time tt(NOW);
      limits *lm = myLimit();
      switch(a * 256 + b)
      {
         case 'A'*256+'B': v = num(user.credit); break;
         case 'A'*256+'D': v = user.address1; break;
         case 'A'*256+'O': case 'P'*256+'O': return 3;
         case 'B'*256+'D': v = io.baud ? "TELNET" : "LOCAL"; break;
         case 'B'*256+'N': v = cfg.bbsname; break;
         case 'B'*256+'P': v = ""; break;
         case 'B'*256+'S': put("\b \b"); return 3;
         case 'C'*256+'L': io.cls(); return 3;
         case 'C'*256+'M': v = num(long(user.highMsgRead)); break;
         case 'C'*256+'N': case 'C'*256+'T': v = groupName("MGROUPS.PB", user.msgGroup); break;
         case 'C'*256+'R': v = num(user.credit); break;
         case 'D'*256+'1': case 'D'*256+'2': case 'D'*256+'3': v = ""; break;
         case 'D'*256+'A': v = datestr(dd); break;
         case 'D'*256+'B': v = "0"; break;
         case 'D'*256+'D': case 'K'*256+'D': v = lm ? num(lm->daily_klimit) : "0"; break;
         case 'D'*256+'E': io.flush(); pbx_delay(500); return 3;
         case 'D'*256+'F':
         {
            const char *e = strchr(s + 3, '%');
            if(!e || e - (s + 3) < 1 || e - (s + 3) > 79) return 0;
            std::string fn(s + 3, size_t(e - (s + 3)));
            size_t dot = fn.rfind('.');
            if(dot != std::string::npos) fn.resize(dot);
            showansascrip((char *)fn.c_str());
            return int(e - s) + 1;
         }
         case 'D'*256+'K': v = num(long(user.kbDownloaded)); break;
         case 'D'*256+'L': v = num(long(user.numDownloads)); break;
         case 'D'*256+'S': v = num(user.level); break;
         case 'D'*256+'T': v = tt[0] < 12 ? "morning" : tt[0] < 18 ? "afternoon" : "evening"; break;
         case 'E'*256+'D': v = datestr(user.expDate); break;
         case 'E'*256+'X': { Date e = user.expDate; v = e.ok() ? num(long(e - dd) > 0 ? long(e - dd) : 0) : "0"; } break;
         case 'E'*256+'S': case 'E'*256+'W': v = "0"; break;
         case 'F'*256+'#': v = num(user.fileArea); break;
         case 'F'*256+'B': { FileArea fa; v = fa.read(user.fileArea) ? (char *)fa.name : ""; } break;
         case 'F'*256+'D': v = datestr(user.firstDate); break;
         case 'F'*256+'K': v = "0"; break;
         case 'F'*256+'N': v = user_firstname; break;
         case 'G'*256+'N': v = user.sex == 2 ? "Ms." : "Mr."; break;
         case 'H'*256+'M': { MsgArea ma; v = ma.read(pbx_msg_area()) ? num(ma.highMsg()) : "0"; } break;
         case 'I'*256+'L': v = "0"; break;
         case 'K'*256+'R': case 'N'*256+'R': v = user.kbDownloaded ? num(long(user.kbUploaded * 100 / user.kbDownloaded)) + "%" : "0%"; break;
         case 'L'*256+'C': v = datestr(user.lastDate); break;
         case 'L'*256+'F': io << '\n'; return 3;
         case 'L'*256+'N': { std::string n = user.name; size_t sp = n.rfind(' '); v = sp == std::string::npos ? "" : n.substr(sp + 1); } break;
         case 'L'*256+'O': v = user.city; break;
         case 'M'*256+'#': v = num(pbx_msg_area()); break;
         case 'M'*256+'B': { MsgArea ma; v = ma.read(pbx_msg_area()) ? (char *)ma.name : ""; } break;
         case 'M'*256+'L': case 'T'*256+'L': v = num(timer.left()); break;
         case 'M'*256+'O': v = num(timer.online()); break;
         case 'M'*256+'R': v = "0"; break;
         case 'N'*256+'D': v = num(node_number); break;
         case 'O'*256+'1': v = ansi_mode ? "ANSI" : avatar ? "AVATAR" : "ASCII"; break;
         case 'O'*256+'2': v = num(user.screenLength); break;
         case 'O'*256+'3': v = onoff(cls_mode); break;
         case 'O'*256+'4': v = onoff(fsed_mode); break;
         case 'O'*256+'5': v = onoff(pause_mode); break;
         case 'O'*256+'6': v = onoff(user.uFlags & UFLAG_HOTKEYS); break;
         case 'O'*256+'7': v = "Off"; break;
         case 'O'*256+'8': v = user.forwardTo[0] ? user.forwardTo : "Off"; break;
         case 'O'*256+'9': v = onoff(ansi_mode || avatar); break;
         case 'P'*256+'A':
            /* the prompt waits by itself (ProBoard adds a TAB to it): not a second time */
            io << S_PRESS_ENTER_TO_CONTINUE;
            if(!strchr(S_PRESS_ENTER_TO_CONTINUE, '\t')) io.wait('\r');
            io << "\r\n"; pbx_paused = true; return 3;
         case 'P'*256+'C': v = user.timesCalled ? num(long(user.msgsPosted * 100 / user.timesCalled)) + "%" : "0%"; break;
         case 'P'*256+'D': case 'P'*256+'N': v = user.dataPhone; break;
         case 'P'*256+'S': v = num(long(user.msgsPosted)); break;
         case 'P'*256+'V': v = user.voicePhone; break;
         case 'P'*256+'W': v = ""; break;                                  /* never shown */
         case 'Q'*256+'D': case 'Q'*256+'U': v = "0"; break;
         case 'R'*256+'N': v = user.name; break;
         case 'S'*256+'1': case 'S'*256+'2': case 'S'*256+'3': v = ""; break;
         case 'S'*256+'C': v = num(totalcalls); break;
         case 'S'*256+'L': v = num(user.level); break;
         case 'S'*256+'N': v = cfg.sysopname; break;
         case 'S'*256+'X': v = user.sex == 2 ? "Female" : "Male"; break;
         case 'T'*256+'A': v = num(user.tbTimeDeposited); break;
         case 'T'*256+'B': v = num(user.tbTimeBalance); break;
         case 'T'*256+'C': v = num(long(user.timesCalled)); break;
         case 'T'*256+'D': v = "0"; break;
         case 'T'*256+'I': v = form("%02d:%02d", tt[0], tt[1]); break;
         case 'T'*256+'K': v = num(long(user.kbToday)); break;
         case 'T'*256+'O': v = num(timer.online()); break;
         case 'T'*256+'T': v = num(long(user.totalTimeUsed)); break;
         case 'T'*256+'U': v = num(num_users); break;
         case 'U'*256+'A': v = num(age()); break;
         case 'U'*256+'B': v = datestr(user.birthDate); break;
         case 'U'*256+'C': v = "1"; break;
         case 'U'*256+'K': v = num(long(user.kbUploaded)); break;
         case 'U'*256+'L': v = num(long(user.numUploads)); break;
         case 'U'*256+'N': v = user.alias[0] ? user.alias : user.name; break;
         case 'U'*256+'U': v = num(user_recnr + 1); break;
         case 'V'*256+'R': v = std::string("PB-X ") + PBX_VERSION; break;
         case 'Z'*256+'P': v = user.address3; break;
         default: return 0;
      }
      value(v);
      return 3;
   }

   if(c != '|') return 0;
   int a = s[1], b = s[2];

   /* PB-X: Mystic's template codes.  |&0-|&9 |&A-|&E: a value the running
      function filled in (prompt info); |!1-|!9: remember where this is on
      the screen and the colour here (screen info) */
   if(a == '&' && b && (isdigit(b) || (toupper(b) >= 'A' && toupper(b) <= 'E')))
   {
      int n = isdigit(b) ? b - '0' : toupper(b) - 'A' + 10;
      value(pbx_prompt_info[n]);
      return 3;
   }
   if(a == '!' && b >= '1' && b <= '9')
   {
      PbxScreenInfo& si = pbx_screen_info[b - '0'];
      si.x = SCREEN.getX(); si.y = SCREEN.getY(); si.attr = SCREEN.attrib(); si.set = true;
      return 3;
   }
   if(!b) return 0;

   /* formatting of the next value */
   if(a == '$' && strchr("CLRTclrDX", b) && isdigit((unsigned char)s[3]) && isdigit((unsigned char)s[4]))
   {
      int n = (s[3] - '0') * 10 + (s[4] - '0');
      bool withChar = strchr("clrDX", b) != NULL;
      if(withChar && !s[5]) return 0;
      if(b == 'D' && pbx_mc_cols() < 80) n = std::min(n, pbx_mc_cols() - 1);   /* a rule for 80 columns: one line here too */
      if(b == 'D') { put(std::string(size_t(n), s[5])); return 6; }
      if(b == 'X') return 0;                                        /* io.cpp does |$X (it knows the column) */
      fmt.type = char(b); fmt.width = n; fmt.fill = withChar ? s[5] : ' ';
      return withChar ? 6 : 5;
   }
   if(a == 'P' && b == 'D') { fmt.pad = true; return 3; }

   /* programs: |PX..| |JS..| |PY..| |MX..| |DX..| */
   if((a == 'P' && b == 'X') || (a == 'J' && b == 'S') || (a == 'P' && b == 'Y') || (a == 'M' && b == 'X') || (a == 'D' && b == 'X'))
   {
      const char *e = strchr(s + 3, '|');
      if(!e || e == s + 3 || e - (s + 3) > 200) return 0;
      runCode(a, b, std::string(s + 3, size_t(e - (s + 3))));
      return int(e - s) + 1;
   }

   /* Mystic |DF<file>| : show a display file (name without extension;
      .ANS/.ASC/.RIP as the caller's terminal needs) */
   if(a == 'D' && b == 'F')
   {
      const char *e = strchr(s + 3, '|');
      if(!e || e == s + 3 || e - (s + 3) > 79) return 0;
      std::string fn(s + 3, size_t(e - (s + 3)));
      size_t dot = fn.rfind('.');
      if(dot != std::string::npos && fn.find_first_of("/\\", dot) == std::string::npos) fn.resize(dot);
      showansascrip((char *)fn.c_str());
      return int(e - s) + 1;
   }

   /* |AN<name>| : NAME.ANM moves until a key is pressed (pbx_anim.cpp) */
   if(a == 'A' && b == 'N')
   {
      const char *e = strchr(s + 3, '|');
      if(!e || e == s + 3 || e - (s + 3) > 60) return 0;
      std::string n(s + 3, size_t(e - (s + 3)));
      if(n.find_first_of(" \r\n") != std::string::npos) return 0;
      if(!pbx_caller_text) pbx_anim_start(n);
      return int(e - s) + 1;
   }

   /* TAP+: |TP<command>| (any TAP+ command, e.g. |TPimgshow;logo.png|) */
   if(a == 'T' && b == 'P')
   {
      const char *e = strchr(s + 3, '|');
      if(!e || e == s + 3 || e - (s + 3) > 2000) return 0;
      pbx_tapplus(std::string(s + 3, size_t(e - (s + 3))));
      return int(e - s) + 1;
   }

   /* sound, pictures */
   if((a == 'A' && b == 'U') || (a == 'A' && b == 'M') || (a == 'I' && b == 'G'))
   {
      const char *e = strchr(s + 3, '|');
      if(!e || e == s + 3 || e - (s + 3) > 300) return 0;
      std::string arg(s + 3, size_t(e - (s + 3)));
      if(a == 'I') picture(arg);
      else if(b == 'U') sound(arg);
      else if(ansi_mode && !pbx_petscii) put("\x1b[M" + arg + "\x0e");
      return int(e - s) + 1;
   }

   /* boxes */
   if(a == '#' && strchr("BIX", b)) { int n = boxCode(s + 1); return n ? n + 1 : 0; }
   if(a == '#' && b == 'V' && s[3] == '#') return popupV(s);       /* PB-X: Mystic pop-ups */
   if(a == '#' && b == 'Y' && s[3] == '#') return popupY(s);
   if(a == '#' && b == 'H' && s[3] == '#') return popupH(s);

   /* one character / hex byte */
   if(a == 'C' && b == 'H' && s[3]) { io << s[3]; return 4; }
   if(a == 'H' && b == 'X' && isxdigit((unsigned char)s[3]) && isxdigit((unsigned char)s[4]))
   {
      char h[3] = { s[3], s[4], 0 };
      io << char(strtol(h, NULL, 16));
      return 5;
   }

   /* flags */
   if((a == 'F' && (b == 'L' || b == 'D')))
   {
      std::string v;
      if(!flagCode(b, s + 3, v)) return 0;
      value(v);
      return 5;
   }

   /* input fields */
   if(a == '-' && (b == 'Y' || b == 'N')) { pbx_ask_default = b == 'Y' ? 1 : 0; return 3; }
   if((a == 'I' && (b == 'F' || b == 'B'))) return 3;
   if(a == 'I' && (b == 'N' || b == 'S') && isdigit((unsigned char)s[3]) && isdigit((unsigned char)s[4]))
   {
      if(b == 'S') pbx_read_max = (s[3] - '0') * 10 + (s[4] - '0');
      return 5;
   }
   if(a == 'R' && b == 'P' && isdigit((unsigned char)s[3]) && isdigit((unsigned char)s[4]))
   {
      linecounter((s[3] - '0') * 10 + (s[4] - '0'));
      return 5;
   }

   /* terminal: iCE colours, fonts (SyncTERM / CTerm sequences) */
   if(a == 'C' && (b == 'Y' || b == 'N')) { if(ansi_mode) put(b == 'Y' ? "\x1b[?33h" : "\x1b[?33l"); return 3; }
   if(a == 'S' && b == 'F' && isdigit((unsigned char)s[3]) && isdigit((unsigned char)s[4]))
   {
      if(ansi_mode) put(form("\x1b[0;%d D", (s[3] - '0') * 10 + (s[4] - '0')));
      return 5;
   }
   if((a == 'T' && b == 'F') || (a == 'L' && b == 'F')) { if(ansi_mode) put("\x1b[0;0 D"); return 3; }
   if((a == 'C' && b == 'D') || (a == 'L' && b == 'C')) { if(ansi_mode) put("\x1b[?33l"); return 3; }

   /* screen / cursor */
   static byte savedAttr = 7;
   if(a == 'B' && b == 'S') { put("\b \b"); return 3; }
   if(a == 'S' && b == 'A') { savedAttr = SCREEN.attrib(); return 3; }
   if(a == 'R' && b == 'A') { if(ansi_mode || avatar) io.fullcolor(savedAttr); return 3; }
   if(a == 'S' && b == 'S') { if(ansi_mode) put("\x1b[s"); return 3; }
   if(a == 'R' && b == 'S') { if(ansi_mode) put("\x1b[u"); return 3; }
   if(a == 'P' && b == 'B') { io.clearinput(); return 3; }
   if(a == 'P' && b == 'E') { io.wait('\r'); return 3; }
   if(a == 'A' && b == 'A') return 3;
   if((a == 'A' && b == 'O') || (a == 'P' && b == 'O')) return 3;    /* ProBoard's own ^B/^C/^E do this */
   if(a == 'C' && b == 'L') { io.cls(); return 3; }
   if(a == 'C' && b == 'R') { io << '\n'; return 3; }
   /* PB-X: |NL = a new line only when the cursor isn't at column 1 (Mystic's
      rcspause does this before the pause prompt) */
   if(a == 'N' && b == 'L') { if(SCREEN.getX() > 1) io << '\n'; return 3; }
   if(a == 'B' && b == 'E') { io << '\x07'; return 3; }
   if(a == 'P' && b == 'I') { io << '|'; return 3; }
   if(a == 'X' && b == 'X') return 3;
   if(a == 'D' && b == 'E') { io.flush(); pbx_delay(500); return 3; }
   if(a == 'P' && b == 'A')                     /* the prompt waits by itself (ProBoard adds a TAB) */
   {
      io << S_PRESS_ENTER_TO_CONTINUE;
      if(!strchr(S_PRESS_ENTER_TO_CONTINUE, '\t')) io.wait('\r');
      io << "\r\n"; pbx_paused = true; return 3;
   }
   if(a == 'P' && b == 'N') { pbx_mc_key(); pbx_paused = true; return 3; }          /* any key, as Mystic; a help screen that did this has waited */

   /* Renegade-style theme colours |T0-|T9 (PBX.INI [Codes] ThemeColors) */
   if(a == 'T' && isdigit(b))
   {
      std::string tc = setting("ThemeColors", "0F 03 0D 0B 09 0E 1F 0C 8C 0A");
      int i = b == '0' ? 9 : b - '1';
      if(int(tc.size()) >= i * 3 + 2)
      {
         char h[3] = { tc[size_t(i * 3)], tc[size_t(i * 3 + 1)], 0 };
         if(ansi_mode || avatar) io.fullcolor(byte(strtol(h, NULL, 16)));
      }
      return 3;
   }

   /* values */
   std::string v;
   if(mysticValue(a, b, v)) { value(v); return 3; }
   (void)file;
   return 0;
}
