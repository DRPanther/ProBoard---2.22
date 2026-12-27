#include <vector>
#include <string>
#define Use_MsgBase
#define Use_TagList
#define Use_LinkedList

#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <tswin.hpp>
#include <time.h>
#include <io.h>
#include <dos.h>
#include "proboard.hpp"
#include "pbx_anim.hpp"
#include "pbx_lang.hpp"
#include "session.hpp"
#include "pbx_platform.h"

// PB-X: display speed (|DI##): characters per second, 0 = full speed

// PB-X: colour change from a pipe code (ANSI/Avatar callers only)
static void pipe_color(byte attr)
{
   if(ansi_mode || avatar) io.fullcolor(attr);
}

// PB-X: Mystic cursor codes |[A## |[B## |[C## |[D## |[X## |[Y## |[K |[0 |[1.
//       'code' is the letter, n the number (-1 when the code takes none).
//       Returns the ANSI to send ("" on a non-ANSI terminal).
static String pipe_cursor(int code, int n)
{
   if(!ansi_mode) return "";
   switch(code)
   {
      case 'A': return form("\x1b[%dA", n);
      case 'B': return form("\x1b[%dB", n);
      case 'C': return form("\x1b[%dC", n);
      case 'D': return form("\x1b[%dD", n);
      case 'X': return form("\x1b[%dG", n);
      case 'Y': return form("\x1b[%dd", n);
      case 'K': return "\x1b[K";
      case '0': return "\x1b[?25l";
      case '1': return "\x1b[?25h";
   }
   return "";
}

static bool pipe_cursor_takes_number(int code) { return strchr("ABCDXY", code) != NULL; }

static long baud_cps   = 0;
static unsigned long baud_sent = 0;
static uint32_t baud_start = 0;

#include "fossil.hpp"
#include "pbx_codes.hpp"
#include "pbx_settings.hpp"
#include "pbx_msgc.hpp"

static String align_string(char *s , int width , int alignment);

static void near
nocarrier()
{
   if(ignore_carrier) return;

   dword ticks = clockticks();

   for(;clockdiff(ticks)<10;)   // Check for 1/2 second
   {
      msleep(100);

      if(fos_carrier(io.port)) return;
   }

   LOG("Carrier lost!");

   exit_proboard();
}

static byte conversion[256];

void
fossilio::init(int p,long b)
{
   byte baudcode;

   for(int i=0;i<256;i++) conversion[i]=i;

   conversion[(byte)'Ú']='+';
   conversion[(byte)'Ã']='+';
   conversion[(byte)'À']='+';
   conversion[(byte)'Â']='+';
   conversion[(byte)'Å']='+';
   conversion[(byte)'Á']='+';
   conversion[(byte)'¿']='+';
   conversion[(byte)'´']='+';
   conversion[(byte)'Ù']='+';
   conversion[(byte)'É']='+';
   conversion[(byte)'Ë']='+';
   conversion[(byte)'»']='+';
   conversion[(byte)'Ì']='+';
   conversion[(byte)'Î']='+';
   conversion[(byte)'¹']='+';
   conversion[(byte)'È']='+';
   conversion[(byte)'Ê']='+';
   conversion[(byte)'¼']='+';
   conversion[(byte)'Ö']='+';
   conversion[(byte)'Ò']='+';
   conversion[(byte)'·']='+';
   conversion[(byte)'Ç']='+';
   conversion[(byte)'×']='+';
   conversion[(byte)'¶']='+';
   conversion[(byte)'Ó']='+';
   conversion[(byte)'Ð']='+';
   conversion[(byte)'½']='+';
   conversion[(byte)'Õ']='+';
   conversion[(byte)'Ñ']='+';
   conversion[(byte)'¸']='+';
   conversion[(byte)'Æ']='+';
   conversion[(byte)'Ø']='+';
   conversion[(byte)'µ']='+';
   conversion[(byte)'Ô']='+';
   conversion[(byte)'Ï']='+';
   conversion[(byte)'¾']='+';
   conversion[(byte)'Í']='-';
   conversion[(byte)'Ä']='-';
   conversion[(byte)'³']='|';
   conversion[(byte)'º']='|';
   conversion[(byte)'Û']='#';
   conversion[(byte)'û']='*';
   conversion[(byte)'']='^';
   conversion[(byte)'']='v';
   conversion[(byte)'°']='#';
   conversion[(byte)'±']='#';
   conversion[(byte)'²']='#';

   port=p;
   baud=b;
   stopenabled=0;
   show_local  = TRUE;
   show_remote = TRUE;
   more_func = NULLFUNC;

   inputbuffer.clear();

   if(baud) fos_init(port);

   if(outputBuffer == NULL)
      outputBuffer = new byte[cfg.IObuffersize];

   bufferPtr = 0;

   SCREEN.disableCursor();
}

void
fossilio::clearinput()
{
   fos_purgeinput(port);
}

fossilio::~fossilio()
{
   cooldown();

   if(outputBuffer != NULL)
      delete [] outputBuffer;
}

void fossilio::cooldown()
{
   if(baud && baud != 65535L)
   {
      fos_purgeoutput(port);
      fos_deinit(port);
   }
}

