/***********************************************************************/
/* NEWS.PEX - Shadowscope News for ProBoard 2.30                       */
/*                                                                     */
/* Port of XQ-ABOARD.MPS (news board by XQTR, as set up on Shadowscope */
/* BBS under Mystic).  Same NEWS.TXT format: one line per screen line, */
/* Mystic |xx colour codes allowed.                                    */
/*                                                                     */
/*   NEWS SHOW  [file]  - show the news (arrow keys / PgUp / PgDn /    */
/*                        Home / End, ESC or ENTER to leave)           */
/*   NEWS LOGIN [file]  - same, but only if the news changed since the */
/*                        caller last saw it (sysops always see it)    */
/*   NEWS EDIT  [file]  - sysop news editor                            */
/*                                                                     */
/* [file] defaults to NEWS.TXT in the ProBoard system directory.       */
/* Background screen: NEWSBG.ANS in the text files directory.         */
/*                                                                     */
/* 12-23-2026 (PB-X): sysop keys while reading, as Mystic's xq-aboard: */
/*   E = A)dd news item / E)dit whole file / Q)uit, A = add at once.   */
/*   Both use PB-X's full-screen editor (menu function 82 edittext /   */
/*   editfile).  Sysop = level 255, as Mystic's s255.                  */
/*                                                                     */
/* 12-26-2026: NEWS.INI in the theme's text files directory gives each */
/*   theme its own colours, window and words (see NEWS.DOC).           */
/*   Under 80 columns (also a Commodore, 40 x 25): a short heading and */
/*   the text wrapped to the screen, as Mystic's xq-aboard.            */
/***********************************************************************/

#include "pb_sdk.h"

#define MAX_LINES   1000
#define LINE_LEN    160
#define WRAP        50
#define SYSOP_LEVEL 255

#define K_UP    1001
#define K_DN    1002
#define K_PGUP  1003
#define K_PGDN  1004
#define K_HOME  1005
#define K_END   1006

static char newsfile[80];
static char seenfile[80];
static char *line[MAX_LINES + 1];       /* each line is malloc()ed */
static char rbuf[LINE_LEN];
static int  nlines;
static char *view[MAX_LINES + 1];       /* what the viewer shows: line[], or wrapped lines of its own */
static int  nview;
static bool narrow;
static int  up = 244, down = 245;       /* the arrows at "more" */
static bool wrapped;                    /* view[] has lines of its own */

/*---------------------------------------------------------------------*/
/* Output                                                              */
/*---------------------------------------------------------------------*/

/* what NEWS.INI can change, with the values used without it            */
static int  WinX = 7, WinY = 6, WinW = 67, WinH = 16;
static int  Attr = 0x07;                /* news text and its background  */
static int  HelpAttr = 0x07;            /* the bottom line               */
static int  MoreAttr = 0x08;            /* " (^v more) "                 */
static int  MoreX = 35, MoreY = 22, HelpY = 25;
static int  DateC = 7, BarC = 8, TextC = 15;   /* shown for |07 |08 |15   */
static char Screen[ 14 ] = "NEWSBG";
static char HelpT[ 100 ] = "Use Arrow Keys to Navigate. ESC/ENTER to Continue";
static char SysT[ 120 ]  = "|15A|07)dd news item   |15E|07)dit whole file   |15Q|07)uit |08: |15";

static char Head40a[ 100 ] = "|08 \260\261\262|04\333|12 S H A D O W S C O P E |04\333|08\262\261\260";
static char Head40b[ 100 ] = "";        /* empty = a line with N E W S in it */
static char Help40[ 80 ]   = "|08Arrows scroll  ESC/ENTER exits";
static char Sys40[ 100 ]   = "|15A|07)dd  |15E|07)dit all  |15Q|07)uit |08: |15";

