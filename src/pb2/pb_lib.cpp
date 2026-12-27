/*
 * pb_lib.cpp - ProBoard 2.x library functions (PB-X compatibility layer)
 *
 * The ProBoard 2.x PB_LIB source was lost; only its header survived (see
 * pb_lib.hpp).  The helper classes below follow ProBoard 3.0's
 * PBLIB, which kept them unchanged.  _User's conversion to and from the
 * RemoteAccess user files was rebuilt from real ProBoard 2.30 data:
 *
 *   - User flags that RemoteAccess has a bit for (ANSI, pause, clear
 *     screen, hotkeys ...) live in the USERS.BBS attribute bytes, mapped
 *     as ProBoard's own SHELL.CPP does; ProBoard-only flags go in
 *     USERSPB.BBS uFlags (the full-screen editor flag in both).
 *   - USERS.BBS strings are Pascal strings, its dates "MM-DD-YY" text.
 *   - USERSIDX.BBS holds RemoteAccess-style CRCs (see pb2_users.h).
 *
 * Writing a user changes only fields whose value changed; everything
 * ProBoard doesn't use (RemoteAccess-only bits, spare bytes) is kept as
 * it was in the file.
 */
#include "pbx_platform.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/entropy.h"
#include "mbedtls/md.h"
#include <string>
#include <filesystem>
#include <system_error>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "pb_lib.hpp"
#include "pb2_users.h"

/* ================================================================== */
/* AccessFlags: flag A = bit 31 ... flag 6 = bit 0                     */
/* ================================================================== */

bool AccessFlags::getflag(int n)   { return (v >> (32 - n)) & 1; }
void AccessFlags::setflag(int n)   { v |=  (uint32_t(1) << (32 - n)); }
void AccessFlags::clearflag(int n) { v &= ~(uint32_t(1) << (32 - n)); }

/* USERS.BBS (RemoteAccess) keeps the access flags the other way round:
   flag A = bit 0 ... flag 6 = bit 31.  ProBoard converts with swapbits()
   (SHELL.CPP).  Confirmed on the Shadowscope data: only flag 1 set on a
   user = 0x04000000 in USERS.BBS (bit 26 = 27th flag). */
static uint32_t
swap_flag_bits(uint32_t x)
{
   uint32_t y = 0;
   for(int i = 0; i < 32; i++) if(x & (uint32_t(1) << i)) y |= uint32_t(1) << (31 - i);
   return y;
}

void
AccessFlags::flagstostr(char *str)
{
   for(int i = 1; i <= 32; i++)
      *str++ = getflag(i) ? char(i > 26 ? i - 27 + '1' : i - 1 + 'A') : '-';

   *str = '\0';
}

/* ================================================================== */
/* CombinedType: bitmap of message areas 1-1000                        */
/* ================================================================== */

CombinedType::CombinedType() { memset(bits, 0xFF, sizeof(bits)); }

bool
CombinedType::connected(int n)
{
   if(n < 1 || n > 1000) return false;
   n--;
   return (bits[n / 8] >> (n % 8)) & 1;
}

void CombinedType::connect(int n)    { if(n >= 1 && n <= 1000) { n--; bits[n / 8] |=  uint8_t(1 << (n % 8)); } }
void CombinedType::disconnect(int n) { if(n >= 1 && n <= 1000) { n--; bits[n / 8] &= uint8_t(~(1 << (n % 8))); } }
void CombinedType::toggle(int n)     { if(connected(n)) disconnect(n); else connect(n); }

/* ================================================================== */
/* TimeFrame: 7 days x 48 half-hour periods                            */
/* ================================================================== */

TimeFrame::TimeFrame() { clear(); }

void TimeFrame::clear()  { memset(periods, 0x00, sizeof(periods)); }
void TimeFrame::setAll() { memset(periods, 0xFF, sizeof(periods)); }

static int period_of(Time& t) { return (t[0] * 60 + t[1]) / 30; }

bool
TimeFrame::enabled() const
{
   Date d(TODAY);
   Time t(NOW);
   return enabled(d, t);
}

bool TimeFrame::enabled(Time& t) const          { Date d(TODAY); return enabled(d, t); }
bool TimeFrame::enabled(Date& d, Time& t) const { return enabled(d.weekDay(), t); }
bool TimeFrame::enabled(int dow, Time& t) const { return enabled(dow, period_of(t)); }

bool
TimeFrame::enabled(int dow, int period) const
{
   return (periods[dow][period / 8] >> (period % 8)) & 1;
}

void TimeFrame::enable(int dow, Time& t)       { enable(dow, period_of(t)); }
void TimeFrame::enable(int dow, int period)    { periods[dow][period / 8] |=  uint8_t(1 << (period % 8)); }
void TimeFrame::disable(int dow, Time& t)      { disable(dow, period_of(t)); }
void TimeFrame::disable(int dow, int period)   { periods[dow][period / 8] &= uint8_t(~(1 << (period % 8))); }

/* ================================================================== */
/* _LanguageString: 8-byte header + text + hotkeys in .PBL files       */
/* ================================================================== */

static char *dupstr(const char *s, size_t n)
{
   char *p = new char[n + 1];
   if(n) memcpy(p, s, n);
   p[n] = '\0';
   return p;
}