byte
fossilio::readkey()
{
   if(KB.hit())
   {
      KEY key=KB.get();
      if(key>256)
      {
         sysopkey(key);
         return 0;
      }
      else
      {
         external=0;
         pbx_anim_key();
         timer.clearinactivity();          // PB-X: any key, wherever it is read
         return (byte)key;
      }
   }

   static dword prevticks = 0;

   if(clockdiff(prevticks)>90)
   {
      static int inchatreq=0;

      prevticks = clockticks();

      timer.check();

      if(!access(form("%sDOWN.%d",syspath,node_number),0))
      {
         io << S_SYSTEM_GOING_DOWN;

         LOG("Going down on external request");

         File f;
         f.open(form("%sISDOWN.%d",syspath,node_number),fmode_create|fmode_write);
         f.close();

         exit_proboard(100);
      }

      if(!inchatreq && cfg.numnodes>1 && !chatflag)
      {
         user_online uo;
         int cht=uo.check_chat();

         if(cht)
         {
            inchatreq=1;
            uo.read(cht);
            io << "\n\n" << S_USER_REQUESTS_CHAT(uo.name,form("%d",cht));

            if(ask(1))
            {
               uo.setstatus(UO_CHATTING);

               io << "\n\n" << S_MULTILINE_CHAT_STARTED;

               multilinechat(cht);

               io << "\n\n" << S_MULTILINE_CHAT_ENDED << "\n\n" << S_PRESS_ENTER_TO_CONTINUE;

               uo.setstatus(UO_BROWSING);
            }
            else
            {
               uo.setstatus(UO_BUSY);
            }

            inchatreq=0;
         }
      }
   }

   if(!baud) return 0;

   FOS_STATUS status = fos_status(port);

   if(!status_carrier(status)) nocarrier();

   if(status_byteready(status))
   {
      external = 1;
      pbx_anim_key();
      timer.clearinactivity();             // PB-X
      return fos_getch(port);
   }
   pbx_anim_tick();                  // PB-X: |AN..| prompts

   return 0;
}

/* PB-X: the screen PB-X keeps in memory (where the cursor is, what pop-ups
   cover) gets the size of the caller's: it was 80 x 24 for everyone, so on a
   40 x 50 screen everything below row 24 was wrong.  Not when it is shown on
   a console */
void
pbx_fit_screen()
{
   static int cols = 0, rows = 0;
   if(tsw_refresh || !pbx_session_console || pbx_session_console->socketHandle() == -1) return;
   int c = pbx_session_console->termCols(), r = pbx_session_console->termRows();
   if(c == cols && r == rows) return;
   cols = c; rows = r;
   if(c < 20 || c > 250) c = 80;
   if(r < 10 || r > 98)  r = r > 98 ? 98 : 25;
   tsw_hsize = c;
   tsw_vsize = r + 1;                        // the last row was the sysop's status line
   SCREEN.change(1, 1, c, r);
}

void
fossilio::flush()
{
   pbx_fit_screen();
   SCREEN.placeCursor();

   if(bufferPtr)
   {
      for(;;)
      {
         FOS_STATUS s = fos_status(port);

         if(!(s & FSTAT_CARRIER)) nocarrier();

         word x = fos_sendblock(port,outputBuffer,bufferPtr);

         if(x >= bufferPtr) break;

         bufferPtr -= x;

         memmove( outputBuffer , &outputBuffer[x] , bufferPtr);
      }

      bufferPtr = 0;
   }
}

fossilio&
fossilio::operator<<(char c)
{
   if(c=='\f' && !cls_mode && user_recnr>=0 && !SCREEN.inEscape()) return *this;

   if(c=='\f' && !SCREEN.inEscape())
   {
      color(COLOR_WHITE);
      linecounter(0);
   }

   if(c=='\n' && !SCREEN.inEscape()) (*this) << '\r';

   if(no_ibm) c=conversion[(byte)c];

   if(byte(c) == byte(255))
   {
      flush();

      return *this;
   }

   pbx_anim_output();
   if(baud && show_remote)
   {
      if(cfg.IObuffersize == 1)
      {
         for(;;)
         {
            FOS_STATUS s = fos_status(port);

            if(!(s & FSTAT_CARRIER)) nocarrier();

            if(s & FSTAT_BUFEMPTY) break;
         }

         fos_send(port,c);
      }
      else
      {
         outputBuffer[bufferPtr++] = c;

         if(bufferPtr == cfg.IObuffersize) flush();
      }
   }

   if(show_local) SCREEN << c;

   return *this;
}

fossilio&
fossilio::operator<<(char *s)
{
   send(s);

   return *this;
}