static struct { char *key;  int *num;  char *str;  int max; } ini[] =
{
     { "WinX", &WinX, NULL, 0 },         { "WinY", &WinY, NULL, 0 },
     { "WinW", &WinW, NULL, 0 },         { "WinH", &WinH, NULL, 0 },
     { "Attr", &Attr, NULL, 0 },         { "HelpAttr", &HelpAttr, NULL, 0 },
     { "MoreAttr", &MoreAttr, NULL, 0 }, { "MoreX", &MoreX, NULL, 0 },
     { "MoreY", &MoreY, NULL, 0 },       { "HelpY", &HelpY, NULL, 0 },
     { "Date", &DateC, NULL, 0 },        { "Bar", &BarC, NULL, 0 },
     { "Text", &TextC, NULL, 0 },        { "Screen", NULL, Screen, 13 },
     { "Head40a", NULL, Head40a, 99 },   { "Head40b", NULL, Head40b, 99 },
     { "Help40", NULL, Help40, 79 },     { "Sysop40", NULL, Sys40, 99 },
     { "Help", NULL, HelpT, 99 },        { "Sysop", NULL, SysT, 119 },
     { NULL, NULL, NULL, 0 }
};

static void ReadIni( void )
{
     FILE *f;
     char *v, *p;
     int   i;

     strcpy( rbuf, Config->txtpath );
     i = strlen( rbuf );
     if ( i && rbuf[ i - 1 ] != '\\' ) strcat( rbuf, "\\" );
     strcat( rbuf, "NEWS.INI" );
     f = fopen( rbuf, "rt" );
     if ( f == NULL ) return;
     while ( fgets( rbuf, LINE_LEN, f ) != NULL )
     {
          p = strchr( rbuf, '\n' );  if ( p ) *p = '\0';
          p = strchr( rbuf, '\r' );  if ( p ) *p = '\0';
          if ( rbuf[ 0 ] == ';' || rbuf[ 0 ] == '#' ) continue;
          v = strchr( rbuf, '=' );
          if ( v == NULL ) continue;
          *v++ = '\0';
          for ( i = 0; ini[ i ].key; i++ )
               if ( !strcmpl( ini[ i ].key, rbuf ) )
               {
                    if ( ini[ i ].num ) *ini[ i ].num = atoi( v );
                    else { strncpy( ini[ i ].str, v, ini[ i ].max );  ini[ i ].str[ ini[ i ].max ] = '\0'; }
               }
     }
     fclose( f );
     if ( WinH < 1 ) WinH = 1;
     if ( WinW < 1 ) WinW = 1;
}

/* visible length of a text with |xx codes */
static int VisLen( const char *s )
{
     int n = 0;

     while ( *s )
          if ( s[0] == '|' && s[1] >= '0' && s[1] <= '9' && s[2] >= '0' && s[2] <= '9' ) s += 3;
          else { n++;  s++; }
     return n;
}

/* print with Mystic |xx codes; returns number of visible characters.   */
/* attr = the colour to start with; map = in the news: |07 |08 |15 are  */
/* the theme's own three colours                                        */
static int PipeA( const char *s, int attr, int map )
{
     int fg = attr & 15, bg = attr >> 4 & 15, n, vis = 0;

     while ( *s )
     {
          if ( s[0] == '|' && s[1] >= '0' && s[1] <= '9' && s[2] >= '0' && s[2] <= '9' )
          {
               n = ( s[1] - '0' ) * 10 + ( s[2] - '0' );
               if ( map )          n = n == 7 ? DateC : n == 8 ? BarC : n == 15 ? TextC : n;
               if ( n < 16 )       fg = n;
               else if ( n < 32 )  bg = n - 16;
               SetFullColor( (byte) ( fg | ( bg << 4 ) ) );
               s += 3;
               continue;
          }
          if ( s[0] == '|' && s[1] == 'C' && s[2] == 'R' )
          {
               putchar( '\n' );
               s += 3;
               continue;
          }
          putchar( *s++ );
          vis++;
     }
     return vis;
}

static int Pipe( const char *s )
{
     return PipeA( s, 0x07, 0 );
}

static void Spaces( int n )
{
     while ( n-- > 0 ) putchar( ' ' );
}

static bool IsSysop( void )
{
     return (bool) ( CurUser->level >= SYSOP_LEVEL );
}

/*---------------------------------------------------------------------*/
/* News file                                                           */
/*---------------------------------------------------------------------*/

static char *NewLine( const char *s )
{
     char *p = (char *) malloc( strlen( s ) + 1 );
     if ( p != NULL ) strcpy( p, s );
     return p;
}

