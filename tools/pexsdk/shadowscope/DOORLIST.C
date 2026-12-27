/***********************************************************************/
/* DOORLIST.PEX - lightbar door lists for PB-X                         */
/*                                                                     */
/* Port of Shadowscope's doorlist.mps (Mystic): first screen = the     */
/* main door menu, "Other Games" opens the category list, a category   */
/* its games; the right panel shows type, author and description.      */
/*                                                                     */
/*   Menu function 60, data:  DOORLIST            the first screen     */
/*                            DOORLIST CATS       the category list    */
/*                            DOORLIST CAT <name> one category         */
/*                                                                     */
/* It is a choice: the door menus stay as they are and keep working.   */
/* This only shows them another way; a game is started by its place in */
/* the door menus (menu function 91 "MENU KEY"), so there is one place */
/* to change a door: its menu.                                         */
/*                                                                     */
/* DATA\DOORLIST.DAT (tab separated, "-" = empty, ; = remark)          */
/*   T name type author access - aliases initials   first screen       */
/*   C name access count flags(H = hidden)          a category         */
/*   G name type author access - aliases initials   a game in it       */
/*   D text                                         description, 2 max */
/*   X KEY <access> MENU KEY     start it: that key of that menu       */
/*   X FUNC <access> <n> <data>  any menu function                     */
/*   X CATS  /  X CAT - <name>   open the category list / a category   */
/*   P (as X)                    runs when the category is opened      */
/*   access: s<level> and f<flags>, e.g. s25fA                         */
/*   a name of "-" is an empty row                                     */
/* DOORLIST.INI in the theme's TXTFILES: colours, positions and words  */
/* (Mystic's file); BGCATS / BGGAMES name the two background screens.  */
/*                                                                     */
/*   MINWIDTH=80 / NARROWMENU=DOORS  a caller with fewer columns goes to */
/*   that menu instead (blank = always the list)                        */
/*   DOORMENU=<menu>  use this menu where DOORLIST.DAT says DOORS, for a */
/*   theme whose own DOORS menu has other doors on those keys           */
/*                                                                     */
/* Keys: Up Down PgUp PgDn Home End, a letter = the next name with it, */
/* / = search (names, aliases, initials), Enter, Esc or Q = back.      */
/***********************************************************************/

#include "pb_sdk.h"

#define MAXENT   300
#define LINELEN  1000
#ifndef EOF
#define EOF (-1)
#endif

#define K_UP    1001
#define K_DN    1002
#define K_PGUP  1003
#define K_PGDN  1004
#define K_HOME  1005
#define K_END   1006

typedef struct { char name[ 41 ], type[ 31 ], auth[ 41 ]; long pos; int count; } ENT;

static ENT  *ent[ MAXENT + 1 ];              /* 1.. n */
static int   nent, isCats;
static char  buf[ LINELEN ], fbuf[ LINELEN ], tmp[ 260 ];
static char  datfile[ 100 ], openCat[ 42 ], query[ 32 ];
static int   Top = 1, Bar = 1;

/* the look: DOORLIST.INI */
static char BgCats[ 13 ] = "DLCATS", BgGames[ 13 ] = "DLGAMES";
static int  ListX = 2, ListY = 3, ListW = 24, ListH = 19, ColLo = 64, ColHi = 110;
static int  InfoX = 31, InfoY = 4, InfoW = 45, InfoH = 17, InfoBg = 7;
static int  ColName = 15, ColRule = 4, ColLabel = 8, ColType = 11, ColAuthor = 14;
static int  ColNone = 8, ColDesc = 7, ColNote = 7, TitleX = 3, TitleY = 1, ColTitle = 79, TitleW = 40;
static int  MinWidth = 80;
static char NarrowMenu[ 9 ] = "DOORS", DoorMenu[ 9 ] = "";
static int  CountX = 64, CountY = 24, ColCount = 8, ColSearch = 15, Transp = 0;
static char LblType[ 41 ] = "type    ", LblAuthor[ 41 ] = "author  ", LblGames[ 41 ] = "games   ";
static char TxtNone[ 41 ] = "unknown", TxtOpen[ 61 ] = "Press Enter to see the games.";
static char TxtEmpty[ 61 ] = "Nothing here yet.", TxtOf[ 21 ] = " of ";
static char TopTitle[ 41 ] = " Door Games ", CatTitle[ 41 ] = " Door Game Categories ";
static char TxtSearch[ 41 ] = "Search for: ", TxtFound[ 41 ] = " Search: ";