byte
fossilio::send(char *str,char *hotkeys_in)
{
   char hk[256], *hotkeys = NULL;     // PB-X: upper-case a copy (literals)
   if(hotkeys_in)
   {
      strncpy(hk, hotkeys_in, sizeof hk - 1);
      hk[sizeof hk - 1] = '\0';
      hotkeys = hk;
      strupr(hotkeys);
   }

   int  str_mode = 0;                    // PB-X: OSC / APC / DCS strings go out as they are
   bool str_esc  = false;

   for(;*str;str++)
   {
      byte c=0;

      if(str_mode)
      {
         (*this) << (*str);
         if((*str == '\\' && str_esc) || (*str == 7 && str_mode == ']')) str_mode = 0;
         str_esc = (*str == 27);
         continue;
      }
      if(*str == 27 && str[1] && strchr("]_P^X", str[1]))
      {
         str_mode = str[1];
         str_esc = false;
         (*this) << (*str) << str[1];
         str++;
         continue;
      }

      if(SCREEN.inEscape())
      {
         (*this) << (*str);

         continue;
      }

      if(stopenabled || hotkeys)
         c = toupper(readkey());

      if(hotkeys && c)
         if(strchr(hotkeys,c))
         {
            return c;
         }

      if(c=='S')
      {
         stopped = TRUE;
         flush();

         return 1;
      }

      if(c=='P')
         wait("P\r");

      c = *str;

      // PB-X: pipe colours and information codes in prompts and other
      //       text (no clear/pause/delay codes here: see sendfile)
      if(c=='|' && str[1] && str[2])
      {
         int a = str[1], b = str[2];
         if(a>='0' && a<='9' && b>='0' && b<='9' && (a-'0')*10+(b-'0') < 32)
         {
            int n = (a-'0')*10 + (b-'0');
            byte cur = SCREEN.attrib();
            pipe_color(n < 16 ? byte((cur & 0xF0) | n) : n < 24 ? byte((cur & 0x0F) | ((n-16) << 4)) : byte((cur & 0x0F) | ((n-24) << 4) | 0x80));
            str += 2;
            continue;
         }
         if(a=='[' && strchr("ABCDXYK01", b))
         {
            int n = -1, used = 2;
            if(pipe_cursor_takes_number(b))
            {
               if(isdigit((unsigned char)str[3]) && isdigit((unsigned char)str[4])) { n = (str[3]-'0')*10 + (str[4]-'0'); used = 4; }
               else used = 0;
            }
            if(used)
            {
               String v = pipe_cursor(b, n);
               for(const char *p = v; *p; p++) (*this) << *p;
               str += used;
               continue;
            }
         }
         if(a=='$' && b=='X' && isdigit((unsigned char)str[3]) && isdigit((unsigned char)str[4]) && (byte)str[5] >= ' ')
         {                                      // PB-X: |$X##C in prompts too: C up to column ##
            int n = (str[3]-'0')*10 + (str[4]-'0');
            if(pbx_mc_cols() < 80) n = min(n, pbx_mc_cols() - 1);
            n -= SCREEN.getX() - 1;
            for(int i = 0; i < n; i++) (*this) << str[5];
            str += 5;
            continue;
         }
         if(a=='D' && b=='F')                   // |DFname| shows a display file
         {
            const char *end = strchr(str + 3, '|');
            if(end && end - (str + 3) > 0 && end - (str + 3) < 80 && pbx_code_allowed(str))
            {
               char fn[81];
               memcpy(fn, str + 3, size_t(end - (str + 3)));
               fn[end - (str + 3)] = 0;
               showansasc(fn);
               str = (char *)end;
               continue;
            }
         }
      }
      // PB-X: every other Mystic |XX code, Renegade %XX and the program
      //       codes, in prompts too (pbx_codes.cpp)
      if(c=='|' || c=='%')
      {
         int used = pbx_mci(str, false);
         if(used > 0) { str += used - 1; continue; }
      }

      if(c=='\t')
      {
         wait('\r');

         continue;
      }

      if(c == 26)
      {
         fullcolor(*(++str));
         continue;
      }

      if(c<8 && c>0)
      {
         color(c);

         continue;
      }

      if(c == 24 || c == 25)
      {
         if(!pbx_code_allowed(str)) continue;      // PB-X: only from the sysop's own text
         int l = int((byte)*(str+1));
         char *fname = new char[l+1];
         strncpy(fname,str+2,l);
         fname[l] = '\0';

         if(c == 24)
            run_sdkfile(fname);
         else
            showansasc(fname);

         str += l+1;

         delete [] fname;

         continue;
      }

      if(c<0x18 && c>0x10 && c!=0x16)
      {
         color((c-0x10)|0x80);
      }
      else
      {
         (*this) << c;
      }
   }

 return 0;
}

#pragma warn -def

const int ALIGN_LEFT   = 0,
          ALIGN_RIGHT  = 1,
          ALIGN_CENTER = 2;