static void Load( void )
{
     FILE *f;
     char *p;

     while ( nlines > 0 ) free( line[ --nlines ] );
     f = fopen( newsfile, "rt" );
     if ( f == NULL ) return;

     while ( nlines < MAX_LINES && fgets( rbuf, LINE_LEN, f ) != NULL )
     {
          p = strchr( rbuf, '\n' );  if ( p ) *p = '\0';
          p = strchr( rbuf, '\r' );  if ( p ) *p = '\0';
          line[ nlines ] = NewLine( rbuf );
          if ( line[ nlines ] == NULL ) break;
          nlines++;
     }
     fclose( f );

     while ( nlines > 0 && line[ nlines - 1 ][ 0 ] == '\0' ) free( line[ --nlines ] );
}

static void Save( void )
{
     FILE *f;
     int   i;

     strcpy( rbuf, newsfile );
     strcat( rbuf, ".bak" );
     remove( rbuf );
     rename( newsfile, rbuf );                        /* the old news = .bak */
     f = fopen( newsfile, "wt" );
     if ( f == NULL ) { rename( rbuf, newsfile ); return; }
     for ( i = 0; i < nlines; i++ )
     {
          fputs( line[ i ], f );
          fputs( "\n", f );
     }
     fclose( f );
}

/* fingerprint of the news text (changes whenever the news changes) */
static void FileStamp( unsigned *d, unsigned *t )
{
     int   i;
     char *p;

     *d = 0;  *t = nlines;
     for ( i = 0; i < nlines; i++ )
          for ( p = line[ i ]; *p; p++ )
          {
               *d = ( *d << 1 ) + ( *d >> 15 ) + (byte) *p;
               *t += (byte) *p;
          }
}

/* has the caller seen this version of the news?  (and remember it)    */
static bool AlreadySeen( void )
{
     FILE    *f;
     unsigned d, t, rec[ 2 ];
     long     pos;
     bool     seen = FALSE;

     FileStamp( &d, &t );
     pos = l_mul( (long) UserRecNr, 4L );

     f = fopen( seenfile, "r+b" );
     if ( f == NULL ) f = fopen( seenfile, "w+b" );
     if ( f == NULL ) return FALSE;

     rec[ 0 ] = rec[ 1 ] = 0;
     if ( fseek( f, pos, SEEK_SET ) == 0 && fread( rec, sizeof( unsigned ), 2, f ) == 2 )
          if ( rec[ 0 ] == d && rec[ 1 ] == t ) seen = TRUE;

     if ( !seen )
     {
          rec[ 0 ] = d;  rec[ 1 ] = t;
          fseek( f, pos, SEEK_SET );
          fwrite( rec, sizeof( unsigned ), 2, f );
     }
     fclose( f );
     return seen;
}

/*---------------------------------------------------------------------*/
/* Keyboard: remote ANSI cursor keys + local keyboard                  */
/*---------------------------------------------------------------------*/

static unsigned long Ticks( void )
{
     return *( (unsigned long far *) 0x0040006CL );
}

/* next character within ~0.5 s, or 0 */
static int NextChar( void )
{
     unsigned long start = Ticks();
     char c;

     while ( Ticks() - start < 9 )
     {
          c = PeekChar();
          if ( c ) return (byte) c;
     }
     return 0;
}

static int GetKey( void )
{
     int  c, c2, c3;
     KEY  k;

     for ( ;; )
     {
          c = (byte) PeekChar();
          if ( c == 0 )
          {
               k = ScanKey();
               switch ( k )
               {
                    case KEY_UP:   return K_UP;
                    case KEY_DN:   return K_DN;
                    case KEY_PGUP: return K_PGUP;
                    case KEY_PGDN: return K_PGDN;
                    case KEY_HOME: return K_HOME;
                    case KEY_END:  return K_END;
               }
               continue;
          }

          ResetInactivity();

          if ( c != 27 ) return c;

          c2 = NextChar();
          if ( c2 != '[' && c2 != 'O' ) return 27;

          c3 = NextChar();
          switch ( c3 )
          {
               case 'A': return K_UP;
               case 'B': return K_DN;
               case 'H': return K_HOME;
               case 'F':
               case 'K': return K_END;
               case 'V': return K_PGUP;
               case 'U': return K_PGDN;
               case '1': case '7': NextChar(); return K_HOME;
               case '4': case '8': NextChar(); return K_END;
               case '5': NextChar(); return K_PGUP;
               case '6': NextChar(); return K_PGDN;
          }
          return 0;
     }
}

