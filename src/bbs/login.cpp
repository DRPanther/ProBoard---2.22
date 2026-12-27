#include "pbx_themes.hpp"
#include "pbx_msgc.hpp"
extern char pbx_picked_theme[9];
bool pbx_theme_picker();
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <dos.h>
#include <tswin.hpp>
#include "proboard.hpp"
#include "pbx_scr.hpp"
#include "pbx_dbglog.hpp"
#include "pbx_prompt.hpp"
#include "pbx_settings.hpp"
#include "session.hpp"
#include "pbx_codes.hpp"
#include <string>
#include "session.hpp"
static bool rlogin_tried = false, rlogin_pw_ok = false;   // PB-X
#include "session.hpp"


static bool newuser( char *username );

#include "pbx_matrix.hpp"
bool pbx_matrix_newuser( char *name )   { return newuser( name ); }   // PB-X: function 95

static bool check_trashcan( char *username );

/* PB-X: function 95: a name a new account may have */
bool pbx_matrix_name_ok( char *name )
{
     if ( strchr( name, ';' ) )  *strchr( name, ';' ) = '\0';

     for ( char *p = name;  *p;  p++ )  if ( *p == '\xFF' )  *p = ' ';

     strip_trailing( name );
     strip_leading(  name );

     if ( ! name[ 0 ] )  return FALSE;

     if ( check_trashcan( name ) )
     {
          LOG( "Trashcan name: \"%s\"", name );

          io << "\n\n" << S_ILLEGAL_NAME << "\n\n";

          return FALSE;
     }

     if ( ! cfg.allowoneword  &&  ! strchr( name, ' ' ) )
     {
          io << "\n\n" << S_WRONG_NAME_FORMAT << "\n\n";

          return FALSE;
     }

     return TRUE;
}



//-------------------------------  
// 0 -> ok   -1 -> User violation
//-------------------------------  