byte
fossilio::sendfile(char *fn,char *hotkeys)
{
   /* PB-X: a file that shows itself (|DFNAME| in NAME.ANS), or files that show
      each other: once is enough.  It ran until the stack was full and the
      node crashed (Shadow Moon's login, 12-24) */
   static std::vector<std::string> showing;
   for(const std::string& x : showing)
      if(!stricmp(x.c_str(), fn) || showing.size() > 12)
      {
         LOG(1, "Display file %.100s shows itself: skipped", fn);
         return 0;
      }
   struct Inside { Inside(const char *n) { showing.push_back(n); } ~Inside() { showing.pop_back(); } } inside(fn);

bool fflag  = FALSE,
     kflag  = FALSE,
     moreok = TRUE,
     stopok = TRUE,
     avt_compr = FALSE;

int alignment = ALIGN_LEFT;

String str;

if(rip_mode && (!show_local || !show_remote))
{
   moreok = FALSE;
   stopok = FALSE;
}

static char *on_string = "ON " , *off_string = "OFF";

int fieldwidth;
byte avt_compr_char = '\0';

// PB-X: per-size screens - NAME.C40.ANS for a caller narrower than 80
//       columns, NAME.C132.ANS for 132 or more (Mystic's name.c40.ans);
//       otherwise (or if there is none) NAME.ANS as before
File f;
std::string dbg_used;                       // PB-X debug: the file actually shown
{
   int cols = pbx_session_console ? pbx_session_console->termCols() : 80;
   const char *size = cols < 80 ? "C40" : cols >= 132 ? "C132" : NULL;
   const char *dot = strrchr(fn, '.');
   const char *sep = strrchr(fn, '\\');
   if(size && dot && (!sep || dot > sep))
   {
      std::string sized = std::string(fn, dot - fn) + "." + size + dot;
      if(!f.open(sized.c_str(), fmode_read, 1024))
      {
         std::string alt = sized;
         if(pbx_lang_fallback(alt, pbx_text_dirs) && f.open(alt.c_str(), fmode_read, 1024)) dbg_used = alt;
      }
      else dbg_used = sized;
   }
}
if(!f.opened() && f.open(fn,fmode_read,1024)) dbg_used = fn;
baud_cps = 0;                                          // PB-X: each file starts at full speed
if(!f.opened())
{
   std::string alt = fn;                       // PB-X: language fallback
   if(!pbx_lang_fallback(alt, pbx_text_dirs) || !f.open(alt.c_str(), fmode_read, 1024))
   {
      if(pbx_debug_on()) pbx_debug("display %s: not found (no language fallback either)", fn);
      return 2;
   }
   dbg_used = alt;
}
if(pbx_debug_on()) pbx_debug("display %s: showing %s", fn, dbg_used.c_str());

// PB-X: ANSI/ASCII screens end at Ctrl-Z; what follows is the SAUCE record
//       (title, author ...), which DOS terminals never showed
bool eof_at_ctrlz = FALSE;
{
   const char *dot = strrchr(fn, '.');
   if(dot && (!stricmp(dot, ".ANS") || !stricmp(dot, ".ASC"))) eof_at_ctrlz = TRUE;
}

char hk[256];                         // PB-X: upper-case a copy (literals)
if(hotkeys)
{
   strncpy(hk, hotkeys, sizeof hk - 1);
   hk[sizeof hk - 1] = '\0';
   hotkeys = hk;
   strupr(hotkeys);
}

linecounter(0);

int  str_mode = 0;                     // PB-X: inside ESC ] / _ / P ... string (its letter)
bool str_esc  = false;
bool stop_asked = false;
for(;;)
   {
   byte c=toupper(readkey());
   if(hotkeys && c) if(strchr(hotkeys,c))
   {
      return c;
   }
   if((c=='S' || c==' ') && stopok) stop_asked = true;   // PB-X: the space bar stops too
   if(stop_asked && !SCREEN.inEscape() && !str_mode)   // PB-X: not in the middle of an escape sequence / string
	 {
	 stopped=1;
    if(ansi_mode) (*this) << "\x1b[0m";                // PB-X: don't leave the file's colours behind
    flush();
	 return 1;
	 }
   if(c=='P') wait("\rP");

   int x=f.readByte();
   if(x<0) break;
   if(x==0x1A && eof_at_ctrlz && !avt_compr && !fflag && !kflag) break;   // PB-X

   // PB-X: OSC / APC / DCS / PM / SOS strings (ESC ] _ P ^ X ... ESC \) go
   //       out as they are: SyncTERM / TAP / TAP+ sound and pictures, fonts.
   //       Nothing in them is a code.
   if(str_mode)
   {
      (*this) << char(x);
      if((x == '\\' && str_esc) || (x == 7 && str_mode == ']')) str_mode = 0;
      str_esc = (x == 27);
      continue;
   }
   if(x == 27 && !avt_compr && !fflag && !kflag)
   {
      long here = f.pos();
      int n = f.readByte();
      if(n >= 0 && strchr("]_P^X", n))
      {
         (*this) << char(27) << char(n);
         str_mode = n;
         str_esc = false;
         continue;
      }
      f.seek(here);
   }

   // PB-X: Mystic / Renegade pipe codes (|00-|23 colours, |DI## speed,
   //       |UN |BN |DA ... information codes).  Only known codes are
   //       taken; anything else after a '|' is shown as it is.
   if(x=='|' && !avt_compr && !fflag && !kflag && !SCREEN.inEscape())
   {
      long here = f.pos();
      int a = f.readByte(), b = f.readByte();
      bool done = true;

      if(a>='0' && a<='9' && b>='0' && b<='9')
      {
         int n = (a-'0')*10 + (b-'0');
         byte cur = SCREEN.attrib();
         if(n < 16)       pipe_color(byte((cur & 0xF0) | n));     // the background stays, a bright one too
         else if(n < 24)  pipe_color(byte((cur & 0x0F) | ((n-16) << 4)));
         else if(n < 32)  pipe_color(byte((cur & 0x0F) | ((n-24) << 4) | 0x80));   // Mystic |24-|31: bright (iCE) / blinking
         else             done = false;
      }
      else if(a=='D' && b=='I')
      {
         int d1 = f.readByte(), d2 = f.readByte();
         if(d1>='0' && d1<='9' && d2>='0' && d2<='9')
         {
            static const long rates[] = { 300, 1200, 2400, 4800, 9600, 19200, 28800, 38400, 57600, 115200 };
            int n = (d1 - '0') * 10 + (d2 - '0');
            flush();
            baud_cps    = n ? rates[n / 10] / 10 : 0;     // characters per second
            baud_sent   = 0;
            baud_start  = pbx_ticks();
         }
         else done = false;
      }
      else if(a=='[' && b && strchr("ABCDXYK01", b))
      {
         int n = -1;
         if(pipe_cursor_takes_number(b))
         {
            int d1 = f.readByte(), d2 = f.readByte();
            if(d1>='0' && d1<='9' && d2>='0' && d2<='9') n = (d1-'0')*10 + (d2-'0');
            else done = false;
         }
         if(done) (*this) << (char *)pipe_cursor(b, n);
      }
      else if(a=='$' && (b=='D' || b=='X'))           // $D##C / $X##C: repeat C
      {
         int d1 = f.readByte(), d2 = f.readByte(), ch = f.readByte();
         if(d1>='0' && d1<='9' && d2>='0' && d2<='9' && ch >= ' ')
         {
            int n = (d1-'0')*10 + (d2-'0');
            if(pbx_mc_cols() < 80) n = min(n, pbx_mc_cols() - 1);      // a rule for 80 columns: one line
            if(b=='X') n -= SCREEN.getX() - 1;
            for(int i = 0; i < n; i++) (*this) << char(ch);
         }
         else done = false;
      }
      else if(a=='D' && b=='F')
      {
         char fn[81]; int n = 0, c;
         while((c = f.readByte()) >= 0 && c != '|' && c != '\r' && c != '\n' && n < 80) fn[n++] = char(c);
         fn[n] = 0;
         if(c == '|' && n)
         {
            long saved_cps = baud_cps; unsigned long saved_sent = baud_sent; uint32_t saved_start = baud_start;
            showansasc(fn);
            baud_cps = saved_cps; baud_sent = saved_sent; baud_start = saved_start;
         }
         else done = false;
      }
      else done = false;

      if(done) continue;
      f.seek(here);
   }

   // PB-X: every other Mystic |XX code, Renegade %XX / ^0-^9 and the
   //       program codes (pbx_codes.cpp)
   if((x=='|' || x=='%' || x=='^') && !avt_compr && !fflag && !kflag && !SCREEN.inEscape())
   {
      long here = f.pos();
      char buf[260];
      int n = 0, c;
      buf[n++] = char(x);
      while(n < 258 && (c = f.readByte()) >= 0) { buf[n++] = char(c); if(c == '\n' && n > 3) break; }
      buf[n] = 0;
      f.seek(here);
      int used = pbx_mci(buf, true);
      if(used > 0) { f.seek(here + used - 1); continue; }
   }

   if(baud_cps)                                         // PB-X: baud emulation
   {
      long due = long(baud_sent++) * 1000L / baud_cps;   // ms since the code
      long now = long(pbx_ticks() - baud_start);
      if(due > now + 15)
      {
         flush();
         pbx_delay(unsigned(due - now));
      }
   }

   byte input=(byte)x;

   if(avt_compr)
     {
      if(fflag || kflag)
        {
         if(!avt_compr_char)
           {
            avt_compr_char = input;
           }
          else
           {
            if(avt_compr_char=='@' || avt_compr_char=='#' || avt_compr_char=='%')
              {
               fieldwidth += input;

               switch(avt_compr_char)
                 {
                  case '@': alignment = ALIGN_LEFT;   break;
                  case '#': alignment = ALIGN_RIGHT;  break;
                  case '%': alignment = ALIGN_CENTER; break;
                 }
              }
            avt_compr = FALSE;
           }
        }
       else
        {
         avt_compr = FALSE;

         (*this) << char(25) << input;
        }

      continue;
     }

   if(SCREEN.inEscape())
     {
      (*this) << input;
      continue;
     }

   if(input == 0x19)
     {
      avt_compr = TRUE;
      avt_compr_char = '\0';
      continue;
     }

   if((fflag || kflag) && input=='.')      // PB-X: RemoteAccess's padding character
     {
      fieldwidth++;
      continue;
     }

   if((fflag || kflag) && (input=='@' || input=='#' || input=='%'))
     {
      fieldwidth++;

      switch(input)
         {
          case '@': alignment = ALIGN_LEFT;   break;
          case '#': alignment = ALIGN_RIGHT;  break;
          case '%': alignment = ALIGN_CENTER; break;
         }

      continue;
     }

   if(fflag)
      {
      switch(input)
        {
        case 'A': str = user.name;                                 break;
        case 'B': str = user.city;                                 break;
        case 'C': str = "";              break;                    // PB-X: was the password - never shown
        case 'D': str = user.dataPhone;                            break;
        case 'E': str = user.voicePhone;                           break;
        case 'F': str = user.lastDate.format("D MMM CCYY");        break;
        case 'G': str = user.lastTime.format("HH:MM:SS");          break;
        case 'H':
        case 'I':
        case 'J':
        case 'K': {
                    char s[33];
                    user.aFlags.flagstostr(s);
                    str = s;
                  } break;
        case 'L':  str = form("%d",user.credit);       break;
        case 'M':  str = form("%lu",user.msgsPosted);   break;
        case 'N':  str = form("%d",user.highMsgRead);  break;
        case 'O':  str = form("%u",user.level);        break;
        case 'P':  str = form("%lu",user.timesCalled);  break;
        case 'Q':  str = form("%lu",user.numUploads);   break;
        case 'R':  str = form("%lu",user.kbUploaded);   break;
        case 'S':  str = form("%lu",user.numDownloads); break;
        case 'T':  str = form("%lu",user.kbDownloaded); break;
        case 'U':  str = form("%ld",user.timeUsed);     break;
        case 'V':  str = form("%d",user.screenLength);  break;
        case 'W':  str = user_firstname;                           break;
        case 'X':  str = (ansi_mode?  on_string:off_string);       break;
        case 'Y':  str = (pause_mode? on_string:off_string);       break;
        case 'Z':  str = (cls_mode?   on_string:off_string);       break;
        case '0':  str = (fsed_mode?  on_string:off_string);       break;
        case '1':  str = user.alias;                               break;
        case '2':  str = (stack_mode? off_string:on_string);       break;
        case '3':  str = (no_ibm?     off_string:on_string);       break;
        case '4':  str = user.state;                               break;
        case '5':  str = user.birthDate.format("D MMM CCYY");      break;
        case '6':  str = user.expDate.format("D MMM CCYY");        break;
        case '7':  str = form("%d",int(user.expDate - Date(TODAY)));   break;
        case '8':  str = (avatar?     on_string:off_string);       break;
        case '9':  str = (avtplus?    on_string:off_string);       break;
        case '>':  str = user.forwardTo;                           break;
        case '<':  str = date_formats_long[user.dateFormat];       break;
        case '[':  str = form("%ld",long(download_limit)-user.kbToday);    break;
        case '!': if(timer.online()<download_delay) str = form("%d",download_delay-timer.online());
                                               else str = "0";
                  break;
        case '$':  str = user.address1;                            break;
        case '\'': str = user.address2;                            break;
        case '&':  str = user.address3;                            break;
        case '`': switch(user.sex)
                   {
                     case  1: str = S_MALE;    break;
                     case  2: str = S_FEMALE;  break;
                     default: str = S_UNKNOWN; break;
                   }
                   break;

        case '~':  str = form("%d",download_delay);    break;
        case ':':  str = user.firstDate.format("D MMM CCYY");        break;
        case '\"': str = user.country; break;
        case '*':  str = form("%d",user.fileGroup); break;
        case '+':  str = form("%d",user.msgGroup); break;
        case '(':  {
                     AreaGroup group;
                     File f(FileName(syspath,"FGROUPS.PB"));
                     f.seek(long(user.fileGroup-1) * sizeof(AreaGroup));
                     if(f.read(&group,sizeof(AreaGroup)) != sizeof(AreaGroup))
                        str = "";
                     else
                        str = group.name;
                   }
                   break;
        case ')':  {
                     AreaGroup group;
                     File f(FileName(syspath,"MGROUPS.PB"));
                     f.seek(long(user.msgGroup-1) * sizeof(AreaGroup));
                     if(f.read(&group,sizeof(AreaGroup)) != sizeof(AreaGroup))
                        str = "";
                     else
                        str = group.name;
                   }
                   break;
        case '=' : str = user.faxPhone;  break;
        case ']' : str = user.comment;   break;                // PB-X: RemoteAccess
        case '_' : str = form("%d",timer.left()); break;       // PB-X: RemoteAccess
        case '\\': str = user.language; break;
        case '^' : break;

        
        //------------  
        // New in v2.2
        //------------  

        case ';': str = ""; break;                               // PB-X: was the password (or ***) - never shown
        }

      (*this) << align_string(str, fieldwidth , alignment);

      fflag=0;
      continue;
      }

   if(kflag)
      {
      Date dd(TODAY);
      Time tt(NOW);

      str.clear();

      switch(input)
         {
         case 'A': str = form("%ld",totalcalls); break;
         case 'B': str = lastcaller.name; break;
         case 'C': str = form("%ld",msgbase.totalMsgs()); break;
         case 'D': str = form("%d",0/*minfo.low*/);   break;
         case 'E': str = form("%d",0/*minfo.high*/);  break;
         case 'F': str = form("%d",num_yells);   break;
         case 'G': str = days_full[dd.weekDay()]; break;
         case 'H': str = form("%d",num_users);   break;
         case 'I': str = tt.format("HH:MM");      break;
         case 'J': str = dd.format("DD MMM CCYY");break;
         case 'K': str = form("%d",timer.online());   break;
         case 'L': str = "0"; break;
         case 'M': str = form("%ld",user.timeUsed);   break;
         case 'N': str = "0"; break;
         case 'O': str = form("%d",timer.left());   break;
         case 'P': str = PBX_VERSION;        break;
         case 'Q': str = form("%d",time_limit);   break;
         case 'R': str = form("%ld",io.baud);   break;
         case 'S': str = days_short[dd.weekDay()];   break;
         case 'T': str = form("%d",download_limit);   break;
         case 'U': str = form("%d",nextevent.minutesleft()); break;
         case 'V': str = form("%02d:%02d",nextevent.start[0],nextevent.start[1]); break;
         case 'W': str = form("%d",node_number);   break;
         case 'X': LOG("Hangup from text file");
                   io.flush();
                   sleep(2);
                   exit_proboard();
         case 'Y': {
                   static char name[sizeof(((MsgArea*)0)->name) + 1];   // PB-X: ma is gone when str is shown
                   MsgArea ma;
                   if(ma.read(pbx_msg_area()))
                     str = strcpy(name, ma.name);
                   else
                     str = S_AREA_NONE;
                   } break;
         case 'Z': {
                   static char name[sizeof(((FileArea*)0)->name) + 1];
                   FileArea fa;
                   if(fa.read(user.fileArea))
                     str = strcpy(name, fa.name);
                   else
                     str = S_AREA_NONE;
                   } break;
         case '0': {
                    MsgArea ma;
                    ma.read(pbx_msg_area());
                    str = form("%ld",ma.numMsgs());
                   }
                   break;
         case '1': str = form("%d",pbx_msg_area()); break;
         case '2': str = form("%d",user.fileArea); break;
         // PB-X: the RemoteAccess codes ProBoard didn't have
         case '$': {                                           // callers today (BINLOG.PB)
                     File bl(FileName(syspath,"BINLOG.PB"));
                     BinLog b; long n = 0;
                     while(bl.opened() && bl.read(&b, sizeof b) == sizeof b) if(b.date == dd) n++;
                     str = form("%ld", n);
                   } break;
         case '&': str = form("%d", taglist.count()); break;
         case '\'': str = "0"; break;                          // KB tagged: not counted
         case '(': str = pb_curlang.name; break;
         case '/': clreol(); kflag = 0; continue;
         case '!':                                             // ^K!NAME| another text file
         case ']': {                                           // ^K]nnn language prompt nnn
                     char nm[81]; int n = 0, c;
                     if(input == '!')
                     {
                        while((c = f.readByte()) >= 0 && c != '|' && c != '\r' && c != '\n' && n < 80) nm[n++] = char(c);
                        nm[n] = 0;
                        if(c == '|' && n) { flush(); showansasc(nm); }
                     }
                     else
                     {
                        while(n < 3 && (c = f.readByte()) >= 0 && isdigit(c)) nm[n++] = char(c);
                        nm[n] = 0;
                        int i = atoi(nm);
                        if(n == 3 && i >= 0 && i < pb_num_lang) (*this) << pb_lang[i].s;
                     }
                     kflag = 0;
                     continue;
                   }
         case '[': {                                           // ^K[cc colour (hex)
                     int c1 = f.readByte(), c2 = f.readByte();
                     if(c1 >= 0 && c2 >= 0 && isxdigit(c1) && isxdigit(c2))
                     {
                        char h[3] = { char(c1), char(c2), 0 };
                        if(ansi_mode || avatar) fullcolor(byte(strtol(h, NULL, 16)));
                     }
                     kflag = 0;
                     continue;
                   }
         }

      (*this) << align_string(str, fieldwidth , alignment);

      kflag=0;
      continue;
      }
   fflag=kflag=fieldwidth=0;
   if(input<27)
    {
    switch(input)
       {
       case  1: wait('\r');
                break;
       case  2: stopok = FALSE;
                break;
       case  3: stopok = TRUE ;
                break;
       case  4: moreok = TRUE ;
                break;
       case  5: moreok = FALSE;
                break;
       case  6: fflag = 1;
                fieldwidth = 2;
                break;
       case 10: (*this) << input;
                if(moreok)
                  if(linecounter())
                  {
                     flush();
                     return 1;
                  }
                break;
       case 11: kflag=1;
                fieldwidth=2;
                break;
       case 17: break;                         // XON/XOFF
       case 19: break;                         // XON/XOFF
       case 23: sleep(1);
                break;
       case 24: {                              // PB-X: RemoteAccess ^X<command>| (only with
                                               //       PBX.INI [Codes] TextShells = Yes)
                  std::string cmd; int c;
                  while((c = f.readByte()) >= 0 && c != '|' && c != '\r' && c != '\n' && cmd.size() < 200) cmd += char(c);
                  if(c == '|' && !cmd.empty())
                  {
                     static int shells = -1;
                     if(shells < 0)
                     {
                        PbxSettings st; st.load(syspath);
                        std::string v = st.get("Codes", "TextShells", "No");
                        shells = !v.empty() && strchr("YyTt1", v[0]) ? 1 : 0;
                     }
                     if(shells) { flush(); shell((char *)cmd.c_str()); }
                     else LOG("^X%s| in a text file: text shells are off (PBX.INI [Codes] TextShells)", cmd.c_str());
                  }
                } break;
       case 26: break;                         // EOF
       default: kflag = fflag = FALSE;
                (*this) << input;
                break;
       }
    }
   else
    (*this) << input;
   }

   flush();

   return 0;
}