static struct { char *key; int *num; char *str; int max; } ini[] =
{
     { "BGCATS", 0, BgCats, 12 },     { "BGGAMES", 0, BgGames, 12 },
     { "LISTX", &ListX },     { "LISTY", &ListY },     { "LISTW", &ListW },     { "LISTH", &ListH },
     { "COLLO", &ColLo },     { "COLHI", &ColHi },
     { "INFOX", &InfoX },     { "INFOY", &InfoY },     { "INFOW", &InfoW },     { "INFOH", &InfoH },
     { "INFOBG", &InfoBg },   { "COLNAME", &ColName }, { "COLRULE", &ColRule }, { "COLLABEL", &ColLabel },
     { "COLTYPE", &ColType }, { "COLAUTHOR", &ColAuthor }, { "COLNONE", &ColNone }, { "COLDESC", &ColDesc },
     { "COLNOTE", &ColNote }, { "TITLEX", &TitleX },   { "TITLEY", &TitleY },   { "COLTITLE", &ColTitle },
     { "TITLEW", &TitleW },   { "COUNTX", &CountX },   { "COUNTY", &CountY },   { "COLCOUNT", &ColCount },
     { "COLSEARCH", &ColSearch }, { "TRANSPARENT", &Transp },
     { "LBLTYPE", 0, LblType, 40 }, { "LBLAUTHOR", 0, LblAuthor, 40 }, { "LBLGAMES", 0, LblGames, 40 },
     { "TXTNONE", 0, TxtNone, 40 }, { "TXTOPEN", 0, TxtOpen, 60 }, { "TXTEMPTY", 0, TxtEmpty, 60 },
     { "TXTOF", 0, TxtOf, 20 },     { "TOPTITLE", 0, TopTitle, 40 }, { "CATTITLE", 0, CatTitle, 40 },
     { "MINWIDTH", &MinWidth }, { "NARROWMENU", 0, NarrowMenu, 8 }, { "DOORMENU", 0, DoorMenu, 8 },
     { "TXTSEARCH", 0, TxtSearch, 40 }, { "TXTFOUND", 0, TxtFound, 40 },
     { 0 }
};

/* the background art, for TRANSPARENT=1 */
static byte SC[ 25 ][ 80 ], SA[ 25 ][ 80 ];

/*---------------------------------------------------------------------*/
/* Files                                                               */
/*---------------------------------------------------------------------*/

static bool GetLine( FILE *f )
{
     char *p;

     if ( fgets( buf, LINELEN, f ) == NULL ) return FALSE;
     p = strchr( buf, '\n' );  if ( p ) *p = '\0';
     p = strchr( buf, '\r' );  if ( p ) *p = '\0';
     return TRUE;
}

/* field n (1..) of the line in buf; "-" = "" */
static char *Fld( int n )
{
     char *p = buf, *q;

     while ( --n > 0 )
     {
          p = strchr( p, '\t' );
          if ( p == NULL ) { fbuf[ 0 ] = '\0'; return fbuf; }
          p++;
     }
     strcpy( fbuf, p );
     q = strchr( fbuf, '\t' );
     if ( q ) *q = '\0';
     if ( !strcmp( fbuf, "-" ) ) fbuf[ 0 ] = '\0';
     return fbuf;
}

/* always clears, whatever the caller's "screen clearing" setting: these are
   full screens */
static void Cls( void )
{
     SetFullColor( 7 );
     printf( "\x1b[2J\x1b[H" );
     GotoXY( 1, 1 );
}

static void Copy( char *to, const char *from, int max )
{
     strncpy( to, from, max );
     to[ max ] = '\0';
}

/* s<level> f<flags> */
static bool Acs( char *a )
{
     accessflags fl = 0;
     word lvl = 0;
     int  n;

     while ( *a )
     {
          if ( *a == 's' || *a == 'S' ) { lvl = atoi( ++a ); while ( isdigit( *a ) ) a++; }
          else if ( *a == 'f' || *a == 'F' )
          {
               a++;
               while ( ( *a >= 'A' && *a <= 'Z' ) || ( *a >= '1' && *a <= '6' ) )
               {
                    n = *a >= 'A' ? *a - 'A' + 1 : *a - '1' + 27;
                    fl |= ul_shl( 1, 32 - n );
                    a++;
               }
          }
          else a++;
     }
     return CheckAccess( lvl, fl );
}

