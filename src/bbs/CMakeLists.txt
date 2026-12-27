# Ported ProBoard 2.22 BBS sources (originals: commit 12b5af4).
# Everything but the DOS-only parts (SHELL, LOADPEX, REGIS, proboard.cpp main).
add_library(pbbs STATIC
  hudson.cpp jam.cpp squish.cpp pbx_sqapi.c msgbase.cpp msg.cpp msgarea.cpp mark.cpp postmsg.cpp
  aka.cpp msgexprt.cpp msgfind.cpp wordwrap.cpp msgdel.cpp
  io.cpp pbx_codes.cpp pbx_js.cpp pbx_js_msg.cpp pbx_js_files.cpp pbx_js_user.cpp pbx_js_bbs.cpp pbx_js_atcode.cpp pbx_js_con.cpp pbx_js_sys.cpp pbx_js_glob.cpp pbx_js_xtrn.cpp pbx_js_sm.cpp pbx_msgc.cpp pbx_msgc_areas.cpp pbx_msged2.cpp pbx_rlogin.cpp pbx_mailbox.cpp pbx_themepick.cpp pbx_fileview.cpp pbx_browse.cpp pbx_prompt.cpp pbx_bbslist.cpp pbx_taglines.cpp pbx_nodemsg.cpp pbx_emailval.cpp pbx_2fa.cpp pbx_mrc.cpp pbx_msp.cpp pbx_callerset.cpp pbx_filelist.cpp pbx_arcpick.cpp pbx_matrix.cpp pbx_rss.cpp pbx_ai.cpp pbx_anim.cpp pbx_rssfeed.cpp pbx_upload.cpp pbx_hold.cpp pbx_jampack.cpp pbx_scr.cpp pbx_jsplat.cpp language.cpp misc.cpp showmsg.cpp readmsg.cpp qscanmsg.cpp msged.cpp
  replymsg.cpp writemsg.cpp forward.cpp msgmove.cpp showans.cpp stacking.cpp
  timer.cpp rip.cpp event.cpp online.cpp filearea.cpp
  terminal.cpp binlog.cpp strvars.cpp setarea.cpp pbx_areaorder.cpp nodelist.cpp
  bulletin.cpp cdrom.cpp chat.cpp cleanup.cpp combined.cpp dl.cpp
  handler.cpp help.cpp inpdate.cpp lastcall.cpp
  fuzzy.cpp listfile.cpp login.cpp mailchk.cpp mchat.cpp menu.cpp music.cpp pbuser.cpp
  rawdir.cpp scanmsg.cpp sellang.cpp sysopkey.cpp tag.cpp tag_rw.cpp
  timelog.cpp timestat.cpp tops.cpp ul.cpp usage.cpp usered.cpp userset.cpp
  userwin.cpp version.cpp viewfile.cpp zip.cpp question.cpp
  protocol.cpp ${CMAKE_SOURCE_DIR}/src/addons/tgrelay/http.cpp
  session.cpp fossil.cpp pbx_glue.cpp pbx_addon_node.cpp pbx_addon_msg.cpp shell.cpp extprog.cpp dropfile.cpp pbxmain.cpp telout.cpp pbx_net.cpp pbx_lang.cpp pbx_debug.cpp)
target_include_directories(pbbs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(pbbs PUBLIC pb2 tswin tslib pbxaddon quickjs mbedtls_pbx PRIVATE miniz_pbx smapi hunspell_pbx qrcodegen_pbx)
if(WIN32)
  target_link_libraries(pbbs PUBLIC ws2_32 winhttp)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(pbbs PRIVATE -fno-strict-aliasing -Wno-write-strings)
endif()