#pragma warn .def

byte
fossilio::wait()
{
 SCREEN.placeCursor();

 timer.check();
 timer.clearinactivity();

 flush();

 byte c;

 if(comstack.pollnext()) return comstack.getnext();

 redo:

 c = inputbuffer.getnext();

 if(c)
   {
    external = 0;
    return c;
   }

 while(!(c=readkey()))
   {
    static unsigned long ticks = clockticks();

    if(clockdiff(ticks)>90)      // Update info-window every 5 seconds.
      {
       update_display();
       ticks = clockticks();
      }

    if(inputbuffer.pollnext()) goto redo;
    timer.checkinactivity();
    pbx_idle();
   }

 return c;
}

void
fossilio::wait(char c)
{
   for(;;)
   {
      int k = toupper(wait());
      if(k == toupper(c)) return;
      if(c == '\r' && k == ' ') return;            // PB-X: Space ends a "press Enter" pause too (sysop 2026-12-23)
      // PB-X: Escape also ends a "press Enter" pause (sysop 2026-12-23); an
      //       arrow key's ESC [ A is swallowed whole, not read as menu keys
      if(c == '\r' && k == 27)
      {
         dword t = clockticks();
         byte n = 0;
         while(clockdiff(t) < 2 && !(n = readkey())) {}
         if(n == '[' || n == 'O')
         {
            for(t = clockticks(); clockdiff(t) < 2; )
            {
               byte m = readkey();
               if(!m) continue;
               if(isalpha(m) || m == '~') break;
               t = clockticks();
            }
            continue;                                   /* an arrow / function key: keep waiting */
         }
         return;
      }
   }
}