static void ThemeFile( char *to, const char *name )
{
     int l;

     strcpy( to, Config->txtpath );
     l = strlen( to );
     if ( l && to[ l - 1 ] != '\\' ) strcat( to, "\\" );
     strcat( to, name );
}

static void ReadIni( void )
{
     FILE *f;
     char *v;
     int   i;

     ThemeFile( tmp, "DOORLIST.INI" );
     f = fopen( tmp, "rt" );
     if ( f == NULL )
     {
          strcpy( tmp, SysPath );
          i = strlen( tmp );
          if ( i && tmp[ i - 1 ] != '\\' ) strcat( tmp, "\\" );
          strcat( tmp, "DOORLIST.INI" );
          f = fopen( tmp, "rt" );
          if ( f == NULL ) return;
     }
     while ( GetLine( f ) )
     {
          if ( buf[ 0 ] == ';' ) continue;
          v = strchr( buf, '=' );
          if ( v == NULL ) continue;
          *v++ = '\0';
          for ( i = 0; ini[ i ].key; i++ )
               if ( !strcmpl( ini[ i ].key, buf ) )
               {
                    if ( ini[ i ].num ) *ini[ i ].num = atoi( v );
                    else Copy( ini[ i ].str, v, ini[ i ].max );
               }
     }
     fclose( f );
     if ( ListH > 25 ) ListH = 25;
     if ( InfoW > 78 ) InfoW = 78;
}

/*---------------------------------------------------------------------*/
/* Lists                                                               */
/*---------------------------------------------------------------------*/

static void Clear( void )
{
     while ( nent > 0 ) free( ent[ nent-- ] );
}

static bool Add( long pos )
{
     ENT *e;

     if ( nent >= MAXENT ) return FALSE;
     e = (ENT *) malloc( sizeof( ENT ) );
     if ( e == NULL ) return FALSE;
     Copy( e->name, Fld( 2 ), 40 );
     e->type[ 0 ] = e->auth[ 0 ] = '\0';
     e->pos = pos;
     e->count = 0;
     if ( buf[ 0 ] == 'C' ) e->count = atoi( Fld( 4 ) );
     else { Copy( e->type, Fld( 3 ), 30 );  Copy( e->auth, Fld( 4 ), 40 ); }
     ent[ ++nent ] = e;
     return TRUE;
}

static void LoadCats( void )
{
     FILE *f = fopen( datfile, "rt" );

     Clear();
     isCats = 1;
     if ( f == NULL ) return;
     while ( GetLine( f ) )
          if ( buf[ 0 ] == 'C' && buf[ 1 ] == '\t' )
          {
               if ( strchr( Fld( 5 ), 'H' ) ) continue;
               if ( !Acs( Fld( 3 ) ) ) continue;
               Add( ftell( f ) );
          }
     fclose( f );
}

/* the T lines (start 0) or the games of the category that starts there */
static void LoadGames( long start )
{
     FILE *f = fopen( datfile, "rt" );
     char  want = start ? 'G' : 'T';

     Clear();
     isCats = 0;
     if ( f == NULL ) return;
     if ( start ) fseek( f, start, SEEK_SET );
     while ( GetLine( f ) )
     {
          if ( buf[ 1 ] != '\t' ) continue;
          if ( buf[ 0 ] == 'C' ) break;
          if ( buf[ 0 ] == want && Acs( Fld( 5 ) ) ) Add( ftell( f ) );
     }
     fclose( f );
}

static bool Has( char *text, const char *upq )
{
     strupr( text );
     return (bool) ( strstr( text, upq ) != NULL );
}