/*---------------------------------------------------------------------*/
/* Viewer                                                              */
/*---------------------------------------------------------------------*/

static void AddView( const char *s )
{
     if ( nview < MAX_LINES && ( view[ nview ] = NewLine( s ) ) != NULL ) nview++;
}

static char para[ 420 ];                /* text waiting to be wrapped */

static void AddText( const char *s, int len )
{
     static char b[ LINE_LEN ];

     strcpy( b, "|15 " );
     strncat( b, s, len );
     AddView( b );
}

/* lines of the window's width out of para; all = the last piece too   */
static void WrapPara( bool all )
{
     int w = WinW - 2, cut;
     char *p;

     while ( strlen( para ) > w )
     {
          cut = w;
          while ( cut > 0 && para[ cut ] != ' ' ) cut--;
          if ( cut == 0 ) cut = w;
          AddText( para, cut );
          p = para + cut;
          while ( *p == ' ' ) p++;
          memmove( para, p, strlen( p ) + 1 );
     }
     if ( all && para[ 0 ] ) { AddText( para, strlen( para ) );  para[ 0 ] = '\0'; }
}

/* view[] = the news as it is, or wrapped for a small screen: the date */
/* on a line of its own, the lines of an item joined and wrapped       */
static void MakeView( void )
{
     static char v[ LINE_LEN ], date[ 14 ], b[ 60 ];
     char *s, *d, *t;
     int   i, k;

     if ( wrapped ) while ( nview > 0 ) free( view[ --nview ] );
     nview = 0;
     wrapped = narrow;
     if ( !narrow )
     {
          for ( i = 0; i < nlines; i++ ) view[ i ] = line[ i ];
          nview = nlines;
          return;
     }

     para[ 0 ] = '\0';
     for ( i = 0; i < nlines; i++ )
     {
          for ( s = line[ i ], d = v; *s; )
               if ( s[0] == '|' && s[1] >= '0' && s[1] <= '9' && s[2] >= '0' && s[2] <= '9' ) s += 3;
               else *d++ = *s++;
          while ( d > v && d[ -1 ] == ' ' ) d--;
          *d = '\0';

          date[ 0 ] = '\0';
          t = v;
          if ( v[0] == ' ' && v[1] >= '0' && v[1] <= '9' )       /* " MM/DD/YYYY # text" */
          {
               strncpy( date, v + 1, 10 );
               date[ 10 ] = '\0';
               t = strlen( v ) > 14 ? v + 14 : "";
          }
          else
          {
               for ( k = 0; k < 12 && v[ k ] == ' '; k++ ) ;
               if ( k == 12 ) t = strlen( v ) > 14 ? v + 14 : "";   /* "            # text" */
          }
          while ( *t == ' ' ) t++;

          if ( date[ 0 ] )
          {
               WrapPara( TRUE );
               strcpy( b, "|07 " );
               strcat( b, date );
               strcat( b, " |08" );
               for ( k = 14; k < WinW; k++ ) strcat( b, "\304" );
               AddView( b );
               strcpy( para, t );
          }
          else if ( *t == '\0' )
          {
               WrapPara( TRUE );
               if ( nview > 0 && view[ nview - 1 ][ 0 ] ) AddView( "" );
          }
          else
          {
               if ( para[ 0 ] ) strcat( para, " " );
               strcat( para, t );
          }
          WrapPara( FALSE );
     }
     WrapPara( TRUE );
     while ( nview > 0 && view[ nview - 1 ][ 0 ] == '\0' ) free( view[ --nview ] );
}