_LanguageString::_LanguageString()
{
   len = numHotkeys = 0;
   color = highlight = promptcolor = flags = 0;
   s = dupstr("", 0);
   hotkeys = dupstr("", 0);
}

_LanguageString::_LanguageString(const _LanguageString& o)
{
   s = hotkeys = NULL;
   *this = o;
}

_LanguageString::_LanguageString(char *str, char *hk, byte c, byte h, byte f, byte pc)
{
   len        = uint16_t(strlen(str));
   numHotkeys = uint16_t(strlen(hk));
   color = c; highlight = h; flags = f; promptcolor = pc;
   s       = dupstr(str, len);
   hotkeys = dupstr(hk, numHotkeys);
}

_LanguageString::~_LanguageString()
{
   delete [] s;
   delete [] hotkeys;
}

void
_LanguageString::operator=(const _LanguageString& o)
{
   if(this == &o) return;
   delete [] s;
   delete [] hotkeys;
   len = o.len; numHotkeys = o.numHotkeys;
   color = o.color; highlight = o.highlight; promptcolor = o.promptcolor; flags = o.flags;
   s       = dupstr(o.s ? o.s : "", len);
   hotkeys = dupstr(o.hotkeys ? o.hotkeys : "", numHotkeys);
}

void
_LanguageString::clear()
{
   delete [] s;
   delete [] hotkeys;
   len = numHotkeys = 0;
   s = dupstr("", 0);
   hotkeys = dupstr("", 0);
}

bool
_LanguageString::read(File& f)
{
   uint8_t hdr[8];

   if(f.read(hdr, 8) != 8) return false;

   delete [] s;
   delete [] hotkeys;

   len         = uint16_t(hdr[0] | (hdr[1] << 8));
   numHotkeys  = uint16_t(hdr[2] | (hdr[3] << 8));
   color       = hdr[4];
   highlight   = hdr[5];
   promptcolor = hdr[6];
   flags       = hdr[7];

   s = new char[len + 1];
   if(len && f.read(s, len) != len) { s[0] = '\0'; return false; }
   s[len] = '\0';

   hotkeys = new char[numHotkeys + 1];
   if(numHotkeys && f.read(hotkeys, numHotkeys) != numHotkeys) { hotkeys[0] = '\0'; return false; }
   hotkeys[numHotkeys] = '\0';

   return true;
}

bool
_LanguageString::write(File& f)
{
   uint8_t hdr[8] = { uint8_t(len), uint8_t(len >> 8), uint8_t(numHotkeys), uint8_t(numHotkeys >> 8),
                      color, highlight, promptcolor, flags };

   return f.write(hdr, 8) == 8
       && (!len        || f.write(s, len) == len)
       && (!numHotkeys || f.write(hotkeys, numHotkeys) == numHotkeys);
}

/* ================================================================== */
/* _User                                                               */
/* ================================================================== */

String _User::sysDir;
String _User::lastSearchSpec;
bool   _User::lastSearchAlias;
bool   _User::lastSearchExact;
bool   _User::lastSearchFuzzy;
long   _User::lastSearchRecord = -1;

/* --- USERS.BBS attribute bits <-> ProBoard user flags --------------- */

struct AttrMap { int byte_no; uint8_t bit; uint32_t uflag; };

/* ProBoard's own mapping (SHELL.CPP, writing RemoteAccess user records
   for doors).  Quiet, page priority and guest have no RemoteAccess bit
   in ProBoard and live only in USERSPB.BBS. */
static const AttrMap attr_map[] =
   {
      { 1, 0x01, UFLAG_DELETED  },
      { 1, 0x02, UFLAG_CLEAR    },
      { 1, 0x04, UFLAG_PAUSE    },
      { 1, 0x08, UFLAG_ANSI     },
      { 1, 0x10, UFLAG_NOKILL   },
      { 1, 0x20, UFLAG_IGNORE   },      /* RA "transfer priority" */
      { 1, 0x40, UFLAG_FSED     },
      { 2, 0x01, UFLAG_HOTKEYS  },
      { 2, 0x02, UFLAG_AVATAR   },
      { 2, 0x08, UFLAG_HIDDEN   },
   };

static uint32_t ra_mapped_uflags()
{
   uint32_t m = 0;
   for(const AttrMap& a : attr_map) m |= a.uflag;
   return m;
}

/* --- "MM-DD-YY" / "HH:MM" text dates in USERS.BBS ------------------- */

/* 2-digit years: dates that can't be in the future (birth, first and
   last call) count as 20YY up to this year and 19YY above it.  Expiry
   dates may be in the future, so they count as 20YY below 80. */
enum { PAST_DATE, ANY_DATE };

static Date parse_ra_date(const char *pas, int kind)
{
   char t[10];
   int  m, d, y;

   pb2_pas2c(pas, t, 9);

   if(sscanf(t, "%d-%d-%d", &m, &d, &y) != 3 || !m || !d)
      return Date();                          /* empty date */

   if(y < 100)
   {
      int pivot = (kind == PAST_DATE) ? Date(TODAY).year() % 100 : 79;
      y += (y <= pivot) ? 2000 : 1900;
   }

   return Date(d, m, y);
}

