#define Use_LinkedList
#define Use_TagList

#include <string.h>
#include <string>
#include <ctype.h>
#include <dos.h>
#include <stdlib.h>
#include <tswin.hpp>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include "pbx_desc.hpp"
#include "proboard.hpp"
#include "pbx_msgc.hpp"
#include "pbx_upload.hpp"
#include "pbx_callerset.hpp"
#include "pbx_prompt.hpp"
#include "pbx_areaorder.hpp"

static char *valid="ABCDEFGHIJKLMNOPQRSTUVWXYZ_1234567890#$";

static void near getfname(char *s,char *fn);
static bool near displayline(char *line,FileArea& fa);

const int MAX_TAGS = 52;

LinkedList<TagFile> taglist;

TagFile  local_tags[MAX_TAGS];   // PB-X: long names
int      num_local_tags;

static   int remember_area = 0;
static  long remember_pos  = -1;

static int last_tag = 0;

static std::string tag_line[MAX_TAGS];   // PB-X: each tagged file's line as shown, to show again after V
static int cur_tag = -1;                 // the file displayline() is showing

/* PB-X: a coloured description wider than the room next to the file's name
   (45) starts at the left instead, or its picture breaks.  desc_wide = the
   widest line of the description lines that follow, 0 = no colours in them */
static int desc_wide = 0;                // for the next file line
static int desc_left = -1;               // where the lines after it start, -1 = as always

static void
desc_look(const std::vector<std::string>& more)
{
   size_t w = 0;
   bool colour = false;
   for(const std::string& l0 : more)
   {
      size_t a = l0.find_first_not_of(" \t");
      if(a == std::string::npos || !strchr("+|", l0[a])) break;
      std::string l = l0.substr(a + 1);
      while(!l.empty() && strchr(" \t\r\n", l.back())) l.pop_back();
      if(pbx_desc_coloured(l)) colour = true;
      w = std::max(w, pbx_desc_plain(l).size());
   }
   desc_wide = colour ? int(w) : 0;
}

static void
desc_look(File& f, const char *line)      // the lines after a file line; the place in the file stays
{
   desc_wide = 0;
   if(!*line || !(strchr(valid, toupper((unsigned char)*line)) || *line == '"' || *line == '!')) return;
   long at = f.pos();
   std::vector<std::string> v;
   char b[500];
   while(v.size() < 100 && f.readLine(b, 499))
   {
      const char *p = b;
      while(*p == ' ' || *p == '\t') p++;
      if(!*p || !strchr("+|", *p)) break;
      v.push_back(b);
   }
   f.seek(at);
   desc_look(v);
}

char tag_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890*#$!@%+=&?|></\~^";

static bool eol = FALSE;

void pbx_view_tagged(TagFile& t);          // PB-X: pbx_fileview.cpp

