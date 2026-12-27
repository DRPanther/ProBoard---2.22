#include <string.h>
#include <string>
#include "proboard.hpp"
#include "pbx_prompt.hpp"

// PB-X: archive headers are byte packed with 16-bit ints (DOS layout)
#pragma pack(1)

static void near zip(File&);
static void near arc(File&);
static void near arj(File&);
static void near lzh(File&);
static void near zoo(File&);
static void near rar(File&);

static bool find_area(char *fn,FileArea &fa);

static void near print(char *,unsigned,unsigned,long,long);

# define NUM_EXT 5

static void show_archive(File& fh, FileName& fn, char *areaname);

// PB-X: with a typed name; menu function 34 itself is in pbx_arcpick.cpp
void
list_archive_name()
{
char input[13];

io << "\f\n" << S_VIEW_ARCHIVE_TITLE_AND_PROMPT;

io.read(input,12,READMODE_UPALL);
if(!input[0]) return;

FileName fn;
File fh;
FileArea fa;

if(!find_area(input,fa))
  {
   io << "\n\n" << S_ARCHIVE_FILE_NOT_FOUND << "\n\n" << S_PRESS_ENTER_TO_CONTINUE;
   return;
  }

fn(fa.filepath,input);

fn.upperCase();

if(!fh.open(fn))
   return;

fn.stripPath();

show_archive(fh, fn, fa.name);
}

// PB-X: the same list for a file picked in a file listing (V); false = not
//       an archive this knows, nothing shown
bool
pbx_view_archive(const char *path, char *areaname)
{
   File fh;
   if(!fh.open(path)) return false;
   char id[8];
   memset(id, 0, sizeof id);
   fh.read(id, 7);
   fh.seek(0);
   if(!(!strncmp(id,"PK\x03\x04",4) || !strncmp(&id[2],"-lh",3) || !strncmp(id,"ZOO",3) ||
        !strncmp(id,"\x60\xEA",2) || !strncmp(id,"Rar",3) || (id[0] == '\x1a' && id[1] >= 1 && id[1] <= 11))) return false;
   FileName fn(path);
   fn.stripPath();
   show_archive(fh, fn, areaname);
   return true;
}

static void
show_archive(File& fh, FileName& fn, char *areaname)
{
LOG(2,"Archive list requested (%s)",(char *)fn);

linecounter(0);
pbx_say((char *)S_ARC_HEAD, { (char *)fn, areaname, (char *)S_ARCHIVE_HEADER_FILENAME, (char *)S_ARCHIVE_HEADER_DATE,
        (char *)S_ARCHIVE_HEADER_TIME, (char *)S_ARCHIVE_HEADER_ORIGSIZE, (char *)S_ARCHIVE_HEADER_COMPSIZE });

linecounter(5);

stopped=0;
io.enablestop();

char ident_buf[20];

fh.read(ident_buf,20);
fh.seek(0);

     if(ident_buf[0] == '\x1a')             arc(fh);
else if(!strncmp(ident_buf,"PK\x03\x04",4)) zip(fh);
else if(!strncmp(&ident_buf[2],"-lh",3))    lzh(fh);
else if(!strncmp(ident_buf,"ZOO",3))        zoo(fh);
else if(!strncmp(ident_buf,"\x60\xEA",2))   arj(fh);
else if(!strncmp(ident_buf,"Rar",3))        rar(fh);

if(!stopped) io << S_ARC_FOOT << S_PRESS_ENTER_TO_CONTINUE;

io.disablestop();
}

static void near
zip(File &f)
{
struct zipfile
    {
    uint32_t signature;
    uint16_t version,gp,method,time,date;
    int32_t crc,comsize,uncomsize;
    uint16_t length,extra;
    } zip_record;

char name[80];

for(;;)
   {
   // PB-X: the name's length comes from the file: names over 79 characters
   //       ran over the buffer and could crash the node
   if(f.read(&zip_record,sizeof(zip_record)) != sizeof(zip_record)) break;
   if(zip_record.signature!=0x04034b50L) break;
   {
      std::string full(zip_record.length, '\0');
      if(zip_record.length && f.read(&full[0],zip_record.length) != int(zip_record.length)) break;
      size_t sl = full.find_last_of("/\\");
      if(sl != std::string::npos && sl + 1 < full.size()) full = full.substr(sl + 1);
      strncpy(name, full.c_str(), sizeof name - 1);
      name[sizeof name - 1] = '\0';
   }

   print(name,zip_record.date,zip_record.time,zip_record.comsize,zip_record.uncomsize);
   if(linecounter() || stopped) break;

   if(zip_record.comsize < 0) break;                       // PB-X: damaged
   f.seek(long(zip_record.comsize)+zip_record.extra,seek_cur);
   }
}

static void near
arc(File &f)
{
struct arcfile
    {
    char name[13];
    int32_t size;
    uint16_t date,time,crc;
    int32_t length;
    } arc_record;

for(;;)
   {
   char mark;

   f.read(&mark,1);
   if(!mark) break;
   f.read(&mark,1);
   if(mark==1)
   {
      if(f.read(&arc_record,23) != 23) break;

      arc_record.length=arc_record.size;
    }
    else
    {
      if(f.read(&arc_record,27) != 27) break;
    }

   print(arc_record.name,arc_record.date,arc_record.time,arc_record.size,arc_record.length);
   if(linecounter() || stopped) break;

   f.seek(arc_record.size,seek_cur);
   }
}