static void put_ra_date(char *pas, const Date& dt, int kind)
{
   if(parse_ra_date(pas, kind) == dt) return; /* unchanged: keep the stored text */

   char t[12];
   if(dt.day() == 0)
      strcpy(t, "00-00-00");
   else
      snprintf(t, sizeof t, "%02d-%02d-%02d", dt.month(), dt.day(), dt.year() % 100);
   pb2_c2pas(t, pas, 9);
}

static Time parse_ra_time(const char *pas)
{
   char t[8];
   int  h, m;

   pb2_pas2c(pas, t, 6);
   if(sscanf(t, "%d:%d", &h, &m) != 2) return Time();
   return Time(h, m, 0);
}

static void put_ra_time(char *pas, const Time& tm)
{
   Time old = parse_ra_time(pas);
   if(old.hour() == tm.hour() && old.minute() == tm.minute()) return;

   char t[8];
   snprintf(t, sizeof t, "%02d:%02d", tm.hour(), tm.minute());
   pb2_c2pas(t, pas, 6);
}

/* Pascal string fields: rewrite only if the text changed */
static void put_pas(char *pas, size_t size, const char *s)
{
   char old[128];
   if(strcmp(pb2_pas2c(pas, old, size < sizeof old ? size : sizeof old), s) == 0) return;
   pb2_c2pas(s, pas, size);
}

/* RemoteAccess CombinedInfo is a list of 200 area numbers; ProBoard keeps a bitmap */
static void combined_from_ra(const uint8_t *info, CombinedType& ct)
{
   memset(&ct, 0, sizeof ct);
   for(int i = 0; i < 200; i++)
   {
      int area = info[i * 2] | (info[i * 2 + 1] << 8);
      if(area) ct.connect(area);
   }
}

static void combined_to_ra(const CombinedType& ct, uint8_t *info)
{
   CombinedType old;
   combined_from_ra(info, old);
   if(memcmp(&old, &ct, sizeof ct) == 0) return;   /* unchanged */

   memset(info, 0, 400);
   int n = 0;
   CombinedType tmp = ct;
   for(int area = 1; area <= 1000 && n < 200; area++)
      if(tmp.connected(area))
      {
         info[n * 2]     = uint8_t(area);
         info[n * 2 + 1] = uint8_t(area >> 8);
         n++;
      }
}

// PB-X: a USERSPB 3-byte date never has a year 1901-1979; such a year
//       comes from a 2-digit-year import (26 meant 2026) - read it as 20xx
static void copy_date(Date& d, const uint8_t *raw)
{
   memcpy(&d, raw, 3);
   if(d[0] && d[2] >= 1 && d[2] < 80) d[2] += 100;
}
static void store_date(uint8_t *raw, const Date& d) { memcpy(raw, &d, 3); }

/* PB-X's own data at the end of the free space of a USERSPB.BBS record */
#pragma pack(push, 1)
struct PbxUserExt { char magic[4]; uint8_t salt[16], hash[32]; uint32_t rounds; char email[61]; uint8_t flags, failed; };
#pragma pack(pop)
static_assert(sizeof(PbxUserExt) == 119, "PB-X user data in USERSPB.BBS");
static const uint32_t PBX_PW_ROUNDS = 200000;

static void
pbx_ext_get(const uint8_t *extra, PbxUserExt& x)
{
   memcpy(&x, extra + 398 - sizeof x, sizeof x);
   if(memcmp(x.magic, "PBX1", 4)) memset(&x, 0, sizeof x);
}