static int
filelist_more()
{
   // PB-X: V = view a file.  A theme that puts its own key after Tag and Edit
   //       in prompts 134 / 347 has the word in its text already; for the
   //       others PB-X adds the key V and prompt 494.
   String keys = eol ? K_END_OF_LIST_TAG : K_MORE_TAG;
   const int viewkey = eol ? 3 : 5;
   bool addview = keys.len() == viewkey;
   if(addview) keys << 'V';

   int rep;
   int i;

   byte oldcolor=SCREEN.attrib();

   for(;;)
   {

      if(eol)
         io << S_END_OF_LIST_TAG;
      else
         io << S_MORE_TAG;

      if(addview) io << S_FV_VIEW_KEY;

      if(eol)
         rep = wait_language_hotkeys(keys);
      else
         rep = wait_language_hotkeys(keys);

      io << '\r' << String(' ',79) << '\r';

      if(rep == '\r') rep = 0;

      if(rep == (eol ? 1 : 3))
      {
         io.show_remote = TRUE;

         String tagged;

         io << '\r' << S_ENTER_FILE_TAGS;

         byte tagcharcol = SCREEN.attrib();

         for(;;)
         {
            char c = toupper(io.wait());

            if(c == '\r') break;

            if(c == '\b' && tagged.len())
            {
               io << "\b\b  \b\b";

               tagged.delLast();
            }

            if(tagged.len() >= 26) continue;

            for(i=0; tag_chars[i] ; i++)
            {
               if(c == tag_chars[i]) break;
            }

            if(tag_chars[i] && i < num_local_tags)
            {
               io << c << "\7,";
               io.fullcolor(tagcharcol);
               tagged << c;
            }
         }

         for(i=0;i<tagged.len();i++)
         {
            int j;   // PB-X: was declared in for()
            for(j=0; tag_chars[j] ; j++)
            {
               if(tagged[i] == tag_chars[j]) break;
            }

            if(!tag_chars[j]) continue;

            if(j+1 > num_local_tags) continue;

            if(!is_tagged(local_tags[j].name , local_tags[j].area))
               taglist.add(local_tags[j]);
         }

         io << '\r' << S_X_FILES_TAGGED(form("%d",taglist.count()));

         io.wait('\r');

         io << "\7\r" << String(' ',language_string_length(S_X_FILES_TAGGED(form("%d",taglist.count())))) << '\r';

      }

      if(rep == viewkey)                     // PB-X: view a file
      {
         io.show_remote = TRUE;

         io << '\r' << S_FV_WHICH;

         char c = toupper(io.wait());
         int j = 0;
         while(tag_chars[j] && tag_chars[j] != c) j++;

         io << '\r' << String(' ',79) << '\r';

         if(c != '\r' && tag_chars[j] && j < num_local_tags)
         {
            pbx_view_tagged(local_tags[j]);

            // the files that were on the screen, with their letters again
            int first = num_local_tags > last_tag && last_tag > 0 ? last_tag : 0;   // the letters go round
            int show  = user.screenLength - 4;
            if(show < 5) show = 5;
            int skip  = num_local_tags > show ? num_local_tags - show : 0;
            for(int t = skip; t < num_local_tags; t++)
               io << (char *)tag_line[(first + t) % num_local_tags].c_str();
            linecounter(0);
         }

         continue;
      }

      if(rep == (eol ? 2:4))
      {
         io.show_remote = TRUE;

         edit_taglist();

         io << "\f\7";

         rep = 0;

      }

      if(eol)
      {
         if(rep == 0) break;
      }
      else
      {
         if(rep >= 0 && rep <= 2) break;
      }

   }

   io.show_remote = TRUE;

   io.fullcolor(oldcolor);

   return rep;
}

void
clear_tags()
{
   last_tag       = 0;
   num_local_tags = 0;
}

static bool
is_whitespace(char c)
{
   return (c==' ' || c=='\t');
}

static char
first_nonblank( char *line )
{
   char f =*line;

   if(is_whitespace(*line))
   {
      int i;   // PB-X: was declared in for()
      for(i=0 ; line[i] != '\0' && is_whitespace(line[i]) ; i++) {}

      f = line[i];
   }

   return f;
}

static int
display_areaname(int areanum, char *areaname , int prevsize)
{
   pbx_say((char *)S_AREA_PROGRESS, { std::to_string(areanum), (char *)form("%*s",-prevsize,areaname) });
   io << "\r\xFF";

   return strlen(areaname);
}

void
list_files(char *data)
{
   FileArea fa;
   int areanum;

   io << "\f\n" << S_FILELIST_PRESS_S_TO_STOP << "\n\n\xFF";

   linecounter(2);
   io.enablestop();

   if(toupper(data[0])=='X')
      areanum = user.fileArea;
   else
      areanum = atoi(data);

   if(!fa.read(areanum)) return;

   if(pbx_caller_set(PBX_SET_FILELIST) && pbx_file_list(areanum)) return;   // PB-X: the lightbar list

   LOG(2,"Files listed (%s)",fa.name);

   File tf;
   if(!tf.open(fa.listpath,fmode_read | fmode_text))
   {
      LOG("Can't open file list %s",fa.listpath);
      return;
   }

   eol = FALSE;
   io.more_func = filelist_more;
   clear_tags();

   char *line = new char[500];

   bool interrupted = FALSE;

   remember_area = fa.areaNum;
   remember_pos  = 0;

   while(tf.readLine(line,499))
   {
      strip_linefeed(line);
      desc_look(tf, line);

      if(!displayline(line,fa))
      {
         interrupted = TRUE;
         break;
      }

      remember_pos = tf.pos();
   }

   io.more_func = NULLFUNC;

   delete [] line;

   if(!interrupted)
   {
      if(num_local_tags)
      {
         eol = TRUE;
         filelist_more();
      }

   }
}