int login()   
{
     char username[ 36 ];
     char password[ 16 ];
     int  i;
     bool systempwd_ok    = FALSE;
     bool login_pex_found = FALSE;

   
     for ( ; ; )
     {
          if ( ! io.baud  && 
               cfg.allowquicklogin ) 
          {
               tsw_showfooter( (char *) pbx_scr( SCR_LOGIN ).c_str(), BAR_COLOR );
          }


          bool ansi  =  user.uFlags & UFLAG_ANSI;


          user.newUser();

          strcpy( user.language, cfg.defaultLanguage );

          user.logLevel = 1;


          if ( ansi ) 
          {
               user.uFlags |= UFLAG_ANSI;
          }


          if ( cfg.usesystempwd    && 
               cfg.systempwd[ 0 ]  && 
               ! systempwd_ok )
          {
               showansascrip( "BEFOREPW" );


               for ( i = 0;  i < cfg.max_passinput;  i++ )   // PB-X: was "int i": three wrong ones got in
               {
                    char pwd[ 16 ];


                    io << S_ENTER_SYSTEM_PASSWORD;

                    io.read( pwd,
                             15,
                             READMODE_PWD );

                    io << "\n\n\xFF";


                    if ( pwd[ 0 ] )
                    {
                         if ( ! stricmp( pwd, cfg.systempwd ) )  
                         {
                              break;
                         }


                         io << S_WRONG_PASSWORD 
                            << "\n\n";

                         LOG( "Wrong system password" );
                    }
               }


               if ( i == cfg.max_passinput )
               {
                    LOG( "Exceeded maximum retries." );

                    io << "\n\n" 
                       << S_HANGING_UP 
                       << "\n\xFF";

                    LOG( "Hanging up" );

                    sleep( 2 );

                    exit_proboard();
               }


               systempwd_ok = TRUE;

               showansascrip( "AFTERPW" );
          }


          user_recnr = -1;

          // PB-X: an rlogin caller names the account (Synchronet style:
          //       server-user = name, client-user = password; also the other
          //       way round).  Known name: no name prompt; right password
          //       too: no password prompt either.
          if ( ! rlogin_tried  &&  pbx_session_console )
          {
               rlogin_tried = TRUE;
               std::string su = pbx_session_console->rloginServerUser(),
                           cu = pbx_session_console->rloginClientUser();
               const std::string *names[2] = { &su, &cu }, *pwds[2] = { &cu, &su };
               for ( int k = 0;  k < 2  &&  user_recnr < 0;  k++ )
               {
                    if ( names[ k ]->empty() )  continue;
                    char nm[ 36 ];
                    snprintf( nm, sizeof nm, "%s", names[ k ]->c_str() );
                    for ( char *c = nm; *c; c++ ) if ( *c == '_' ) *c = ' ';
                    bool found = user.search( nm );
                    while ( found  &&  ( user.uFlags & UFLAG_DELETED ) )  found = user.searchNext();
                    if ( ! found  &&  cfg.allowalias )  found = user.search( nm, TRUE, FALSE, TRUE );
                    if ( found  &&  ! ( user.uFlags & UFLAG_DELETED ) )
                    {
                         user_recnr = int( user.record );
                         strcpy( username, user.name );
                         const char *pw = pwds[ k ]->c_str();
                         rlogin_pw_ok = pw[ 0 ]  &&  user.checkPassword( pw );
                         if ( ! rlogin_pw_ok  &&  pbx_session_console->rloginTrusted() )
                         {
                              rlogin_pw_ok = true;
                              LOG( "rlogin user %s (trusted host %s)", user.name, pbx_session_console->peerAddress().c_str() );
                         }
                         else
                         LOG( "rlogin user %s%s", user.name, rlogin_pw_ok ? " (password given)" : "" );
                    }
               }
               if ( user_recnr >= 0 )  break;
          }


          pbx_matrix_login();                      // PB-X: PBX.INI [Matrix] - a menu first


          // PB-X: _LOGIN.PEX gets the *address* of username (a 16-bit far
          //       pointer into ProBoard) to fill in; the PEX host gives
          //       it a copy in the PEX's own memory and copies it back
          // PB-X: with the built-in theme picker (PBX.INI [Themes] Picker = Built-in)
          //       _LOGIN.PEX isn't run: it would show its own theme list again
          static int pbx_builtin_picker = -1;
          if ( pbx_builtin_picker < 0 )
          {
               PbxSettings ps;
               ps.load( syspath );
               pbx_builtin_picker = ps.themeAsk && ps.themePicker;
          }
          if ( ! pbx_builtin_picker  &&  run_sdkfile( form( "/I _LOGIN %lu", 
                                  (unsigned long) pbx_share_with_pex( username, sizeof username ) ) )  >=  0 )
          {
               login_pex_found = TRUE;
          }


          if ( user_recnr >= 0 )
          {
               break;
          }


          if ( ! login_pex_found )
          {
               io << '\r' 
                  << S_ENTER_YOUR_NAME;


               int saved_x;
               int saved_y;


               SCREEN.getPos( saved_x, saved_y );

               io.read( username,
                        35,
                        READMODE_UPFIRST );


               if ( strchr( username, ';' ) ) 
               {
                    *strchr( username, ';' )  =  '\0';
               }


               for ( i = 0;  username[ i ];  i++ )
               {
                    if ( username[ i ]  ==  '\xFF' )
                    {
                         username[ i ]  =  ' ';
                    }
               }


               strip_trailing( username );
               strip_leading(  username );

               tsw_showfooter( "", BAR_COLOR );


               if ( ! username[ 0 ] )
               {
                    if ( ! io.baud )
                    {
                         strcpy( username, cfg.sysopname );

                         SCREEN.setPos( saved_x, saved_y );

                         SCREEN.attrib( ( SCREEN.attrib() & 0xF )  |  0x10 );
                         
                         
                         io << username;


                         for ( i = 0;  i  <  35 - strlen( username );  i++ )
                         {
                              io << ' ';
                         }
                    }
                    else
                    {
                         io << "\n\n\xFF";

                         continue;
                    }
               }


               if ( check_trashcan( username ) )
               {
                    LOG( "Trashcan name: \"%s\"", username );

                    io << "\n\n";
                    
                    
                    if ( showansascrip( "TRASHCAN" )  ==  ANS_NOFILE )
                    {
                         io << S_ILLEGAL_NAME 
                            << "\n\n";
                    }


                    continue;
               }


               rip_reset();
               rip_textmode();


               io << "\n\n\7" 
                  << S_SCANNING_USER_FILE 
                  << char( 0xFF );


               bool found  =  user.search( username );


               while ( found  && 
                       ( user.uFlags & UFLAG_DELETED ) )
               {
                    found = user.searchNext();
               }


               user_recnr  =  found 
                                ?  int( user.record ) 
                                :  -1;

         
               if ( ! found  && 
                    cfg.allowalias )
               {
                    found  =  user.search( username,
                                           TRUE,
                                           FALSE,
                                           TRUE );

                    user_recnr  =  found 
                                     ?  int( user.record ) 
                                     :  -1;
               }


               if ( pbx_debug_on() )
                    pbx_debug( "login: name typed \"%s\" -> %s record %d", username,
                               user_recnr >= 0 ? "found" : "not found,", user_recnr );

               if ( user_recnr < 0      && 
                    ! cfg.allowoneword  && 
                    ! strchr( username, ' ' ) )
               {
                    LOG( "Illegal name: \"%s\"", username );

                    io << "\n\n" 
                       << S_WRONG_NAME_FORMAT 
                       << "\n\n";


                    continue;
               }
          }


          login_date.today();
          login_time.now();


          if ( user_recnr < 0 )
          {
               LOG( "User not located : %s", username );

               run_sdkfile( "/I NEWUSER" );

               showansascrip( "NEWUSER" );


               io << "\n\n" 
                  << S_ARE_YOU_A_NEW_USER( username );

         
               if ( io.ask( 0 ) )
               {
                    user_recnr  =  newuser( username )  
                                     ?  int( user.record ) 
                                     :  ( -1 );

                    return 0;
               }
               else
               {
                    io << "\n\n";

                    LOG( "Name misspelled (%s).", username );


                    continue;
               }
          }
          else
          {
               break;
          }
     }


     read_taglist();

     login_date.today();
     login_time.now();


     // PB-X: the theme picked before login is this user's theme from now on
     //       (written to the user file after the password)
     bool new_theme = pbx_picked_theme[ 0 ]  &&  stricmp( user.language, pbx_picked_theme );

     if ( pbx_picked_theme[ 0 ] )
          strcpy( user.language, pbx_picked_theme );

     if ( user.language[ 0 ] )
     {
          if ( ! ReadLanguage( user.language ) )
          {
               if ( ! ReadLanguage( cfg.defaultLanguage ) )
               {
                    fatalerror( "Default language not found" );
               }
          }


          readconfig();
     }


     if ( ! user.lastNewFilesCheck.ok() )
     {
          user.lastNewFilesCheck.today();
     }


     if ( user.lastDate  !=  Date( TODAY )  || 
          ( user.uFlags & UFLAG_GUEST ) )
     {
          user.timeUsed = 0;
          user.kbToday  = 0;
     }


     if ( user.level < min_level )
     {
          LOG( "User \"%s\" not allowed to logon", user.name );


          if ( showansascrip( "NOACCESS" )  ==  ANS_NOFILE )
          {
               io << "\7\n\n" 
                  << S_NO_ACCESS_ON_THIS_NODE 
                  << "\n\xFF";
          }


          sleep( 2 );

          exit_proboard();
     }


     if ( pbx_account_locked() )             // PB-X
     {
          user_recnr = -1;

          return -1;
     }


     if ( ( user.uFlags & UFLAG_LOCALONLY )  && 
          io.baud )
     {
          LOG( "User \"%s\" not allowed to logon from remote", user.name );

          io << "\7\n\n" 
             << S_NO_ACCESS_ON_THIS_NODE 
             << "\n\xFF";

          sleep( 2 );

          exit_proboard();
     }


     update_display();

     pbx_log_field( "user", user.name );
     LOG( "User logged in: %s", user.name );


     if ( ! login_pex_found )
     {
          for ( i = 0;  ! rlogin_pw_ok  &&  ( io.baud  ||  ! cfg.allowquicklogin );  i++ )
          {
               io << "\n\n";


               if ( ! i )
               {
                    showansascrip( "BEFOREPW" );
               }


               io << S_ENTER_PASSWORD;

               io.read( password,
                        15,
                        READMODE_PWD );


               if ( user.checkPassword( password ) )
               {
                    pbx_typed_password = password;       // PB-X: for @<PASSWORD>@ in this call

                    if ( ! user.pwRounds )               // PB-X: from before passwords were encrypted
                    {
                         user.setPassword( password );
                         pbx_debug_where = "login (password encrypted)";
                         user.write( FALSE );
                    }

                    pbx_right_password();                 // PB-X: tries counted from 0 again

                    break;
               }


               LOG( "Wrong password" );

               if ( pbx_log_on( PBXL_DEBUG ) )            // PB-X: what was typed only at the debug level (sysop's choice)
                    pbx_debug( "Wrong password, typed \"%s\"", password );

               io << "\n\n" 
                  << S_WRONG_PASSWORD;


               {                                          // PB-X: count it, warn, lock ([Login] LockAfter)
                    int r = pbx_wrong_password();

                    if ( r == 2 )
                    {
                         pbx_right_password();

                         break;
                    }

                    if ( r == 1 )
                    {
                         user_recnr = -1;

                         return -1;
                    }
               }


               if ( i  ==  cfg.max_passinput - 1 )
               {
                    LOG( "User exceeded maximum password tries" );

                    
                    if ( cfg.pwdmessages  && 
                         ! ( user.uFlags & UFLAG_GUEST ) )
                    {
                         LOG( "Posting message to user & sysop" );

                         {
                              std::string day = (char *) form( "%d %s %d", login_date[ 0 ], months_short[ login_date[ 1 ] ], login_date[ 2 ] + 1900 );
                              std::string at  = (char *) form( "%02d:%02d", login_time[ 0 ], login_time[ 1 ] );

                              write_msgtmp( (char *) pbx_fill( (char *) S_SEC_TO_USER, { day, at, user.name } ).c_str() );
                              post_message( (char *) S_SEC_FROM, user.name, (char *) S_SEC_SUBJECT, cfg.securityboard, TRUE );

                              write_msgtmp( (char *) pbx_fill( (char *) S_SEC_TO_SYSOP, { day, at, user.name } ).c_str() );
                              post_message( (char *) S_SEC_FROM, cfg.sysopname, (char *) S_SEC_SUBJECT, cfg.securityboard, TRUE );
                         }
                    }


                    io << "\n\n" 
                       << S_LEAVE_MESSAGE_TO_SYSOP;

                    
                    if ( io.ask() )
                    {
                         io << '\n';

                         writemsg( form( "%d /T=Sysop",
                                         cfg.securityboard ) );
                    }


                    io << "\n\n" 
                       << S_HANGING_UP 
                       << "\n\xFF";

                    LOG( "Hanging up" );

                    sleep( 2 );

                    user_recnr = -1;


                    return -1;
               }
          }


          showansascrip( "AFTERPW" );
     }


     if ( new_theme )                        // PB-X: saved at once
          pbx_save_theme();


     io << '\n';


     if ( cfg.asksex  && 
          ! user.sex )
     {
          io << '\n' 
             << S_ASK_SEX;


          char k  =  wait_language_hotkeys( K_ASK_SEX, FALSE );


          user.sex  =  k + 1;


          io  <<  ( k ? S_FEMALE
                      : S_MALE 
                  );

          io  <<  '\n';
     }


     if ( cfg.askBirthDay == 1  && 
          ! user.birthDate.ok() )
     {
          do
          {
               io << '\n' 
                  << S_ASK_BIRTHDATE( date_formats_long[ user.dateFormat ] );

               InputDate( user.birthDate, user.dateFormat );
          }
          while ( ! user.birthDate.ok() );


          io << '\n';
     }


     pbx_2fa_login();        // PB-X: two-factor login (PBX.INI [Login] TwoFactor)

     password_ok = TRUE;


     if ( ! cfg.allowansi ) 
     {
          user.uFlags &= ~UFLAG_ANSI;
     }


     if ( user.expDate[ 0 ] )
     {
          int ex  =  user.expDate  -  Date( TODAY );


          if ( ex <= 0 )
          {
               if ( user.expLevel < user.level )
               {
                    word oldlevel = user.level;
                    user.level    = user.expLevel;


                    int f;   // PB-X: was declared in for()
                    for(f = 1;  f <= 32;  f++ )
                    {
                         if ( user.expFlagsOn.getflag( f ) )
                         {
                              user.aFlags.setflag( f );
                         }
                    }


                    for ( f = 1;  f <= 32;  f++ )
                    {
                         if ( user.expFlagsOff.getflag( f ) )
                         {
                              user.aFlags.clearflag( f );
                         }
                    }


                    run_sdkfile( form( "/I EXPIRED %u", oldlevel ) );


                    if ( showansascrip( "EXPIRED" )  ==  ANS_NOFILE )
                    {
                         io << '\n' 
                            << S_LEVEL_EXPIRED 
                            << "\n\n" 
                            << S_PRESS_ENTER_TO_CONTINUE;
                    }
               }
          }
          else
          {
               if ( ex <= 30 )
               {
                    if ( showansascrip( "EXP_WARN" )  ==  ANS_NOFILE )
                    {
                         io << '\n' 
                            << S_LEVEL_WILL_EXPIRE( form( "%d", ex ) ) 
                            << "\n\n";

                         io << S_PRESS_ENTER_TO_CONTINUE;
                    }
               }
          }
     }


     if ( user.level < 1 )
     {
          LOG( "Access denied (Level 0 - Locked out)" );

          io << '\n' 
             << S_LOCKED_OUT 
             << "\n\n" 
             << S_HANGING_UP 
             << '\xFF';

          sleep( 2 );

          exit_proboard();
     }


     if ( user.fileArea <= 0 ) 
     {
          user.fileArea = 1;
     }


     if ( user.msgArea  <= 0 ) 
     {
          user.msgArea  = 1;
     }


     if ( cfg.discrete  && 
          ! strcmpl( user.name, cfg.sysopname ) ) 
     {
          user.uFlags |= UFLAG_HIDDEN;
     }


     if ( user.uFlags & UFLAG_ATTEN )
     {
          if ( playsong( "ATTEN", 
                         "\x1b", 
                         0 )  ==  1 )
          {
               for ( i = 0;  i < 5;  i++ )
               {
                    sound( word( 1000  +  i * 400 ) );

                    msleep( 100 );
               }


               nosound();
          }
     }


     return 0;
}