void
_User::fromRa(RA2_UsersBBS& ra_, RA2_UsersXiBBS&, RA2_UsersPbBBS& pb_)
{
   const PB2_RA2_USERS&   ra = reinterpret_cast<const PB2_RA2_USERS&>(ra_);
   const PB2_RA2_USERSPB& pb = reinterpret_cast<const PB2_RA2_USERSPB&>(pb_);
   long rec = record;

   memset(this, 0, sizeof(*this));
   record = int32_t(rec);

   pb2_pas2c(ra.Name,         name,      sizeof name);
   pb2_pas2c(ra.Handle,       alias,     sizeof alias);
   pb2_pas2c(ra.Location,     city,      sizeof city);
   pb2_pas2c(ra.Organisation, company,   sizeof company);
   pb2_pas2c(ra.Address1,     address1,  sizeof address1);
   pb2_pas2c(ra.Address2,     address2,  sizeof address2);
   pb2_pas2c(ra.Address3,     address3,  sizeof address3);
   pb2_pas2c(ra.Comment,      comment,   sizeof comment);
   pb2_pas2c(ra.ForwardTo,    forwardTo, sizeof forwardTo);
   pb2_pas2c(ra.VoicePhone,   voicePhone,sizeof voicePhone);
   pb2_pas2c(ra.DataPhone,    dataPhone, sizeof dataPhone);

   strncpy(country,  pb.country,  sizeof country  - 1);
   strncpy(state,    pb.state,    sizeof state    - 1);
   strncpy(faxPhone, pb.faxPhone, sizeof faxPhone - 1);
   strncpy(passWord, pb.passWord, sizeof passWord - 1);
   strncpy(language, pb.language, sizeof language - 1);

   passWordCRC     = ra.PasswordCRC;
   level           = ra.Security;
   sex             = ra.Sex;
   dateFormat      = ra.DateFormat;
   defaultProtocol = ra.DefaultProtocol;
   screenWidth     = ra.ScreenWidth;
   screenLength    = ra.ScreenLength;
   timeUsed        = ra.Elapsed;
   timesCalled     = uint32_t(ra.NoCalls);
   numDownloads    = uint32_t(ra.Downloads);
   kbDownloaded    = uint32_t(ra.DownloadsK);
   numUploads      = uint32_t(ra.Uploads);
   kbUploaded      = uint32_t(ra.UploadsK);
   msgsPosted      = ra.MsgsPosted;
   kbToday         = ra.TodayK;
   credit          = ra.Credit;
   pending         = ra.Pending;
   fileArea        = ra.FileArea;
   msgArea         = ra.MsgArea;
   fileGroup       = ra.FileGroup;
   msgGroup        = ra.MsgGroup;
   highMsgRead     = uint32_t(ra.LastRead);
   aFlags          = swap_flag_bits(ra.Flags);   /* RA: flag A = bit 0 */

   birthDate = parse_ra_date(ra.BirthDate, PAST_DATE);
   lastDate  = parse_ra_date(ra.LastDate,  PAST_DATE);
   firstDate = parse_ra_date(ra.FirstDate, PAST_DATE);
   expDate   = parse_ra_date(ra.SubDate,   ANY_DATE);
   lastTime  = parse_ra_time(ra.LastTime);

   combined_from_ra(ra.CombinedInfo, combinedBoards);

   /* flags: RemoteAccess attribute bits + whatever USERSPB.BBS holds
      (ProBoard 2.30 keeps e.g. the full-screen editor flag in both) */
   uFlags = pb.uFlags;
   for(const AttrMap& a : attr_map)
      if(((a.byte_no == 1 ? ra.Attribute : ra.Attribute2) & a.bit))
         uFlags |= a.uflag;

   copy_date(lastPwdChange,     pb.lastPwdChange);
   copy_date(lastNewFilesCheck, pb.lastNewFilesCheck);
   copy_date(tbTimePayback,     pb.tbTimePayback);
   copy_date(tbKbPayback,       pb.tbKbPayback);
   copy_date(tbLastUsed,        pb.tbLastUsed);

   logLevel          = uint16_t(pb.logLevel);
   tbTimeBalance     = pb.tbTimeBalance;
   tbKbBalance       = pb.tbKbBalance;
   tbTimeWithdrawn   = pb.tbTimeWithdrawn;
   tbKbWithdrawn     = pb.tbKbWithdrawn;
   tbTimeDeposited   = pb.tbTimeDeposited;
   tbKbDeposited     = pb.tbKbDeposited;
   tbTimeLoaned      = pb.tbTimeLoaned;
   tbKbLoaned        = pb.tbKbLoaned;
   expLevel          = pb.expLevel;
   expFlagsOn        = pb.expFlagsOn;
   expFlagsOff       = pb.expFlagsOff;
   memcpy(&mailCheckBoards, pb.mailCheckBoards, sizeof mailCheckBoards);
   totalTimeUsed     = pb.totalTimeUsed;
   qwkMaxMsgsPerArea = pb.qwkMaxMsgsPerArea;
   qwkMaxMsgs        = pb.qwkMaxMsgs;
   qwkArchiver       = pb.qwkArchiver;
   ripFont           = pb.ripFont;
   checkMail         = pb.checkMail;
   checkNewFiles     = pb.checkNewFiles;

   PbxUserExt x;
   pbx_ext_get(pb.extra, x);
   memcpy(pwSalt, x.salt, sizeof pwSalt);
   memcpy(pwHash, x.hash, sizeof pwHash);
   pwRounds     = x.rounds;
   memcpy(email, x.email, sizeof email);
   email[sizeof email - 1] = 0;
   pbxFlags     = x.flags;
   failedLogins = x.failed;
   pbxDirty     = 0;
}