/* PB-X: every #tag in the areas searched, with how many files have it; FALSE = none */
static bool
show_tags(BitArray& arealist, int group)
{
   std::map<std::string,int> n;
   FileArea fa;
   char line[500];
   for(int z : pbx_areas_in_order(true))
   {
      if(!arealist[z] || !fa.read(z) || !check_access(fa.level,fa.flags,fa.flagsNot)) continue;
      if(group && !fa.allGroups && fa.groups[0] != group && fa.groups[1] != group && fa.groups[2] != group && fa.groups[3] != group) continue;
      File tf;
      if(!tf.open(fa.listpath,fmode_read | fmode_text)) continue;
      while(tf.readLine(line,499))
         for(char *p = strchr(line,'#'); p; p = strchr(p + 1,'#'))
         {
            if(p == line || !strchr(" +!;|,",p[-1])) continue;      /* not in a file name */
            std::string t = "#";
            for(char *q = p + 1; isalnum((unsigned char)*q) || *q == '-' || *q == '_'; q++) t += char(tolower((unsigned char)*q));
            if(t.size() > 2 && t.size() < 22 && t.find_first_not_of("#0123456789") != std::string::npos) n[t]++;
         }
   }
   if(n.empty()) { pbx_say((char *)S_FS_NO_TAGS, {}); return FALSE; }
   std::vector<std::pair<int,std::string>> v;
   for(auto& x : n) v.push_back({ -x.second, x.first });
   std::sort(v.begin(), v.end());
   pbx_say((char *)S_FS_TAGS_HEAD, {});
   int per = std::max(1, pbx_mc_cols() / 29), k = 0;
   for(auto& x : v)
   {
      pbx_say((char *)S_FS_TAG, { x.second, std::to_string(-x.first) });
      if(++k % per == 0) io << '\n';
      if(k >= per * 18) break;
   }
   if(k % per) io << '\n';
   return TRUE;
}

void
keyword_search(char *data)
{
   FileArea fa;
   char item[41];

   io << "\f\n";
   pbx_say((char *)S_FS_HINT, {});
   io << S_KEYWORD_SEARCH_TITLE_AND_PROMPT;

   io.read(item,40,READMODE_UPALL);

   if(!*item) return;

   int group = 0;

   String param[40];
   BitArray arealist(MAX_FILE_AREAS,1);

   int npara=parse_data(data,param);

   create_arealist(param,npara,arealist);

   for(int i = 0;i<npara;i++)
   {
      if(param[i] == "/FG")
         group           = user.fileGroup;

      if(!strnicmp(param[i],"/FG=",4))
         group           = atoi(&param[i][4]);
   }

   if(!strcmp(item,"#"))                          // PB-X: the tags in use
   {
      if(!show_tags(arealist,group)) return;
      std::string q = pbx_mc_ask((char *)S_FS_ASK_TAG, 40, "#");
      if(q.empty() || q == "#") return;
      strcpy(item, q.c_str());
   }
   PbxQuery query;                                // PB-X: words, "phrases", -without, #tags - in the whole description
   query.parse(item);

   LOG(2,"Keyword search (%s)",item);

   io << "\n\f\n" << S_SEARCHING_FOR_KEYWORD(item) << "\n\n";

   linecounter(2);
   io.enablestop();
   File tf;

   char *line = new char[500];

   eol = FALSE;
   io.more_func = filelist_more;
   clear_tags();

   bool interrupted = FALSE;
   int prev_arealen = 1;

   for(int z : pbx_areas_in_order(true))
   {
      if(interrupted) break;
      bool linefeed = TRUE;

      if(!arealist[z] || !fa.read(z) || !check_access(fa.level,fa.flags,fa.flagsNot)) continue;

      if(group && !fa.allGroups)
      {
         int g;   // PB-X: was declared in for()
         for(g=0;g<4;g++)
         {
            if(fa.groups[g] == group)
               break;
         }

         if(g==4)
            continue;
      }

      prev_arealen = display_areaname(z,fa.name,prev_arealen);

      if(stopped) break;

      tf.close();
      if(!tf.open(fa.listpath,fmode_read | fmode_text))
      {
         LOG("Can't open file list %s",fa.listpath);
         continue;
      }

      std::vector<std::string> rec;               // PB-X: a file's name line and all its description lines
      auto show = [&]()
      {
         if(!rec.empty() && !interrupted)
         {
            std::string all;
            for(const std::string& l : rec) all += (all.empty() ? "" : " ") + (all.empty() ? l : l.substr(l.find_first_not_of(" \t+!;|") == std::string::npos ? l.size() : l.find_first_not_of(" \t+!;|")));
            if(query.match(pbx_desc_plain(all)))
            {
               if(linefeed) { io << '\n'; if(linecounter()) interrupted = TRUE; }
               linefeed = FALSE;
               for(size_t i = 0; i < rec.size() && !interrupted; i++)
               {
                  char out[500];                         /* not in "line": the next file's name is still in it */
                  strcpy(out, rec[i].c_str());
                  if(!i) desc_look(std::vector<std::string>(rec.begin() + 1, rec.end()));
                  if(!displayline(out,fa)) interrupted = TRUE;
               }
            }
         }
         rec.clear();
      };
      while(!interrupted && tf.readLine(line,499))
      {
         strip_linefeed(line);
         char fnb = first_nonblank(line);
         if(*line && (strchr(valid,toupper(*line)) || *line == '"')) { show(); if(!interrupted) rec.push_back(line); }
         else if(!rec.empty() && rec.size() < 60 && fnb && strchr("+!;|",fnb)) rec.push_back(line);
         else show();
      }
      show();
   }

   delete [] line;

   io.more_func = NULLFUNC;

   if(num_local_tags && !interrupted)
   {
      eol = TRUE;
      filelist_more();
   }
}