static void LoadSearch( void )
{
     FILE *f = fopen( datfile, "rt" );
     bool  catok = TRUE, hit;
     int   i;
     char  q[ 36 ];

     Clear();
     isCats = 0;
     if ( f == NULL ) return;
     strupr( query );
     while ( GetLine( f ) )
     {
          if ( buf[ 1 ] != '\t' ) continue;
          if ( buf[ 0 ] == 'C' ) { catok = Acs( Fld( 3 ) ); continue; }
          if ( ( buf[ 0 ] != 'T' && buf[ 0 ] != 'G' ) || !catok ) continue;
          hit = Has( Fld( 2 ), query );
          if ( fbuf[ 0 ] == '\0' ) continue;
          if ( !hit ) hit = Has( Fld( 7 ), query );
          if ( !hit )
          {
               tmp[ 0 ] = ',';
               Copy( tmp + 1, Fld( 8 ), 240 );
               strcat( tmp, "," );
               sprintf( q, ",%s,", query );
               hit = Has( tmp, q );
          }
          if ( !hit || !Acs( Fld( 5 ) ) ) continue;
          Copy( tmp, Fld( 2 ), 40 );
          for ( i = 1; i <= nent; i++ ) if ( !strcmpl( ent[ i ]->name, tmp ) ) hit = FALSE;
          if ( hit ) Add( ftell( f ) );
     }
     fclose( f );
}

static long FindCat( char *name )
{
     FILE *f = fopen( datfile, "rt" );
     long  p = 0;

     if ( f == NULL ) return 0;
     while ( GetLine( f ) )
          if ( buf[ 0 ] == 'C' && buf[ 1 ] == '\t' && !strcmpl( Fld( 2 ), name ) )
          {
               if ( Acs( Fld( 3 ) ) ) p = ftell( f );
               break;
          }
     fclose( f );
     return p;
}

/*---------------------------------------------------------------------*/
/* Starting things                                                     */
/*---------------------------------------------------------------------*/

/* the X (or P) lines after pos: 0 = done, 2 = category list, 3 = openCat */
static int Run( long pos, char tag )
{
     FILE *f;
     int   r = 0, n;
     char  cmd[ 6 ];
     static char arg[ 200 ];

     for ( ;; )
     {
          f = fopen( datfile, "rt" );
          if ( f == NULL ) return 0;
          fseek( f, pos, SEEK_SET );
          for ( ;; )
          {
               if ( !GetLine( f ) ) { fclose( f ); return r; }
               if ( buf[ 0 ] == tag && buf[ 1 ] == '\t' ) break;
               if ( buf[ 0 ] != 'D' && buf[ 0 ] != ';' ) { fclose( f ); return r; }
          }
          pos = ftell( f );
          fclose( f );                            /* not open while the door runs */
          Copy( cmd, Fld( 2 ), 5 );
          if ( !Acs( Fld( 3 ) ) ) continue;
          Copy( arg, Fld( 4 ), 199 );
          if ( !strcmpl( cmd, "CATS" ) ) return 2;
          if ( !strcmpl( cmd, "CAT" ) ) { Copy( openCat, arg, 40 ); return 3; }
          Cls();
          if ( !strcmpl( cmd, "KEY" ) )
          {
               if ( DoorMenu[ 0 ] && !strncmp( arg, "DOORS ", 6 ) )
               {
                    sprintf( tmp, "%s %s", DoorMenu, arg + 6 );
                    MenuFunction( 91, tmp );
               }
               else MenuFunction( 91, arg );
          }
          else if ( !strcmpl( cmd, "FUNC" ) )
          {
               char *p = arg;

               n = atoi( p );
               while ( *p && *p != ' ' ) p++;
               if ( *p ) p++;
               MenuFunction( n, p );
          }
     }
}

/*---------------------------------------------------------------------*/
/* Keyboard                                                            */
/*---------------------------------------------------------------------*/

static unsigned long Ticks( void )
{
     return *( (unsigned long far *) 0x0040006CL );
}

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
     int c;
     KEY k;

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
               msleep( 10 );
               continue;
          }
          ResetInactivity();
          if ( c != 27 ) return c;
          c = NextChar();
          if ( c != '[' && c != 'O' ) return 27;
          c = NextChar();
          switch ( c )
          {
               case 'A': return K_UP;
               case 'B': return K_DN;
               case 'H': return K_HOME;
               case 'F': case 'K': return K_END;
               case 'V': return K_PGUP;
               case 'U': return K_PGDN;
               case '1': case '7': NextChar(); return K_HOME;
               case '4': case '8': NextChar(); return K_END;
               case '5': NextChar(); return K_PGUP;
               case '6': NextChar(); return K_PGDN;
          }
     }
}