/* rows of the caller's screen: ask where the cursor is after sending   */
/* it far down.  CurUser has only what the caller once set; a Commodore */
/* has 25 whatever that says.  0 = no answer.                           */
static int ScreenRows( void )
{
     unsigned long start = Ticks();
     int  r = 0;
     char c;

     printf( "\033[s\033[255B\033[255C\033[6n\033[u" );
     while ( Ticks() - start < 36 )                              /* 2 s */
     {
          c = PeekChar();
          if ( c == 0 ) continue;
          if ( c == '[' ) r = 0;
          else if ( c >= '0' && c <= '9' ) r = r * 10 + ( c - '0' );
          else if ( c == ';' )                         /* row;column R */
          {
               start = Ticks();
               while ( Ticks() - start < 18 && PeekChar() != 'R' ) ;
               return r >= 10 && r < 200 ? r : 0;
          }
     }
     return 0;
}

/* the window under 80 columns, as Mystic's: up to 37 lines of text    */
static void SmallScreen( void )
{
     int rows;

     narrow = (bool) ( CurUser->screenWidth >= 20 && CurUser->screenWidth < 80 );
     if ( !narrow ) return;
     rows = ScreenRows();
     if ( rows == 0 ) rows = CurUser->screenLength;
     if ( rows <= 25 ) { up = '^';  down = 'v'; }          /* a Commodore has no 244 and 245 */
     WinX = 2;
     WinY = 4;
     WinW = CurUser->screenWidth > 60 ? 58 : CurUser->screenWidth - 2;
     WinH = rows > 0 && rows < 44 ? rows - 7 : 37;
     if ( WinH < 10 ) WinH = 10;
     MoreX = WinX + WinW - 12;
     MoreY = WinY + WinH;
     HelpY = MoreY + 1;
}

/* a text in the middle of the bottom line, on a line of one colour    */
static void Bottom( const char *s )
{
     int w = narrow ? CurUser->screenWidth : 80, x;

     GotoXY( 1, HelpY );
     SetFullColor( (byte) HelpAttr );
     Spaces( w - 1 );
     x = w / 2 - VisLen( s ) / 2;
     GotoXY( x < 1 ? 1 : x, HelpY );
     PipeA( s, HelpAttr, 0 );
}

static void Heading( void )
{
     int i;

     GotoXY( 1, 1 );
     Pipe( Head40a );
     GotoXY( 1, 2 );
     if ( Head40b[ 0 ] ) { Pipe( Head40b );  return; }
     Pipe( "|08" );
     for ( i = 0; i < 13; i++ ) putchar( 196 );
     Pipe( "|15 N E W S |08" );
     for ( i = 22; i < CurUser->screenWidth - 2; i++ ) putchar( 196 );
}

static void DrawPage( int top )
{
     int i, v;

     for ( i = 0; i < WinH; i++ )
     {
          GotoXY( WinX, WinY + i );
          SetFullColor( (byte) Attr );
          v = ( top + i < nview ) ? PipeA( view[ top + i ], Attr, 1 ) : 0;
          SetFullColor( (byte) Attr );
          Spaces( WinW - v );
     }
}

/*---------------------------------------------------------------------*/
/* Editor (sysop)                                                      */
/*---------------------------------------------------------------------*/

static bool IsItemStart( int i )
{
     /* item lines look like "|07 MM/DD/YYYY |08.. |15text"; continuation */
     /* lines have blanks where the date is                               */
     char *s = line[ i ];
     if ( s[0] == '|' && s[1] >= '0' && s[1] <= '9' ) s += 3;
     return (bool) ( s[0] == ' ' && s[1] >= '0' && s[1] <= '9' );
}

static int ItemList( int *start )
{
     int i, n = 0;

     for ( i = 0; i < nlines; i++ )
          if ( IsItemStart( i ) ) start[ n++ ] = i;
     start[ n ] = nlines;
     return n;
}

static bool Insert( int at, const char *s )
{
     int   i;
     char *p;

     if ( nlines >= MAX_LINES ) return FALSE;
     p = NewLine( s );
     if ( p == NULL ) return FALSE;
     for ( i = nlines; i > at; i-- ) line[ i ] = line[ i - 1 ];
     line[ at ] = p;
     nlines++;
     return TRUE;
}