#define MAX_NEWFILES 200



void new_files( char *data )
{
     int      group = 0;
     FileArea fa;
     Date     cmpdate;
     char     dateinput[ 9 ];
     String   param[ 40 ];
     BitArray arealist( MAX_FILE_AREAS, 1 );
     
     struct   newfile
     {
          char name[ 13 ];
     }
          *newf;

     int npara  =  parse_data( data, param );


     for ( int i = 0;  i < npara;  i++ )
     {
          if ( param[ i ]  ==  "/FG" )
          {
               group  =  user.fileGroup;
          }


          if ( ! strnicmp( param[ i ],  
                           "/FG=",  
                           4 ) )
          {
               group  =  atoi( & param[ i ][ 4 ] );
          }
     }


     LOG( 2, "New files listed" );


     io << "\f\n" 
        << S_NEW_FILES_SEARCH_TITLE_AND_PROMPT( date_formats_long[ user.dateFormat ] );

     InputDate( cmpdate, user.dateFormat );


     if ( ! cmpdate.ok() )
     {
          cmpdate         = user.lastNewFilesCheck;
          newFilesChecked = TRUE;
     }


     io << "\n\f\n"
        << S_SEARCHING_FOR_NEW_FILES( form( "%d %s %4d",
                                            cmpdate[ 0 ],
                                            months_short[ cmpdate[ 1 ] ],
                                            cmpdate[ 2 ]  +  1900 ) )

                                            // Y2K LOOKS OKAY FOR 4-DIGIT
        << "\n\n\xFF";


     create_arealist( param,
                      npara,
                      arealist );


     newf  =  new newfile[MAX_NEWFILES];


     linecounter( 2 );

     io.enablestop();


     eol          = FALSE;
     io.more_func = filelist_more;

     clear_tags();


     char *line          =  new char[ 500 ];
     bool  interrupted   =  FALSE;
     int   prev_arealen  =  1;


     for ( int z : pbx_areas_in_order( true ) )
     {
          if ( interrupted ) break;
          bool linefeed = TRUE;


          if ( ! arealist[ z ]  || 
               ! fa.read( z )   || 
               ! check_access( fa.level,
                               fa.flags,
                               fa.flagsNot ) )
          {
               continue;
          }


          if ( group  && 
               ! fa.allGroups )
          {
               int g;   // PB-X: was declared in for()
               for(g = 0;  g < 4;  g++ )
               {
                    if ( fa.groups[ g ]  ==  group )
                    {
                         break;
                    }
               }              


               if ( g == 4 )
               {
                    continue;
               }
          }


          prev_arealen  =  display_areaname( z,
                                             fa.name,
                                             prev_arealen );

          if ( stopped )
          {
               interrupted = TRUE;
               
               break;
          }


          DirScan find( FileName( fa.filepath, "*.*" ) );


          int num_new;   // PB-X: was declared in for()
          for(num_new = 0;  
          
                int( find )  &&  
                num_new < MAX_NEWFILES;
                
                find++ )
          {
               if ( find.date() >= cmpdate )
               {
                    strcpy( newf[ num_new++ ].name,  find.name() );
               }
          }


          if ( ! num_new ) 
          {
               continue;
          }


          File tf;


          if ( ! tf.open( fa.listpath,
                          fmode_read | fmode_text ) )
          {
               LOG( "Can't open file list %s",  fa.listpath );

               continue;
          }


          for ( bool found = FALSE;  tf.readLine( line, 499 ); )
          {
               strip_linefeed( line );


               if ( ( strchr( valid,  toupper( *line ) ) || *line == '"' )  &&    // PB-X
                    *line )
               {
                    char file[ 256 ];


                    found = FALSE;


                    getfname( line, file );

                    strupr( file );


                    int i;   // PB-X: was declared in for()
                    for(i = 0;  i < num_new;  i++ )
                    {
                         if ( ! strcmp( newf[ i ].name,  file ))
                         {
                              break;
                         }
                    }


                    if ( i < num_new )
                    {
                         found = TRUE;


                         if ( linefeed )
                         {
                              io << '\n';


                              if ( linecounter() )
                              {
                                   interrupted = TRUE;

                                   break;
                              }
                         }
                    
                    
                         linefeed = FALSE;
                    
                    
                         desc_look( tf, line );
                         if ( ! displayline( line, fa ) )
                         {
                              interrupted = TRUE;

                              break;
                         }
                    }
               }
               else
               {
                    char fnb  =  first_nonblank( line );


                    if ( fnb    && 
                         found  && 
                         strchr( "+|!;", fnb ) )
                    {
                         if ( linefeed )
                         {
                              io << '\n';


                              if ( linecounter() )
                              {
                                   interrupted = TRUE;

                                   break;
                              }
                         }
                    
                    
                         linefeed = FALSE;

                    
                         desc_look( tf, line );
                         if ( ! displayline( line, fa ) )
                         {
                              interrupted = TRUE;

                              break;
                         }
                    }
               }
          }
     }


     delete [] line;
     delete [] newf;


     io.more_func = NULLFUNC;


     if ( ! interrupted )
     {
          if ( num_local_tags )
          {
               eol = TRUE;

               filelist_more();
          }

     }
}