byte
fossilio::wait(char *s_in)
{
   char s[256];                       // PB-X: upper-case a copy; callers
   strncpy(s, s_in, sizeof s - 1);    //       pass string literals
   s[sizeof s - 1] = '\0';
   strupr(s);

   for(;;)
   {
      char k = toupper(wait());

      if(strchr(s,k)) return k;
   }
}

void
fossilio::drawfield(int max)
{
   int i;

   if(ansi_mode || avatar)
   {
      fullcolor((SCREEN.attrib()) & (0xF) | (cfg.promptColor<<4));
      if(S_INPUT_COLOR[0]) (*this) << S_INPUT_COLOR;       // PB-X: the theme's own (prompt INPUT_COLOR)

      if(!avatar)
      {
         for(i=0;i<max;i++) (*this) << ' ';
         (*this) << form("\x1b[%dD",max);
      }
      else
      {
         (*this) << char(25) << ' ' << char(max);

         if(avtplus)
         {
            (*this) << char(22) << char(25) << char(2)
                     << char(22) << char(5)  << char(max);
         }
         else
            for(i=0;i<max;i++) (*this) << '\b';
      }
   }
}

void
fossilio::read(char *s,int max,byte mode)
{
 char k;
 int i=0;

 if(pbx_read_max > 0) { if(pbx_read_max < max) max = pbx_read_max; pbx_read_max = 0; }   // PB-X: |IS##

 if(!(mode&READMODE_NOFIELD))
   drawfield(max);


 i=0;
 while((k=wait())!=13)
    {
     if(k==27 || k==10 || k==9) continue;
     if(k==8)
       {
        if(i>0)
          {
           i--;
           (*this) << "\b \b";
          }
       }
      else if(i<max && (isprint(k) || (k & 0x80)))
              {
               switch(mode & 7)
                 {
                  case READMODE_ALL    : break;
                  case READMODE_DIGITS : if(!isdigit(k)) continue;
                                         break;
                  case READMODE_UPFIRST: if(i==0 || s[i-1]=='.' ||  s[i-1]==' ' ||  s[i-1]=='-')
                                                k=toupper(k);
                                           else k=tolower(k);
                                         break;
                  case READMODE_UPALL  : k=toupper(k);
                 }
               s[i++]=k;
               if(mode &  READMODE_PWD) (*this) << cfg.pwdchar;
                                   else (*this) << k;
              }
    }

   io << '\r';
   s[i]='\0';

   if(avatar)
      (*this) << char(22) << char(1) << char(SCREEN.attrib()&0x0F);
   else
      if(ansi_mode) (*this) << "\x1b[40m";

   flush();
}

