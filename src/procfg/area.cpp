#define Use_DynamicArrayFile

#include <string.h>
#include <tswin.hpp>
#include "procfg.hpp"
#include "area.hpp"


_MsgArea
MsgArea::fEmpty(long r)
{
   _MsgArea ma;

   CLEAR_OBJECT(ma);

   ma.areaNum = r+1;

   return ma;
}

_FileArea
FileArea::fEmpty(long)
{
   _FileArea fa;

   CLEAR_OBJECT(fa);

   return fa;
}


int Area::selected_start = -1;
int Area::selected_end   = -1;

int MsgArea::file_count = 0;
File MsgArea::f;
DynamicArrayFile<_MsgArea> *MsgArea::df = NULL;

int FileArea::file_count = 0;
File FileArea::f;
DynamicArrayFile<_FileArea> *FileArea::df = NULL;

MsgArea::MsgArea()
{
   if(file_count <= 0)
   {
      f.open(FileName(syspath,"MESSAGES.PB"),fmode_rw | fmode_copen);

      file_count = 0;

      if(!f.opened()) return;

      df = new DynamicArrayFile<_MsgArea>(f);

      df->setEmptyFunc(fEmpty);

      selStart(-1);
      selEnd(-1);
   }

   file_count++;
}

MsgArea::~MsgArea()
{
    if(file_count <= 1 && f.opened())
    {
       delete df;

       f.close();

       file_count = 1;
    }

    file_count--;
}

bool
MsgArea::read(int rec)
{
   return df->read(rec-1,*this);
}

bool
MsgArea::write(int rec)
{
   areaNum = rec;

   return df->write(rec-1,*this);
}

bool
MsgArea::clear(int rec)
{
   CLEAR_OBJECT(*((_MsgArea *)this));

   return write(rec);
}

int
MsgArea::numAreas()
{
   return int(df->numRecords());
}

bool
MsgArea::remove(int rec)
{
   return df->remove(rec-1);
}


dword
MsgArea::crc()
{
   return crc32(this,sizeof(_MsgArea));
}

FileArea::FileArea()
{
   if(file_count <= 0)
   {
      f.open(FileName(syspath,"FILECFG.PRO"),fmode_rw | fmode_copen);

      file_count = 0;

      if(!f.opened()) return;

      df = new DynamicArrayFile<_FileArea>(f);

      df->setEmptyFunc(fEmpty);

      selStart(-1);
      selEnd(-1);
   }

   file_count++;
}

FileArea::~FileArea()
{
    if(file_count <= 1 && f.opened())
    {
       delete df;

       f.close();

       file_count = 1;
    }

    file_count--;
}

bool
FileArea::read(int rec)
{
   areaNum = rec;

   return df->read(rec-1,*this);
}

bool
FileArea::write(int rec)
{
   areaNum = rec;

   return df->write(rec-1,*this);
}

bool
FileArea::clear(int rec)
{
   CLEAR_OBJECT(*((_FileArea *)this));

   return write(rec);
}

int
FileArea::numAreas()
{
   return int(df->numRecords());
}

bool
FileArea::remove(int rec)
{
   return df->remove(rec-1);
}

dword
FileArea::crc()
{
   return crc32(this,sizeof(_FileArea));
}

int
newAreaNumber(Area& a, bool file)
{
   int n = a.numAreas();
   if(n < (file ? MAX_FILEAREA : MAX_MSGAREA)) return n + 1;
   for(int i = 1; i <= n; i++) if(a.read(i) && !(file ? ((FileArea&)a).name[0] : ((MsgArea&)a).name[0])) return i;
   return 0;
}