void
filename_search(char *data)
{
   int group = 0;
   char search[61];   // PB-X: long names

   io << "\f\n" << S_FILENAME_SEARCH_TITLE_AND_PROMPT;

   io.read(search,60,READMODE_UPALL);

   if(!*search) return;

   FileArea fa;
   String param[40];
   BitArray arealist(MAX_FILE_AREAS,1);

   int npara = parse_data(data,param);

   for(int i = 0;i<npara;i++)
   {
      if(param[i] == "/FG")
         group           = user.fileGroup;

      if(!strnicmp(param[i],"/FG=",4))
         group           = atoi(&param[i][4]);
   }

   LOG(2,"Filename search (%s)",search);

   io << "\n\f\n" << S_SEARCHING_FOR_FILENAME(search) << "\n\n\xFF";

   create_arealist(param,npara,arealist);

   linecounter(2);
   io.enablestop();

   char *line = new char[500];

   bool interrupted = FALSE;
   int prev_arealen = 1;

   eol = FALSE;
   io.more_func = filelist_more;
   clear_tags();

   for(int z : pbx_areas_in_order(true))
   {
      if(interrupted) break;
      bool linefeed = TRUE;

      if(!arealist[z] || !fa.read(z) || !check_access(fa.level,fa.flags,fa.flagsNot)) continue;

      if(group && !fa.allGroups)
      {
         int g;   // PB-X: was declared in for()
         for(g=0;g<4;g++)
         {
            if(fa.groups[g] == group)
               break;
         }

         if(g==4)
            continue;
      }

      prev_arealen = display_areaname(z,fa.name,prev_arealen);

      File tf;

      if(!tf.open(fa.listpath,fmode_read | fmode_text))
      {
         LOG("Can't open file list %s",fa.listpath);
         continue;
      }

      if(stopped)
      {
         interrupted = TRUE;
         break;
      }

      for(bool found = FALSE ; tf.readLine(line,499) ; )
      {
         strip_linefeed(line);
         if((strchr(valid,toupper(*line)) || *line == '"') && *line)   // PB-X: "long name"
         {
            found=0;
            char file[256];
            getfname(line,file);
            if(!matchfile(search,file)) continue;

            found = TRUE;

            if(linefeed)
            {
               io << '\n';

               if(linecounter())
               {
                  interrupted = TRUE;
                  break;
               }
            }
            linefeed = FALSE;

            desc_look(tf, line);
            if(!displayline(line,fa))
            {
               interrupted = TRUE;
               break;
            }
         }
         else
         {
            char fnb = first_nonblank(line);

            if(fnb && found && strchr("+|!;",fnb))
            {
               if(linefeed)
               {
                  io << '\n';

                  if(linecounter())
                  {
                     interrupted = TRUE;
                     break;
                  }
               }

               linefeed = FALSE;

               desc_look(tf, line);
               if(!displayline(line,fa))
               {
                  interrupted = TRUE;
                  break;
               }
            }
         }
      }
   }

   delete [] line;

   io.more_func = NULLFUNC;

   if(!interrupted)
   {
      if(num_local_tags)
      {
         eol = TRUE;
         filelist_more();
      }

   }
}

