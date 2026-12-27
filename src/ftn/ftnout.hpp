/*
 * ftnout.hpp - outgoing mail: packets per link, bundled into the BSO
 * outbound (FTS-5005) or the link's filebox
 */
#pragma once
#include <functional>
#include <map>
#include <string>
#include "ftncfg.hpp"
#include "ftnmsg.hpp"

class FtnOutbound
{
public:
   explicit FtnOutbound(const FtnConfig& c) : cfg(c) {}
   ~FtnOutbound() { flush(); }
   std::function<void(const std::string&)> log;

   /* echomail to a link: the packed message gets our AKA -> the link */
   bool echo(const FtnLink& l, const FtnMsg& m);
   /* netmail through a link (the route): addresses stay the message's own */
   bool netmail(const FtnLink& l, const FtnMsg& m);
   /* close packets, bundle them and hand them to the mailer (BSO / filebox);
      also picks up packets left over from an earlier run */
   void flush();
   /* packets of a run that was cut off (.tmp): the whole messages in them still go.
      Only for the one program that writes here (pbxtoss, with its busy flag) */
   void recover();
   int  messages() const { return count; }

private:
   struct Open { FtnPktWriter w; std::string path; long msgs = 0; };
   const FtnConfig& cfg;
   std::map<std::string, Open> open;             // key: link address
   int count = 0;
   bool add(const FtnLink& l, const FtnMsg& m);
   std::string tempDir(const FtnLink& l) const;
   bool deliver(const FtnLink& l, const std::string& pkt);
   void say(const std::string& s) { if(log) log(s); }
};

/* where mail for a link goes: the filebox, or its BSO base name (no extension) */
std::string ftn_link_bso_base(const FtnConfig& c, const FtnLink& l);