int
fossilio::read(int& i,int len)
{
   long l;
   int ret = read(l,(len<5)?len:5);

   if(ret >= 0) i = int(l);

   return ret;
}

int
fossilio::read(long& i,int len)
{
   char s[10];

   read(s,(len<10)?len:10,READMODE_DIGITS);
   if(!s[0]) return -1;

   i = atol(s);

   return 0;
}


void
fossilio::hangup()
{
   if(baud) fos_setdtr(port,0);
}

/* PB-X: Yes / No as a lightbar (Mystic's prompts 316 and 317): prompt 812 shows
   Yes picked, 813 No.  Left, Right, Tab and Space change it, Enter takes it;
   the letters (hotkeys of 010) answer at once.  -1 = no bar for this caller */
static int
ask_bar(int def)
{
   if(!ansi_mode || pbx_petscii || !*S_ASK_YES_BAR || !*S_ASK_NO_BAR) return -1;
   const char *keys = def ? K_ASK_YES_NO : K_ASK_NO_YES;
   if(strlen(keys) < 2) return -1;
   io << " ";
   int x = SCREEN.getX(), y = SCREEN.getY();
   byte a = SCREEN.attrib();
   int yes = def ? 1 : 0;
   for(bool draw = true;;)
   {
      if(draw)
      {
         io << form("\x1b[%d;%dH", y, x);
         io.fullcolor(a);
         io << (yes ? S_ASK_YES_BAR : S_ASK_NO_BAR) << char(0xFF);
         draw = false;
      }
      int k = pbx_mc_key();
      if(k == 13) break;
      if(k == MK_LEFT || k == MK_RIGHT || k == 9 || k == ' ') { yes = !yes; draw = true; continue; }
      int c = k < 256 ? toupper(k) : 0;
      if(c && (c == toupper((unsigned char)keys[0]) || c == toupper((unsigned char)keys[1])))
      {
         int want = c == toupper((unsigned char)keys[0]);
         if(want != yes)
         {
            yes = want;
            io << form("\x1b[%d;%dH", y, x);
            io.fullcolor(a);
            io << (yes ? S_ASK_YES_BAR : S_ASK_NO_BAR);
         }
         break;
      }
   }
   pbx_anim_key();                                        /* a moving bar stands still now */
   io.fullcolor(a);
   io << char(0xFF);
   return yes;
}