void
_User::toRa(RA2_UsersBBS& ra_, RA2_UsersXiBBS&, RA2_UsersPbBBS& pb_)
{
   PB2_RA2_USERS&   ra = reinterpret_cast<PB2_RA2_USERS&>(ra_);
   PB2_RA2_USERSPB& pb = reinterpret_cast<PB2_RA2_USERSPB&>(pb_);

   put_pas(ra.Name,         sizeof ra.Name,         name);
   put_pas(ra.Handle,       sizeof ra.Handle,       alias);
   put_pas(ra.Location,     sizeof ra.Location,     city);
   put_pas(ra.Organisation, sizeof ra.Organisation, company);
   put_pas(ra.Address1,     sizeof ra.Address1,     address1);
   put_pas(ra.Address2,     sizeof ra.Address2,     address2);
   put_pas(ra.Address3,     sizeof ra.Address3,     address3);
   put_pas(ra.Comment,      sizeof ra.Comment,      comment);
   put_pas(ra.ForwardTo,    sizeof ra.ForwardTo,    forwardTo);
   put_pas(ra.VoicePhone,   sizeof ra.VoicePhone,   voicePhone);
   put_pas(ra.DataPhone,    sizeof ra.DataPhone,    dataPhone);

   ra.PasswordCRC     = passWordCRC;
   ra.Security        = level;
   ra.Sex             = sex;
   ra.DateFormat      = dateFormat;
   ra.DefaultProtocol = defaultProtocol;
   ra.ScreenWidth     = uint8_t(screenWidth);
   ra.ScreenLength    = screenLength;
   ra.Elapsed         = int16_t(timeUsed);
   ra.NoCalls         = int32_t(timesCalled);
   ra.Downloads       = int32_t(numDownloads);
   ra.DownloadsK      = int32_t(kbDownloaded);
   ra.Uploads         = int32_t(numUploads);
   ra.UploadsK        = int32_t(kbUploaded);
   ra.MsgsPosted      = uint16_t(msgsPosted);
   ra.TodayK          = kbToday;
   ra.Credit          = credit;
   ra.Pending         = pending;
   ra.FileArea        = fileArea;
   ra.MsgArea         = msgArea;
   ra.FileGroup       = fileGroup;
   ra.MsgGroup        = msgGroup;
   ra.LastRead        = int32_t(highMsgRead);
   ra.Flags           = swap_flag_bits(uint32_t(aFlags));
   ra.XIrecord        = record;

   put_ra_date(ra.BirthDate, birthDate, PAST_DATE);
   put_ra_date(ra.LastDate,  lastDate,  PAST_DATE);
   put_ra_date(ra.FirstDate, firstDate, PAST_DATE);
   put_ra_date(ra.SubDate,   expDate,   ANY_DATE);
   put_ra_time(ra.LastTime,  lastTime);

   combined_to_ra(combinedBoards, ra.CombinedInfo);

   /* Flags: only rewrite them if they changed, so records ProBoard (or
      an import tool) wrote stay exactly as they are */
   uint32_t oldFlags = pb.uFlags;
   for(const AttrMap& a : attr_map)
      if(((a.byte_no == 1 ? ra.Attribute : ra.Attribute2) & a.bit))
         oldFlags |= a.uflag;

   bool flagsChanged = (oldFlags != uFlags);

   if(flagsChanged)
      for(const AttrMap& a : attr_map)
      {
         uint8_t& b = (a.byte_no == 1) ? ra.Attribute : ra.Attribute2;
         if(uFlags & a.uflag) b |= a.bit; else b &= uint8_t(~a.bit);
      }

   strncpy(pb.name, name, sizeof pb.name - 1);
   pb.name[sizeof pb.name - 1] = '\0';
   if(strcmp(pb.country,  country))  strncpy(pb.country,  country,  sizeof pb.country);
   if(strcmp(pb.state,    state))    strncpy(pb.state,    state,    sizeof pb.state);
   if(strcmp(pb.faxPhone, faxPhone)) strncpy(pb.faxPhone, faxPhone, sizeof pb.faxPhone);
   if(strcmp(pb.passWord, passWord)) strncpy(pb.passWord, passWord, sizeof pb.passWord);
   if(strcmp(pb.language, language)) strncpy(pb.language, language, sizeof pb.language);

   store_date(pb.lastPwdChange,     lastPwdChange);
   store_date(pb.lastNewFilesCheck, lastNewFilesCheck);
   store_date(pb.tbTimePayback,     tbTimePayback);
   store_date(pb.tbKbPayback,       tbKbPayback);
   store_date(pb.tbLastUsed,        tbLastUsed);

   pb.logLevel          = int16_t(logLevel);
   pb.tbTimeBalance     = tbTimeBalance;
   pb.tbKbBalance       = tbKbBalance;
   pb.tbTimeWithdrawn   = tbTimeWithdrawn;
   pb.tbKbWithdrawn     = tbKbWithdrawn;
   pb.tbTimeDeposited   = tbTimeDeposited;
   pb.tbKbDeposited     = tbKbDeposited;
   pb.tbTimeLoaned      = tbTimeLoaned;
   pb.tbKbLoaned        = tbKbLoaned;
   pb.expLevel          = expLevel;
   pb.expFlagsOn        = expFlagsOn;
   pb.expFlagsOff       = expFlagsOff;
   /* ProBoard-only flags go here; the full-screen editor flag is kept in
      both files, as ProBoard 2.30 does */
   if(flagsChanged)
      pb.uFlags = (uFlags & ~ra_mapped_uflags()) | (uFlags & UFLAG_FSED);
   memcpy(pb.mailCheckBoards, &mailCheckBoards, sizeof pb.mailCheckBoards);
   pb.totalTimeUsed     = totalTimeUsed;
   pb.qwkMaxMsgsPerArea = qwkMaxMsgsPerArea;
   pb.qwkMaxMsgs        = qwkMaxMsgs;
   pb.qwkArchiver       = qwkArchiver;
   pb.ripFont           = ripFont;
   pb.checkMail         = checkMail;
   pb.checkNewFiles     = checkNewFiles;

   if(pbxDirty)
   {
      PbxUserExt x;
      pbx_ext_get(pb.extra, x);
      if(pbxDirty & 1) { memcpy(x.salt, pwSalt, sizeof x.salt); memcpy(x.hash, pwHash, sizeof x.hash); x.rounds = pwRounds; }
      if(pbxDirty & 2) memcpy(x.email, email, sizeof x.email);
      if(pbxDirty & 4) x.flags  = pbxFlags;
      if(pbxDirty & 8) x.failed = failedLogins;
      memcpy(x.magic, "PBX1", 4);
      memcpy(pb.extra + sizeof pb.extra - sizeof x, &x, sizeof x);
   }
}