/*---------------------------------------------------------------------*/
/* Drawing                                                             */
/*---------------------------------------------------------------------*/

static void Put( int x, int y, int a, const char *s )
{
     GotoXY( x, y );
     SetFullColor( (byte) a );
     while ( *s ) putchar( *s++ );
}

static void Fill( int x, int y, int a, int c, int n )
{
     GotoXY( x, y );
     SetFullColor( (byte) a );
     while ( n-- > 0 ) putchar( c );
}

/* read the art into SC / SA (it is plain ANSI) */
static void Grab( const char *name )
{
     static byte a2p[ 8 ] = { 0, 4, 2, 6, 1, 5, 3, 7 };
     FILE *f;
     int   c, x = 0, y = 0, at = 7, n, i, p[ 8 ];

     memset( SC, ' ', sizeof( SC ) );
     memset( SA, 7, sizeof( SA ) );
     ThemeFile( tmp, name );
     strcat( tmp, ".ANS" );
     f = fopen( tmp, "rb" );
     if ( f == NULL ) return;
     while ( ( c = fgetc( f ) ) != EOF && c != 26 )
     {
          if ( c == '\r' ) { x = 0; continue; }
          if ( c == '\n' ) { y++; continue; }
          if ( c != 27 )
          {
               if ( x > 79 ) { x = 0; y++; }
               if ( y < 25 ) { SC[ y ][ x ] = c;  SA[ y ][ x ] = at; }
               x++;
               continue;
          }
          if ( fgetc( f ) != '[' ) continue;
          n = 0;
          memset( p, 0, sizeof( p ) );
          while ( ( c = fgetc( f ) ) != EOF && ( isdigit( c ) || c == ';' || c == '?' ) )
          {
               if ( c == ';' ) { if ( n < 7 ) n++; }
               else if ( c != '?' ) p[ n ] = p[ n ] * 10 + c - '0';
          }
          switch ( c )
          {
               case 'H': case 'f': y = p[ 0 ] ? p[ 0 ] - 1 : 0;  x = p[ 1 ] ? p[ 1 ] - 1 : 0;  break;
               case 'A': y -= p[ 0 ] ? p[ 0 ] : 1;  if ( y < 0 ) y = 0;  break;
               case 'B': y += p[ 0 ] ? p[ 0 ] : 1;  break;
               case 'C': x += p[ 0 ] ? p[ 0 ] : 1;  if ( x > 79 ) x = 79;  break;
               case 'D': x -= p[ 0 ] ? p[ 0 ] : 1;  if ( x < 0 ) x = 0;  break;
               case 'm':
                    for ( i = 0; i <= n; i++ )
                    {
                         if ( p[ i ] == 0 ) at = 7;
                         else if ( p[ i ] == 1 ) at |= 8;
                         else if ( p[ i ] == 5 ) at |= 128;
                         else if ( p[ i ] >= 30 && p[ i ] <= 37 ) at = ( at & 0xF8 ) | a2p[ p[ i ] - 30 ];
                         else if ( p[ i ] >= 40 && p[ i ] <= 47 ) at = ( at & 0x8F ) | ( a2p[ p[ i ] - 40 ] << 4 );
                    }
                    break;
          }
     }
     fclose( f );
}

static void Restore( int x, int y, int w )
{
     GotoXY( x, y );
     while ( w-- > 0 && x <= 80 && y <= 25 )
     {
          SetFullColor( SA[ y - 1 ][ x - 1 ] );
          putchar( SC[ y - 1 ][ x - 1 ] );
          x++;
     }
}

/* of the two colours in the art there, the one a letter in fg shows on best */
static int BackOf( int x, int y, int fg )
{
     static int lum[ 16 ] = { 0, 2, 4, 6, 3, 5, 5, 10, 6, 9, 12, 13, 10, 11, 14, 15 };
     int c = SC[ y - 1 ][ x - 1 ], f = SA[ y - 1 ][ x - 1 ] & 15, b = SA[ y - 1 ][ x - 1 ] >> 4;

     if ( c == ' ' || c == 0 || c == 255 ) return b;
     if ( c == 219 ) return f;
     return abs( lum[ f ] - lum[ fg ] ) > abs( lum[ b ] - lum[ fg ] ) ? f : b;
}