int
fossilio::ask(int def)
{
 int ret;
 String keys;

 if(pbx_ask_default >= 0) { def = pbx_ask_default; pbx_ask_default = -1; }   // PB-X: |-Y / |-N

 if(pbx_yn_answer >= 0)                     // PB-X: a |#Y box already answered it
 {
   ret = pbx_yn_answer;
   pbx_yn_answer = -1;
   return ret;
 }

 if((ret = ask_bar(def)) >= 0) return ret;   // PB-X

 if(def)
 {
   io  << S_ASK_YES_NO;
   keys = K_ASK_YES_NO;
 }
 else
 {
   io  << S_ASK_NO_YES;
   keys = K_ASK_NO_YES;
 }

 keys << '\r';

 char k = wait(keys);

 if(k == keys[0])
   ret = TRUE;
 if(k == keys[1])
   ret = FALSE;
 if(k == keys[2])
   ret = def;

 if(ret)
   (*this) << S_YES;
 else
   (*this) << S_NO;

 (*this) << char(0xFF);

 return ret;
}

void
fossilio::color(byte c)
{
   current_color=c;

   int blink=(int)(c & 0x80);
   c &= 0x7;

   if(avatar)
      {
      static char colors[] = { 0,4,2,6,1,5,3,7 };

      (*this) << char(22) << char(1);
      (*this) << char(colors[c]|8);
      if(blink) (*this) << char(22) << char(2);
      return;
      }

   if(!ansi_mode) return;

   String s("\x1b[0;1;3");

   s << (char)(c+'0');
   if(blink) s << ";5";
   s << 'm';

   for(int i=0;s[i];i++) (*this) << s[i];
}

void
fossilio::cls()
{
   (*this) << '\f' << char(0xFF);
}


void
fossilio::enablestop()
{
 stopenabled = 1;
 stopped = 0;
}

void
fossilio::disablestop()
{
 stopenabled = stopped = 0;
}

static
String
align_string(char *s , int width , int alignment)
{
    String ret_s;
    int i,j = width-strlen(s);

    if(strlen(s) >= width) return String(s);

    switch(alignment)
    {
        case ALIGN_LEFT   : for(i=0;i<width && s[i];i++) ret_s << s[i];
                            for(   ;i<width;i++) ret_s << ' ';
                            break;
        case ALIGN_CENTER : j = (width-strlen(s))/2;
        case ALIGN_RIGHT  : for(i=0 ; i<j ; i++) ret_s << ' ';
                            for(    ; i<width && s[i-j] ; i++) ret_s << s[i-j];
                            for(    ; i<width           ; i++) ret_s << ' ';
    }

    return ret_s;
}