static void near
print(char *name,unsigned date,unsigned time,long csize,long usize)
{
Date d; d.fileDate(date);
Time t; t.fileTime(time);

strip_path(name);
pbx_say((char *)S_ARC_ROW, { name, (char *)form("%02d %3.3s %04d",d[0],months_short[d[1]],d[2]+1900),
        (char *)form("%02d:%02d",t[0],t[1]), std::to_string(usize), std::to_string(csize) });
}

static void near
lzh(File &f)
{
struct lzhfile
   {
   byte headsiz,headchk;
   char headid[3];
   int16_t method;
   uint32_t pacsiz,orgsiz;
   uint16_t time,date,attr;
   byte fnlen;
   char Fname[256];                                        // PB-X: headsiz can be 255 (was 80: overflow)
   } lzh_record;

for(;;)
  {
  if(f.read(&lzh_record.headsiz,1)<1) break;
  if(f.read(&lzh_record.headchk,(int)lzh_record.headsiz+1)<((int)lzh_record.headsiz+1)) break;
  if(strncmp(lzh_record.headid,"-lh",3)) break;
  if(lzh_record.fnlen > 240) break;                       // PB-X
  lzh_record.Fname[lzh_record.fnlen]='\0';
  if(lzh_record.pacsiz > 0x7FFFFFFFUL) break;

  print(lzh_record.Fname,lzh_record.date,lzh_record.time,lzh_record.pacsiz,lzh_record.orgsiz);
  if(linecounter() || stopped) break;

  f.seek(lzh_record.pacsiz,seek_cur);
  }
}

static void near
zoo(File &f)
{
struct zoo_header
   {
   char text[20];
   uint32_t zoo_tag;
   int32_t zoo_start;
   // De rest moeme nie-Šn!
   } zoo_record;

struct direntry
   {
   int32_t zoo_tag;
   char type,packing_method;
   int32_t next,offset;
   uint16_t date,time,file_crc;
   int32_t org_size,size_now;
   byte major_ver,minor_ver,deleted,struc;
   int32_t comment;
   uint16_t cmt_size;
   char fname[13];
   } zoo_head;

f.read(&zoo_record,sizeof(zoo_record));
f.seek(zoo_record.zoo_start);

for(;;)
  {
  if(f.read(&zoo_head,sizeof(zoo_head)) != sizeof(zoo_head)) break;   // PB-X
  if(!zoo_head.next) break;
  zoo_head.fname[12] = '\0';                             // PB-X

  print(zoo_head.fname,zoo_head.date,zoo_head.time,zoo_head.size_now,zoo_head.org_size);
  if(linecounter() || stopped) break;

  f.seek(zoo_head.next);
  }
}

static void near
arj(File &f)
{
struct {
   uint16_t id;
   uint16_t hdrsize;
   byte first_hdrsize;
   byte version;
   byte version_needed;
   byte OS;
   byte arjflags;
   byte method;
   byte filetype;
   byte reserved1;
   uint16_t time;
   uint16_t date;
   int32_t comsize;
   int32_t uncomsize;
   int32_t crc;
   uint16_t filespecpos;
   uint16_t accessmode;
  } arj_record;

char name[80];

for(int count = 1;;count++)
   {
    long pos = f.pos();

    if(f.read(&arj_record,sizeof(arj_record)) != sizeof(arj_record)) break;   // PB-X

    if(arj_record.id != 0xEA60 || !arj_record.hdrsize) break;

    f.seek(pos+arj_record.first_hdrsize+4);

    memset(name, 0, sizeof name);
    f.read(name,79);                                       // PB-X: always ends

    if(count > 1)
      {
       print(name,arj_record.date,arj_record.time,arj_record.comsize,arj_record.uncomsize);

       if(linecounter() || stopped) break;
      }

    if(count == 1)
      f.seek(pos+arj_record.hdrsize+10);
    else
      f.seek(pos+arj_record.hdrsize+10+arj_record.comsize);
   }
}

static void near
rar(File &f)
{
   struct block_header
      {
         word crc;
         byte type;
         word flags;
         word blockSize;
      };
   struct file_header
      {
         word  crc;
         byte  type;
         word  flags;
         word  blockSize;
         int32_t packSize;
         int32_t unpackSize;
         byte  hostOs;
         dword fileCrc;
         word  fileTime;
         word  fileDate;
         byte  unpackVersion;
         byte  method;
         word  nameSize;
         dword fileAttr;
      };


   for(;;)
   {
      block_header bh;
      file_header  fh;

      long pos = f.pos();

      if(f.read(&bh,sizeof(bh)) != sizeof(bh))
         break;

      if(bh.type == 0x74)
      {
         f.seek(pos);
         if(f.read(&fh,sizeof(fh)) != sizeof(fh) || !fh.blockSize) break;   // PB-X

         char *fname = new char[fh.nameSize+1];

         f.read(fname,fh.nameSize);
         fname[fh.nameSize] = '\0';

         print(fname,fh.fileDate,fh.fileTime,fh.packSize,fh.unpackSize);

         f.seek(pos + fh.blockSize + fh.packSize);
      }
      else
      {
         if(!bh.blockSize) break;                            // PB-X: damaged, or RAR 5: no endless loop
         f.seek(pos + bh.blockSize);
      }
   }
}


bool
find_area(char *fn,FileArea &fa)
{
   File idx;

   if(idx.open(FileName(syspath,"FILESIDX.PB") , fmode_read , cfg.fastmode ? 8192:4096))
   {
      FilesIdx fidx;

      for(;;)
      {
         if(idx.read(&fidx,sizeof(fidx)) != sizeof(fidx)) break;

         if(!stricmp(fidx.name,fn))
         {
            if(fa.read(fidx.area) && check_access(fa.level,fa.flags,fa.flagsNot))
               return TRUE;
         }
      }
   }

   return FALSE;
}