/* Put, or see-through text when TRANSPARENT=1 */
static void WX( int x, int y, int a, const char *s )
{
     if ( !Transp ) { Put( x, y, a, s ); return; }
     a &= 15;
     for ( ; *s && x <= 80; s++, x++ )
     {
          if ( *s == ' ' ) { Restore( x, y, 1 ); continue; }
          GotoXY( x, y );
          SetFullColor( (byte) ( a | ( ( BackOf( x, y, a ) & 7 ) << 4 ) ) );
          putchar( *s );
     }
}

static void InfoLine( int y, char *lbl, char *val, int col )
{
     int l = strlen( lbl );

     WX( InfoX, y, ColLabel, lbl );
     if ( *val == '\0' ) { WX( InfoX + l, y, ColNone, TxtNone ); return; }
     Copy( fbuf, val, InfoW > l ? InfoW - l : 0 );
     WX( InfoX + l, y, col, fbuf );
}

/* word-wrap s into the panel from row y; the next free row */
static int Wrap( char *s, int y )
{
     static char out[ 82 ];
     int n;

     while ( *s && y < InfoY + InfoH )
     {
          while ( *s == ' ' ) s++;
          n = strlen( s );
          if ( n > InfoW )
          {
               n = InfoW;
               while ( n > 0 && s[ n ] != ' ' ) n--;
               if ( n == 0 ) n = InfoW;
          }
          if ( n == 0 ) break;
          Copy( out, s, n );
          WX( InfoX, y++, ColDesc, out );
          s += n;
     }
     return y;
}

static void ShowInfo( int n )
{
     ENT  *e;
     FILE *f;
     int   i, w, y;

     if ( n < 1 || n > nent || ent[ n ]->name[ 0 ] == '\0' ) return;
     e = ent[ n ];
     for ( y = InfoY; y < InfoY + InfoH; y++ )
          if ( Transp ) Restore( InfoX, y, InfoW ); else Fill( InfoX, y, InfoBg, ' ', InfoW );
     Copy( fbuf, e->name, InfoW );
     WX( InfoX, InfoY, ColName, fbuf );
     w = strlen( fbuf );
     if ( w < 12 ) w = 12;
     memset( tmp, 196, w );
     tmp[ w ] = '\0';
     WX( InfoX, InfoY + 1, ColRule, tmp );
     if ( isCats )
     {
          sprintf( tmp, "%d", e->count );
          InfoLine( InfoY + 3, LblGames, tmp, ColType );
          WX( InfoX, InfoY + 6, ColNote, TxtOpen );
          return;
     }
     InfoLine( InfoY + 3, LblType, e->type, ColType );
     InfoLine( InfoY + 4, LblAuthor, e->auth, ColAuthor );
     f = fopen( datfile, "rt" );
     if ( f == NULL ) return;
     fseek( f, e->pos, SEEK_SET );
     y = InfoY + 6;
     for ( i = 0; i < 2 && GetLine( f ) && buf[ 0 ] == 'D'; i++ ) y = Wrap( Fld( 2 ), y );
     fclose( f );
}

static void DrawRow( int row, int n, bool hi )
{
     static char out[ 82 ];
     char *t = n >= 1 && n <= nent ? ent[ n ]->name : "";
     int   l;

     if ( *t == '\0' ) hi = FALSE;
     if ( Transp && !hi )
     {
          Restore( ListX, ListY + row - 1, ListW );
          Copy( out, t, ListW - 1 );
          WX( ListX + 1, ListY + row - 1, ColLo, out );
          return;
     }
     out[ 0 ] = ' ';
     Copy( out + 1, t, ListW - 1 );
     for ( l = strlen( out ); l < ListW; l++ ) out[ l ] = ' ';
     out[ ListW ] = '\0';
     Put( ListX, ListY + row - 1, hi ? ColHi : ColLo, out );
}

static void DrawList( void )
{
     int r;

     for ( r = 1; r <= ListH; r++ ) DrawRow( r, Top + r - 1, (bool) ( r == Bar ) );
}

static int RealUpTo( int n )
{
     int i, c = 0;

     for ( i = 1; i <= n && i <= nent; i++ ) if ( ent[ i ]->name[ 0 ] ) c++;
     return c;
}