/* ------------------------------------------------------ passwords */
/* PBKDF2-HMAC-SHA256 with a random salt for each user.  ProBoard never told
   upper from lower case in passwords, so the upper-cased text is what counts:
   everybody's password keeps working. */
bool pbx_encrypt_passwords = false;

static bool
pw_derive(const char *pw, const uint8_t *salt, uint32_t rounds, uint8_t *out)
{
   std::string u = pw;
   for(char& ch : u) ch = char(toupper((unsigned char)ch));
   return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const unsigned char *)u.data(), u.size(), salt, 16, rounds, 32, out) == 0;
}

bool
_User::checkPassword(const char *typed) const
{
   if(pwRounds)
   {
      uint8_t h[32], diff = 0;
      if(!pw_derive(typed, pwSalt, pwRounds, h)) return false;
      for(int i = 0; i < 32; i++) diff |= uint8_t(h[i] ^ pwHash[i]);
      return diff == 0;
   }
   if(passWord[0]) return !stricmp(passWord, typed);
   std::string t = typed;
   return RaCrc((char *)t.c_str()) == passWordCRC;
}

void
_User::setPassword(const char *newpw)
{
   std::string p = newpw;                       /* newpw may be this->passWord */
   pbxDirty |= 1;
   memset(passWord, 0, sizeof passWord);
   if(pbx_encrypt_passwords && !p.empty())
   {
      mbedtls_entropy_context e;
      mbedtls_entropy_init(&e);
      uint8_t rnd[MBEDTLS_ENTROPY_BLOCK_SIZE];
      bool ok = mbedtls_entropy_func(&e, rnd, sizeof rnd) == 0;
      mbedtls_entropy_free(&e);
      if(ok)
      {
         memcpy(pwSalt, rnd, sizeof pwSalt);
         memcpy(&passWordCRC, rnd + 16, 4);      /* the old checksum gives a password away: random now */
         if(!passWordCRC) passWordCRC = 1;
         if(pw_derive(p.c_str(), pwSalt, PBX_PW_ROUNDS, pwHash)) { pwRounds = PBX_PW_ROUNDS; return; }
      }
   }
   pwRounds = 0;
   memset(pwSalt, 0, sizeof pwSalt);
   memset(pwHash, 0, sizeof pwHash);
   snprintf(passWord, sizeof passWord, "%.15s", p.c_str());
   passWordCRC = RaCrc(passWord);
}

long
pbx_encrypt_all_passwords(const char *usersDir)
{
   std::string d = usersDir;
   if(!d.empty() && d.back() != '\\' && d.back() != '/') d += '\\';
   pbx_set_old_user_dir(d.c_str());
   _User::setDir((char *)d.c_str());
   long n = _User::numUsers(), done = 0;
   for(long r = 0; r < n && pbx_encrypt_passwords; r++)
   {
      _User u, now;
      if(!u.read(r) || !u.passWord[0]) continue;
      std::string plain = u.passWord;
      u.setPassword(plain.c_str());                   /* takes a moment ... */
      if(u.passWord[0] || !now.read(r) || plain != now.passWord) continue;   /* ... it may have changed meanwhile */
      memcpy(now.pwSalt, u.pwSalt, sizeof now.pwSalt);
      memcpy(now.pwHash, u.pwHash, sizeof now.pwHash);
      now.pwRounds    = u.pwRounds;
      now.passWordCRC = u.passWordCRC;
      now.pbxDirty   |= 1;
      memset(now.passWord, 0, sizeof now.passWord);
      if(now.write(false)) done++;
   }
   return done;
}

void _User::setEmail(const char *a)            { char t[sizeof email]; snprintf(t, sizeof t, "%s", a); memset(email, 0, sizeof email); strcpy(email, t); pbxDirty |= 2; }
void _User::setPbxFlag(uint8_t f, bool on)     { pbxFlags = uint8_t(on ? pbxFlags | f : pbxFlags & ~f); pbxDirty |= 4; }
void _User::setFailedLogins(int n)             { failedLogins = uint8_t(n < 0 ? 0 : n > 255 ? 255 : n); pbxDirty |= 8; }

_User::_User()
{
   memset(this, 0, sizeof(*this));
}

long
_User::numUsers()
{
   File f;

   if(!f.open(FileName(sysDir, "USERS.BBS")))
      return 0;

   return f.len() / long(sizeof(RA2_UsersBBS));
}

/* Read record 'rec' of one of the user files into 'buf' (zero-filled if missing) */
static bool read_rec(const char *dir, const char *fname, long rec, void *buf, unsigned size)
{
   File f;

   memset(buf, 0, size);
   if(!f.open(FileName(dir, fname)))
      return false;
   f.seek(rec * long(size));
   return f.read(buf, size) == size;
}

static bool write_rec(const char *dir, const char *fname, long rec, const void *buf, unsigned size)
{
   File f;

   if(!f.open(FileName(dir, fname), fmode_rw | fmode_copen))
      return false;
   f.seek(rec * long(size));
   return f.write(buf, size) == size;
}

/* PB-X: a record without a name that is marked deleted is free (pbxmaint) */
bool pbx_reuse_users = true;

static bool
is_free(const RA2_UsersBBS& r) { return r.Name[0] == 0 && (r.Attribute & 0x01); }