//------------------------------  
// returns record number of user
//------------------------------  

static 
bool newuser( char *username )  
{
     if ( ! cfg.newuserlevel )
     {
          if ( showansascrip( "PRIVATE" )  ==  ANS_NOFILE )
          {
               io << "\n\n"
                  << S_PRIVATE_SYSTEM  <<  "\n\n"
                  << S_HANGING_UP      <<  '\xFF';
          }


          sleep( 2 );

          LOG( "Private System - New User rejected" );

          exit_proboard();
     }


     if ( cfg.newuserlevel < min_level )
     {
          if ( showansascrip( "NOACCESS" )  ==  ANS_NOFILE )
          {
               io << "\n\n" 
                  << S_NOT_FOR_NEW_USERS 
                  << "\n\xFF";
          }


          sleep( 2 );

          LOG( "New user rejected" );

          exit_proboard();
     }


     bool tmp_ansi = ansi_mode;


     user.newUser();
     
     strcpy( user.language, cfg.defaultLanguage );


     if ( tmp_ansi )
     {
          user.uFlags |= UFLAG_ANSI;
     }


     if ( cfg.europe )
     {
          user.dateFormat = 2;
     }


     strcpy( user.name, username );

     LOG( "Creating new user." );

     run_sdkfile( "/I NEWUSER1" );

     showansascrip( "NEWUSER1" );


     for ( ; ; )
     {
          int     num_languages = 0;
          for ( const std::string& nm : pbx_lang_names( syspath ) )   // PB-X: themes folder too
               if ( nm != "_DEFAULT" )  num_languages++;


          if ( pbx_picked_theme[ 0 ] )             // PB-X: picked before login
               strcpy( user.language, pbx_picked_theme );
          else if ( num_languages > 1 )
          {
               io << "\n\n";

               select_language();
          }


          if ( cfg.allowansi  &&  ! pbx_petscii )
          {
               io << "\n\n" 
                  << S_ASK_ANSI;


               if ( io.ask( 1 ) )
               {
                    user.uFlags |= UFLAG_ANSI;
               }
          }


          if ( cfg.allowavatar  &&  ! pbx_petscii )
          {
               io << "\n\n" 
                  << S_ASK_AVATAR;


               if ( io.ask( 0 ) )
               {
                    user.uFlags |= UFLAG_AVATAR;
               }


               if ( avatar )
               {
                    io << "\n\n" 
                       << S_ASK_AVATAR_PLUS;


                    if ( io.ask( 0 ) )
                    {
                         user.uFlags |= UFLAG_AVTPLUS;
                    }
               }
          }


          if ( ansi_mode )
          {
               io << "\n\n" 
                  << S_ASK_FSED;


               if ( io.ask( 1 ) )
               {
                    user.uFlags |= UFLAG_FSED;
               }
          }


          io << "\n\n" 
             << S_ASK_CLS;


          if ( io.ask( 1 ) )
          {
               user.uFlags |= UFLAG_CLEAR;
          }


          user.uFlags |= UFLAG_PAUSE;     // PB-X: "more" is on for everybody, no question (sysop 2026-12-27); function 27 / the settings turn it off


          io << "\n\n" 
             << S_ASK_SCREENLENGTH( "24" );


          char length[ 3 ];


          io.read( length,
                   2,
                   READMODE_DIGITS );

          user.screenLength  =  atoi( length );
          
          
          if ( user.screenLength < 5 )
          {
               user.screenLength = 24;
          }


          do
          {
               do
               {
                    io << "\n\n" 
                       << S_ASK_CITY;

                    io.read( user.city, 25 );
               }
               while ( strlen( user.city )  <  3 );


               if ( cfg.askstate )
               {
                    io << "\n\n" 
                       << S_ASK_STATE;

                    io.read( user.state, 25 );
               }
          }
          while ( cfg.askstate  && 
                  strlen( user.state )  <  2 );


          if ( cfg.askcountry )
          {
               do
               {
                    io << "\n\n" 
                       << S_ASK_COUNTRY;

                    io.read( user.country, 25 );
               }
               while ( strlen( user.country )  <  2 );
          }


          if ( cfg.askaddress )
          {
               io << "\n\n" 
                  << S_ASK_MAILING_ADDRESS 
                  << "\n\n";

               io.read( user.address1, 50 );

               io << '\n';

               io.read( user.address2, 50 );

               io << '\n';

               io.read( user.address3, 50 );
          }


          if ( cfg.askvoicephone )
          {
               do
               {
                    io << "\n\n" 
                       << S_ASK_VOICE_PHONE;

                    io.read( user.voicePhone, 15 );
               }
               while ( strlen( user.voicePhone )  <  6 );
          }


          if ( cfg.askdataphone )
          {
               io << "\n\n" 
                  << S_ASK_DATA_PHONE;

               io.read( user.dataPhone, 15 );
          }


          if ( cfg.askfaxphone )
          {
               io << "\n\n" 
                  << S_ASK_FAX_PHONE;

               io.read( user.faxPhone, 15 );
          }


          {                                          // PB-X: PBX.INI [NewUsers] AskEmail
               PbxSettings st;

               st.load( syspath );

               std::string ask = st.get( "NewUsers", "AskEmail", "No" );

               if ( ! ask.empty()  &&  toupper( (unsigned char) ask[ 0 ] ) == 'Y' )
               {
                    std::string a = pbx_mc_ask( S_NEWUSER_ASK_EMAIL, 60, "" );

                    if ( a.find( '@' ) != std::string::npos ) 
                         user.setEmail( a.c_str() );
               }
          }


          if ( cfg.askdateformat )
          {
               io << "\n\n";

               change_dateformat();
          }


          if ( cfg.asksex )
          {
               io << "\n\n" 
                  << S_ASK_SEX;


               char k  =  wait_language_hotkeys( K_ASK_SEX, FALSE );


               user.sex  =  k + 1;

               io  <<  (
                         k ? S_FEMALE
                           : S_MALE
                       );
          }


          if ( cfg.askBirthDay )
          {
               do
               {
                    io << "\n\n" 
                       << S_ASK_BIRTHDATE( date_formats_long[ user.dateFormat ] );

                    InputDate( user.birthDate, user.dateFormat );


                    if ( ! user.birthDate.ok() )
                    {
                         if ( cfg.askBirthDay > 1 )
                         {
                              user.birthDate.set( 0, 0, 0 );
                              
                              break;
                         }
                         else 
                         {
                              continue;
                         }
                    }
               }
               while ( ! user.birthDate.ok() );
          }


          if ( cfg.allowalias )
          {
               for ( ; ; )
               {
                    user.alias[ 0 ]  =  0;

                    io << "\n\n" 
                       << S_ASK_ALIAS;

                    io.read( user.alias,
                             30,
                             READMODE_UPFIRST );

        
                    if ( ! user.alias[ 0 ] )
                    {
                         break;
                    }


                    User tmpuser;
                    
                    
                    if ( tmpuser.search( user.alias )  || 
                         tmpuser.search( user.alias,
                                         TRUE,
                                         FALSE,
                                         TRUE ) )
                    {
                         io << "\n\n" 
                            << S_ALIAS_BEING_USED;
                         
                         continue;
                    }
                    else 
                    {
                         break;
                    }
               }
          }


          char pass[ 16 ];


          for ( ; ; )
          {
               io << "\n\n" 
                  << S_ASK_PASSWORD( form( "%d", cfg.min_passlength ), "15" );

               io.read( user.passWord,
                        15,
                        READMODE_PWD );
      
      
               if ( strlen( user.passWord )  <  cfg.min_passlength )
               {
                    io << "\n\n" 
                       << S_ILLEGAL_PASSWORD;

                    continue;
               }


               io << "\n\n" 
                  << S_ASK_PASSWORD_AGAIN;

               io.read( pass,
                        15,
                        READMODE_PWD );

      
               if ( ! strcmpl( pass, user.passWord ) )
               {
                    break;
               }
          }


          password_ok = TRUE;

          user.level    = cfg.newuserlevel;
          user.logLevel = cfg.newuserloglevel;
          user.aFlags   = cfg.newuserflags;


          io << "\n\n\n" 
             << S_ASK_EVERYTHING_CORRECT;

          
          if ( io.ask( 1 ) )
          {
               break;
          }
          else
          {
               LOG( "Missed some questions, reentering..." );
          }
     }


     user.uFlags   |= UFLAG_HOTKEYS;
     user.fileArea  = 1;
     user.msgArea   = 1;


     io << '\n';

     LOG( "New user created." );

     run_sdkfile( "/I NEWUSER2" );

     showansascrip( "NEWUSER2" );
     questionnaire( "NEWUSER"  );

     user.lastDate.today();                    // PB-X: was commented out (3.0 sets it)
     user.lastTime.now();
     user.firstDate.today();
     user.lastNewFilesCheck.today();


     pbx_debug_where = "new user";
     return  user.write( TRUE );
}