static void Count( int n )
{
     static char out[ 60 ];

     sprintf( tmp, "%d%s%d", RealUpTo( n ), TxtOf, RealUpTo( nent ) );
     sprintf( out, "%15.40s", tmp );
     WX( CountX, CountY, ColCount, out );
}

static void Screen( char *title )
{
     SetFullColor( 7 );
     Cls();
     MenuFunction( 5, isCats ? BgCats : BgGames );
     if ( Transp ) Grab( isCats ? BgCats : BgGames );
     Copy( tmp, title, TitleW );
     if ( tmp[ 0 ] ) WX( TitleX, TitleY, ColTitle, tmp );
     DrawList();
     if ( nent ) { ShowInfo( Top + Bar - 1 );  Count( Top + Bar - 1 ); }
}

/*---------------------------------------------------------------------*/
/* Picking                                                             */
/*---------------------------------------------------------------------*/

/* nearest real item from i going dir, else the other way; 0 = none */
static int Settle( int i, int dir )
{
     int k;

     if ( i < 1 ) i = 1;
     if ( i > nent ) i = nent;
     for ( k = i; k >= 1 && k <= nent; k += dir ) if ( ent[ k ]->name[ 0 ] ) return k;
     for ( k = i; k >= 1 && k <= nent; k -= dir ) if ( ent[ k ]->name[ 0 ] ) return k;
     return 0;
}

static int StepTo( int i, int dir )
{
     int k = i, n;

     for ( n = 0; n < nent; n++ )
     {
          k += dir;
          if ( k < 1 ) k = nent;
          if ( k > nent ) k = 1;
          if ( ent[ k ]->name[ 0 ] ) return k;
     }
     return i;
}

/* the item number, 0 = Esc / Q, -1 = search */
static int Pick( char *title )
{
     int c, i, j, k, old;

     if ( Top + Bar - 1 > nent ) Top = Bar = 1;
     i = nent ? Settle( Top + Bar - 1, 1 ) : 0;
     if ( i )
     {
          if ( i < Top ) Top = i;
          if ( i > Top + ListH - 1 ) Top = i - ListH + 1;
          Bar = i - Top + 1;
     }
     else Clear();
     Screen( title );
     if ( nent == 0 )
     {
          WX( InfoX, InfoY, ColNote, TxtEmpty );
          GetKey();
          return 0;
     }
     for ( ;; )
     {
          GotoXY( 80, 24 );
          SetFullColor( 7 );
          c = GetKey();
          old = Top;
          i = Top + Bar - 1;
          switch ( c )
          {
               case K_UP:   i = StepTo( i, -1 ); break;
               case K_DN:   i = StepTo( i, 1 ); break;
               case K_PGUP: i = Settle( i - ListH, -1 ); break;
               case K_PGDN: i = Settle( i + ListH, 1 ); break;
               case K_HOME: i = Settle( 1, 1 ); break;
               case K_END:  i = Settle( nent, -1 ); break;
               case 27: case 'q': case 'Q': return 0;
               case 13: return i;
               case 10: continue;
               case '/': return -1;
               default:
                    for ( j = 1; j <= nent; j++ )
                    {
                         k = i + j;
                         if ( k > nent ) k -= nent;
                         if ( toupper( ent[ k ]->name[ 0 ] ) == toupper( c ) ) { i = k; break; }
                    }
          }
          if ( i == Top + Bar - 1 ) continue;
          if ( i < Top ) Top = i;
          if ( i > Top + ListH - 1 ) Top = i - ListH + 1;
          if ( Top != old ) { Bar = i - Top + 1;  DrawList(); }
          else
          {
               DrawRow( Bar, Top + Bar - 1, FALSE );
               Bar = i - Top + 1;
               DrawRow( Bar, i, TRUE );
          }
          ShowInfo( i );
          Count( i );
     }
}