static bool
zero_user(const char *dir, long rec)
{
   RA2_UsersBBS   ra; memset(&ra, 0, sizeof ra);
   RA2_UsersXiBBS xi; memset(&xi, 0, sizeof xi);
   RA2_UsersPbBBS pb; memset(&pb, 0, sizeof pb);
   PB2_RA2_USERSIDX idx; memset(&idx, 0xFF, sizeof idx);
   ra.Attribute = 0x01;
   return write_rec(dir, "USERSIDX.BBS", rec, &idx, sizeof idx) && write_rec(dir, "USERS.BBS", rec, &ra, sizeof ra)
       && write_rec(dir, "USERSXI.BBS", rec, &xi, sizeof xi) && write_rec(dir, "USERSPB.BBS", rec, &pb, sizeof pb);
}

/* the first free record, clean; -1 = none */
static long
free_user(const char *dir)
{
   File f;
   if(!f.open(FileName(dir, "USERS.BBS"))) return -1;
   RA2_UsersBBS r;
   for(long i = 0; f.read(&r, sizeof r) == sizeof r; i++)
      if(is_free(r))
      {
         f.close();
         r.Attribute = 0;
         return zero_user(dir, i) && write_rec(dir, "USERS.BBS", i, &r, sizeof r) ? i : -1;
      }
   return -1;
}

bool pbx_user_free(long rec) { return rec >= 0 && rec < _User::numUsers() && zero_user(_User::dir(), rec); }

/* free records at the end of the files go; how many are left, -1 = can't */
long
pbx_users_trim()
{
   long n = _User::numUsers(), left = n;
   {
      File f;
      if(!f.open(FileName(_User::dir(), "USERS.BBS"))) return -1;
      RA2_UsersBBS r;
      while(left > 0)
      {
         f.seek((left - 1) * long(sizeof r));
         if(f.read(&r, sizeof r) != sizeof r || !is_free(r)) break;
         left--;
      }
   }
   if(left == n) return n;
   const struct { const char *name; long size; } files[] = { { "USERSIDX.BBS", long(sizeof(PB2_RA2_USERSIDX)) }, { "USERSPB.BBS", long(sizeof(RA2_UsersPbBBS)) },
                                                             { "USERSXI.BBS", long(sizeof(RA2_UsersXiBBS)) }, { "USERS.BBS", long(sizeof(RA2_UsersBBS)) } };
   for(auto& x : files)
   {
      char h[1024];
      pbx_host_path(FileName(_User::dir(), x.name), h, sizeof h);
#ifndef _WIN32
      pbx_resolve_case(h, sizeof h);
#endif
      std::error_code ec;
      if(std::filesystem::file_size(h, ec) > (unsigned long long)(left * x.size) && !ec) std::filesystem::resize_file(h, (unsigned long long)(left * x.size), ec);
      if(ec) return -1;
   }
   return left;
}

void (*pbx_user_write_hook)(const char *name, const char *oldname, long record, bool append) = nullptr;

bool
_User::read(long recno)
{
   RA2_UsersBBS   ra;
   RA2_UsersXiBBS xi;
   RA2_UsersPbBBS pb;

   if(!read_rec(sysDir, "USERS.BBS", recno, &ra, sizeof ra))
      return false;

   read_rec(sysDir, "USERSXI.BBS", recno, &xi, sizeof xi);
   read_rec(sysDir, "USERSPB.BBS", recno, &pb, sizeof pb);

   record = int32_t(recno);
   fromRa(ra, xi, pb);
   return true;
}

bool
_User::write(bool append)
{
   if(passWord[0] && pbx_encrypt_passwords)     /* PB-X: a new password (or one from before): never written readable */
      setPassword(passWord);

   if(append)
   {
      record = pbx_reuse_users ? int32_t(free_user(sysDir)) : -1;      /* PB-X: one that pbxmaint freed */
      if(record < 0) record = int32_t(numUsers());
   }

   if(pbx_user_write_hook)                      /* PB-X: debug log of every user write */
   {
      RA2_UsersBBS old;
      char oldname[40] = "";
      if(read_rec(sysDir, "USERS.BBS", record, &old, sizeof old))
      {
         int n = (unsigned char)old.Name[0]; if(n > 35) n = 35;
         memcpy(oldname, old.Name + 1, n); oldname[n] = 0;
      }
      pbx_user_write_hook(name, oldname, long(record), append);
   }

   /* Start from what is on disk so fields ProBoard doesn't use survive */
   RA2_UsersBBS   ra;
   RA2_UsersXiBBS xi;
   RA2_UsersPbBBS pb;

   read_rec(sysDir, "USERS.BBS",   record, &ra, sizeof ra);
   read_rec(sysDir, "USERSXI.BBS", record, &xi, sizeof xi);
   read_rec(sysDir, "USERSPB.BBS", record, &pb, sizeof pb);

   toRa(ra, xi, pb);

   PB2_RA2_USERSIDX idx;
   idx.NameCRC   = pb2_ra_namecrc(name);
   idx.HandleCRC = pb2_ra_namecrc(alias);

   return write_rec(sysDir, "USERS.BBS",    record, &ra,  sizeof ra)
       && write_rec(sysDir, "USERSXI.BBS",  record, &xi,  sizeof xi)
       && write_rec(sysDir, "USERSPB.BBS",  record, &pb,  sizeof pb)
       && write_rec(sysDir, "USERSIDX.BBS", record, &idx, sizeof idx);
}