static 
bool check_trashcan( char *username )
{
     File f;

   
     if ( ! f.open( FileName( syspath, "TRASHCAN.CTL" ),
                              fmode_read | fmode_text ) ) 
     {
          return FALSE;
     }


     for ( ; ; )
     {
          char s[ 80 ];


          if ( ! f.readLine( s, 79 ) )
          {
               return FALSE;
          }


          strip_linefeed( s );


          if ( ! strcmpl( s, username ) )
          {
               return TRUE;
          }
     }
}



void show_intro()
{



     if ( pbx_petscii )                       // PB-X: a Commodore doesn't answer
          user.uFlags |= UFLAG_ANSI;
     else
          io << "\x1b[5n\x1b[c\x1b[!\r";     // PB-X: + ESC[c: which terminal (CTerm / SyncTERM type)
     io.flush();   // PB-X: send the probe now, or the answer comes after the wait


     String response;
     dword  ticks = clockticks();


     for ( ;  clockdiff( ticks )  <  30  &&  io.baud  &&  ! pbx_petscii; )
     {
          char k = io.readkey();


          if ( ! k )  
          {
               continue;
          }


          response << k;


          if ( strstr( response, "RIPSCRIP" ) )
          {
               rip_detected = TRUE;
          }


          if ( strstr( response, "\x1b[" ) )
          {
               user.uFlags |= UFLAG_ANSI;
          }


          if ( rip_detected  &&  
               ( user.uFlags & UFLAG_ANSI ) ) 
          {
               break;
          }
   }


     // PB-X: SyncTERM's engine (SyncTERM, TERMinator, ...) answers ESC[c
     //       with ESC[=67;84;101;114;109 ("CTerm").  Only those are asked
     //       whether they take TAP+ (TERMinator answers "tapquery").
     pbx_term_cterm = strstr( response, "\x1b[=67;84;101;114;109" ) ? 1 : 0;
     pbx_term_tapplus = 0;
     if ( pbx_term_cterm  &&  pbx_tap_detect_mode() == "Yes" )
     {
          pbx_tapplus( "tapquery" );
          String r2;
          for ( dword t2 = clockticks();  clockdiff( t2 ) < 18  &&  io.baud; )
          {
               char k = io.readkey();
               if ( ! k ) continue;
               r2 << k;
               if ( strstr( r2, "800;tapreply" ) ) { pbx_term_tapplus = 1; break; }
          }
     }
     LOG( 2, "Terminal: %s%s", pbx_term_cterm ? "SyncTERM type (CTerm)" : "other",
          pbx_term_tapplus ? ", TAP+" : "" );


     if ( rip_detected ) 
     {
          for ( ticks = clockticks();  
                clockdiff( ticks )  <  18  && 
                io.baud;
              ) 
          {
               io.readkey();
          }
     }


     if ( cfg.disableRIP ) 
     {
          rip_detected = FALSE;
     }


     if ( rip_detected ) 
     {
          LOG( "*** RIP DETECTED ***" );
     }


     if ( ! io.baud )
     {
          user.uFlags |= UFLAG_ANSI;
     }


     // PB-X: the login header is the display file LOGINHDR (ANS/RIP/ASC/AVT,
     //       size variants, every display code), shown now that ANSI/RIP is
     //       known; without one: "PB-X v0.2" (was "ProBoard v2.22b ... Freeware")
     // PB-X: rlogin callers (BBS links, door servers) get no screens before
     //       the login at all (sysop 2026-12-23): no bot check, LOGINHDR or INTRO
     if ( pbx_session_console  &&  ! strcmp( pbx_session_console->protocol(), "rlogin" ) )
     {
          return;
     }

     // PB-X: a pre-login PEX (PBX.INI [Login] BotCheck, e.g. ANTIBOT), as
     //       ProBoard 2.30 runs ANTIBOT.PEX; not for the connection types in
     //       BotCheckSkip (default "rlogin ssh local": BBS links, SSH, the console)
     {
          PbxSettings st;
          st.load( syspath );
          std::string pex  = st.get( "Login", "BotCheck" );
          std::string skip = " " + st.get( "Login", "BotCheckSkip", "rlogin ssh local" ) + " ";
          for ( char& c : skip ) { c = char( tolower( (unsigned char) c ) ); if ( c == ',' ) c = ' '; }
          std::string how = pbx_session_console ? pbx_session_console->protocol() : "local";
          if ( ! io.baud ) how = "local";
          if ( ! pex.empty()  &&  skip.find( " " + how + " " ) == std::string::npos )
          {
               LOG( 2, "Pre-login check %s (%s)", pex.c_str(), how.c_str() );
               run_sdkfile( (char *) pex.c_str() );
          }
     }

     if ( showansascrip( "LOGINHDR" )  ==  ANS_NOFILE )
     {
          io << "\fPB-X v" PBX_VERSION "\n\n" << char( 0xFF );
     }

     pbx_tapplus_event( PBX_TAP_LOGIN );     // PB-X: TAP+ files to cache at login


     rip_send_icons();


     // PB-X: with the built-in theme picker (PBX.INI [Themes] Picker = Built-in)
     //       INTRO comes after the pick, in the picked theme: before it, the
     //       picker's own screen wiped it at once.  A theme whose name prompt
     //       (000) shows a screen of its own (|DFname|) gets no INTRO
     if ( pbx_theme_picker()  &&  strstr( S_ENTER_YOUR_NAME, "|DF" ) )
     {
          return;
     }

     if ( ! show_rip( form( "INTRO%d", node_number ) ) )
     {
          if ( ! show_rip( "INTRO" ) )
          {
               if ( showansasc( form( "INTRO%d", node_number ),
                                NULL )  ==  ANS_NOFILE )
               {
                    if ( showansasc( "INTRO", NULL )  ==  ANS_NOFILE )
                    {
                         showansasc( "LOGO" );
                    }
               }
          }
          else
          {
               rip_text_window( 0,
                                21,
                                79,
                                24,
                                2 );
          }
     }
}