static void Search( void )
{
     int g, st, sb;
     static char title[ 80 ];

     for ( ;; )
     {
          Fill( 1, 24, ColSearch, ' ', 79 );
          Put( 1, 24, ColSearch, TxtSearch );
          query[ 0 ] = '\0';
          Input( query, 30, INPUT_ALL | INPUT_NOFIELD );
          if ( query[ 0 ] == '\0' ) return;
          st = sb = 1;
          for ( ;; )
          {
               LoadSearch();
               Top = st;  Bar = sb;
               sprintf( title, "%s%s ", TxtFound, query );
               g = Pick( title );
               st = Top;  sb = Bar;
               if ( g == 0 ) return;
               if ( g < 0 ) break;
               Run( ent[ g ]->pos, 'X' );
          }
     }
}

static void RunCat( long start, char *name )
{
     int  g, gt = 1, gb = 1;
     char title[ 50 ];

     sprintf( title, " %s ", name );
     Run( start, 'P' );
     for ( ;; )
     {
          LoadGames( start );
          Top = gt;  Bar = gb;
          g = Pick( title );
          gt = Top;  gb = Bar;
          if ( g == 0 ) return;
          if ( g < 0 ) Search();
          else Run( ent[ g ]->pos, 'X' );
     }
}

static void RunCats( void )
{
     int  c, ct = 1, cb = 1;
     char name[ 42 ];

     for ( ;; )
     {
          LoadCats();
          Top = ct;  Bar = cb;
          c = Pick( CatTitle );
          ct = Top;  cb = Bar;
          if ( c == 0 ) return;
          if ( c < 0 ) Search();
          else { strcpy( name, ent[ c ]->name );  RunCat( ent[ c ]->pos, name ); }
     }
}

/* the columns the caller's screen has now: go far right and ask where the
   cursor is.  No answer in a second = the width in the user's settings */
static int Columns( void )
{
     unsigned long start = Ticks();
     int  c, n = 0, st = 0, dflt = CurUser->screenWidth;

     if ( dflt < 20 ) dflt = 80;
     printf( "\x1b[255C\x1b[6n\r" );
     while ( Ticks() - start < 18 )
     {
          c = (byte) PeekChar();
          if ( c == 0 ) { msleep( 10 ); continue; }
          if ( c == 27 ) st = 1;
          else if ( st == 1 ) st = c == '[' ? 2 : 0;
          else if ( st == 2 ) { if ( c == ';' ) { st = 3; n = 0; } else if ( !isdigit( c ) ) st = 0; }
          else if ( st == 3 )
          {
               if ( isdigit( c ) ) { if ( n < 1000 ) n = n * 10 + c - '0'; }
               else return c == 'R' && n >= 20 ? n : dflt;
          }
     }
     return dflt;
}

main( int argc, char *argv[] )
{
     int   i, t, tt = 1, tb = 1;
     long  p;
     FILE *f;

     strcpy( datfile, SysPath );
     i = strlen( datfile );
     if ( i && datfile[ i - 1 ] != '\\' ) strcat( datfile, "\\" );
     strcat( datfile, "DOORLIST.DAT" );
     f = fopen( datfile, "rt" );
     if ( f == NULL ) { Log( 1, "DOORLIST: %s is missing", datfile );  return 1; }
     fclose( f );
     ReadIni();

     if ( NarrowMenu[ 0 ] && Columns() < MinWidth )
     {
          MenuFunction( 2, NarrowMenu );
          return 0;
     }
     if ( argc > 1 && !strcmpl( argv[ 1 ], "CATS" ) ) { RunCats();  goto done; }
     if ( argc > 2 && !strcmpl( argv[ 1 ], "CAT" ) )
     {
          for ( i = 2; i < argc; i++ )
          {
               if ( strlen( openCat ) + strlen( argv[ i ] ) > 38 ) break;
               if ( i > 2 ) strcat( openCat, " " );
               strcat( openCat, argv[ i ] );
          }
          p = FindCat( openCat );
          if ( p ) RunCat( p, openCat );
          goto done;
     }
     for ( ;; )
     {
          LoadGames( 0 );
          Top = tt;  Bar = tb;
          t = Pick( TopTitle );
          tt = Top;  tb = Bar;
          if ( t == 0 ) break;
          if ( t < 0 ) { Search();  continue; }
          t = Run( ent[ t ]->pos, 'X' );
          if ( t == 2 ) RunCats();
          if ( t == 3 )
          {
               p = FindCat( openCat );
               if ( p ) RunCat( p, openCat );
          }
     }
done:
     Clear();
     SetFullColor( 7 );
     Cls();
     return 0;
}
