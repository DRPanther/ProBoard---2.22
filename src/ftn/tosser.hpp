/*
 * tosser.hpp - pbxtoss: toss inbound mail into PB-X message areas,
 * forward echomail to the other links, route netmail (FTS-0004 / FTS-4009)
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <unordered_set>
#include "ftncfg.hpp"
#include "ftnout.hpp"

struct TossStats
{
   int packets = 0, badPackets = 0, bundles = 0, echomail = 0, netmail = 0,
       forwarded = 0, routed = 0, dupes = 0, bad = 0, areafix = 0, tics = 0, badTics = 0;
};

/* the dupe database: FTN\DUPES.DAT (8-byte hash + 4-byte time per record).
   add() is on the disk at once: a crash or a call that breaks off never makes
   the same mail go out twice */
class FtnDupes
{
public:
   ~FtnDupes() { if(f) fclose(f); }
   bool load(const std::string& path, int days);         // false: it can't be written (then no mail may go)
   bool seen(uint64_t h) const { return all.count(h) != 0; }
   bool add(uint64_t h);
private:
   FILE *f = nullptr;
   std::unordered_set<uint64_t> all;
};

/* echomail: by MSGID (without one: the same as the text hash).  Netmail: tag = "" */
uint64_t ftn_dupe_hash(const std::string& tag, const FtnMsg& m);
/* by who, when and what: the same message under another MSGID, or none */
uint64_t ftn_dupe_text_hash(const std::string& tag, const FtnMsg& m);
/* the MSGIDs that are in a JAM area, as ftn_dupe_hash() makes them */
void ftn_area_msgids(int area, const std::string& tag, std::unordered_set<uint64_t>& to);

/* write a message into a PB-X message area; returns the new message number (< 1: failed) */
long pbx_write_area(int area, const FtnMsg& m, uint32_t attr, const std::string& note = "");

/* run the tosser: inbound + unsecure inbound */
TossStats ftn_toss(FtnConfig& c, FtnOutbound& out, const std::function<void(const std::string&)>& log);