/* one line of the new item: the date on the first, blanks on the rest  */
static int  itemAt;
static char itemDate[ 12 ];

static void Emit( const char *s )
{
     char full[ LINE_LEN ];

     sprintf( full, "|07 %s |08%c |15%s", itemAt == 0 ? itemDate : "          ", 219, s );
     if ( Insert( itemAt, full ) ) itemAt++;
}

/* Sysop: write an item in the full-screen editor; it gets today's date */
/* and goes on top.  Typed lines stay lines; longer ones are wrapped.   */
static void AddItem( void )
{
     char       out[ LINE_LEN ];
     char      *p;
     int        n, cut, blank = 0;
     time_t     now;
     struct tm *tm;
     FILE      *f;

     MenuFunction( 82, "edittext 50" );               /* the text -> MSGTMP */
     f = fopen( "MSGTMP", "rt" );
     if ( f == NULL ) return;                         /* aborted or empty   */

     now = time( NULL );
     tm  = localtime( &now );
     sprintf( itemDate, "%02d/%02d/%04d", tm->tm_mon + 1, tm->tm_mday, tm->tm_year + 1900 );
     itemAt = 0;

     while ( fgets( rbuf, LINE_LEN - 40, f ) != NULL )
     {
          p = rbuf + strlen( rbuf );
          while ( p > rbuf && ( p[ -1 ] == '\n' || p[ -1 ] == '\r' || p[ -1 ] == ' ' ) ) *--p = '\0';
          p = rbuf;
          if ( *p == '\0' ) { blank++; continue; }
          if ( itemAt > 0 )
               while ( blank > 0 ) { Emit( "" ); blank--; }
          blank = 0;
          while ( ( n = strlen( p ) ) > WRAP )
          {
               cut = WRAP;
               while ( cut > 0 && p[ cut ] != ' ' ) cut--;
               if ( cut == 0 ) cut = WRAP;
               strncpy( out, p, cut );
               out[ cut ] = '\0';
               Emit( out );
               p += cut;
               while ( *p == ' ' ) p++;
          }
          if ( *p ) Emit( p );
     }
     fclose( f );
     remove( "MSGTMP" );

     if ( itemAt == 0 ) return;
     {
          char sep[ LINE_LEN ];
          sprintf( sep, "|07            |08%c |15", 219 );
          Insert( itemAt, sep );
     }
     Save();
     Log( 1, "News item added" );
}

static void DeleteItem( void )
{
     static int start[ MAX_LINES + 1 ];
     char       buf[ 6 ];
     int        n, i, k, a, b;

     n = ItemList( start );
     if ( n == 0 ) { Pipe( "|CR|12There are no news items.|CR" ); return; }

     putchar( '\n' );
     for ( i = 0; i < n; i++ )
     {
          SetFullColor( 0x0F );  printf( "%3d ", i + 1 );
          SetFullColor( 0x07 );
          Pipe( line[ start[ i ] ] );
          putchar( '\n' );
          if ( i == 17 && n > 18 ) { Pipe( "|08    ...|CR" ); break; }
     }

     Pipe( "|CR|07Delete which item |08(|151|08-|15" );
     printf( "%d", n );
     Pipe( "|08, |15Enter|08=|07cancel|08)|07: " );
     Input( buf, 3, INPUT_DIGITS );
     k = atoi( buf );
     if ( k < 1 || k > n ) return;

     a = start[ k - 1 ];
     b = start[ k ];
     for ( i = a; i < b; i++ ) free( line[ i ] );
     for ( i = b; i < nlines; i++ ) line[ a + i - b ] = line[ i ];
     nlines -= b - a;

     Save();
     Pipe( "|CR|15News item deleted.|CR" );
}