// PB-X: a long file name is written in quotes: "Long Name (1990).zip"
static const char *
take_fname(const char *s, String& fn)
{
   fn = "";
   if(*s == '"')
   {
      for(s++ ; *s && *s != '"' ; s++) fn << *s;
      if(*s == '"') s++;
      return s;
   }
   while(!is_whitespace(*s) && *s) fn << (*s++);
   return s;
}

static void near
getfname(char *s,char *fn)
{
   String f;
   take_fname(s, f);
   strncpy(fn, f, 255);
   fn[255] = '\0';
}

void
split_line( char *s , String& fname , Date& date , long& size , int& counter , String& desc , FileArea& fa)
{
   char *prev_s;
   String token;

   size = -1;
   date.set(0,0,0);

   s = (char *)take_fname(s, fname);   // PB-X: quoted long names

   prev_s = s;

   while(*s)
   {
      token.clear();

      prev_s = s;

      while(is_whitespace(*s) && *s) s++;                   // Skip whitespace
      while(!is_whitespace(*s) && *s) token << (*s++);

      bool date_del_found = FALSE;
      bool non_num_found  = FALSE;

      for(int j=0;token[j];j++)
      {
         char c = token[j];

         if(strchr("/-.",c))
            date_del_found = TRUE;
         else
            if(!isdigit(c))
               non_num_found = TRUE;
      }

      if(non_num_found)
         break;

      if(date_del_found)
         parse_date(date,token,fa.dateFormat);
      else
         size = atol(token);

      if(!*s)
         prev_s = s;
   }

   s = prev_s;

   while(is_whitespace(*s) && *s) s++;                   // Skip whitespace

   desc = s;

   if(size<0 || !date.ok())
   {
      DirScan f(FileName(fa.filepath,fname));

      if(!int(f))
      {
         size = 0;
         date(0,0,0);
      }
      else
      {
         if(!date.ok())
            date = f.date();

         if(size < 0)
            size = f.size();
      }
   }

   counter = 0;

   bool in_counter = FALSE;
   String counter_string;

   for(int i=0 ; desc[i] ; i++)
   {
      if(desc[i] == ']')
      {
         i++;
         while(is_whitespace(desc[i]) && desc[i]) i++;

         if(!desc[i]) i--;

         desc.del(0,i);

         counter = atoi(counter_string);
         break;
      }

      if(in_counter)
      {
         if(isdigit(desc[i]))
            counter_string << desc[i];
         else
            break;
      }

      if(desc[i] == '[')
         in_counter = TRUE;
   }
}