bool
_User::search(char *spec, bool exact, bool fuzzy, bool findalias)
{
   lastSearchSpec   = spec;
   lastSearchExact  = exact;
   lastSearchFuzzy  = fuzzy;
   lastSearchAlias  = findalias;
   lastSearchRecord = -1;

   return search();
}

bool
_User::searchNext()
{
   return search();
}

bool
_User::search()
{
   long n = numUsers();

   if(lastSearchExact)
   {
      uint32_t crc = pb2_ra_namecrc(lastSearchSpec);
      File f;

      if(!f.open(FileName(sysDir, "USERSIDX.BBS")))
         return false;

      PB2_RA2_USERSIDX idx;
      f.seek((lastSearchRecord + 1) * long(sizeof idx));

      while(f.read(&idx, sizeof idx) == sizeof idx)
      {
         lastSearchRecord++;
         if((lastSearchAlias ? idx.HandleCRC : idx.NameCRC) == crc && read(lastSearchRecord))
            return true;
      }
      return false;
   }

   while(++lastSearchRecord < n)
   {
      if(!read(lastSearchRecord))
         return false;

      String text = lastSearchAlias ? alias : name;

      if(lastSearchFuzzy ? text.fuzzySearch(lastSearchSpec, 75) >= 0
                         : stricmp(text, lastSearchSpec) == 0)
         return true;
   }
   return false;
}

String
_User::findAlias(char *spec)
{
   _User u;

   if(u.search(spec, true, false, true))
      return String(u.name);

   return String("");
}

void
_User::newUser()
{
   memset(this, 0, sizeof(*this));

   defaultProtocol   = 'Z';
   strcpy(language, "ENGLISH");
   uFlags            = UFLAG_PAUSE;          /* PB-X: the "more" prompt is on unless the caller turns it off */
   screenWidth       = 80;
   screenLength      = 24;
   logLevel          = 1;
   qwkMaxMsgsPerArea = 100;
   qwkMaxMsgs        = 500;
   fileArea          = 1;
   msgArea           = 1;
   memset(&mailCheckBoards, 0xFF, sizeof mailCheckBoards);
   memset(&combinedBoards,  0xFF, sizeof combinedBoards);
}

String
_User::firstName()
{
   char s[36];

   strcpy(s, name);
   if(strchr(s, ' '))
      *strchr(s, ' ') = '\0';

   return String(s);
}

/* ------------------------------------------------------------------ */
/* Name CRCs                                                           */
/* ------------------------------------------------------------------ */

/* RemoteAccess index CRC: CRC-32 of the upper-cased name, no final
   inversion, empty name = 0 */
dword
RaCrc(char *s)
{
   return pb2_ra_namecrc(s);
}

/* JAM: CRC-32 of the lower-cased name, starting at FFFFFFFF, no final
   inversion (JAM specification, "CRC-32 of the lowercase name") */
dword
JamCrc(char *s)
{
   uint32_t crc = 0xFFFFFFFFu;
   for(; *s; s++)
   {
      unsigned char c = (unsigned char)*s;
      if(c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
      crc ^= c;
      for(int k = 0; k < 8; k++)
         crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
   }
   return crc;
}


/* ------------------------------------------------------------------ */
/* Language prompts                                                    */
/* ------------------------------------------------------------------ */

/* Fill in a language prompt's parameters: "%a" .. "%z" (with optional
   printf width/precision, "%-10a") are the 1st .. 26th string argument.
   Not in the 2.22 archive (it was in the 2.x PBLIB); this is the same
   function from the ProBoard 3.0 PBLIB (src/lib/pblib/language.cpp). */
String
parse_lang(char *fmt , ...)
{
   const char *valid_chars = "-1234567890.";
   String result;

   if(!strchr(fmt,'%'))
   {
      result = fmt;
   }
   else
   {
      char *s;
      int param_count;
      bool in_par;

      for( s=fmt , param_count=0 , in_par = false; *s ; s++ )
      {
         if(in_par)
         {
            if(islower(*s))
            {
               param_count = *s - 'a' + 1;
            }

            if(!strchr(valid_chars,*s))
            {
               in_par = false;
            }
         }

         if(*s == '%') in_par = true;
      }

      static char *param[26];
      String fmt_str;

      va_list arglist;
      va_start(arglist,fmt);

      for(int i=0; i <param_count ; i++)
         param[i] = va_arg(arglist,char *);

      va_end(arglist);   /* PB-X: missing in the 3.0 code */

      for(s = fmt , in_par = false; *s ; s++)
      {
         if(in_par)
         {
            if(strchr(valid_chars,*s))
            {
               fmt_str << *s;
            }
            else
            {
               if(islower(*s))
               {
                  fmt_str << 's';
                  result  << form(fmt_str , param[*s - 'a']);
                  in_par = false;
               }
               else
               {
                  result << fmt_str << *s;
                  in_par = false;
               }
            }
         }
         else
         {
            if(*s == '%')
            {
               in_par = true;
               fmt_str = '%';
            }
            else
            {
               result << *s;
            }
         }
      }
   }

   return result;
}