static void Viewer( void )
{
     int  top = 0, k, more, lastmore = -1;
     int  maxtop;
     char cmd[ 100 ];

redraw:
     MakeView();
     maxtop = nview > WinH ? nview - WinH : 0;
     top = 0;
     lastmore = -1;
     printf( "\f" );
     if ( narrow ) Heading();
     else          MenuFunction( 5, Screen );
     Bottom( narrow ? Help40 : HelpT );

     DrawPage( top );

     for ( ;; )
     {
          more = ( top > 0 ? 1 : 0 ) + ( top < maxtop ? 2 : 0 );
          if ( more != lastmore )
          {
               lastmore = more;
               GotoXY( MoreX, MoreY );
               SetFullColor( (byte) MoreAttr );
               printf( " (%c%c more) ", ( more & 1 ) ? up : ' ', ( more & 2 ) ? down : ' ' );
          }

          GotoXY( narrow ? CurUser->screenWidth - 1 : 80, narrow ? HelpY : 25 );
          k = GetKey();

          if ( k == 27 || k == 13 ) break;

          if ( IsSysop() && ( k == 'e' || k == 'E' || k == 'a' || k == 'A' ) )
          {
               k = toupper( k );
               if ( k == 'E' )
               {
                    Bottom( narrow ? Sys40 : SysT );
                    k = WaitKeys( "AEQ\r\033" );
               }
               if ( k == 'A' ) AddItem();
               else if ( k == 'E' )
               {
                    sprintf( cmd, "editfile %s", newsfile );
                    MenuFunction( 82, cmd );
               }
               if ( k == 'A' || k == 'E' ) Load();
               goto redraw;
          }

          switch ( k )
          {
               case K_UP:   if ( top > 0 ) top--;                         else continue; break;
               case K_DN:   if ( top < maxtop ) top++;                    else continue; break;
               case K_PGUP: top = top > WinH - 1 ? top - ( WinH - 1 ) : 0;              break;
               case K_PGDN: top = top + ( WinH - 1 ) < maxtop ? top + ( WinH - 1 ) : maxtop; break;
               case K_HOME: top = 0;                                                      break;
               case K_END:  top = maxtop;                                                 break;
               default:     continue;
          }
          DrawPage( top );
     }

     SetFullColor( 0x07 );
     printf( "\f" );
}

static void Editor( void )
{
     char c;

     if ( !IsSysop() ) return;

     for ( ;; )
     {
          Load();
          Pipe( "|CR|CR|08- |04Shadowscope News Editor |08-|CR|CR" );
          Pipe( "|08[|15A|08] |07Add a news item (dated today, goes on top)|CR" );
          Pipe( "|08[|15E|08] |07Edit the whole news file|CR" );
          Pipe( "|08[|15D|08] |07Delete a news item|CR" );
          Pipe( "|08[|15V|08] |07View the news|CR" );
          Pipe( "|08[|15Q|08] |07Quit|CR|CR|04Selection|08: |15" );

          c = WaitKeys( "AEDVQ\r\033" );
          printf( "%c\n", c >= ' ' ? c : ' ' );

          if ( c == 'A' ) AddItem();
          else if ( c == 'E' ) { char cmd[ 100 ]; sprintf( cmd, "editfile %s", newsfile ); MenuFunction( 82, cmd ); }
          else if ( c == 'D' ) DeleteItem();
          else if ( c == 'V' ) Viewer();
          else break;
     }
}

/*---------------------------------------------------------------------*/

main( int argc, char *argv[] )
{
     char mode;
     int  l;

     strcpy( seenfile, SysPath );
     l = strlen( seenfile );
     if ( l && seenfile[ l - 1 ] != '\\' ) strcat( seenfile, "\\" );
     strcpy( newsfile, seenfile );
     strcat( newsfile, "NEWS.TXT" );
     strcat( seenfile, "NEWSSEEN.DAT" );

     if ( argc > 2 ) strcpy( newsfile, argv[ 2 ] );

     mode = argc > 1 ? argv[ 1 ][ 0 ] : 'S';
     if ( mode >= 'a' ) mode -= 32;

     if ( mode == 'E' ) { ReadIni(); SmallScreen(); Editor(); return 0; }

     if ( !( CurUser->uFlags & UFLAG_ANSI ) ) return 0;     /* needs ANSI, like the Mystic one */

     ReadIni();
     Load();
     if ( nlines == 0 ) return 0;

     if ( mode == 'L' && AlreadySeen() && !IsSysop() ) return 0;
     if ( mode != 'L' ) AlreadySeen();                        /* viewing counts as seen */
     SmallScreen();

     Viewer();
     return 0;
}