static void
RemoveDangerousChars(String& s)
{
   if(strpbrk(s,"\x09\x18\x19"))
   {
      int i;

      while((i = s.find("\x09")) >= 0)
         s.del(i,1);
      while((i = s.find("\x18")) >= 0)
         s.del(i,1);
      while((i = s.find("\x19")) >= 0)
         s.del(i,1);
   }
}



static 
bool near displayline( char     *line,
                       FileArea &fa )
{
     String str;
     String wrap;
     String wrapcolor;
     int    left_margin;


     if ( 
          (
            strchr( valid,  toupper( *line ) )  || 
            *line == '"'                        ||     // PB-X: "long name"

            (
              *line=='!'  && 
              strchr( valid,  toupper( line[ 1 ] ) )
            )
          )
          && *line )
     {
          Date   date;
          long   size;
          int    counter;
          String fname;
          String desc;


          split_line( line, 
                      fname, 
                      date, 
                      size, 
                      counter, 
                      desc, 
                      fa );

          RemoveDangerousChars( desc );


          str  =  fullcolor_string( cfg.listColorTag );

          local_tags[ last_tag ].area  =  fa.areaNum;


          strncpy( local_tags[ last_tag ].name,  fname, 255 );   // PB-X: long names
          local_tags[ last_tag ].name[ 255 ] = '\0';
          if ( fname.len() <= 12 )
               strupr( local_tags[ last_tag ].name );


          cur_tag = size ? last_tag : -1;                // PB-X


          if ( size )
          {
               str  <<  tag_chars[ last_tag ] 
                    <<  ' ';


               if ( last_tag >= num_local_tags ) 
               {
                    num_local_tags  =  last_tag + 1;
               }


               last_tag  =  ( ++last_tag )  %  
                            min( MAX_TAGS,
                                 (
                                  /* rip_mode 
                                    ? rip_screenlines
                                    : */
                                         user.screenLength 
                                 )
                               );
          }
          else
          {
               str << "  ";
          }


          str  <<  fullcolor_string( cfg.listColorFileName );

          if ( fname.len() > 12 )                        // PB-X: long name on
          {                                              // its own line
               str  <<  (char *) fname  <<  "\n"  <<  String( ' ', 15 );
          }
          else
               str  <<  form( "%-12s ",  (char *) fname );


          if ( size )
          {
               str  <<  fullcolor_string( cfg.listColorDate );

               str  <<  date.format( date_formats_long[ user.dateFormat ] );


            // form( "%02d/%02d/%02d",
            //       date[ ( cfg.europe ? 0 : 1 ) ],
            //       date[ ( cfg.europe ? 1 : 0 ) ],
            //       date[ 2 ] % 100 );                // Y2K FIXED!
            //       date[ 2 ] );                      // Y2K BUG!


               str  <<  fullcolor_string( cfg.listColorSize );


               if ( ( size + 512L )  /  1024L  >  1000L )
               {
                    str  <<  form( "%2ld.%1ldM ",
                                   ( size + 512L )  /    1024L / 1024L,
                                 ( ( size + 512L )  %  ( 1024L * 1024L ) )  /  
                                     1024L * 10L / 1024L );
               }
               else
               {
                    if ( size >= 1000L )
                    {
                         str  <<  form( "%4ldk ", 
                                        ( size + 512L )  /  1024L );
                    }
                    else
                    {
                         str  <<  form( "%4ldb ",  size );
                    }
               }
          }
          else
          {
               str  <<  fullcolor_string( cfg.listColorMissing );
               str  <<  "  <MISSING>   ";
          }


          if ( ! cfg.hideFileCounter )
          {
               str  <<  fullcolor_string( cfg.listColorCounter );
               str  <<  form( "[%02d]",  counter );


               if ( counter < 100 )
               {
                    str << ' ';
               }
          }


          wrapcolor  =  fullcolor_string( cfg.listColorDesc );
          
          
          str << wrapcolor;
          io  << str;

          if ( cur_tag >= 0 )
               tag_line[ cur_tag ] = (char *) str;       // PB-X


          if ( stopped ) 
          {
               return FALSE;
          }


          left_margin  =  34  -  5 * cfg.hideFileCounter;

          str = desc;

          desc_left = -1;                                // PB-X
          if ( desc_wide )
          {
               int w = std::max( desc_wide, int( pbx_desc_plain( (char *) desc ).size() ) );
               if ( w > 79 - left_margin  &&  w <= 77 )
               {
                    left_margin = desc_left = 1;
                    io << '\n' << ' ';
                    if ( cur_tag >= 0 ) { tag_line[ cur_tag ] += "\n"; cur_tag = -1; }
                    if ( linecounter()  ||  stopped ) return FALSE;
               }
          }
          desc_wide = 0;
     }
     else
     {
          char fnb  =  first_nonblank( line );

          cur_tag = -1;                                  // PB-X


          if ( fnb  && 
               strchr( "+|", fnb ) )
          {
               line  =  strchr( line, fnb );
          }


          switch ( *line )
          {
               case '|':
               case '+':

                    line++;

                    while ( is_whitespace( *line )  && 
                            *line != '\0' )
                    {
                         line++;
                    }


                    left_margin  =  desc_left >= 0 ? desc_left : 34  -  5 * cfg.hideFileCounter;
                    wrapcolor    =  fullcolor_string( cfg.listColorDesc );

                    io.fullcolor( cfg.listColorDesc );

                    io  <<  String( ' ', left_margin );
               
                    break;


               case '!':
               
                    left_margin = 0;

                    io.fullcolor( cfg.listColorDesc );

                    wrapcolor  =  fullcolor_string( cfg.listColorDesc );

                    line++;
               
                    break;


               case ';':
               
                    left_margin = 0;

                    io.fullcolor( cfg.listColorDesc );

                    wrapcolor  =  fullcolor_string( cfg.listColorDesc );

                    line++;
               
                    break;


               default :
               
                    left_margin = 0;

                    io.fullcolor( cfg.listColorSeperator );

                    wrapcolor  =  fullcolor_string( cfg.listColorSeperator );
               
                    break;
          }


          str = line;

          RemoveDangerousChars( str );
     }


     str.replace( "\t", " " );


     if ( stopped ) 
     {
          return FALSE;
     }


     // PB-X: a description with colours (ANSI, |00 to |23): only those are
     // sent, and they don't count for the width
     if ( pbx_desc_coloured( (char *) str ) )
     {
          std::vector<std::string> part;

          if ( ansi_mode )
               part  =  pbx_desc_show( (char *) str, 79 - left_margin );
          else
          {
               std::string t = pbx_desc_plain( (char *) str );
               size_t w = size_t( 79 - left_margin );
               for ( size_t i = 0;  i == 0 || i < t.size();  i += w )
                    part.push_back( t.substr( i, w ) );
          }

          for ( size_t i = 0;  i < part.size();  i++ )
          {
               if ( i )
                    io  <<  wrapcolor  <<  String( ' ', left_margin );

               if ( ansi_mode )
                    part[ i ] += "\x1b[0m";

               for ( char c : part[ i ] ) io << c;

               io << '\n';

               if ( cur_tag >= 0 )
               {
                    tag_line[ cur_tag ] += part[ i ] + "\n";
                    cur_tag = -1;
               }

               if ( linecounter()  ||  stopped )
                    return FALSE;
          }

          io.flush();

          return TRUE;
     }


     for ( ; ; )
     {
          int l  =  wordwrap( str,
                              wrap,
                              79 - left_margin );

          str << '\n';
          io  << str;

          if ( cur_tag >= 0 )                            // PB-X
          {
               tag_line[ cur_tag ] += (char *) str;
               cur_tag = -1;
          }


          if ( linecounter()  || 
               stopped ) 
          {
               return FALSE;
          }


          if ( ! l ) 
          {
               break;
          }


          io  <<  wrapcolor 
              <<  String( ' ', left_margin );

          if ( stopped ) 
          {
               return FALSE;
          }


          str = wrap;
     }


     io.flush();


     return TRUE;
}


