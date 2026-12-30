// SPDX-FileCopyrightText: 2026 Kebag Logic
// SPDX-License-Identifier: CERN-OHL-W-2.0
//
// KL_gptp_engine protocol round-trip -- v5, the servo round.
//
//  1..4   pdelay bring-up: byte-exact both roles, asCapable at the
//         second good exchange and not the first (Milan 4.2.6.2.4)
//  1a     a Pdelay_Req sourced from OUR OWN clockIdentity, arriving
//         while the boot request waits for its egress timestamp, draws
//         no frame and cannot steal that timestamp (1588-2008 9.5.2.2,
//         #26)
//  1c     equal-sequence Pdelay_Req/Pdelay_Resp claims are separated by
//         messageType; a stamped unclaimed Resp_FU cannot consume either
//         claim, and the true request stamp still produces 600 ns (#28)
//  3a     a requester differing from us in only one half of its
//         clockIdentity is a neighbour and is still answered, so a
//         compare narrowed to either half goes red (#26)
//  1b     a Follow_Up for the boot request (sequence 0) ahead of any
//         Resp, from the zero identity a never-armed pairing holds, is
//         ignored: "armed with sequence 0" is not "nothing armed" (#8)
//  1d     #82: before any peer the plane is its own grandmaster. Every cycle
//         from cold release to the first timer beat publishes thisClock
//         with the one-entry path {thisClock} and gmPresent, and exactly
//         one commit, on the first clock edge out of reset, carries them
//         with no other flag (802.1AS-2020 10.3.13.2.4 b, g, i)
//  2b     a Pdelay_Resp (and its Follow_Up) sourced from OUR OWN
//         clockIdentity, answering the outstanding request, is ignored:
//         it neither moves the delay nor climbs the ladder (IEEE
//         1588-2008 9.5.2.2, 802.1AS-2011 Figure 11-8, #23)
//  3b     a foreign-domain Pdelay_Req draws no frame and counts one drop;
//         a domain-0 request right after it is answered (8.1, #6)
//  3c     a header-only and a cut Pdelay_Req draw no frame and count one
//         drop each; the complete request after them is answered (#12)
//  3d     an unlisted messageType (0x1, 0xD, 0xF) with a valid header
//         draws no frame at all and counts one drop each, and the flags
//         do not move (Table 11-3's NOTE: not used in this standard, #22)
//  5..9   grandmaster life: timeout become (asCapable-gated), Announce/
//         Sync/Follow_Up byte-exact, BTCA both directions, adoption;
//         phase 7 holds an equal-sequence Sync and Pdelay_Resp, returns
//         the response stamp first, stamps its unclaimed Resp_FU, then
//         proves the Sync still receives its own timestamp (#28)
//  7c     802.1AS-2011 11.4.1/11.4.2.3: the Pdelay flag bits a receiver
//         ignores. Three exchanges differing only in the flags word --
//         0200/0000, the captured 0208/0008, and twoStep flipped -- each
//         compute the same modelled delay, while a cut response, one at a
//         neighbour's requesting clockIdentity and a Follow_Up at a
//         foreign requesting portNumber stay refused while carrying the
//         reserved bit (#64)
//  7b     802.1AS-2011 11.2.15.3: a Pdelay_Resp_Follow_Up pairs with one
//         Pdelay_Resp for the outstanding request only -- before any
//         Resp, with a stale sequenceId, behind a stale Resp (0xEEEE,
//         and the outstanding sequence with its high byte flipped),
//         from another responder, duplicated, or for a superseded
//         request it leaves the delay and asCapable unmoved; the paired
//         one and the next exchange still compute (#8)
//  26b    a completed exchange cannot be completed again: the identical
//         pair replayed is not a second exchange (asCapable holds down),
//         a skewed replay cannot move the delay (Figure 11-8, Cor2) (#8)
//  27b    a second identity answering AFTER the first responder's
//         Follow_Up still counts for the Milan 4.2.6.2.5 cease: the
//         completed exchange's post-completion path reaches the identity
//         bookkeeping (cease, silence, resume, re-earn) (#8)
//  8b     a better Announce in a foreign domain never reaches BTCA: GM,
//         parent, flags and the raw published vector hold (8.1, #6)
//  8c..8m 802.1AS-2011 10.3.10.2.1 qualifyAnnounce: a better Announce
//         from our own clock identity, with stepsRemoved 255 / 0x0100 /
//         0xFFFF, or with our identity in its path trace (second hop,
//         eighth hop, fourth of twelve, FIRST hop of two, the only hop)
//         is refused before any state moves and is not a parser drop;
//         the boundary control (stepsRemoved 254, a one-hop trace
//         without us, in a bank whose upper hop words still hold our
//         identity) and two half-identity controls (source and first
//         hop differing from ours in one 32-bit half) adopt, and a
//         degrade hands mastership back each time (#7). It opens with
//         a), b) and c) on paths whose count is not stepsRemoved+1 (#88).
//         A TLV-less control keeps the [thisClock] mastership left (#87)
// 8n      #85: a slave port publishes the received pathSequence with
//         thisClock appended (802.1AS-2011 10.3.10.2.1 d): a directly
//         attached grandmaster [GM] publishes [GM, thisClock], a
//         four-bridge path publishes its five entries and thisClock, seven
//         entries put thisClock in the last of the eight entries, eight or
//         more publish their first eight, an empty TLV publishes
//         [thisClock] (#88), and an absent TLV keeps the [thisClock]
//         mastership left (#87)
// 8o      #88: a better grandmaster whose path count is not stepsRemoved+1
//         (a NOTE to 802.1AS-2011 10.5.3.3.4), or whose path is not headed
//         by it, is elected, and its path is published as received from
//         entry 0 with thisClock appended, and every degraded grandmaster
//         yields. The issue's two shapes are phase 43
// 8p      #87: without a path trace TLV, pathTrace keeps its previous value
//         (802.1AS-2011 10.3.10.2.1 d): a better grandmaster G2 without a
//         TLV keeps G1's path, with G1 at entry 0; from the parent an empty
//         TLV publishes [thisClock] and a path headed elsewhere publishes
//         that head at entry 0
// 8q      #116: an Announce cut to 67 or 68 octets, at or just after its
//         priority2 octet, is one parser drop that keeps nothing reserved:
//         after each length alone, and after both, a better master's whole
//         Announce is not dropped and is adopted (802.1AS-2011 10.3.10.2.1,
//         10.3.11). And a chaser releases nothing: behind an owner still
//         queued, an Announce after the chaser and a gap is a counted drop
//         that never commits, and only the owner is adopted
// 10..12  slave sync path: offset, sync-ok verdict, the 125 ms
//         Follow_Up and 375 ms sync receipt timeouts (Table 4.2); the
//         first pair after asCapable, a link-up about 1 ms off, steps (#68).
//         #89: with the grandmaster still announcing, the receipt timeout
//         ages it and this plane is grandmaster within 375 ms and one BMCA
//         pass of the last usable pair (802.1AS-2011 10.3.11, Cor1)
// 11b     a Sync/Follow_Up pair in a foreign domain never steers: the
//         offset, the PHC writes and the flags hold, and the foreign
//         Sync leaves no pending slot for a domain-0 Follow_Up (#6)
// 11c     a Follow_Up without its information TLV never steers and does
//         not consume the pending Sync; the complete one pairs (#11)
// 11d     a Sync padded to the 60-byte Ethernet minimum, and one padded
//         to 74, still pair
// 11e     three Sync/Follow_Up pairs differing only in their flags word
//         -- 0200/0000, 0208/0008 and twoStep flipped -- pair, steer and
//         re-base the PHC alike (Table 11-4 ignored on reception, #64)
// 12b     #68: a receipt timeout keeps the servo locked: the same
//         grandmaster, re-elected once its Sync is heard again, 50 us off
//         slews, and after a second timeout 150 us off steps once
// 13..15  the servo under the #68 policy. At link-up (after asCapable
//         falls and rises) +-15 us slews and +-25 us steps once, +-20 us
//         slews and +-(20 us + 1 ns) steps; once locked +-90 us slews and
//         +-110 us steps once, +-100 us slews and +-(100 us + 1 ns) steps;
//         the PI addend against an exact-integer mirror; closed-loop lock
//         on a +140 ppm master (one re-base carrying the surviving
//         integrator)
// 15b     #68: that master jumps +-90 us while locked; the slew rides the
//         +-200 ppm clamp for several pairs, never beyond it, never steps,
//         and settles back to lock
// 16..17  Sync/Follow_Up pairing by sequenceId AND source (11.4.4)
// 18,18b  BTCA tie-breaks: steps then source switch the parent with no
//         sync-ok flicker; a delayed dispatch reads the complete frozen epoch
//         its event names, so a worse announce rejects cleanly
// 18c     #68: a grandmaster identity change clears sync-ok and keeps the
//         servo locked: 50 us off it slews, 5 ms off it steps once
// 18d     #68: a failover -- a receipt timeout with asCapable held, then a
//         new grandmaster through the same parent -- keeps the servo
//         locked: -50 us off it slews, and after a second failover 150 us
//         off it steps once
// 19..21  parent degradation yields mastership immediately (10.3.5) and
//         keeps sync-ok (#84), in the commit that names thisClock, though
//         the Sync receipt timeout expires while that Announce still waits
//         behind a stalled Pdelay response; the Sync body stays zero while
//         its Follow_Up carries the live egress stamp; an asCapable fall
//         stops consumption and steering. #68: the first pair after the
//         return from mastership is locked, and 50 us off it slews; the
//         first after asCapable falls and returns is a link-up, and 25 us
//         off it steps once
// 21b,21c become resets the best record (no ghost GM after a quiet
//         ride to mastership); the priority vector outranks the
//         identity in the compare order
// 21d     the delayed-dispatch shape with a BETTER announce adopts from its
//         frozen context
// 22..26  the pdelay verdict tail: a negative delay, the threshold,
//         two-exchange recovery, the stale ratio window. 25 (#90, #91):
//         four lost responses keep asCapable and the fifth clears it, for
//         no response, no Follow_Up, a duplicated response and three
//         responses (802.1AS-2011 Figure 11-8 RESET, Cor1 and Cor2)
// 27      the Milan 4.2.6.2.5 cease rule: storm, silence, resume,
//         re-earn -- and same-identity duplicates are not a storm
// 28b     #68: after a warm reset the lock survives in scratch, yet the
//         first pair is a link-up (the reset clears asCapable, and its
//         rise re-arms): 25 us off, it steps once
// 31      reset after a Pdelay_Req, Pdelay_Resp or Sync SEND but before its
//         boundary return invalidates the volatile owner; request, response
//         and master Sync cadence each recover autonomously (#41)
// 32      start, middle, one-cycle and long TX backpressure preserve bytes;
//         two peer requests wait behind one response claim and each gets
//         its own response Follow_Up after its own boundary stamp (#40/#33)
// 33      every frame the run transmitted, swept by messageType against
//         11.4.2.3/Table 11-4: Pdelay_Req, Follow_Up and
//         Pdelay_Resp_Follow_Up carry 0x0000, Sync and Pdelay_Resp carry
//         0x0200, none of the five carries the reserved 0x0008, and
//         Announce keeps the common 10.5.2.2.6 ptpTimescale (#64)
// 34      #68: every addend pulse of the whole run lies inside the +-200
//         ppm envelope the parent's egress reconstruction derives
// 35      #82: a peer wins with its three-entry path; a warm reset taken
//         while it is elected commits thisClock and {thisClock}, with a zero
//         tail and gmPresent alone, once and at once; the retained record
//         cannot compete, so a peer worse than this plane leaves thisClock
//         selected and a live peer worse than the absent winner is elected
//         with its own path; when that peer falls silent, Pdelay still
//         answering, the mastership commit names thisClock and {thisClock}
//         again, with gmPresent
// 36      #82: the elected peer's Pdelay stops while its Announces and
//         Syncs continue, so sync-ok is set when asCapable falls; within
//         2 ms of the fall thisClock and {thisClock} are committed with
//         gmPresent alone, the incapable port's Announces elect nothing,
//         and once capable, with no Announce, the port becomes master
//         within one receipt interval; then a live peer worse than the
//         dropped one is elected. Every commit of the run naming thisClock
//         carries {thisClock}
// 37      #84: a grandmaster's own time is the domain's time, so the master
//         role is synchronised. Every cycle of the run that publishes the
//         master bit publishes sync-ok beside it, and every commit that
//         leaves mastership for a peer grandmaster clears it. The parent's
//         tu is 0 there except during a Milan v1.2 Annex B.1.1 holdover;
//         mastership arms one only by replacing a peer grandmaster
// 38      #85: every commit naming a peer grandmaster ends its path with
//         thisClock, once, unless eight received entries fill it
// 39      #89, after 36 and ahead of the whole-run grades: a grandmaster
//         adopted with no usable Sync is aged within 375 ms of its adoption;
//         then Sync stops, loses its Follow_Up, has it after the next Sync, or
//         names the next sequenceId, while Announce continues: each time the
//         takeover lands within 375 ms and one BMCA pass, the aged port stays
//         master for 3 s of Announces, and recovered Sync, heard as master
//         without steering, lets the next Announce re-elect the grandmaster
//         once. Sync every 250 ms keeps it deferring, and a Follow_Up 60 ms
//         after its Sync is used
// 40      #89, after 39: an expiry ages the port whatever role it finds.
//         One usable pair heard as master, then Sync lost again, leaves
//         the next Announce aged; one 124 ms after the pair re-elects.
//         Mastership from an Announce lapse leaves the Sync watch running,
//         and a Sync pending at the takeover keeps its 125 ms Follow_Up
//         watch: its Follow_Up 200 ms later pairs with nothing, 60 ms later
//         it is heard
// 41      #89, the fourth pass only, after 36: ageing on Sync needs
//         gmPresent. The aged port refuses a priority1 1 Announce, elects a
//         better priority1 255 peer and keeps it 4 s without Sync, then
//         a priority1 1 Announce ages at once and this plane is master
// 42      #89, the fourth pass only, after 41: a priority1 255 peer's
//         usable Sync raises sync-ok, and when its Sync stops, sync-ok
//         clears within syncReceiptTimeout with the peer still elected
// 43      #88, after 40 and ahead of the whole-run grades: the issue's two
//         shapes (priority1 247 against 248: stepsRemoved 3 with one entry,
//         and a head that is not the grandmaster) are elected, publish
//         their path from its received head, and stop our Announce for a
//         whole interval of the parent's usable Sync
// 44      #94, after 43: inside a Milan v1.2 4.2.6.2.5 cease the port
//         falls for 1.2 s (802.1AS-2011 10.2.4.11). Nothing is sent while
//         it is down; on the rise one Pdelay_Req goes out at once
//         (INITIAL_SEND_PDELAY_REQ, Figure 11-8), then one per interval.
//         Unanswered, only the fifth loss after the rise commits asCapable
//         FALSE; answered, asCapable takes two exchanges (4.2.6.2.4)
// 45      #94: a capable master's port falls for 6.5 s while the peer
//         talks. asCapable falls with a commit within 2 ms, nothing is
//         sent or committed while it is down, and on the rise one request
//         goes out at once and asCapable takes two exchanges again
// 46      #94: a Pdelay_Resp built after the fall is not sent, and its
//         claim does not hold the next request after the rise
// 47      #94: without a toggle the cease ends after its countdown and
//         two beats, 5 s from the last request with this 3 s image
// 48      #94: a Follow_Up after the fall, a t1 after it, or a Follow_Up
//         queued behind a stall before it completes no exchange while
//         the port is disabled
// 49      #94: a frame stalled at its first byte is withdrawn at the
//         fall, asCapable falls within 2 ms, and no frame starts while
//         the port is disabled
// 50      #94: a frame stalled after 1, 34 or 67 accepted bytes keeps its
//         place and completes whole; asCapable still falls within 2 ms
// 51      #94: a warm reset taken with the port disabled inside a cease:
//         the first rise sends a request at once
// 52      #100: the Follow_Up information TLV of each mastership
//         (802.1AS-2011 10.2.8.2.1 j) to l), 11.4.4.3): gmTimeBaseIndicator
//         counts masterships, lastGmPhaseChange is the last slave offset,
//         scaledLastGmFreqChange rate 0 less the rate estimate (#107), after
//         a lock on a master 100 ppm fast; zero for a grandmaster lost
//         before any pair
// 53      #100: the announce receipt watch from the received interval
//         (10.3.9.1): logMessageInterval 1 ages at 6 s, -1 at 1.5 s
// 54      #100: Announces exactly 3.0 s apart age the port, whatever the
//         order their events and the expiry reach the queue; 2.999 s apart,
//         or one whose handler a stalled transmitter holds past the
//         deadline, do not
// 55      #100: Pdelay_Resp at the late bound keep asCapable; 1 ns past it
//         each is a lost response, and the fifth clears asCapable
// 56      #100: every Announce carries the image's clockAccuracy: 0x22 by
//         default, 0xFE in the fourth pass's image
// 57      #106: a better grandmaster announces 3.000 s to 3.010 s apart, at
//         several phases against the millisecond tick: in every gap the
//         port is aged and this plane's master Announce is on the wire after
//         the instant, before the next Announce re-elects the grandmaster
//         (Milan v1.2 Table 4.2, 802.1AS-2011 Figures 10-13 and 10-15)
// 58      #106: on regaining mastership from a grandmaster turned worse, the
//         first master Announce leaves within 1 ms, then four more each 1 s
//         after the one before; with a better Announce 1 ms behind the worse
//         one, the master Announce still leaves first
// 59      #107: grandmasters at +10, -10, +100 and -100 ppm against this
//         plane's oscillator, each from mastership: the mean trim of the
//         last 10 s settles within 0.2 ppm of the grandmaster's rate and the
//         offset stays within 1 us (802.1AS-2020 B.1.1: two LocalClocks each
//         within 100 ppm of TAI)
// 60      #107: a grandmaster +60 ppm jumps 90 us and leaves two pairs later:
//         the mastership's rate is this oscillator's within one trim unit,
//         and a grandmaster 10 ppm from this oscillator is then followed
//         within 0.2 ppm (802.1AS-2020 10.1.2.1, 10.2.4.14)
// 61      #107: under +-8 ns origin noise, after grandmasters at +10, -10
//         and +10 ppm, scaledLastGmFreqChange is within 50 % of the time
//         base's change (or 1 ppb), the qual's grading (11.4.4.3.9)
// 62      #109, after 61 and ahead of the whole-run grades: computed link
//         delays of -3, -80, -81, -149 and -150 ns keep asCapable, are
//         published as computed and enter the next Follow_Up's offset
//         exactly; a 100 ns link with both latency constants 200 ns
//         over-stated computes -100 ns and measures the true offset, 0,
//         exactly
// 63      #120: -151, -263, -300, -800, -801 and -5,000,000 ns, and the
//         most negative delay the wire can make the datapath compute, each
//         clear asCapable at that exchange, are published as the used
//         value (floored at -800 ns), leave the next Follow_Up unused, and
//         two good exchanges, not one, restore asCapable
// 64      #109: 800 ns keeps asCapable; 801 ns clears it, and the next
//         Follow_Up is not used; so does the most positive delay the wire
//         can give beside an ordinary t3, above 2^59 ns
// 65      #126: the neighbor's clock steps by 1 ms to 70,000 s, both ways,
//         between two exchanges or inside one, with answers after 21.2 us
//         and 10 ms: one ratio is refused, asCapable stands, and every
//         published delay is the true one
// 66      #126: a neighbor at +400 or -400 ppm, the most two sound clocks
//         and this clock's trim can show: no ratio is refused
// 67      #126: a neighbor at +600 or -600 ppm: every exchange is lost, the
//         fifth clears asCapable, and it returns with the rate
// 68      #126: first contact, on three fresh engines: a step between the
//         first two exchanges, one inside the first, and a first exchange
//         whose t2 and t3 are both far
// 69      #126: what a refused exchange keeps: the next Sync pair uses the
//         last good delay, and after four more lost responses, when no
//         ratio can be formed, the answer uses the last good ratio
// 70      milan-fpga #1337: a step of the PHC between a peer's Pdelay_Req
//         (t2) and our Pdelay_Resp's launch (t3): in every clock of the
//         request, then in every seventh until long after the accepted
//         result. The answer stays without its Follow_Up, its claim is
//         retired, and the next request is answered in full. A step before
//         the arrival or after the result changes nothing
// 71      milan-fpga #1337: the same for requests that wait: one in the
//         parent, which tells that its time is stale, and three in the
//         event queue behind an open answer; two with no clock between
//         them; and up to 256 steps in one exchange
// 72      milan-fpga #1343: software sets the PHC inside our own exchange,
//         from the request's launch to the end of the Follow_Up. The last
//         good delay and asCapable stay, however many exchanges in a row.
//         A settime at any later moment leaves the next exchange right:
//         its ratio window does not reach back over the step
//
// A fourth pass (+not-gm-capable, an image built with --p1 255 and
// --clock-accuracy 0xFE) runs only the phases a self publication passes
// through: boot, mastership, 36..38, 41, 42 and 56.
// There thisClock is not grandmaster-capable, so gmPresent stays clear in
// every self publication and is set only while a capable peer is elected
// (10.3.13.2.4 g). Its checks print with a "p1 255 " prefix.
//
// All frames and expectations built independently from 802.1AS-2011 +
// Milan v1.2 4.2.6. The pdelay model mirrors the SPEC formula in exact
// integer arithmetic (Q2.30 ratio, arithmetic shift for /2), never the
// DUT's internals.

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <verilated.h>
#include "VKL_gptp_engine.h"
#include "../../common/verilator_harness.hpp"

constexpr uint64_t OUR_MAC = 0x02A1B2C3D4E5ull;
constexpr uint64_t OUR_CID = 0x02A1B2FFFEC3D4E5ull;
constexpr uint64_t PEER_CID = 0x0080E1FFFE112233ull;
// thisPort: the portNumber of our own portIdentity, and so the only
// requestingPortIdentity.portNumber a Pdelay message addressed to us
// can carry (802.1AS-2011 11.2.15.3, Figure 11-8). FOREIGN_PN is another
// port of this same clock -- the identity half that used to be unchecked
constexpr uint16_t OUR_PN = 1;
constexpr uint16_t FOREIGN_PN = 99;
//! an identity that shares OUR clockIdentity's low 32 bits and differs
//! above them, used by two rounds: as the second responder of the Milan
//! 4.2.6.2.5 probes, which the 1588-2008 9.5.2.2 compare must admit
//! (FPGA-gPTP #23), and as a genuine requester the responder must answer
//! (#26). A compare narrowed to the low half refuses it, which is how
//! both rounds catch that narrowing.
//!
//! DERIVED from OUR_CID, never hand-copied. A literal keeps the halves it
//! was written with, and --mac moves OUR_CID: measured on this suite, one
//! byte of difference in the high-half fixture and the high-half
//! narrowing mutation escapes silently at 340/340, where the derived form
//! gives 336/340. The static_asserts below are the second lock, so the
//! shared halves cannot drift without the build saying so
constexpr uint64_t NEAR_CID =
    0x0077770000000000ull | (OUR_CID & 0xFFFFFFFFull);
//! its mirror: a requester sharing our HIGH 32 bits and differing below,
//! so a compare narrowed to the high half refuses this one instead (#26)
constexpr uint64_t REQ_HI_CID =
    (OUR_CID & 0xFFFFFFFF00000000ull) | 0x00112233ull;
static_assert((NEAR_CID & 0xFFFFFFFFull) == (OUR_CID & 0xFFFFFFFFull),
              "NEAR_CID must share OUR_CID's low half");
static_assert((NEAR_CID >> 32) != (OUR_CID >> 32),
              "NEAR_CID must differ from OUR_CID above the halfway line");
static_assert((REQ_HI_CID >> 32) == (OUR_CID >> 32),
              "REQ_HI_CID must share OUR_CID's high half");
static_assert((REQ_HI_CID & 0xFFFFFFFFull) != (OUR_CID & 0xFFFFFFFFull),
              "REQ_HI_CID must differ from OUR_CID below the halfway line");
constexpr uint32_t OUR_CQ = 0xF822436A;

// publish flags bits (the retired software contract)
constexpr uint32_t FL_PRESENT = 1;
constexpr uint32_t FL_AMGM = 2;
constexpr uint32_t FL_ASCAP = 4;
constexpr uint32_t FL_SYNCOK = 8;

namespace {

//! The whole KL_gptp_engine round-trip: the Verilated model, the wire and
//! PHC models that drive it, the independent spec mirrors that grade it, and
//! the phases named in the file header, in the order they run.
//!
//! Every piece of state a phase leaves behind for a later phase is a member
//! here rather than a file-scope variable (C++ Core Guidelines I.2), so a
//! reader can see the whole of what one phase can disturb by reading one
//! class rather than the whole translation unit.
class GptpEngineHarness {
 public:
  //! #82: the image was built with priority1 255, so thisClock is not
  //! grandmaster-capable and the self publication carries no gmPresent
  explicit GptpEngineHarness(bool not_gm_capable)
      : self_present(not_gm_capable ? 0u : FL_PRESENT),
        check_prefix(not_gm_capable ? "p1 255 " : "") {}

  //! Runs every phase in file order and prints the one tally line the sweep
  //! parses. Returns the process exit status: 0 pass, 1 fail.
  int run_suite() {
    if (self_present == 0)
      run_the_self_publication_phases();
    else
      run_every_phase();
    printf("%d checks: %d PASS, %d FAIL\n", checks, checks - fails, fails);
    return fails ? 1 : 0;
  }

 private:

  //! The fourth pass: the phases a self publication passes through, and no
  //! others. The rest of the suite scripts a grandmaster-capable plane.
  void run_the_self_publication_phases() {
    bring_the_engine_out_of_reset();
    check_the_boot_pdelay_request();
    publish_thisclock_before_any_peer();
    txts_idx(our_req_idx, T1);   // the boot request's stamp, as phase 2
    raise_ascapable_on_the_second_exchange();
    become_master_on_announce_receipt_timeout();
    drop_a_peer_whose_pdelay_stops();
    age_only_while_a_grandmaster_is_present();
    clear_sync_ok_when_sync_stops_without_a_grandmaster_present();
    hold_every_committed_path_coherent();
    keep_sync_ok_in_every_master_cycle();
    end_every_peer_path_with_thisclock();
    announce_the_image_clock_accuracy();
  }

  //! The shipping passes: every phase named in the file header, in order.
  void run_every_phase() {
    bring_the_engine_out_of_reset();
    check_the_boot_pdelay_request();
    publish_thisclock_before_any_peer();
    ignore_a_self_sourced_pdelay_request();
    answer_peer_requests_across_our_pending_stamp();
    separate_claims_differing_only_in_the_sequence_high_byte();
    separate_equal_sequence_request_and_response_claims();
    ignore_a_follow_up_for_the_boot_request();
    compute_the_first_exchange_delay();
    ignore_a_self_sourced_pdelay_response();
    answer_a_peer_initiated_exchange();
    answer_a_requester_whose_identity_nearly_matches_ours();
    refuse_a_foreign_domain_pdelay_request();
    refuse_a_truncated_pdelay_request();
    refuse_an_unlisted_message_type();
    raise_ascapable_on_the_second_exchange();
    become_master_on_announce_receipt_timeout();
    check_our_announce();
    check_our_sync_and_follow_up();
    pair_a_follow_up_only_with_the_outstanding_resp();
    pair_a_pdelay_exchange_whose_flag_bits_are_ignored();
    stay_master_against_a_worse_announce();
    refuse_a_better_announce_in_a_foreign_domain();
    refuse_unqualified_announces_and_admit_the_controls();
    append_thisclock_to_each_received_path();
    defer_whatever_the_path_count();
    keep_the_previous_path_without_a_tlv();
    adopt_after_an_announce_cut_at_its_priority_word();
    hold_the_owner_s_context_past_a_chaser();
    adopt_a_better_announce_and_hold_its_path();
    clamp_a_deep_path_and_take_a_parent_refresh();
    walk_past_an_unknown_tlv_to_a_later_path_trace();
    refuse_a_malformed_announce_suffix();
    copy_a_path_trace_whose_head_is_not_the_announced_gm();
    hold_the_frozen_announce_context_under_overload();
    stop_sync_transmission_after_adoption();
    steer_on_the_first_peer_sync();
    pair_nothing_with_a_late_follow_up();
    never_steer_from_a_foreign_domain_sync_pair();
    never_steer_from_a_follow_up_without_its_tlv();
    pair_a_padded_sync();
    pair_a_sync_whose_flag_bits_are_ignored();
    age_the_grandmaster_at_the_sync_receipt_timeout();
    stay_locked_across_a_receipt_timeout();
    step_over_twenty_microseconds_at_link_up();
    step_over_a_hundred_microseconds_once_locked();
    slew_on_a_five_microsecond_offset();
    converge_the_closed_loop_on_a_fast_master();
    slew_a_locked_master_jump_inside_the_envelope();
    pair_nothing_with_a_wrong_sequence_follow_up();
    pair_nothing_with_a_follow_up_from_the_wrong_source();
    break_btca_ties_on_steps_then_source();
    read_a_complete_frozen_epoch_in_a_delayed_dispatch();
    stay_locked_across_a_grandmaster_change();
    stay_locked_across_a_failover_after_a_receipt_timeout();
    take_mastership_when_the_parent_degrades();
    keep_the_two_step_sync_body_zero();
    stop_consuming_sync_when_ascapable_falls();
    reset_the_best_record_on_become();
    outrank_the_identity_with_the_priority_vector();
    process_a_better_delayed_announce_from_its_epoch();
    accept_a_negative_delay_inside_the_milan_floor();
    drop_ascapable_over_the_threshold();
    recover_ascapable_in_two_good_exchanges();
    clear_ascapable_at_the_fifth_lost_response();
    hold_the_ratio_across_a_stale_window();
    refuse_to_complete_an_exchange_twice();
    cease_on_multiple_responders_and_re_earn();
    cease_on_a_late_second_identity();
    resume_after_a_warm_reset_during_a_cease();
    link_up_again_after_a_warm_reset();
    refuse_a_chasing_follow_up_the_resp_arrival();
    refuse_a_runt_chaser_the_predecessor_stamp();
    recover_the_request_cadence_across_reset();
    recover_the_response_claim_across_reset();
    recover_the_sync_cadence_across_reset();
    hold_two_response_claims_under_backpressure();
    deliver_two_results_at_every_separation();
    retire_only_the_lost_result_s_own_claim();
    hold_a_complete_pair_until_its_own_t1();
    postpone_only_the_initiating_beats_without_credit();
    stall_every_byte_position_of_one_frame();
    hold_the_media_dependent_transmit_flags();
    exercise_the_slew_level_contract();
    keep_every_addend_inside_the_consumer_envelope();
    return_to_thisclock_around_a_winning_peer();
    drop_a_peer_whose_pdelay_stops();
    age_a_grandmaster_whose_sync_fails();
    age_the_port_whatever_role_the_timeout_finds();
    defer_a_whole_interval_to_the_issue_shapes();
    run_the_port_enable_phases();
    run_the_followup_tlv_phases();
    run_the_mastership_wire_phases();
    run_the_rate_phases();
    run_the_negative_delay_phases();
    run_the_neighbor_step_phases();
    check_the_whole_run();
  }

  //! What every phase before has watched, judged once at the end
  void check_the_whole_run() {
    hold_every_committed_path_coherent();
    keep_sync_ok_in_every_master_cycle();
    end_every_peer_path_with_thisclock();
  }

  //! #126, phases 65 to 69: the neighbor's clock steps or runs wrong
  void run_the_neighbor_step_phases() {
    hold_ascapable_across_a_neighbor_step();
    take_every_rate_of_two_sound_clocks();
    clear_ascapable_on_a_rate_no_sound_clock_has();
    use_the_kept_delay();
    use_the_kept_ratio();
    withhold_the_answer_a_step_falls_into();
    withhold_the_answers_of_waiting_requests();
    GptpEngineHarness between(false);
    between.meet_a_neighbor_that_steps(false);
    GptpEngineHarness inside(false);
    inside.meet_a_neighbor_that_steps(true);
    GptpEngineHarness far(false);
    far.meet_a_neighbor_with_far_stamps();
    GptpEngineHarness own(false);
    own.keep_the_delay_across_our_own_settime();
    checks += between.checks + inside.checks + far.checks + own.checks;
    fails += between.fails + inside.fails + far.fails + own.fails;
  }

  //! #94, phases 44 to 51: portEnabled, in file order
  void run_the_port_enable_phases() {
    end_the_cease_on_a_port_toggle();
    drop_ascapable_at_a_link_loss();
    drop_a_frame_built_across_the_fall();
    keep_the_countdown_exit();
    complete_no_exchange_across_the_fall();
    withdraw_a_frame_stalled_at_its_first_byte();
    finish_a_frame_started_before_the_fall();
    end_a_retained_cease_at_the_first_rise();
  }

  //! flags bit 0 in a self publication: gmPresent when thisClock is
  //! grandmaster-capable (802.1AS-2020 10.3.13.2.4 g)
  const uint32_t self_present;
  //! names the pass on every failed check, so a control can name the pass
  const char *const check_prefix;
  int checks = 0;
  int fails = 0;
  void expect(const char *what, uint64_t got, uint64_t exp) {
    checks++;
    if (got != exp) {
      fails++;
      printf("FAIL %s%-28s got %016llx exp %016llx\n", check_prefix, what,
             static_cast<unsigned long long>(got),
             static_cast<unsigned long long>(exp));
    }
  }

  struct Frame {
    std::vector<uint8_t> b;
    void u8(uint8_t v) { b.push_back(v); }
    void u16(uint16_t v) { u8(v >> 8); u8(v & 0xFF); }
    void u32(uint32_t v) { u16(v >> 16); u16(v & 0xFFFF); }
    void u48(uint64_t v) { u16((v >> 32) & 0xFFFF); u32(v & 0xFFFFFFFF); }
    void u64(uint64_t v) { u32(v >> 32); u32(v & 0xFFFFFFFF); }
    void ts(uint64_t ns) { u48(ns / 1000000000ull); u32(ns % 1000000000ull); }
  };

  Frame ptp(uint8_t mtype, uint16_t seq, uint64_t corr,
            uint16_t flags, uint16_t body_len,
            uint64_t src = PEER_CID) {
    Frame f;
    f.u48(0x0180C200000Eull);
    f.u48(0x0080E1112233ull);
    f.u16(0x88F7);
    f.u8(0x10 | mtype); f.u8(0x02);
    f.u16(34 + body_len);
    f.u8(0); f.u8(0);
    f.u16(flags);
    f.u64(corr);
    f.u32(0);
    f.u64(src); f.u16(1);
    f.u16(seq);
    // logMessageInterval: an Announce's is its currentLogAnnounceInterval
    // (802.1AS-2011 10.5.2.2.11), 0 for the 1 s these peers announce at,
    // and the engine times its receipt watch from it (10.3.9.1, #100).
    // No other message's value is read
    f.u8(0x05); f.u8(mtype == 0xB ? ANN_LOG_INTERVAL : 0x7F);
    return f;
  }

  //! the logMessageInterval octet of a built frame (header octet 33)
  static constexpr size_t LOG_INTERVAL_AT = 14 + 33;
  static constexpr uint8_t ANN_LOG_INTERVAL = 0;

  // a Follow_Up: header, preciseOriginTimestamp and the information TLV
  // (802.1AS-2011 Table 11-9: 76 octets; 11.4.4.3 / Table 11-10: tlvType
  // 0x3, lengthField 28, organizationId 00-80-C2, organizationSubType 1,
  // then cumulativeScaledRateOffset, gmTimeBaseIndicator, lastGmPhaseChange
  // and scaledLastGmFreqChange). Until #11 every Follow_Up this suite sent
  // stopped after the timestamp: the shape the parser wrongly accepted was
  // the shape the bench called valid
  //! `flags` is 11.4.2.3's transmitted value by default. A probe passes
  //! another only to prove the receiver ignores those bits (11.4.1).
  Frame follow_up(uint16_t seq, uint64_t corr, uint64_t origin,
                  uint64_t src = PEER_CID, uint16_t flags = 0x0000) {
    Frame g = ptp(0x8, seq, corr, flags, 42, src);
    g.ts(origin);
    g.u16(0x0003); g.u16(28);
    g.u8(0x00); g.u8(0x80); g.u8(0xC2);
    g.u8(0x00); g.u8(0x00); g.u8(0x01);
    g.u32(0);                                    // cumulativeScaledRateOffset
    g.u16(0);                                    // gmTimeBaseIndicator
    for (int i = 0; i < 12; i++) g.u8(0);        // lastGmPhaseChange
    g.u32(0);                                    // scaledLastGmFreqChange
    return g;
  }


  //! Owns the Verilated model for this harness's lifetime;
  //! `final()` runs on every path out (Core Guidelines R.11).
  const milan::tb::Model<VKL_gptp_engine> model;
  VKL_gptp_engine *dut = model.get();   // the file's own observing pointer
  //! the sequenceId a boundary stamper reads out of the frame it stamps
  //! (PTP header offset 30, frame offset 44)
  uint16_t seq_of(const std::vector<uint8_t> &f) {
    return f.size() > 45 ? static_cast<uint16_t>((f[44] << 8) | f[45]) : 0;
  }
  //! the messageType nibble the parent boundary stamper returns beside it
  uint8_t type_of(const std::vector<uint8_t> &f) {
    return f.size() > 14 ? static_cast<uint8_t>(f[14] & 0xF) : 0;
  }

  uint64_t cyc = 0;
  uint64_t commits_seen = 0;
  //! pub_path_o carries pathTrace's first eight entries from entry 0,
  //! flattened into 8x2 little-endian 32-bit words (see pub_path_entry
  //! below). The head is entry 0; the tail is the seven entries after it.
  static constexpr unsigned PATH_TAIL_SLOTS = 7;
  struct PubSnap {
    uint64_t gm;
    uint64_t parent;
    uint8_t count;
    uint64_t head;
    uint64_t tail[PATH_TAIL_SLOTS];
    uint64_t cyc;    //!< the harness cycle that sampled this commit
    uint32_t flags;
    uint32_t pdelay; //!< #120: pub_pdelay_ns_o at the commit
  };
  std::vector<PubSnap> commit_snaps;
  static constexpr size_t MAX_COMMIT_SNAPS = 1000000;
  //! #82: from cold release to the first timer beat every cycle's outputs
  //! are graded, not only its commits: the cycles seen, and those whose
  //! grandmaster is not thisClock, whose path is not {thisClock} or whose
  //! gmPresent is not the self publication's
  bool boot_watch = false;
  uint64_t boot_cycles = 0;
  uint64_t boot_bad_gm = 0;
  uint64_t boot_bad_path = 0;
  uint64_t boot_bad_present = 0;
  //! #84: every cycle of the run is graded: those whose published flags
  //! carry the master bit, and those of them without sync-ok
  uint64_t master_cycles = 0;
  uint64_t master_unsynced_cycles = 0;

  // ---- TX backpressure ------------------------------------------------------
  //! every Pdelay_Req transmitted so far: a beat judges the request before
  //! it, so the #90 phases count losses in these
  uint64_t pd_reqs_sent = 0;
  std::vector<std::vector<uint8_t>> txf;
  std::vector<uint64_t> txns;               // egress ts fed per frame
  //! the cycle each frame's first byte left, per frame (#94)
  std::vector<uint64_t> txsof;
  //! the cycle of every accepted first byte, a frame that never ended
  //! included (#94)
  std::vector<uint64_t> txstarts;
  uint64_t cur_sof = 0;
  std::vector<uint8_t> cur;
  bool in_tx = false;
  bool auto_txts = false;
  int auto_pend = -1;

  // ---- the egress result face: valid/ready, the whole tuple held ------------
  //! The engine takes a result only on a beat where valid and ready are both
  //! high, so this harness models a PRODUCER: it offers one complete tuple
  //! and holds every field of it stable until that beat happens. A one-cycle
  //! pulse would be a silently lost transfer, and replacing an unaccepted
  //! offer is exactly the defect under repair, so offer_result refuses to do
  //! either rather than hide them.
  bool ts_offer = false;
  uint64_t ts_offer_ns = 0;
  uint16_t ts_offer_seq = 0;
  uint8_t ts_offer_type = 0;
  bool ts_offer_ok = true;
  uint8_t ts_offer_gen = 1;
  uint64_t ts_beats = 0;          //!< accepted beats seen by the harness
  uint64_t ts_offer_waits = 0;    //!< cycles an offer waited for ready
  //! the value the last accepted beat carried, kept so a test can prove the
  //! engine did not resample a later offer into an earlier result
  uint64_t ts_last_taken_ns = 0;

  void drive_result_face() {
    dut->txts_valid_i = ts_offer ? 1 : 0;
    dut->txts_ns_i    = ts_offer_ns;
    dut->txts_seq_i   = ts_offer_seq;
    dut->txts_type_i  = ts_offer_type;
    dut->txts_ok_i    = ts_offer_ok ? 1 : 0;
    dut->txts_gen_i   = ts_offer_gen;
  }

  //! Frames whose result this phase delivers by hand, named by the tag the
  //! parent stamper would report. The automatic producer skips exactly
  //! these, so withholding one frame's result never silences the stamps of
  //! unrelated frames: that would leave a claim standing for the wrong
  //! reason and make a later assertion pass or fail by accident.
  std::vector<std::pair<uint8_t, uint16_t>> withheld;

  void withhold(uint8_t type, uint16_t seq) {
    withheld.emplace_back(type, seq);
  }

  void release_withheld() { withheld.clear(); }

  void release_withheld(uint8_t type, uint16_t seq) {
    for (size_t i = 0; i < withheld.size(); i++)
      if (withheld[i].first == type && withheld[i].second == seq) {
        withheld.erase(withheld.begin() + static_cast<long>(i));
        return;
      }
  }

  bool is_withheld(size_t idx) {
    for (const std::pair<uint8_t, uint16_t> &w : withheld)
      if (w.first == type_of(txf[idx]) && w.second == seq_of(txf[idx]))
        return true;
    return false;
  }

  void offer_result(uint64_t ns, uint16_t seq, uint8_t type,
                    bool ok = true, uint8_t gen = 1) {
    if (ts_offer)
      expect("producer never replaces an unaccepted result", 1, 0);
    ts_offer = true;
    ts_offer_ns = ns;
    ts_offer_seq = seq;
    ts_offer_type = type;
    ts_offer_ok = ok;
    ts_offer_gen = gen;
  }

  // ---- the PHC: a live timestamp_counter model the servo can steer ----------
  // Q24 accumulator, 500 ns nominal per tick (2 MHz); adjfine addend and
  // adjtime steps applied exactly as the parent counter would
  unsigned __int128 phc_acc = 0;
  int32_t phc_adj = 0;
  std::vector<uint64_t> steps_seen;         // every adjtime write
  std::vector<uint32_t> adj_seen;           // every adjfine write
  //! the cycle of each of those write-enable samples: a pulse held for two
  //! cycles is two entries, and a step's order against its addend is here
  std::vector<uint64_t> step_cyc;
  std::vector<uint64_t> adj_cyc;
  //! every addend pulse of the whole run graded against the consumer's
  //! envelope (#68): the count outside it, and the count exactly on it
  uint64_t adj_out_of_envelope = 0;
  uint64_t adj_on_the_rail = 0;
  struct SlewEdge { uint64_t cycle; bool active; };
  std::vector<SlewEdge> slew_edges;
  bool slew_previous = false;
  uint64_t slew_async_changes = 0;
  uint64_t slew_early_clears = 0;
  std::vector<bool> slew_at_step;

  //! a settime or an adjtime by another master than this engine
  static constexpr int64_t FOREIGN_STEP_NS = 10000000;
  int64_t foreign_step_ns = FOREIGN_STEP_NS;
  bool foreign_step = false;

  uint64_t phc() { return static_cast<uint64_t>(phc_acc >> 24); }

  //! #100: the cycle of the first edge with rst_n high after it was low
  uint64_t rst_release_cyc = 0;
  bool rst_was_high = false;

  //! #100: the engine's millisecond prescaler restarts on the first edge
  //! with rst_n high, so its ticks fall 1999 + 2000 k cycles after it
  void note_reset_release() {
    if (dut->rst_n && !rst_was_high) rst_release_cyc = cyc;
    rst_was_high = dut->rst_n;
  }
  //! #100: Milan v1.2 4.2.6.2.6's 15 ms turnaround and a round trip at
  //! Milan 4.2.6.1.1's 800 ns neighborPropDelayThresh, read on a clock up
  //! to 300 ppm off TAI (802.1AS-2011 B.1.1's 100 ppm and the 200 ppm
  //! trim) and rounded up, plus B.1.2's 40 ns granule for each of t1 and t4
  static constexpr uint64_t P100_LATE_NS =
      ((15000000ull + 2ull * 800ull) * 1000300ull + 999999ull) / 1000000ull +
      2ull * 40ull;
  static_assert(P100_LATE_NS == 15006181ull, "the #100 late bound");

  //! The published face at this commit, as a consumer sampling only
  //! commits sees it
  void record_commit() {
    PubSnap s{};
    s.gm = dut->pub_gm_id_o;
    s.parent = dut->pub_parent_id_o;
    s.count = dut->pub_path_count_o;
    s.cyc = cyc;
    s.flags = dut->pub_flags_o;
    s.pdelay = dut->pub_pdelay_ns_o;
    s.head = pub_path_head();
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++)
      s.tail[k] = pub_path_tail(k);
    commit_snaps.push_back(s);
  }

  void tick() {
    note_reset_release();
    if (auto_pend >= 0 && !ts_offer) {
      if (is_withheld(static_cast<size_t>(auto_pend))) {
        auto_pend = -1;                            // this phase delivers it
      } else {
        uint64_t ns = phc() + 200;                 // MAC pipeline latency
        offer_result(ns, seq_of(txf[auto_pend]), type_of(txf[auto_pend]));
        txns[auto_pend] = ns;
        auto_pend = -1;
      }
    }
    drive_result_face();
    //! the PHC takes the engine's step at the end of its strobe's clock, and
    //! a step of another master where a phase asks for one (milan-fpga #1337)
    dut->phc_step_eff_i = dut->phc_step_we_o || foreign_step;
    if (foreign_step)
      phc_acc += static_cast<unsigned __int128>(
          static_cast<__int128>(foreign_step_ns) * (1 << 24));
    foreign_step = false;
    dut->clk_i = 0; dut->eval();
    if (bool(dut->phc_slew_active_o) != slew_previous) slew_async_changes++;
    //! the accepted beat is sampled where the engine samples it
    const bool ts_beat = ts_offer && dut->txts_ready_o;
    const bool tx_fire = dut->tx_valid_o && dut->tx_ready_i;
    const uint8_t tx_data = dut->tx_data_o;
    const bool tx_sof = dut->tx_sof_o;
    const bool tx_eof = dut->tx_eof_o;
    dut->clk_i = 1; dut->eval();
    const bool slew = dut->phc_slew_active_o;
    if (slew != slew_previous) {
      slew_edges.push_back({cyc, slew});
      if (!slew && dut->rst_n && !dut->phc_addend_we_o) slew_early_clears++;
      slew_previous = slew;
    }
    if (boot_watch) {
      boot_cycles++;
      if (dut->pub_gm_id_o != OUR_CID) boot_bad_gm++;
      bool self_path = dut->pub_path_count_o == 1 &&
                       pub_path_head() == OUR_CID;
      for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++)
        self_path &= pub_path_tail(k) == 0;
      if (!self_path) boot_bad_path++;
      if ((dut->pub_flags_o & FL_PRESENT) != self_present) boot_bad_present++;
    }
    if (dut->pub_flags_o & FL_AMGM) {
      master_cycles++;
      if (!(dut->pub_flags_o & FL_SYNCOK)) master_unsynced_cycles++;
    }
    if (dut->pub_commit_o) commits_seen++;
    //! The record is bounded: a defect that commits on every cycle must
    //! fail its checks, not exhaust the host. A clean run commits hundreds.
    if (dut->pub_commit_o && commit_snaps.size() < MAX_COMMIT_SNAPS)
      record_commit();
    if (dut->phc_addend_we_o) {
      phc_adj = static_cast<int32_t>(dut->phc_addend_o);
      adj_seen.push_back(dut->phc_addend_o);
      adj_cyc.push_back(cyc);
      const int64_t a = phc_adj;
      if (a > SV_AMAX || a < -SV_AMAX) adj_out_of_envelope++;
      if (a == SV_AMAX || a == -SV_AMAX) adj_on_the_rail++;
    }
    if (dut->phc_step_we_o) {
      slew_at_step.push_back(dut->phc_slew_active_o);
      steps_seen.push_back(dut->phc_step_o);
      step_cyc.push_back(cyc);
      phc_acc += static_cast<unsigned __int128>(
          static_cast<__int128>(static_cast<int64_t>(dut->phc_step_o)) << 24);
    }
    phc_acc += static_cast<unsigned __int128>(
        static_cast<uint64_t>((500ll << 24) + phc_adj));
    if (tx_fire) {
      if (tx_sof) {
        cur.clear();
        in_tx = true;
        cur_sof = cyc;
        txstarts.push_back(cyc);
      }
      if (in_tx) cur.push_back(tx_data);
      if (tx_eof && in_tx) {
        if (type_of(cur) == 0x2) pd_reqs_sent++;
        txf.push_back(cur);
        txns.push_back(0);
        txsof.push_back(cur_sof);
        if (auto_txts) auto_pend = static_cast<int>(txf.size()) - 1;
        in_tx = false;
      }
    }
    if (ts_beat) {
      ts_offer = false;
      ts_beats++;
      ts_last_taken_ns = ts_offer_ns;
    } else if (ts_offer) {
      ts_offer_waits++;
    }
    cyc++;
  }

  void run(uint64_t n) { while (n--) tick(); }

  //! Settle whatever result the automatic producer still owes, BOUNDED in
  //! DUT cycles. A result face that stops accepting must fail this suite,
  //! not hang it: an unbounded drain would turn a wedged result path into
  //! a stalled process, and a stalled process is not a verdict.
  void drain_automatic_results() {
    for (int k = 0; k < 200000 && (auto_pend >= 0 || ts_offer); k++) tick();
    if (auto_pend >= 0 || ts_offer)
      expect("the result face keeps accepting", 0, 1);
  }

  //! `stale`: the PHC stepped while the frame waited in the parent, which
  //! tells it with the frame's time (milan-fpga #1337). It is a statement
  //! about the first octet only: after it, the input says the opposite.
  void send_frame(const std::vector<uint8_t> &bytes, uint64_t rx_ts,
                  bool stale = false) {
    dut->rx_ts_i = rx_ts;
    dut->rx_ts_stale_i = stale;
    for (size_t i = 0; i < bytes.size(); i++) {
      if (i == 1) dut->rx_ts_stale_i = !stale;
      dut->rx_valid_i = 1;
      dut->rx_data_i = bytes[i];
      dut->rx_sof_i = (i == 0);
      dut->rx_eof_i = (i + 1 == bytes.size());
      dut->rx_err_i = 0;
      tick();
    }
    dut->rx_valid_i = 0; dut->rx_sof_i = 0; dut->rx_eof_i = 0;
  }

  //! Offer one CHOSEN transmitted frame's result, reporting its own header
  //! identity the way the parent boundary stamper does, and run until the
  //! engine takes it. Bounded: a face that never accepts must fail the
  //! suite rather than hang it.
  void deliver_result(size_t idx, uint64_t ns, bool ok = true,
                      uint8_t gen = 1) {
    if (idx < txf.size()) release_withheld(type_of(txf[idx]), seq_of(txf[idx]));
    offer_result(ns, idx < txf.size() ? seq_of(txf[idx]) : 0,
                 idx < txf.size() ? type_of(txf[idx]) : 0, ok, gen);
    for (int n = 0; n < 200000 && ts_offer; n++) tick();
    if (ts_offer) expect("offered result was accepted", 0, 1);
  }

  void txts_idx(size_t idx, uint64_t ns) { deliver_result(idx, ns); }

  //! stamp the frame last sent, the common case
  void txts(uint64_t ns) {
    txts_idx(txf.empty() ? 0 : txf.size() - 1, ns);
  }

  // ---- pdelay model: the spec formula in the ROM's exact integer forms ------
  // nrr = ((t3-t3')<<30)/(t4-t4') when the window fits 32 bits;
  // D = (((nrr*(t4-t1))>>30) - (t3-t2)) >>arith 1, uncorrected before the
  // first ratio. Mirrors 802.1AS-2011 11.2.15.3 / Milan 4.2.6, not the DUT.
  struct PdelayModelState {
    uint64_t nr3 = 0;
    uint64_t nr4 = 0;
    uint64_t nrr = 0;
    int64_t d = 0;
    int count = 0;
    bool stale_skip = false;       // last window rejected as > 2^32 ns
    bool refused = false;          // last ratio further from 1 than NRR_BAND
    int answers = 0;               // pairs answered, refused ones included
    int refusals = 0;
  };
  //! the ratio 1 in Q2.30, and the band around it, 488 ppm: a ratio outside
  //! is a step of the neighbor's clock
  static constexpr uint64_t NRR_ONE = uint64_t{1} << 30;
  static constexpr uint64_t NRR_BAND = uint64_t{1} << 19;
  PdelayModelState pdm;

  void model_exchange(uint64_t t1, uint64_t t2, uint64_t t3,
                      uint64_t t4) {
    pdm.stale_skip = false;
    pdm.refused = false;
    if (pdm.nr3 != 0) {
      uint64_t num = t3 - pdm.nr3;
      uint64_t den = t4 - pdm.nr4;
      if ((den >> 32) == 0) {
        const uint64_t ratio =
            den != 0 ? (num << 30) / den : ~uint64_t{0};
        pdm.refused = ratio + NRR_BAND < NRR_ONE ||
                      ratio >= NRR_ONE + NRR_BAND;
        if (!pdm.refused) pdm.nrr = ratio;
      } else {
        pdm.stale_skip = true;
      }
    }
    pdm.nr3 = t3; pdm.nr4 = t4;
    pdm.answers++;
    pdm.refusals += pdm.refused;
    if (pdm.refused) return;       // a lost response: no delay, no verdict
    uint64_t turn = t4 - t1;
    uint64_t corr = turn;
    if (pdm.nrr != 0) {
      int64_t prod =
          static_cast<int64_t>(static_cast<int32_t>(pdm.nrr & 0xFFFFFFFFull)) *
          static_cast<int64_t>(static_cast<int32_t>(turn & 0xFFFFFFFFull));
      corr = static_cast<uint64_t>(prod) >> 30;
    }
    pdm.d = static_cast<int64_t>(corr - (t3 - t2)) >> 1;
    pdm.count++;
  }

  // ---- servo mirror: the #68 step-vs-slew policy in exact integer form -----
  // The policy as docs/INTEGRATION.md records it, not as the ROM encodes it:
  // a LINK-UP pair (the first after asCapable rises, which every reset
  // forces, and after nothing else) steps when |offset| exceeds 20 us; a
  // LOCKED pair, including the first after a grandmaster identity change,
  // a Sync receipt timeout or a return from mastership, steps above
  // 100 us; every other pair slews through the PI. The whole written trim
  // is clamped to the consumer's envelope. The caller says whether the
  // pair is a link-up, from the phase it scripted, never from the DUT.
  // Gains match gen_gptp_ucode.py at --clk-hz 2000000
  static constexpr int64_t SV_STEP_LINKUP_NS = 20000;
  static constexpr int64_t SV_STEP_LOCKED_NS = 100000;
  static constexpr int64_t SV_GAIN_M = 4295;
  static constexpr int64_t SV_GAIN_S = 6;
  //! THE CONSUMER'S ENVELOPE, derived here as the parent derives it: its
  //! KL_gptp_txret.sv refuses every egress timestamp taken while |addend|
  //! exceeds PHC_ADJ_MAX_C = (RECON_REL_PPM_P * 2^24 * 1000 + clk / 2) /
  //! clk, with RECON_REL_PPM_P = 200 and clk the clock the generator is
  //! given (this suite's 2 MHz). Written out, not copied from either side
  static constexpr int64_t SV_CLK_HZ = 2000000;
  static constexpr int64_t SV_ENV_PPM = 200;
  static constexpr int64_t SV_AMAX =
      (SV_ENV_PPM * (int64_t{1} << 24) * 1000 + SV_CLK_HZ / 2) / SV_CLK_HZ;
  //! the integrator clamp: the same +-200 ppm
  static constexpr int64_t SV_ILIM = SV_AMAX;
  struct ServoModelState {
    int64_t intg = 0;
    bool stepped = false;                          // last sample stepped
    uint64_t step_val = 0;
    int64_t addend = 0;
  };
  ServoModelState svm;

  static int64_t clamp_to(int64_t v, int64_t lim) {
    return v > lim ? lim : (v < -lim ? -lim : v);
  }

  //! the PI output, before the envelope clamp
  static int64_t pi_out(int64_t t, int64_t intg) {
    return (t - (t >> 2)) + intg;
  }

  void servo_mirror(int64_t off, bool linkup) {
    const int64_t thr = linkup ? SV_STEP_LINKUP_NS : SV_STEP_LOCKED_NS;
    if (off > thr || off < -thr) {
      svm.stepped = true;
      svm.step_val = static_cast<uint64_t>(-off);
      // the surviving rate estimate, alone
      svm.addend = -clamp_to(svm.intg, SV_AMAX);
      return;
    }
    svm.stepped = false;
    const int64_t t = (off * SV_GAIN_M) >> SV_GAIN_S;
    svm.intg = clamp_to(svm.intg + (t >> 2), SV_ILIM);
    svm.addend = -clamp_to(pi_out(t, svm.intg), SV_AMAX);
  }

  //! the data of the last addend pulse, or a value no 32-bit addend can
  //! carry when there was none: a missing pulse then fails its check
  //! instead of reading past an empty record
  uint64_t last_adj() const {
    return adj_seen.empty() ? ~0ull : adj_seen.back();
  }

  //! whether the PHC face shows exactly the pulses the mirror names for
  //! the pair just consumed: one step pulse carrying -offset and then one
  //! addend pulse, or the addend pulse alone
  bool steered_as_mirror(size_t s0, size_t a0) {
    const bool addend = adj_seen.size() == a0 + 1 &&
                        adj_seen.back() == adj_bits(svm.addend);
    if (!svm.stepped) return addend && steps_seen.size() == s0;
    return addend && steps_seen.size() == s0 + 1 &&
           steps_seen.back() == svm.step_val && step_cyc.back() < adj_cyc.back();
  }

  //! the addend a 32-bit PHC write carries for a mirror value
  static uint32_t adj_bits(int64_t addend) {
    return static_cast<uint32_t>(static_cast<int32_t>(addend));
  }

  // ---- auto peer: answers every Pdelay_Req the DUT transmits ----------------
  // peer clock runs at +2^-13 (~122 ppm) against ours; turnaround fields are
  // constants of the mode, the ingress stamp is t1 + wire turnaround.
  //! PD_NOFU answers with a Pdelay_Resp and no Follow_Up, PD_DUP with two
  //! identical Pdelay_Resp and one Follow_Up, PD_DUP3 with three (#90, #91).
  //! None of the three completes an exchange (802.1AS-2011 Figure 11-8: a
  //! second response is RESET), so none of them feeds the pdelay model
  //! PD_EDGE answers at the #100 late bound, PD_LATE 1 ns past it.
  //! #109: PD_SET answers so that the computed delay is exactly pd_target;
  //! PD_WIRE sends pd_t2_wire as raw timestamp fields
  enum PdMode { PD_OFF, PD_NORMAL, PD_NEG, PD_FAR, PD_SKIP, PD_SELF, PD_DUAL,
                PD_DUP, PD_DUAL_LATE, PD_NOFU, PD_DUP3, PD_EDGE, PD_LATE,
                PD_SET, PD_WIRE };
  int64_t pd_target = 0;
  //! a PTP Timestamp as sent: 48-bit seconds, 32-bit nanoseconds
  struct WireTs { uint64_t sec; uint32_t ns; };
  WireTs pd_t2_wire{0, 0};
  //! the nanosecond count a receiver folds from `w` as the ROM does
  //! (e_full_ts): the low 32 bits of the seconds field taken signed (MULS is
  //! signed 32 x 32) times 1e9, plus the nanoseconds field, which nothing
  //! range-checks. The spec formula holds on these folded values
  static uint64_t wire_ns(WireTs w) {
    const int64_t s = static_cast<int32_t>(static_cast<uint32_t>(w.sec));
    return static_cast<uint64_t>(s * 1000000000ll) + w.ns;
  }

  //! #109: the residence time t3 - t2 for which the spec formula computes
  //! exactly `d` from these stamps. It moves t2: a t3 moved that far would be
  //! a step of the neighbor's clock (#126)
  uint64_t resid_for(uint64_t t1, uint64_t t3, uint64_t t4, int64_t d) {
    uint64_t resid = 20000;
    for (int k = 0; k < 8; k++) {
      const PdelayModelState save = pdm;
      model_exchange(t1, t3 - resid, t3, t4);
      const int64_t got = pdm.d;
      pdm = save;
      if (got == d) break;
      resid += static_cast<uint64_t>(2 * (got - d));
    }
    return resid;
  }
  PdMode pd_mode = PD_SKIP;         // SKIP: consume silently
  size_t pd_seen = 0;
  int pd_self_sent = 0;             // PD_SELF pairs actually sent

  //! #126: what the neighbor's clock has been stepped by, and its rate
  //! beside the ordinary +122 ppm
  int64_t peer_step = 0;
  int64_t peer_extra_ppm = 0;
  //! #126: a step the neighbor makes between its next t2 and t3
  int64_t peer_step_inside = 0;
  //! t4 - t1 of an ordinary answer
  uint64_t pd_turn = 21200;

  uint64_t peer_ns(uint64_t ours) {
    return 5000000ull + ours + (ours >> 13) + peer_step +
           static_cast<int64_t>(ours) * peer_extra_ppm / 1000000;
  }

  //! Change the neighbor's rate at this moment, without a step
  void set_peer_rate(int64_t ppm) {
    const uint64_t now = phc();
    const uint64_t before = peer_ns(now);
    peer_extra_ppm = ppm;
    peer_step += static_cast<int64_t>(before - peer_ns(now));
  }

  void service_pdelay() {
    while (pd_seen < txf.size()) {
      size_t i = pd_seen;
      if ((txf[i].size() <= 14) || ((txf[i][14] & 0xF) != 0x2)) {
        pd_seen++;
        continue;
      }
      if (txns[i] == 0) return;            // egress ts not fed yet
      pd_seen++;
      if (pd_mode == PD_OFF) continue;     // lost response
      if (pd_mode == PD_SKIP) continue;    // pre-enable housekeeping
      uint16_t seq = static_cast<uint16_t>((txf[i][44] << 8) | txf[i][45]);
      uint64_t t1 = txns[i];
      uint64_t t2 = peer_ns(t1 + 300);
      if (pd_mode == PD_SELF) {
        // our own request reflected back at us: the pair answers the
        // outstanding sequenceId with our requestingPortIdentity, so every
        // other gate admits it and only the sourcePortIdentity compare can
        // refuse it. Its residency is 19,800, a delay near 700 rather than
        // the 600 of a genuine exchange, so an accepted pair MOVES the
        // published delay (still under the 800 ns threshold, which must
        // not be what refuses it). No model_exchange: it never happened
        Frame f = ptp(0x3, seq, 0, 0x0200, 20, OUR_CID);
        f.ts(t2); f.u64(OUR_CID); f.u16(1);
        send_frame(f.b, t1 + 21200);
        run(400);
        Frame g = ptp(0xA, seq, 0, 0x0000, 20, OUR_CID);
        g.ts(t2 + 19800); g.u64(OUR_CID); g.u16(1);
        send_frame(g.b, t1 + 21200 + 1000);
        run(400);
        pd_self_sent++;
        continue;
      }
      uint64_t resid = 20000;              // D = +600 after correction
      if (pd_mode == PD_NEG) resid = 21300;   // D ~ -49: Milan 4.2.6.2.7
      if (pd_mode == PD_FAR) resid = 19200;   // D ~ +1001: over threshold
      uint64_t t3 = t2 + resid;
      uint64_t t4 = t1 + pd_turn;
      if (pd_turn != 21200)                // #126: a slower answer, 600 ns
        t3 = peer_ns(t1 + 300 + pd_turn - 1200);
      if (pd_mode == PD_SET) t2 = t3 - resid_for(t1, t3, t4, pd_target);
      t3 += peer_step_inside;
      peer_step += peer_step_inside;
      peer_step_inside = 0;
      if (pd_mode == PD_EDGE || pd_mode == PD_LATE) {
        // #100: a response P100_LATE_NS after its request, or 1 ns later.
        // At the bound its residence keeps the corrected delay at 600 ns;
        // past it, the residence is that of a 650 ns delay, so a late pair
        // the plane completed would move the published delay
        const uint64_t turn = P100_LATE_NS + (pd_mode == PD_LATE ? 1 : 0);
        const uint64_t trip = pd_mode == PD_LATE ? 1300 : 1200;
        t4 = t1 + turn;
        t3 = t2 + (pdm.nrr != 0 ? (pdm.nrr * turn) >> 30 : turn) - trip;
      }
      const bool wire = pd_mode == PD_WIRE;
      if (wire) t2 = wire_ns(pd_t2_wire);
      Frame f = ptp(0x3, seq, 0, 0x0200, 20);
      if (wire) { f.u48(pd_t2_wire.sec); f.u32(pd_t2_wire.ns); }
      else f.ts(t2);
      f.u64(OUR_CID); f.u16(1);
      send_frame(f.b, t4);
      run(400);
      if (pd_mode == PD_NOFU) continue;   // the Follow_Up never comes
      const int dups = pd_mode == PD_DUP3 ? 2 :
          (pd_mode == PD_DUAL || pd_mode == PD_DUP) ? 1 : 0;
      for (int k = 1; k <= dups; k++) {
        uint64_t src2 = (pd_mode == PD_DUAL) ? NEAR_CID
                                             : PEER_CID;
        // a pairing with a later response would compute 600 + 60 k ns
        Frame d = ptp(0x3, seq, 0, 0x0200, 20, src2);
        d.ts(t2 + 40 * k); d.u64(OUR_CID); d.u16(1);
        send_frame(d.b, t4 + 80 * k);
        run(400);
      }
      Frame g = ptp(0xA, seq, 0, 0x0000, 20);
      g.ts(t3);
      g.u64(OUR_CID); g.u16(1);
      send_frame(g.b, t4 + 1000);
      run(400);
      if (pd_mode == PD_DUAL_LATE) {
        // the second identity answers AFTER the first responder's
        // Follow_Up: the exchange has completed, so this response takes
        // the handler's post-completion path, which must still reach the
        // Milan 4.2.6.2.5 identity bookkeeping
        Frame d = ptp(0x3, seq, 0, 0x0200, 20, NEAR_CID);
        d.ts(t2 + 40); d.u64(OUR_CID); d.u16(1);
        send_frame(d.b, t4 + 2000);
        run(400);
      }
      // a late response completes no exchange (#100)
      if (dups == 0 && pd_mode != PD_LATE) model_exchange(t1, t2, t3, t4);
    }
  }

  void run_svc(uint64_t n) {
    while (n--) { tick(); if ((n & 255) == 0) service_pdelay(); }
  }

  bool wait_flags(uint32_t mask, uint32_t want, uint64_t max_ticks) {
    for (uint64_t n = 0; n < max_ticks; n++) {
      if ((dut->pub_flags_o & mask) == want) return true;
      tick();
      if ((n & 255) == 0) service_pdelay();
    }
    return false;
  }

  bool wait_exchanges(int count, uint64_t max_ticks) {
    for (uint64_t n = 0; n < max_ticks; n++) {
      if (pdm.count >= count) return true;
      tick();
      if ((n & 255) == 0) service_pdelay();
    }
    return false;
  }

  //! Run, the auto-peer answering in its current mode, until `count`
  //! Pdelay_Req frames have gone out in all. Bounded in DUT cycles
  bool wait_requests(uint64_t count, uint64_t max_ticks) {
    for (uint64_t n = 0; n < max_ticks; n++) {
      if (pd_reqs_sent >= count) return true;
      tick();
      if ((n & 255) == 0) service_pdelay();
    }
    return false;
  }

  size_t tx_seen = 0;
  std::vector<uint8_t> wait_tx(int mtype, uint64_t max_cycles,
                               size_t *idx_out = nullptr) {
    for (uint64_t n = 0; n < max_cycles; n++) {
      while (tx_seen < txf.size()) {
        size_t i = tx_seen++;
        if (mtype < 0 || (txf[i].size() > 14 && (txf[i][14] & 0xF) == mtype)) {
          if (idx_out) *idx_out = i;
          return txf[i];
        }
      }
      tick();
      if ((n & 255) == 0) service_pdelay();
    }
    printf("FAIL wait_tx type %d: timeout\n", mtype);
    fails++; checks++;
    return {};
  }

  // a sync+FU pair from `src`; returns the offset the plane should see
  void sync_pair(uint16_t seq, uint64_t local_rx, uint64_t origin,
                 uint64_t src = PEER_CID) {
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, src);
    f.ts(0);
    send_frame(f.b, local_rx);
    run(2000);
    Frame g = follow_up(seq, 0, origin, src);
    send_frame(g.b, local_rx + 500);
    run(6000);
  }

  //! One pair whose offset, as the plane measures it (local minus master,
  //! less the modelled link delay, no correctionField), is exactly `off`,
  //! graded against the #68 policy. `linkup` and `want_step` are what the
  //! calling phase scripted; the mirror must agree with them, and the PHC
  //! face must show exactly the pulses the policy names: one step pulse
  //! carrying -offset, then one addend pulse carrying the bare integrator;
  //! or no step pulse and one addend pulse carrying the clamped PI output.
  //! The published verdict is low before a link-up pair and high before a
  //! locked one, except after a grandmaster identity change, a receipt
  //! timeout or mastership, which clear it and yet keep the servo locked:
  //! `verdict_before` says so there.
  void expect_policy_pair(const char *tag, uint16_t seq, uint64_t local_rx,
                          int64_t off, bool linkup, bool want_step,
                          uint64_t src = PEER_CID, int verdict_before = -1) {
    char n[128];
    const size_t s0 = steps_seen.size();
    const size_t a0 = adj_seen.size();
    const bool high = verdict_before < 0 ? !linkup : verdict_before != 0;
    snprintf(n, sizeof n, "%s: sync-ok %s before the pair", tag,
             high ? "high" : "low");
    expect(n, dut->pub_flags_o & FL_SYNCOK, high ? FL_SYNCOK : 0u);
    sync_pair(seq, local_rx,
              local_rx - static_cast<uint64_t>(pdm.d)
                  - static_cast<uint64_t>(off),
              src);
    servo_mirror(off, linkup);
    snprintf(n, sizeof n, "%s: the harness mirror agrees", tag);
    expect(n, svm.stepped, want_step);
    snprintf(n, sizeof n, "%s: offset published", tag);
    expect(n, static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(off));
    snprintf(n, sizeof n, "%s: step pulses", tag);
    expect(n, steps_seen.size() - s0, want_step ? 1u : 0u);
    snprintf(n, sizeof n, "%s: addend pulses", tag);
    expect(n, adj_seen.size() - a0, 1);
    if (adj_seen.size() > a0) {
      snprintf(n, sizeof n, "%s: addend matches the mirror", tag);
      expect(n, adj_seen.back(), adj_bits(svm.addend));
      const int64_t a = static_cast<int32_t>(adj_seen.back());
      snprintf(n, sizeof n, "%s: addend inside the envelope", tag);
      expect(n, a <= SV_AMAX && a >= -SV_AMAX, 1);
    }
    if (want_step && steps_seen.size() > s0 && adj_seen.size() > a0) {
      snprintf(n, sizeof n, "%s: step carries -offset", tag);
      expect(n, steps_seen.back(), static_cast<uint64_t>(-off));
      snprintf(n, sizeof n, "%s: step pulse precedes its addend", tag);
      expect(n, step_cyc.back() < adj_cyc.back(), 1);
      snprintf(n, sizeof n, "%s: step data holds after the pulse", tag);
      expect(n, dut->phc_step_o, steps_seen.back());
    }
    snprintf(n, sizeof n, "%s: sync-ok raised", tag);
    expect(n, dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
  }

  // an announce carrying {p1, gmid, steps} from `src`
  void announce(uint16_t seq, uint8_t p1, uint64_t gmid,
                uint16_t steps, uint64_t src) {
    // 802.1AS-2011 10.5.3.3.4: N=stepsRemoved+1. These BTCA helpers use a
    // canonical path headed by GM and ending at the announcing source.
    std::vector<uint64_t> path;
    path.push_back(gmid);
    for (uint16_t i = 1; i < steps; i++)
      path.push_back(0x00A000FFFE000000ull + i);
    if (steps != 0) path.push_back(src);
    const uint16_t tlv = static_cast<uint16_t>(4 + 8 * path.size());
    Frame a = ptp(0xB, seq, 0, 0x0008, static_cast<uint16_t>(30 + tlv), src);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(p1); a.u32(OUR_CQ); a.u8(248);
    a.u64(gmid);
    a.u16(steps); a.u8(0xA0);
    a.u16(0x0008); a.u16(static_cast<uint16_t>(8 * path.size()));
    for (uint64_t hop : path) a.u64(hop);
    send_frame(a.b, 5000000);
    run(6000);
  }

  // an announce carrying {p1, gmid, steps} from `src` with a path trace TLV
  // (802.1AS-2011 10.5.3.3: tlvType 0x0008, one clockIdentity per hop);
  // an empty path omits the TLV, unless `empty_tlv` asks for a zero-length
  // one, an empty pathSequence (#88)
  void send_announce(uint16_t seq, uint8_t p1, uint64_t gmid,
                     uint16_t steps, uint64_t src,
                     const std::vector<uint64_t> &path, uint64_t rx_ts,
                     bool empty_tlv = false) {
    send_frame(announce_frame(seq, p1, gmid, steps, src, path, empty_tlv).b,
               rx_ts);
    run_svc(6000);
  }

  //! The Announce send_announce sends, built and not sent
  Frame announce_frame(uint16_t seq, uint8_t p1, uint64_t gmid,
                       uint16_t steps, uint64_t src,
                       const std::vector<uint64_t> &path,
                       bool empty_tlv = false) {
    const bool has_tlv = !path.empty() || empty_tlv;
    uint16_t tlv = has_tlv ? static_cast<uint16_t>(4 + 8 * path.size()) : 0;
    Frame a = ptp(0xB, seq, 0, 0x0008, static_cast<uint16_t>(30 + tlv), src);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(p1); a.u32(OUR_CQ); a.u8(248);
    a.u64(gmid);
    a.u16(steps); a.u8(0xA0);
    if (has_tlv) {
      a.u16(0x0008); a.u16(static_cast<uint16_t>(8 * path.size()));
      for (uint64_t hop : path) a.u64(hop);
    }
    return a;
  }

  uint64_t fld48(const std::vector<uint8_t> &f, size_t o) {
    uint64_t v = 0; for (int i = 0; i < 6; i++) v = (v << 8) | f[o + i];
    return v;
  }
  uint64_t fld64(const std::vector<uint8_t> &f, size_t o) {
    uint64_t v = 0; for (int i = 0; i < 8; i++) v = (v << 8) | f[o + i];
    return v;
  }
  uint32_t fld32(const std::vector<uint8_t> &f, size_t o) {
    return (f[o] << 24) | (f[o + 1] << 16) | (f[o + 2] << 8) | f[o + 3];
  }
  uint16_t fld16(const std::vector<uint8_t> &f, size_t o) {
    return static_cast<uint16_t>((f[o] << 8) | f[o + 1]);
  }

  //! Verilator exposes the 8x64 flattened publication as little-endian
  //! 32-bit words. Keep this oracle outside the RTL's indexing expression.
  uint64_t pub_path_entry(unsigned k) {
    return static_cast<uint64_t>(dut->pub_path_o[2 * k])
         | (static_cast<uint64_t>(dut->pub_path_o[2 * k + 1]) << 32);
  }
  //! entry 0, the head of pathTrace: the received head, or thisClock
  uint64_t pub_path_head() { return pub_path_entry(0); }
  //! tail slot `slot` is entry slot + 1
  uint64_t pub_path_tail(unsigned slot) { return pub_path_entry(slot + 1); }

  //! #82: the committed path is exactly `path`, from entry 0, with every
  //! inactive entry zero. {thisClock} is count one, thisClock at entry 0.
  static bool committed_path_is(const PubSnap &s,
                                const std::vector<uint64_t> &path) {
    bool same = !path.empty() && s.count == path.size() &&
                s.head == path[0];
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++)
      same &= s.tail[k] == (k + 1 < path.size() ? path[k + 1] : 0);
    return same;
  }

  //! #85, #88: the pathTrace a present path trace TLV leaves published, as
  //! 802.1AS-2011 10.3.10.2.1 d) states it: the received pathSequence, its
  //! head included, with thisClock appended, bounded to the first eight
  //! entries, all the publication carries. An empty one gives {thisClock}.
  //! Without a TLV, d) writes nothing: each probe names the kept path.
  static std::vector<uint64_t> path_trace_of(std::vector<uint64_t> received) {
    received.push_back(OUR_CID);
    if (received.size() > 8) received.resize(8);
    return received;
  }

  //! the first commit sampled at or after index `mark`, if one landed
  const PubSnap *first_commit_since(size_t mark) const {
    return commit_snaps.size() > mark ? &commit_snaps[mark] : nullptr;
  }

  //! #120: the first commit at or after `mark` that publishes `pdelay`
  const PubSnap *first_commit_with_delay(size_t mark, uint32_t pdelay) const {
    for (size_t k = mark; k < commit_snaps.size(); k++)
      if (commit_snaps[k].pdelay == pdelay) return &commit_snaps[k];
    return nullptr;
  }

  void check_common(const char *tag, const std::vector<uint8_t> &f,
                    uint8_t mtype, uint16_t flags, int msglen,
                    uint8_t logint) {
    char n[64];
    // 802.1AS-2011 Table 11-7: Sync and Follow_Up have their own control
    // values; Announce and every Pdelay message use the delay-management
    // value. Keep this oracle independent from the µcode header builder.
    //
    // The caller's `flags` is checked byte-exact for the same reason. For
    // the five Ethernet messages of 11.4.1 that value comes from 11.4.2.3
    // and Table 11-4, which override the common flags field of 10.5.2.2.6:
    // twoStepFlag for Sync and Pdelay_Resp, every other bit FALSE. Announce
    // is outside that list and keeps the common ptpTimescale. The whole
    // transmitted set is swept once more in
    // hold_the_media_dependent_transmit_flags below (#64).
    uint8_t control = 0x05;
    if (mtype == 0x0) control = 0x00;
    if (mtype == 0x8) control = 0x02;
    if (static_cast<int>(f.size()) != 14 + msglen) {
      snprintf(n, 64, "%s size", tag);
      expect(n, f.size(), static_cast<uint64_t>(14 + msglen));
      return;
    }
    snprintf(n, 64, "%s DA", tag);     expect(n, fld48(f, 0), 0x0180C200000Eull);
    snprintf(n, 64, "%s SA", tag);     expect(n, fld48(f, 6), OUR_MAC);
    snprintf(n, 64, "%s type", tag);   expect(n, f[14], 0x10 | mtype);
    snprintf(n, 64, "%s len", tag);    expect(n, fld16(f, 16), msglen);
    snprintf(n, 64, "%s flags", tag);  expect(n, fld16(f, 20), flags);
    snprintf(n, 64, "%s srcCID", tag); expect(n, fld64(f, 34), OUR_CID);
    snprintf(n, 64, "%s srcPN", tag);  expect(n, fld16(f, 42), 1);
    snprintf(n, 64, "%s control", tag); expect(n, f[46], control);
    snprintf(n, 64, "%s logint", tag); expect(n, f[47], logint);
  }



  // ---- what one phase records for a later phase to read --------------------
  //! the first commit index after the cold reset, the cycle of the first
  //! clock edge out of it, and the cycle the first timer beat's Pdelay_Req
  //! completed: the interval phase 1d grades
  size_t cold_boot_mark = 0;
  uint64_t cold_release_cyc = 0;
  uint64_t boot_beat_cyc = 0;
  //! phase 1's boot Pdelay_Req: the transmit slot whose egress timestamp is
  //! still outstanding through phase 1c, and the stamp finally returned for it
  size_t our_req_idx = 0;
  uint64_t T1 = 0;
  //! phase 3's peer-initiated exchange: its ingress and turnaround stamps,
  //! the time base phases 3a..3d keep sending against
  uint64_t T2R = 0;
  uint64_t T3R = 0;
  //! phase 7b's pinned publication, refreshed once the paired Follow_Up
  //! computes, so the probes after it compare against the new baseline
  uint32_t pd0 = 0;
  uint32_t fl0 = 0;
  //! phase 8's published raw announce vector, re-read by phase 8b
  uint64_t ANNQ8 = 0;
  //! phase 9's adopted grandmaster and the announcer that loses to it: both
  //! are still named by the BTCA, overload and cease phases that follow
  uint64_t GMID = 0;
  uint64_t WORSE_GM = 0;
  uint64_t WORSE_SRC = 0;
  uint64_t PATH_B1 = 0;
  uint64_t PATH_C1 = 0;
  uint64_t Q_C1 = 0;
  std::vector<uint64_t> Q_PATH_C;
  //! phases 10..14's sync fixture: the ingress and origin stamps, the
  //! correctionField they carry, and the offsets they must produce
  uint64_t TRX = 0;
  uint64_t ORIGIN = 0;
  uint64_t CORR_NS = 0;
  uint64_t OFF = 0;
  uint64_t TRX2 = 0;
  uint64_t ORIGIN2 = 0;
  uint64_t OFF2 = 0;
  //! phase 16's ingress stamp, still the time base of phases 17 and 21
  uint64_t TRX6 = 0;
  //! phase 21b's newcomer, re-checked by 21c and 21d
  uint64_t NEWGM = 0;
  uint64_t NEWSRC = 0;
  //! phase 32's two held peer requests: the sequenceIds, the requesting
  //! clockIdentities and portNumbers, and the boundary stamps returned
  static constexpr uint16_t Q1 = 0x1111;
  static constexpr uint16_t Q2 = 0x2222;
  static constexpr uint64_t C1 = PEER_CID;
  static constexpr uint64_t C2 = NEAR_CID;
  static constexpr uint16_t P1 = 1;
  static constexpr uint16_t P2 = 2;
  static constexpr uint64_t TS1 = 8100111ull;
  static constexpr uint64_t TS2 = 8200222ull;

  void bring_the_engine_out_of_reset() {
    dut->rst_n = 0;
    dut->rx_valid_i = 0; dut->rx_sof_i = 0; dut->rx_eof_i = 0;
    dut->rx_err_i = 0; dut->rx_data_i = 0; dut->rx_ts_i = 0;
    dut->rx_ts_stale_i = 0; dut->phc_step_eff_i = 0;
    dut->tx_ready_i = 1;
    ts_offer = false;
    drive_result_face();
    dut->tx_credit_i = 1;
    //! the port is enabled from before reset release, so the boot cadence
    //! sends the first request and no portEnabled edge is raised (#94)
    dut->port_enabled_i = 1;
    for (int i = 0; i < 8; i++) tick();
    //! ready is low through reset: a beat the engine would not record must
    //! not look accepted to the producer
    expect("reset holds the result face closed", dut->txts_ready_o, 0);
    expect("slew: cold reset clears the level", dut->phc_slew_active_o, 0);
    dut->rst_n = 1;
    cold_boot_mark = commit_snaps.size();
    cold_release_cyc = cyc;
    boot_watch = true;                     // until the first beat (phase 1)
    run(2);                                // the boot commit is behind us

    // Before the ROM init leg has written S_CID, no complete all-hop loop
    // comparison is possible. A first-event over-cap Announce with our identity
    // only beyond the retained public window must therefore be refused, not
    // queued in hope that the mirror appears before dispatch.
    {
      const uint16_t d0 = dut->dbg_rx_drop_o;
      const size_t c0 = commit_snaps.size();
      std::vector<uint64_t> path = {0x00C001FFFE000001ull};
      for (unsigned i = 1; i < 8; i++)
        path.push_back(0x00C0010000000000ull + i);
      path.push_back(OUR_CID);
      send_announce(0xC001, 1, path[0], 8, PEER_CID, path, 1000);
      expect("pre-init deep Announce: no commit", commit_snaps.size(), c0);
      expect("pre-init deep Announce: parser refusal", dut->dbg_rx_drop_o,
             static_cast<uint16_t>(d0 + 1));
      expect("pre-init deep Announce: GM stays thisClock", dut->pub_gm_id_o,
             OUR_CID);
    }
  }

  // ---- 1: our Pdelay_Req; asCapable must start low ----------------------
  void check_the_boot_pdelay_request() {
    std::vector<uint8_t> req = wait_tx(0x2, 3200000);
    boot_watch = false;                    // phase 1d grades up to here
    boot_beat_cyc = cyc;
    our_req_idx = txf.empty() ? 0 : txf.size() - 1;
    if (!req.empty()) {
      check_common("pdreq", req, 0x2, 0x0000, 54, 0x00);
      uint64_t z = 0;
      for (int i = 48; i < 68; i++) z |= req[i];
      expect("pdreq body zero", z, 0);
    }
    expect("asCapable low at boot", dut->pub_flags_o & FL_ASCAP, 0);
    T1 = 1000000ull;
  }

  // ---- 1d: #82 -- before any peer the plane is its own grandmaster -----
  // 802.1AS-2020 10.3.13.2.4 b): with no port vector, gmPriority is the
  // systemPriorityVector, so thisClock is the grandmaster, and i) makes
  // pathTrace {thisClock}, and g) sets gmPresent from that vector's
  // priority1. That holds from reset release, not from the first
  // one-second beat, whose init leg is the first microcode to run. So
  // every cycle from release to that beat is graded, and so is the one
  // commit a consumer needs to copy the bank: exactly one in the interval,
  // on the first clock edge out of reset, carrying all three
  void publish_thisclock_before_any_peer() {
    printf("INFO #82 cold release graded for %llu cycles to the first beat\n",
           static_cast<unsigned long long>(boot_cycles));
    expect("#82 cold release: every cycle to the first beat names thisClock",
           boot_bad_gm, 0);
    expect("#82 cold release: every cycle to the first beat has {thisClock}",
           boot_bad_path, 0);
    expect("#82 cold release: every cycle to the first beat has gmPresent",
           boot_bad_present, 0);
    size_t n = 0;
    const PubSnap *s = nullptr;
    for (size_t i = cold_boot_mark; i < commit_snaps.size(); i++)
      if (commit_snaps[i].cyc < boot_beat_cyc) {
        n++;
        if (!s) s = &commit_snaps[i];
      }
    expect("#82 cold release: one commit before the first beat", n, 1);
    expect("#82 cold release: that commit is the first edge after release",
           s ? s->cyc - cold_release_cyc : ~0ull, 0);
    expect("#82 cold release: that commit carries thisClock and {thisClock}",
           s && s->gm == OUR_CID && committed_path_is(*s, {OUR_CID}), 1);
    expect("#82 cold release: that commit's flags are gmPresent alone",
           s ? s->flags : ~0u, self_present);
  }

  // ---- 1a: a self-sourced Pdelay_Req draws nothing -----------------------
  // IEEE 1588-2008 9.5.2.2: "A message received at the same port that
  // issued the message shall be ignored", compared on sourcePortIdentity
  // against the port's own portIdentity (its Table 17). 802.1AS-2011
  // Figure 11-9 (MDPdelayResp) carries no such condition, so 9.5.2.2 is
  // the whole mandate on this side (#26). The window is chosen, not
  // incidental: the boot Pdelay_Req is still waiting for its egress
  // timestamp, which is exactly when a reflection of it arrives, and
  // answering steals that timestamp through the shared S_PEND cell
  // (#28), so phase 2's published delay below is this phase's real
  // oracle: 600 if the request was ignored, 500,600 if it was answered.
  // No counter moves, because the refusal is in the ucode and
  // dbg_rx_drop_o counts what the parser refused
  void ignore_a_self_sourced_pdelay_request() {
    size_t mark = txf.size();
    uint16_t drops = dut->dbg_rx_drop_o;
    uint32_t flags0 = dut->pub_flags_o;
    Frame q = ptp(0x2, 0x9901, 0, 0x0000, 20, OUR_CID);
    q.u64(0); q.u16(0); q.ts(0);
    q.b.resize(68);
    send_frame(q.b, T1 - 1000);
    run(8000);
    int resps = 0;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) resps++;
    expect("self-sourced request: no Pdelay_Resp", resps, 0);
    expect("self-sourced request: no frame at all", txf.size(), mark);
    expect("self-sourced request: not a parser drop", dut->dbg_rx_drop_o,
           drops);
    expect("self-sourced request: flags unmoved", dut->pub_flags_o, flags0);
  }

  // ---- 1c: peer requests inside our own request's outstanding interval --
  // Our Pdelay_Req is out and its egress timestamp has not come back, so
  // the plane owes itself a stamp for the whole of this interval. A peer
  // running its own cadence sends into that interval, we answer, and the
  // answer must not divert the stamp our request is waiting for
  // (FPGA-gPTP #28). The leads are spread across the interval rather
  // than bunched at its edge, because the interval is not a few cycles:
  // the steal was measured at leads from 0 to 1,000,000 cycles, so a
  // single near-boundary case would look the same whether a fix closed
  // the whole interval or only its last cycles.
  //
  // The last response's stamp is then returned BEFORE our request's,
  // which is the discriminating case: positional matching, crediting
  // stamps in hand-over order, gives that stamp to our request and this
  // phase goes red. Matching by the sequenceId the stamper reports does
  // not care what order they arrive in.
  void answer_peer_requests_across_our_pending_stamp() {
    uint16_t drops_1c = 0;
    const uint64_t P3_TS = 850000ull;
    size_t p3_idx = 0;
    uint16_t p3_seq = 0;
    {
      const std::array<long, 3> leads = {10, 2000, 200000};
      const std::array<uint64_t, 3> response_ts =
          {810000ull, 830000ull, P3_TS};
      size_t mark = txf.size();
      drops_1c = dut->dbg_rx_drop_o;
      int n = 0;
      for (long lead : leads) {
        run(static_cast<uint64_t>(lead));
        p3_seq = static_cast<uint16_t>(0x9900 + n);
        size_t response_mark = txf.size();
        Frame q = ptp(0x2, p3_seq, 0, 0x0000, 20, PEER_CID);
        q.u64(0); q.u16(0); q.ts(0);
        q.b.resize(68);
        send_frame(q.b, 900000 + 1000 * n);
        run(4000);
        bool seen = false;
        for (size_t i = response_mark; i < txf.size(); i++)
          if (type_of(txf[i]) == 0x3 && seq_of(txf[i]) == p3_seq) {
            p3_idx = i;
            seen = true;
          }
        expect("peer request across our window: response sent",
               seen ? 1 : 0, 1);
        // One response context is intentionally live at a time. Retire the
        // first two before presenting the next request; the third remains
        // outstanding for the response-before-request-stamp ordering below.
        if (seen && n < 2) {
          size_t fu_mark = txf.size();
          txts_idx(p3_idx, response_ts[n]);
          run(8000);
          bool fu_seen = false;
          for (size_t i = fu_mark; i < txf.size(); i++)
            if (type_of(txf[i]) == 0xA && seq_of(txf[i]) == p3_seq)
              fu_seen = true;
          expect("peer request across our window: Follow_Up sent",
                 fu_seen ? 1 : 0, 1);
        }
        n++;
      }
      int resps = 0;
      for (size_t i = mark; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) {
          resps++;
          p3_idx = i;
        }
      // Three requests still draw three Pdelay_Resps, but a later request is
      // not allowed to overwrite live response context: the first two claims
      // are retired above and the last remains pending for the ordering probe.
      expect("peer requests across our window: three Pdelay_Resps", resps, 3);
      expect("peer requests across our window: none was a parser drop",
             dut->dbg_rx_drop_o, drops_1c);
    }
    {
      size_t mark = txf.size();
      txts_idx(p3_idx, P3_TS);            // the RESPONSE's stamp, returned
      run(8000);                          // before our own request's
      std::vector<uint8_t> u;
      for (size_t i = mark; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0xA) u = txf[i];
      expect("out-of-order stamp: the Resp_FU is built", u.empty() ? 0 : 1, 1);
      if (!u.empty()) {
        expect("out-of-order stamp: it pairs its own request",
               fld16(u, 44), p3_seq);
        expect("out-of-order stamp: it carries its own timestamp",
               fld48(u, 48) * 1000000000ull + fld32(u, 54), P3_TS);
      }
    }
  }

  void separate_claims_differing_only_in_the_sequence_high_byte() {
    const uint64_t P5_TS = 890000ull;
    size_t p5_idx = 0;
    // two claims outstanding whose tags differ ONLY in the high byte of
    // the sequenceId: ours is 0 and this request's is 0x0100. A compare
    // narrowed to the low 8 bits reads them as equal, gives this
    // response's stamp to our request and never builds the Resp_FU, and
    // every other tag pair in this suite differs in the low byte, so
    // without this case that narrowing survives untouched. It is the
    // same blindness the pinned txts_seq_i had: a field nothing varies
    // is a field nothing tests
    size_t mark = txf.size();
    Frame q = ptp(0x2, 0x0100, 0, 0x0000, 20, PEER_CID);
    q.u64(0); q.u16(0); q.ts(0);
    q.b.resize(68);
    send_frame(q.b, 904000);
    run(4000);
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) p5_idx = i;
    mark = txf.size();
    txts_idx(p5_idx, P5_TS);
    run(8000);
    std::vector<uint8_t> u;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0xA) u = txf[i];
    expect("high-byte-only difference: the Resp_FU is built",
           u.empty() ? 0 : 1, 1);
    if (!u.empty()) {
      expect("high-byte-only difference: it pairs its own request",
             fld16(u, 44), 0x0100);
      expect("high-byte-only difference: it carries its own timestamp",
             fld48(u, 48) * 1000000000ull + fld32(u, 54), P5_TS);
    }
  }

  void separate_equal_sequence_request_and_response_claims() {
    const uint64_t P4_TS = 870000ull;
    size_t p4_idx = 0;
    size_t p4_rfu_idx = 0;
    bool p4_rfu_seen = false;
    {
      // Both ends start their independent request counters at zero, so the
      // peer's request and our outstanding request have the SAME sequenceId.
      // Return the response's stamp first: sequenceId-only credit gives it
      // to our request, while {messageType, sequenceId} must build this
      // response's own Follow_Up and leave our request claim intact (#28).
      size_t mark = txf.size();
      Frame q = ptp(0x2, 0, 0, 0x0000, 20, PEER_CID);
      q.u64(0); q.u16(0); q.ts(0);
      q.b.resize(68);
      send_frame(q.b, 906000);
      run(4000);
      bool p4_seen = false;
      for (size_t i = mark; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) {
          p4_idx = i;
          p4_seen = true;
        }
      expect("equal sequences: the request is still answered",
             p4_seen ? 1 : 0, 1);
      if (p4_seen)
        expect("equal sequences: its response carries our own sequence",
               fld16(txf[p4_idx], 44), 0);
      if (p4_seen) txts_idx(p4_idx, P4_TS);
      run(8000);
      std::vector<uint8_t> u;
      for (size_t i = mark; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0xA) {
          u = txf[i];
          p4_rfu_idx = i;
          p4_rfu_seen = true;
        }
      expect("equal sequences: response-first stamp builds the Resp_FU",
             u.empty() ? 0 : 1, 1);
      if (!u.empty()) {
        expect("equal sequences: Resp_FU carries the response stamp",
               fld48(u, 48) * 1000000000ull + fld32(u, 54), P4_TS);
      }
    }
    // A Resp_FU itself leaves no claim, but the boundary still stamps it.
    // Its sequence is also zero. That unclaimed type must not consume the
    // still-outstanding request claim. Phase 2's 600 ns result below is the
    // end-to-end oracle: sequence-only credit moves it far from 600 ns.
    if (p4_rfu_seen) {
      txts_idx(p4_rfu_idx, T1 + 110000);
      run(2000);                         // separate this from open #31
    }
    txts_idx(our_req_idx, T1);
    run(2000);
    tx_seen = txf.size();          // this phase's frames are accounted for
  }

  // ---- 1b: a Follow_Up for the boot request ahead of any Resp ----------
  // sequence 0 is the first request the plane sends (and recurs every
  // 65,536 requests): "armed with sequence 0" must differ from "nothing
  // armed". A never-armed pairing holds a zero responder identity, so
  // the forged frame carries exactly that identity: only the armed bit
  // can refuse it (FPGA-gPTP #8)
  void ignore_a_follow_up_for_the_boot_request() {
    Frame g = ptp(0xA, 0, 0, 0x0000, 20, 0);
    g.ts(T1 + 20000); g.u64(OUR_CID); g.u16(1);
    send_frame(g.b, T1 + 22200);
    run(6000);
    expect("boot Follow_Up before any Resp: pdelay unmoved",
           dut->pub_pdelay_ns_o, 0);
    expect("boot Follow_Up before any Resp: asCapable unmoved",
           dut->pub_flags_o & FL_ASCAP, 0);
  }

  // ---- 2: one good exchange (D = 600); not capable yet ------------------
  void compute_the_first_exchange_delay() {
    const uint64_t T2 = peer_ns(T1 + 300);
    const uint64_t T3 = T2 + 20000;
    const uint64_t T4 = T1 + 21200;
    {
      Frame f = ptp(0x3, 0, 0, 0x0200, 20);
      f.ts(T2); f.u64(OUR_CID); f.u16(1);
      send_frame(f.b, T4);
      run(4000);
      Frame g = ptp(0xA, 0, 0, 0x0000, 20);
      g.ts(T3); g.u64(OUR_CID); g.u16(1);
      send_frame(g.b, T4 + 1000);
      run(6000);
      model_exchange(T1, T2, T3, T4);
    }
    expect("pub pdelay ex1", dut->pub_pdelay_ns_o, static_cast<uint32_t>(pdm.d));
    expect("one exchange not capable", dut->pub_flags_o & FL_ASCAP, 0);
  }

  // ---- 2b: a Pdelay_Resp sourced from OUR clockIdentity is ignored ------
  // IEEE 1588-2008 9.5.2.2: "A message received at the same port that
  // issued the message shall be ignored", identified by comparing the
  // received sourcePortIdentity with the port's own portIdentity (its
  // Table 17). 802.1AS-2011 Figure 11-8 carries the same condition into
  // the MDPdelayReq machine, where asCapable is set only if
  // rcvdPdelayRespPtr->sourcePortIdentity.clockIdentity != thisClock. A
  // loop or a misconfigured bridge reflecting our own Pdelay_Req back at
  // us is not a neighbour, and one exchange has already completed here,
  // so an accepted pair would be the SECOND and would raise asCapable
  // (FPGA-gPTP #23). The pair is refused by nothing else: it answers the
  // outstanding sequenceId, carries our requestingPortIdentity, and its
  // delay lands near 700 ns, under the threshold
  void ignore_a_self_sourced_pdelay_response() {
    uint32_t fl0 = dut->pub_flags_o;
    uint32_t d0 = dut->pub_pdelay_ns_o;
    int c0 = pdm.count;
    uint16_t dr0 = dut->dbg_rx_drop_o;
    pd_seen = txf.size();
    pd_mode = PD_SELF;
    pd_self_sent = 0;
    auto_txts = true;                  // the cadence request needs its t1
    run_svc(2600000);
    expect("self-sourced pair: one was answered", pd_self_sent >= 1, 1);
    // sent is not the same as admitted: without this the three checks
    // below would pass vacuously if the frame were ever refused at the
    // parser instead, which is where it must NOT be refused, the parser
    // holding no identity of its own. The refusal is in the ucode, so
    // the parser's counter must not move
    expect("self-sourced pair: not a parser drop", dut->dbg_rx_drop_o, dr0);
    expect("self-sourced pair: asCapable unmoved",
           dut->pub_flags_o & FL_ASCAP, fl0 & FL_ASCAP);
    expect("self-sourced pair: pdelay unmoved", dut->pub_pdelay_ns_o, d0);
    expect("self-sourced pair: no exchange modelled", pdm.count, c0);
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = false;                 // phase 3 feeds its own timestamps
  }

  // ---- 3: peer initiates -> our Resp + Resp_FU --------------------------
  void answer_a_peer_initiated_exchange() {
    T2R = 2000000ull;
    T3R = 2050000ull;
    {
      Frame f = ptp(0x2, 0x55AA, 0, 0x0000, 20);
      f.u64(0); f.u16(0); f.ts(0);
      f.b.resize(68);
      send_frame(f.b, T2R);
    }
    std::vector<uint8_t> resp = wait_tx(0x3, 400000);
    if (!resp.empty()) {
      check_common("pdresp", resp, 0x3, 0x0200, 54, 0x7F);
      expect("pdresp seq", fld16(resp, 44), 0x55AA);
      expect("pdresp t2", fld48(resp, 48) * 1000000000ull + fld32(resp, 54),
             T2R);
      expect("pdresp reqCID", fld64(resp, 58), PEER_CID);
    }
    txts(T3R);
    std::vector<uint8_t> rfu = wait_tx(0xA, 400000);
    if (!rfu.empty()) {
      check_common("pdrfu", rfu, 0xA, 0x0000, 54, 0x7F);
      expect("pdrfu seq", fld16(rfu, 44), 0x55AA);
      expect("pdrfu t3", fld48(rfu, 48) * 1000000000ull + fld32(rfu, 54),
             T3R);
      expect("pdrfu reqCID", fld64(rfu, 58), PEER_CID);
    }
  }

  // ---- 3a: a requester whose identity nearly matches ours is answered ---
  // the refusal above compares all 64 bits of the clockIdentity. These
  // two requesters differ from ours in only one half each, so a compare
  // narrowed to the low half refuses the first and one narrowed to the
  // high half refuses the second: either way a genuine neighbour loses
  // its Pdelay_Resp and this phase goes red.
  //
  // Only FMT_D is a symmetric narrowing here. The ISA masks operand A
  // alone (KL_gptp_ucpu.sv:188-194; b_or_imm_w keeps all 64 bits), so
  // FMT_W and FMT_B make the compare unsatisfiable rather than narrow:
  // nothing is ever refused, this phase stays green, and the loss shows
  // in phase 1a instead, where the self-sourced request is answered
  void answer_a_requester_whose_identity_nearly_matches_ours() {
    struct Near {
      const char *tag;
      uint64_t cid;
      uint16_t seq;
      uint64_t rx;
      uint64_t tx;
    };
    const Near near[] = {
      {"low-half", NEAR_CID, 0x55B1, T2R + 20000, T3R + 20000},
      {"high-half", REQ_HI_CID, 0x55B2, T2R + 40000, T3R + 40000},
    };
    for (const Near &n : near) {
      Frame f = ptp(0x2, n.seq, 0, 0x0000, 20, n.cid);
      f.u64(0); f.u16(0); f.ts(0);
      f.b.resize(68);
      send_frame(f.b, n.rx);
      std::vector<uint8_t> r = wait_tx(0x3, 400000);
      char nm[80];
      snprintf(nm, sizeof nm, "%s requester: answered", n.tag);
      expect(nm, r.empty() ? 0 : 1, 1);
      if (!r.empty()) {
        snprintf(nm, sizeof nm, "%s requester: its sequence", n.tag);
        expect(nm, fld16(r, 44), n.seq);
        snprintf(nm, sizeof nm, "%s requester: its reqCID", n.tag);
        expect(nm, fld64(r, 58), n.cid);
      }
      txts(n.tx);
      std::vector<uint8_t> u = wait_tx(0xA, 400000);
      snprintf(nm, sizeof nm, "%s requester: Resp_FU pairs", n.tag);
      expect(nm, u.empty() ? 0 : static_cast<uint64_t>(fld16(u, 44)), n.seq);
    }
  }

  // ---- 3b: a foreign-domain Pdelay_Req draws no frame; domain 0 does ----
  // the responder is the wire-visible role, and Pdelay_Req is one of the
  // two header-only types whose min_ok_r is set regardless of bad_r, so
  // the parser's end-of-frame gate is the only barrier after the domain
  // arm: a gate that dropped the frame but still dispatched the event
  // would answer from the STALE bank. Domain 0x10 has a zero low nibble,
  // so a compare narrowed to four bits would admit it (FPGA-gPTP #6)
  void refuse_a_foreign_domain_pdelay_request() {
    uint16_t drops = dut->dbg_rx_drop_o;
    size_t mark = txf.size();
    Frame f = ptp(0x2, 0x55AB, 0, 0x0000, 20);
    f.b[18] = 0x10;                              // domainNumber, byte 4
    f.u64(0); f.u16(0); f.ts(0);
    f.b.resize(68);
    send_frame(f.b, T2R + 100000);
    run(4000);
    int resps = 0;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) resps++;
    expect("foreign-domain request: no Pdelay_Resp", resps, 0);
    expect("foreign-domain request: dropped and counted",
           dut->dbg_rx_drop_o, static_cast<uint16_t>(drops + 1));
    tx_seen = txf.size();
    Frame g = ptp(0x2, 0x55AC, 0, 0x0000, 20);   // domain 0, right after
    g.u64(0); g.u16(0); g.ts(0);
    g.b.resize(68);
    send_frame(g.b, T2R + 200000);
    std::vector<uint8_t> r2 = wait_tx(0x3, 400000);
    if (!r2.empty()) {
      expect("domestic request after it: answered", fld16(r2, 44), 0x55AC);
      expect("domestic request after it: reqCID", fld64(r2, 58), PEER_CID);
    }
    txts(T3R + 200000);
    std::vector<uint8_t> u2 = wait_tx(0xA, 400000);
    if (!u2.empty())
      expect("domestic request after it: Resp_FU pairs", fld16(u2, 44),
             0x55AC);
  }

  // ---- 3c: a truncated Pdelay_Req draws no frame; a complete one does ---
  // 802.1AS-2011 11.4.5 / Table 11-11: a Pdelay_Req is 54 octets, the
  // header and two reserved 10-octet fields; until #12 the parser's
  // minimum was the 34-octet header, so a header-only request dispatched
  // and the responder answered it from that header. Three shapes in turn:
  // header-only (messageLength 34 in a 48-byte frame, the issue's shape,
  // refused at the messageLength byte ahead of every bank write), a
  // declared 54 cut at 53 octets (refused at the end-of-frame gate), then
  // the complete request. The first two draw no Pdelay_Resp over the
  // window and count one drop each; the third is answered with its own
  // sequence and its Resp_FU, so the refusals left the responder intact
  void refuse_a_truncated_pdelay_request() {
    uint16_t drops = dut->dbg_rx_drop_o;
    size_t mark = txf.size();
    Frame f = ptp(0x2, 0x55AD, 0, 0x0000, 0);      // 34 octets: header only
    send_frame(f.b, T2R + 300000);
    run(4000);
    Frame g = ptp(0x2, 0x55AE, 0, 0x0000, 20);
    g.u64(0); g.u16(0); g.ts(0);
    g.b.resize(67);                                // declared 54, cut at 53
    send_frame(g.b, T2R + 350000);
    run(4000);
    int resps = 0;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x3) resps++;
    expect("truncated requests: no Pdelay_Resp", resps, 0);
    expect("truncated requests: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 2));
    tx_seen = txf.size();
    Frame k = ptp(0x2, 0x55AF, 0, 0x0000, 20);     // the complete request
    k.u64(0); k.u16(0); k.ts(0);
    k.b.resize(68);
    send_frame(k.b, T2R + 400000);
    std::vector<uint8_t> r3 = wait_tx(0x3, 400000);
    if (!r3.empty()) {
      expect("complete request after them: answered", fld16(r3, 44), 0x55AF);
      expect("complete request after them: reqCID", fld64(r3, 58), PEER_CID);
    }
    txts(T3R + 400000);
    std::vector<uint8_t> u3 = wait_tx(0xA, 400000);
    if (!u3.empty())
      expect("complete request after them: Resp_FU pairs", fld16(u3, 44),
             0x55AF);
  }

  // ---- 3d: an unlisted messageType draws nothing and is counted --------
  // 802.1AS-2011 Tables 10-5 and 11-3 name the seven messageType values
  // a gPTP port carries, and the NOTE under Table 11-3 says the others
  // "are not used in this standard": IEEE 1588-2008 Table 19 assigns
  // three of them to Delay_Req, Delay_Resp and Management and reserves
  // the rest. None has a handler here. Until
  // #22 the parser admitted any of them with a valid header and the
  // engine's entry table sent the resulting code-0 event to the timer
  // program at 512, whose slot came from the descriptor's low bits: slot
  // 0 is the cadence leg, so a type-0x1 frame drew a Pdelay_Req off the
  // 11.5.2.2 interval and walked the lost-response count, and as master
  // slot 1 emitted a Sync. The three shapes the issue names, each an
  // otherwise valid 44-octet frame: the window is proven quiet first, no
  // frame at all leaves the lane after them, each counts one drop, and
  // the flags do not move. Phase 4 then earns asCapable as before, so
  // the refusals cannot pass by having deafened the plane.
  void refuse_an_unlisted_message_type() {
    size_t pre = txf.size();
    run(4000);
    expect("unlisted types: the window starts quiet", txf.size(), pre);
    size_t mark = txf.size();
    uint16_t drops = dut->dbg_rx_drop_o;
    uint32_t flags0 = dut->pub_flags_o;
    const std::array<uint8_t, 3> unlisted = {0x1, 0xD, 0xF};
    for (uint8_t mt : unlisted) {
      Frame f = ptp(mt, static_cast<uint16_t>(0x56A0 + mt), 0, 0x0000, 10);
      f.ts(0);
      send_frame(f.b, T2R + 450000);
      run(4000);
    }
    expect("unlisted types: no frame transmitted", txf.size(), mark);
    expect("unlisted types: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 3));
    expect("unlisted types: flags unmoved", dut->pub_flags_o, flags0);
  }

  // ---- 4: the live peer raises asCapable on the SECOND exchange ---------
  void raise_ascapable_on_the_second_exchange() {
    auto_txts = true;
    pd_seen = txf.size();                  // answer only fresh requests
    pd_mode = PD_NORMAL;
    expect("second exchange -> capable",
           wait_flags(FL_ASCAP, FL_ASCAP, 6000000ull), 1);
    expect("capable at two exchanges", pdm.count, 2);
    expect("pub pdelay corrected", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
  }

  // ---- 5: announce receipt timeout -> become master ---------------------
  // A slave sends no Announce, so phase 6 grades the first one from here:
  // the wait can overrun the rise by one blocking Pdelay answer, which can
  // hold the first Announce (#120: four more ROM words moved such an answer
  // across the rise, and phase 6 then searched past the first Announce)
  size_t pre_master_tx = 0;
  void become_master_on_announce_receipt_timeout() {
    pre_master_tx = txf.size();
    expect("became master",
           wait_flags(FL_AMGM, FL_AMGM, 12000000ull), 1);
    run(200);  // raw words move before COMMIT; grade the complete transaction
    expect("master flags", dut->pub_flags_o & 7,
           self_present | FL_AMGM | FL_ASCAP);
    expect("#84 first mastership: the master flags carry sync-ok",
           dut->pub_flags_o & 0xF,
           self_present | FL_AMGM | FL_ASCAP | FL_SYNCOK);
    expect("gm is us", dut->pub_gm_id_o, OUR_CID);
    expect("self path has one entry", dut->pub_path_count_o, 1);
    expect("self path entry 0 is thisClock", pub_path_head(), OUR_CID);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      char n[64]; snprintf(n, sizeof(n), "self path tail %u is zero", k);
      expect(n, pub_path_tail(k), 0);
    }
  }

  // ---- 6: our Announce ---------------------------------------------------
  void check_our_announce() {
    tx_seen = pre_master_tx;
    std::vector<uint8_t> ann = wait_tx(0xB, 400000);
    if (!ann.empty()) {
      check_common("ann", ann, 0xB, 0x0008, 76, 0x00);
      expect("ann utc", fld16(ann, 58), 37);
      expect("ann p1", ann[61], 248);
      expect("ann cq", fld32(ann, 62), OUR_CQ);
      expect("ann p2", ann[66], 248);
      expect("ann gmid", fld64(ann, 67), OUR_CID);
      expect("ann steps", fld16(ann, 75), 0);
      expect("ann tsrc", ann[77], 0xA0);
      expect("ann tlv", fld32(ann, 78), 0x00080008);
      expect("ann path0", fld64(ann, 82), OUR_CID);
    }
  }

  // ---- 7: our Sync + Follow_Up ------------------------------------------
  void check_our_sync_and_follow_up() {
    size_t sidx = 0;
    std::vector<uint8_t> sy = wait_tx(0x0, 800000, &sidx);
    uint16_t sseq = 0;
    if (!sy.empty()) {
      check_common("sync", sy, 0x0, 0x0200, 44, 0xFD);
      uint8_t reserved = 0;
      for (int i = 48; i < 58; i++) reserved |= sy[i];
      expect("sync reserved body zero", reserved, 0);
      sseq = fld16(sy, 44);
    }
    // wait_tx returns on the frame's EOF, one tick before the automatic
    // boundary-stamp helper would return its stamp. Hold this Sync claim,
    // then make a peer request with the SAME sequenceId. The response's
    // stamp arrives first and must build a Resp_FU, not a Sync Follow_Up.
    expect("sync collision: stamp is pending", auto_pend, static_cast<int>(sidx));
    auto_txts = false;
    auto_pend = -1;
    size_t collision_mark = txf.size();
    Frame same = ptp(0x2, sseq, 0, 0x0000, 20, PEER_CID);
    same.u64(0); same.u16(0); same.ts(0);
    same.b.resize(68);
    send_frame(same.b, phc() + 1000);
    run(8000);
    size_t collision_resp_idx = 0;
    bool collision_resp_seen = false;
    for (size_t i = collision_mark; i < txf.size(); i++)
      if (type_of(txf[i]) == 0x3) {
        collision_resp_idx = i;
        collision_resp_seen = true;
      }
    expect("sync collision: equal-sequence request answered",
           collision_resp_seen ? 1 : 0, 1);

    const uint64_t RESP_COLLISION_TS = 7110000ull;
    size_t response_stamp_mark = txf.size();
    if (collision_resp_seen)
      txts_idx(collision_resp_idx, RESP_COLLISION_TS);
    run(8000);
    size_t collision_rfu_idx = 0;
    bool collision_rfu_seen = false;
    int premature_sync_fu = 0;
    for (size_t i = response_stamp_mark; i < txf.size(); i++) {
      if (type_of(txf[i]) == 0xA) {
        collision_rfu_idx = i;
        collision_rfu_seen = true;
        expect("sync collision: Resp_FU carries response stamp",
               fld48(txf[i], 48) * 1000000000ull + fld32(txf[i], 54),
               RESP_COLLISION_TS);
      }
      if (type_of(txf[i]) == 0x8) premature_sync_fu++;
    }
    expect("sync collision: response stamp builds Resp_FU",
           collision_rfu_seen ? 1 : 0, 1);
    expect("sync collision: response stamp does not build Sync FU",
           premature_sync_fu, 0);

    // The emitted Resp_FU is stamped too, but leaves no claim. Its type-A
    // stamp shares the sequenceId and must not consume the pending Sync.
    if (collision_rfu_seen) {
      txts_idx(collision_rfu_idx, RESP_COLLISION_TS + 1000);
      run(2000);                                // avoid open buffering #31
    }
    const uint64_t SYNC_COLLISION_TS = 7220000ull;
    size_t sync_stamp_mark = txf.size();
    if (!sy.empty()) txts_idx(sidx, SYNC_COLLISION_TS);
    run(8000);
    std::vector<uint8_t> fu;
    for (size_t i = sync_stamp_mark; i < txf.size(); i++)
      if (type_of(txf[i]) == 0x8) fu = txf[i];
    expect("sync collision: own stamp still builds Sync FU",
           fu.empty() ? 0 : 1, 1);
    if (!fu.empty()) {
      check_common("syncfu", fu, 0x8, 0x0000, 76, 0xFD);
      expect("syncfu seq", fld16(fu, 44), sseq);
      expect("syncfu origin", fld48(fu, 48) * 1000000000ull + fld32(fu, 54),
             SYNC_COLLISION_TS);
      expect("syncfu tlv", fld32(fu, 58), 0x0003001C);
      expect("syncfu org", fld48(fu, 62), 0x0080C2000001ull);
    }
    auto_txts = true;
    pd_seen = txf.size();
  }

  // rpn is requestingPortIdentity.portNumber: ours unless a probe
  // addresses the frame to another port of this clock. `flags` is
  // 11.4.2.3's transmitted value by default; a probe passes another only
  // to prove the receiver ignores those bits (11.4.1)
  void resp(uint16_t s, uint64_t src, uint64_t t2v, uint64_t rx,
            uint16_t rpn = OUR_PN, uint64_t rcid = OUR_CID,
            uint16_t flags = 0x0200) {
    Frame f = ptp(0x3, s, 0, flags, 20, src);
    f.ts(t2v); f.u64(rcid); f.u16(rpn);
    send_frame(f.b, rx);
    run(2000);
  }

  void rfu(uint16_t s, uint64_t src, uint64_t t3v, uint64_t rx,
           uint16_t rpn = OUR_PN, uint64_t rcid = OUR_CID,
           uint16_t flags = 0x0000) {
    Frame g = ptp(0xA, s, 0, flags, 20, src);
    g.ts(t3v); g.u64(rcid); g.u16(rpn);
    send_frame(g.b, rx);
    run(6000);
  }

  // the completion path can only touch asCapable (the ladder and the
  // threshold verdict), so that is the bit pinned; the role bits are
  // the announce machinery's and move on their own cadence
  void unmoved(const char *tag) {
    char n[96];
    snprintf(n, 96, "%s: pdelay unmoved", tag);
    expect(n, dut->pub_pdelay_ns_o, pd0);
    snprintf(n, 96, "%s: asCapable unmoved", tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, fl0 & FL_ASCAP);
  }

  // ---- 7b: a Pdelay_Resp_Follow_Up pairs with one Pdelay_Resp only ------
  // 802.1AS-2011 11.2.15.3 (Figure 11-8): a Pdelay_Resp is taken only
  // when it answers the OUTSTANDING request (its sequenceId, our
  // requestingPortIdentity), and a Pdelay_Resp_Follow_Up only when it
  // carries that sequenceId and comes from that responder; everything
  // else is ignored and neither neighborPropDelay nor the ladder moves.
  // The auto-peer is silenced so every frame is hand-built against the
  // DUT's own request; a wrongly consumed Follow_Up carries a t3 skewed
  // +2 us, so the published delay would move by -1 us (FPGA-gPTP #8) and,
  // below #120's -150 ns lower bound, asCapable would fall: both are witnesses
  void pair_a_follow_up_only_with_the_outstanding_resp() {
    const uint64_t STRANGER = 0x00BAD0FFFE000002ull;
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    std::vector<uint8_t> rq = wait_tx(0x2, 4000000);
    expect("7b: a request to pair against", !rq.empty(), 1);
    uint16_t seq = rq.empty() ? 0 : fld16(rq, 44);
    size_t rqi = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rqi] == 0; k++) tick();
    uint64_t t1 = txns[rqi];
    uint64_t t2 = peer_ns(t1 + 300), t3 = t2 + 20000, t4 = t1 + 21200;
    pd0 = dut->pub_pdelay_ns_o;
    fl0 = dut->pub_flags_o;
    // (i) a Follow_Up before any Pdelay_Resp: nothing is armed
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1000);
    unmoved("Follow_Up before any Resp");
    // (ii) the parent campaign's probe: a stale sequenceId, our identity
    rfu(0xEEEE, PEER_CID, 1000, t4 + 1100);
    unmoved("stale-sequence Follow_Up");
    // (iii) a stale Resp + Follow_Up pair: the Resp answers nothing
    // outstanding, so it must not arm the pairing either
    resp(0xEEEE, PEER_CID, t2, t4);
    rfu(0xEEEE, PEER_CID, t3 + 2000, t4 + 1200);
    unmoved("stale-sequence Resp + Follow_Up pair");
    // (iii-b) a stale pair whose sequenceId differs from the outstanding
    // one in the HIGH byte only: a byte-wide sequence compare would arm
    resp(static_cast<uint16_t>(seq ^ 0x0100), PEER_CID, t2, t4);
    rfu(static_cast<uint16_t>(seq ^ 0x0100), PEER_CID, t3 + 2000, t4 + 1250);
    unmoved("high-byte-stale Resp + Follow_Up pair");
    // (iii-b2) the other half of the same identity, and the direction
    // FPGA-gPTP #30 found unpinned: a Pdelay_Resp addressed to a
    // NEIGHBOUR's requesting clockIdentity arms nothing. NEAR_CID shares
    // OUR_CID's low 32 bits, so a compare narrowed to that half admits
    // it; every genuine response in this suite carries our identity, so
    // nothing else here drives this direction
    resp(seq, PEER_CID, t2, t4, OUR_PN, NEAR_CID);
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1280);
    unmoved("Resp at a neighbour's requesting clockIdentity");
    // (iii-c) Figure 11-8 qualifies the response on the WHOLE
    // requestingPortIdentity, clockIdentity AND portNumber. A response
    // right in every other respect -- the outstanding sequenceId, our
    // clockIdentity, the usual responder -- but addressed to another
    // port of this clock arms nothing, so the perfect Follow_Up behind
    // it pairs with nothing (FPGA-gPTP #36). The Follow_Up carries OUR
    // portNumber deliberately: with the arm on both messages, a pair
    // carrying the stranger's on both frames is refused by EITHER of
    // them and could not fail for the reason it names
    resp(seq, PEER_CID, t2, t4, FOREIGN_PN);
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1260);
    unmoved("Resp at a foreign requesting portNumber");
    // (iv) the legitimate Resp arms the pairing; a Follow_Up with the
    // right sequenceId and our identity from ANOTHER source is not it
    resp(seq, PEER_CID, t2, t4);
    rfu(seq, STRANGER, t3 + 2000, t4 + 1300);
    unmoved("Follow_Up from another responder");
    // (iv-b) the engine's own hardening, its portNumber half: the
    // pairing is still armed from (iv)'s Resp and this Follow_Up carries
    // the armed sequenceId from the armed responder, so the requesting
    // portNumber is the only thing wrong with it. The compare lives in
    // the PDPOST leg rather than beside its clockIdentity half; see the
    // microcode comment there for the ROM-layout reason
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1320, FOREIGN_PN);
    unmoved("Follow_Up at a foreign requesting portNumber");
    // (iv-c) the same hardening, its clockIdentity half, and the
    // direction FPGA-gPTP #30 measured as unpinned on THIS path: the
    // pairing is still armed from (iv)'s Resp and this Follow_Up carries
    // the armed sequenceId, the armed responder and OUR portNumber, so
    // the requesting clockIdentity is the only thing wrong with it.
    // NEAR_CID shares OUR_CID's low 32 bits, so a compare narrowed to
    // that half admits it, and (v) behind it is the retained valid
    // Follow_Up control that keeps this probe from passing vacuously
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1340, OUR_PN, NEAR_CID);
    unmoved("Follow_Up at a neighbour's requesting clockIdentity");
    // (v) the paired Follow_Up still computes
    rfu(seq, PEER_CID, t3, t4 + 1400);
    model_exchange(t1, t2, t3, t4);
    expect("the paired Follow_Up computes", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
    expect("the paired Follow_Up keeps capable",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    pd0 = dut->pub_pdelay_ns_o;
    fl0 = dut->pub_flags_o;
    refuse_duplicate_and_superseded_follow_ups(seq, t3, t4);
  }

  void refuse_duplicate_and_superseded_follow_ups(
      uint16_t seq, uint64_t t3, uint64_t t4) {
    // (vi) a duplicate Follow_Up: the pairing was consumed, one per Resp
    rfu(seq, PEER_CID, t3 + 2000, t4 + 1500);
    unmoved("duplicate Follow_Up");
    // (vii) a Follow_Up for a superseded request: its Resp did arrive,
    // but the next request owns the pairing now, so it must not compute
    // against the new request's t1
    tx_seen = txf.size();
    std::vector<uint8_t> rq2 = wait_tx(0x2, 4000000);
    expect("7b: a second request", !rq2.empty(), 1);
    uint16_t seq2 = rq2.empty() ? 0 : fld16(rq2, 44);
    size_t rq2i = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rq2i] == 0; k++) tick();
    uint64_t t1b = txns[rq2i];
    uint64_t t2b = peer_ns(t1b + 300), t3b = t2b + 20000, t4b = t1b + 21200;
    resp(seq2, PEER_CID, t2b, t4b);               // and no Follow_Up
    tx_seen = txf.size();
    std::vector<uint8_t> rq3 = wait_tx(0x2, 4000000);
    expect("7b: a third request", !rq3.empty(), 1);
    uint16_t seq3 = rq3.empty() ? 0 : fld16(rq3, 44);
    size_t rq3i = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rq3i] == 0; k++) tick();
    uint64_t t1c = txns[rq3i];
    uint64_t t2c = peer_ns(t1c + 300), t3c = t2c + 20000, t4c = t1c + 21200;
    rfu(seq2, PEER_CID, t3b, t4c + 1000);
    unmoved("Follow_Up for a superseded request");
    resp(seq3, PEER_CID, t2c, t4c);
    rfu(seq3, PEER_CID, t3c, t4c + 1100);
    model_exchange(t1c, t2c, t3c, t4c);
    expect("the next exchange computes", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
    expect("still capable after the probes",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    pd_seen = txf.size();                  // the peer answers fresh ones only
    pd_mode = PD_NORMAL;
  }

  // ---- 7c: the Pdelay flag bits a receiver must ignore ------------------
  // 802.1AS-2011 Table 11-4 makes Pdelay_Resp's twoStepFlag "reserved as
  // TRUE, ignored on reception", and 11.4.1 makes every reserved field
  // "transmitted with all bits of the field 0 and ignored by the receiver".
  // So an otherwise qualifying exchange must reach the SAME verdict
  // whatever those bits carry: the 0x0208 shape a peer was captured
  // transmitting, and the shape with twoStepFlag cleared, must compute the
  // same delay as the conformant 0x0200/0x0000 pair (#64).
  //
  // Each variant answers a FRESH request, because a completed exchange
  // cannot complete twice (Figure 11-8 as corrected by Cor2), and each is
  // graded against the independent model rather than against the previous
  // variant's published value.
  //
  // Every variant also carries its OWN turnaround residency, so the delay
  // it should publish is ~200 ns from the one standing before it -- phase
  // 7b's +600 included, which is why the ladder starts at +500 -- and all
  // of them sit inside the Milan window that keeps asCapable up. Without
  // that a dropped variant would leave a stale delay the model happened to
  // predict anyway: three exchanges of identical shape compute the same
  // value, and the check would have passed on a receiver that refused the
  // frame outright. That was measured, not assumed: with one residency for
  // all three, the reserved-bit parser mutant in this lane's evidence
  // satisfied the delay check anyway and was caught by the drop counter
  // alone; against the ladder it fails the delay check by its own name as
  // well. The ladder is not left to inspection either: each
  // variant first asserts that its own prediction differs from the value
  // already published, so an edit that flattens it fails here by name
  // instead of quietly weakening the check behind it.
  //
  // The controls afterwards carry the reserved bit too. Tolerating an
  // ignored bit must not have become a blanket acceptance, so a malformed
  // response, a response at a neighbour's requesting clockIdentity and a
  // Follow_Up at a foreign requesting portNumber are all still refused
  // while carrying it, and the correct pair behind them still computes.
  void pair_a_pdelay_exchange_whose_flag_bits_are_ignored() {
    struct Variant {
      const char *tag;
      uint16_t resp;
      uint16_t rfu;
      uint64_t resid;            // D is about (t4 - t1 - resid) / 2
    };
    const Variant variants[] = {
      {"pdelay flags 0200/0000", 0x0200, 0x0000, 20200},  // conformant, ~500
      {"pdelay flags 0208/0008", 0x0208, 0x0008, 20600},  // captured, ~300
      {"pdelay flags 0000/0200", 0x0000, 0x0200, 21000},  // flipped, ~100
    };
    pd_mode = PD_SKIP;
    int computed = 0;
    uint32_t previous = dut->pub_pdelay_ns_o;
    for (const Variant &v : variants) {
      char n[96];
      tx_seen = txf.size();
      std::vector<uint8_t> rq = wait_tx(0x2, 4000000);
      snprintf(n, sizeof n, "%s: a request to answer", v.tag);
      expect(n, rq.empty() ? 0 : 1, 1);
      if (rq.empty()) continue;
      const uint16_t seq = fld16(rq, 44);
      const size_t rqi = tx_seen - 1;
      for (int k = 0; k < 400 && txns[rqi] == 0; k++) tick();
      const uint64_t t1 = txns[rqi];
      const uint64_t t2 = peer_ns(t1 + 300);
      const uint64_t t3 = t2 + v.resid;
      const uint64_t t4 = t1 + 21200;
      const uint16_t drops = dut->dbg_rx_drop_o;
      resp(seq, PEER_CID, t2, t4, OUR_PN, OUR_CID, v.resp);
      rfu(seq, PEER_CID, t3, t4 + 1000, OUR_PN, OUR_CID, v.rfu);
      model_exchange(t1, t2, t3, t4);
      // the guard on the check below, and it grades the BENCH: an
      // expectation equal to the delay already published would be met by a
      // frame that never arrived, so each variant must predict one of its
      // own before its published value is allowed to satisfy anything
      snprintf(n, sizeof n, "%s: a delay of its own", v.tag);
      expect(n, static_cast<uint32_t>(pdm.d) != previous, 1);
      snprintf(n, sizeof n, "%s: the exchange computes", v.tag);
      expect(n, dut->pub_pdelay_ns_o, static_cast<uint32_t>(pdm.d));
      previous = dut->pub_pdelay_ns_o;
      snprintf(n, sizeof n, "%s: not a parser drop", v.tag);
      expect(n, dut->dbg_rx_drop_o, drops);
      snprintf(n, sizeof n, "%s: keeps capable", v.tag);
      expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
      computed++;
    }
    expect("every ignored-flag pdelay variant ran", computed, 3);
    refuse_bad_pdelay_frames_carrying_the_reserved_bit();
  }

  void refuse_bad_pdelay_frames_carrying_the_reserved_bit() {
    tx_seen = txf.size();
    std::vector<uint8_t> rq = wait_tx(0x2, 4000000);
    expect("7c: a request for the controls", rq.empty() ? 0 : 1, 1);
    if (rq.empty()) { pd_seen = txf.size(); pd_mode = PD_NORMAL; return; }
    const uint16_t seq = fld16(rq, 44);
    const size_t rqi = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rqi] == 0; k++) tick();
    const uint64_t t1 = txns[rqi];
    const uint64_t t2 = peer_ns(t1 + 300);
    const uint64_t t3 = t2 + 20000;
    const uint64_t t4 = t1 + 21200;
    pd0 = dut->pub_pdelay_ns_o;
    fl0 = dut->pub_flags_o;

    // (a) malformed: a 54-octet Pdelay_Resp declared and cut at 53, with
    // the reserved bit set. The parser refuses the frame and counts it
    const uint16_t drops = dut->dbg_rx_drop_o;
    Frame cut = ptp(0x3, seq, 0, 0x0208, 20, PEER_CID);
    cut.ts(t2); cut.u64(OUR_CID); cut.u16(OUR_PN);
    cut.b.resize(67);
    send_frame(cut.b, t4);
    run(2000);
    expect("reserved-bit cut Resp: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 1));
    unmoved("reserved-bit cut Resp");

    // (b) wrong identity: every other gate admits it, and NEAR_CID shares
    // OUR_CID's low half, so a compare narrowed to that half takes it
    resp(seq, PEER_CID, t2, t4, OUR_PN, NEAR_CID, 0x0208);
    rfu(seq, PEER_CID, t3, t4 + 1000, OUR_PN, OUR_CID, 0x0008);
    unmoved("reserved-bit Resp at a neighbour's identity");

    // (c) the legitimate response arms the pairing; a Follow_Up addressed
    // to another port of this clock is still not its partner
    resp(seq, PEER_CID, t2, t4, OUR_PN, OUR_CID, 0x0208);
    rfu(seq, PEER_CID, t3, t4 + 1100, FOREIGN_PN, OUR_CID, 0x0008);
    unmoved("reserved-bit Follow_Up at a foreign port");

    // (d) the pair that is wrong in nothing but those ignored bits still
    // computes, so none of the refusals above passed vacuously
    rfu(seq, PEER_CID, t3, t4 + 1200, OUR_PN, OUR_CID, 0x0008);
    model_exchange(t1, t2, t3, t4);
    expect("reserved-bit pair still computes", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
    expect("reserved-bit pair keeps capable", dut->pub_flags_o & FL_ASCAP,
           FL_ASCAP);
    pd_seen = txf.size();                  // the peer answers fresh ones only
    pd_mode = PD_NORMAL;
  }

  // ---- 8: worse announce -> stay master ---------------------------------
  void stay_master_against_a_worse_announce() {
    {
      Frame f = ptp(0xB, 9, 0, 0x0008, 42);
      for (int i = 0; i < 10; i++) f.u8(0);
      f.u16(0xFFC4); f.u8(0);
      f.u8(250); f.u32(OUR_CQ); f.u8(248);
      f.u64(0xAABBCCFFFE010203ull);
      f.u16(0); f.u8(0xA0);
      f.u16(0x0008); f.u16(8); f.u64(0xAABBCCFFFE010203ull);
      send_frame(f.b, 5000000);
      run_svc(6000);
    }
    expect("still master", dut->pub_flags_o & FL_AMGM, FL_AMGM);
    expect("gm still us", dut->pub_gm_id_o, OUR_CID);
    ANNQ8 =
        (0xFFC4ull << 48) | (250ull << 40)
        | (static_cast<uint64_t>(OUR_CQ) << 8) | 248ull;
    expect("annq published", dut->pub_annq_o, ANNQ8);
  }

  // ---- 8b: a BETTER announce in a foreign domain cannot move the GM ----
  // 802.1AS-2011 8.1: the gPTP domain number is 0; IEEE 1588-2008 9.5.1:
  // only messages whose domainNumber matches are accepted for processing.
  // priority1 1 wins BTCA outright in domain 0; in domain 5 it must never
  // reach the announce handler, whose FIRST act is publishing the raw
  // vector -- so pub_annq_o still holding phase 8's vector proves the
  // frame was refused before any state moved (FPGA-gPTP #6)
  void refuse_a_better_announce_in_a_foreign_domain() {
    uint16_t drops = dut->dbg_rx_drop_o;
    uint32_t flags = dut->pub_flags_o;
    Frame f = ptp(0xB, 11, 0, 0x0008, 30, 0x00A5A5FFFE000005ull);
    f.b[18] = 5;                                 // domainNumber, byte 4
    for (int i = 0; i < 10; i++) f.u8(0);
    f.u16(0xFFC4); f.u8(0);
    f.u8(1); f.u32(OUR_CQ); f.u8(248);
    f.u64(0x0000000000005555ull);
    f.u16(0); f.u8(0xA0);
    send_frame(f.b, 5500000);
    run_svc(6000);
    expect("foreign-domain announce: still master",
           dut->pub_flags_o & FL_AMGM, FL_AMGM);
    expect("foreign-domain announce: gm still us", dut->pub_gm_id_o, OUR_CID);
    expect("foreign-domain announce: parent still us", dut->pub_parent_id_o,
           OUR_CID);
    expect("foreign-domain announce: flags untouched", dut->pub_flags_o,
           flags);
    expect("foreign-domain announce: raw vector never published",
           dut->pub_annq_o, ANNQ8);
    expect("foreign-domain announce: dropped and counted",
           dut->dbg_rx_drop_o, static_cast<uint16_t>(drops + 1));
  }

  //! `parent_canary` false drops the parent check alone: an own-source probe
  //! names thisClock as its source, so even an admitted frame would leave
  //! thisClock the published parent, and no defect could fail that check.
  void refuse_probe(const char *tag, uint16_t seq, uint64_t gm,
                    uint16_t steps, uint64_t src,
                    const std::vector<uint64_t> &path, uint64_t rx,
                    bool parent_canary = true) {
    uint32_t flags0 = dut->pub_flags_o;
    uint64_t annq0 = dut->pub_annq_o;
    uint16_t drops0 = dut->dbg_rx_drop_o;
    send_announce(seq, 1, gm, steps, src, path, rx);
    char n[96];
    snprintf(n, 96, "%s: still master", tag);
    expect(n, dut->pub_flags_o & FL_AMGM, FL_AMGM);
    snprintf(n, 96, "%s: gm still us", tag);
    expect(n, dut->pub_gm_id_o, OUR_CID);
    if (parent_canary) {
      snprintf(n, 96, "%s: parent still us", tag);
      expect(n, dut->pub_parent_id_o, OUR_CID);
    }
    snprintf(n, 96, "%s: flags untouched", tag);
    expect(n, dut->pub_flags_o, flags0);
    snprintf(n, 96, "%s: raw vector never published", tag);
    expect(n, dut->pub_annq_o, annq0);
    snprintf(n, 96, "%s: parser-drop policy", tag);
    expect(n, dut->dbg_rx_drop_o, drops0);
  }

  // an adopt-control: a priority1-1 announce that MUST be adopted, then
  // the same announcer degrades below us, a parent update our own
  // vector then wins (10.3.5), and mastership returns at once. Each control
  // starts from mastership, so a TLV-less one keeps {thisClock} (#87)
  void adopt_control(const char *tag, uint16_t seq, uint64_t gm,
                     uint16_t steps, uint64_t src,
                     const std::vector<uint64_t> &path, uint64_t rx) {
    char n[96];
    const uint16_t drops0 = dut->dbg_rx_drop_o;
    send_announce(seq, 1, gm, steps, src, path, rx);
    snprintf(n, 96, "%s: adopted", tag);
    expect(n, dut->pub_gm_id_o, gm);
    snprintf(n, 96, "%s: announcer is the parent", tag);
    expect(n, dut->pub_parent_id_o, src);
    snprintf(n, 96, "%s: no longer master", tag);
    expect(n, dut->pub_flags_o & FL_AMGM, 0);
    const std::vector<uint64_t> served =
        path.empty() ? std::vector<uint64_t>{OUR_CID} : path_trace_of(path);
    snprintf(n, 96, "%s: raw path count", tag);
    expect(n, dut->pub_path_count_o, served.size());
    snprintf(n, 96, "%s: raw path head", tag);
    expect(n, pub_path_head(), served[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      const uint64_t want = (k + 1 < served.size()) ? served[k + 1] : 0;
      snprintf(n, 96, "%s: raw path tail %u", tag, k + 1);
      expect(n, pub_path_tail(k), want);
    }
    snprintf(n, 96, "%s: parser accepts", tag);
    expect(n, dut->dbg_rx_drop_o, drops0);
    send_announce(static_cast<uint16_t>(seq + 1), 250, gm, steps, src, path,
                  rx + 100000);
    snprintf(n, 96, "%s: degraded parent yields", tag);
    expect(n, dut->pub_flags_o & 3, FL_PRESENT | FL_AMGM);
    snprintf(n, 96, "%s: gm is us again", tag);
    expect(n, dut->pub_gm_id_o, OUR_CID);
    snprintf(n, 96, "%s: degraded frame parser accepts", tag);
    expect(n, dut->dbg_rx_drop_o, drops0);
  }

  // ---- 8c..8m: 802.1AS-2011 10.3.10.2.1 qualifyAnnounce -----------------
  // every probe carries priority1 1, which wins BTCA outright (phase 9
  // adopts priority1 100), so the only way the plane stays master is the
  // qualification refusing the frame before the compare. The handler's
  // first write is the raw vector publish, so pub_annq_o holding proves
  // nothing moved; the parser accepted every frame, so the drop counter
  // must NOT move either. The order is deliberate: accepted frames
  // alternate between the two message banks, and the boundary control
  // lands two frames after the [foreign, OUR_CID] probe, in the bank
  // whose word 17 still holds our identity: only a walk reading past
  // the hop count can see it (FPGA-gPTP #7)
  void refuse_unqualified_announces_and_admit_the_controls() {
    const uint64_t PEER2 = 0x0080E1FFFE445566ull;
    // #88: a), b) and c) on paths whose count differs from stepsRemoved+1,
    // which the parser now admits, so the microcode alone must refuse them.
    // Each leads its own kind, so removing that rule moves this plane first.
    const uint64_t GM_R = 0x00F4F4FFFE000001ull;
    refuse_probe("#88 own source, one entry, stepsRemoved 3", 46, GM_R, 3,
                 OUR_CID, {GM_R}, 5520000, false);
    refuse_probe("#88 stepsRemoved 255, one entry", 47, GM_R, 255, PEER2,
                 {GM_R}, 5540000);
    refuse_probe("#88 short loop, stepsRemoved 5", 48, GM_R, 5, PEER2,
                 {GM_R, OUR_CID}, 5560000);
    // 8c: (a) sent by this time-aware system: our own clockIdentity as
    // the source, a foreign MAC (a reflected or forged frame)
    refuse_probe("own-source announce", 12, 0x0000000000002222ull, 0,
                 OUR_CID, {0x0000000000002222ull}, 5600000);
    // 8d: (b) stepsRemoved 255 (IEEE 1588-2008 9.3.2.5 d)
    refuse_probe("stepsRemoved-255 announce", 13, 0x0000000000002222ull, 255,
                 PEER2, {}, 5700000);
    // 8g: (c) the FIRST nonzero incoming PathTrace after reset, beyond the
    // cap: twelve hops, ours the fourth. The parser publishes deferred count
    // word 12 on the event edge; an enqueue snapshot without write-through
    // sees reset-stale zero and wrongly admits this frame. The true count
    // reports twelve, the bank holds eight, and the walk must still see us.
    {
      std::vector<uint64_t> path;
      for (int i = 0; i < 12; i++) path.push_back(0x6000 + i);
      path[9] = OUR_CID;
      refuse_probe("deep-trace loop announce", 16, 0x0000000000006000ull, 11,
                   PEER2, path, 5800000);
    }
    // 8f: (c) at the bank's cap: eight hops, ours the eighth
    {
      std::vector<uint64_t> path;
      for (int i = 0; i < 7; i++) path.push_back(0x5000 + i);
      path.push_back(OUR_CID);
      refuse_probe("eighth-hop loop announce", 15, 0x0000000000005000ull, 7,
                   PEER2, path, 5900000);
    }
    // 8i: (c) at the FIRST hop, the one loop an end station meets without
    // forgery: our own Announce as grandmaster returned through a bridge
    // (the bridge's source identity, so (a) does not fire; pathSequence[0]
    // is us, the bridge behind it). A walk reading the next bank word
    // would miss it
    refuse_probe("first-hop loop announce", 19, OUR_CID, 1,
                 PEER2, {OUR_CID, 0x0000000000007777ull}, 6000000);
    // 8j: (c) a single-hop trace that is us, the grandmaster field ours too
    refuse_probe("single-hop loop announce", 20, OUR_CID, 0, PEER2,
                 {OUR_CID}, 6100000);
    // 8e: (c) our identity as the second hop of a two-hop path trace
    // (the parent campaign's probe shape); this frame leaves our
    // identity in word 17 of its bank for the boundary control below
    refuse_probe("path-trace-loop announce", 14, 0x0000000000003333ull, 1,
                 PEER2, {0x0000000000003333ull, OUR_CID}, 6200000);
    // 8m: (b) above 255: 0x0100, which a byte-wide compare would admit
    refuse_probe("stepsRemoved-0x0100 announce", 21, 0x0000000000002222ull,
                 0x0100, PEER2, {}, 6300000);
    // 8h: the largest PathTrace that fits the declared untagged Ethernet
    // payload (messageLength 1500) remains valid. Publication clamps to
    // eight, but qualification has examined all 179 identities.
    const uint64_t GMQ = 0x00D1D1FFFE000004ull;
    const uint64_t SRCQ = 0x00D1D1FFFE000005ull;
    std::vector<uint64_t> max_path = {GMQ};
    for (unsigned i = 1; i < 178; i++)
      max_path.push_back(0x00D1000000000000ull + i);
    max_path.push_back(SRCQ);
    adopt_control("boundary-clean announce", 17, GMQ, 178, SRCQ, max_path,
                  6400000);
    // 8m: (b) the field's maximum
    refuse_probe("stepsRemoved-0xFFFF announce", 22, 0x0000000000002222ull,
                 0xFFFF, PEER2, {}, 6600000);
    // 8k, 8l: the identity compares are 64 bits wide. Two adopt-controls
    // whose source clockIdentity and whose first hop each differ from
    // ours in ONE 32-bit half only (8k: the source in the high half, the
    // hop in the low half; 8l: the other way round): a compare narrowed
    // to either half would refuse a legitimate master
    adopt_control("half-identity control A", 23, 0x00D2D2FFFE000006ull, 1,
                  OUR_CID ^ (1ull << 40),
                  {0x00D2D2FFFE000006ull, OUR_CID ^ 1ull}, 6700000);
    adopt_control("half-identity control B", 25, 0x00D3D3FFFE000007ull, 1,
                  OUR_CID ^ 1ull,
                  {0x00D3D3FFFE000007ull, OUR_CID ^ (1ull << 40)}, 6900000);
    // A competing fixed Announce without PathTrace is otherwise qualified.
    // 802.1AS-2011 10.3.10.2.1 d) then writes no pathTrace, so the
    // {thisClock} mastership left stays (10.3.12.1.4 i), #87): it must not
    // fabricate `[GM]`, publish the empty sequence, or retain the preceding
    // half-identity control, whose degrade handed mastership back.
    adopt_control("TLV-less competition control", 27,
                  0x00D4D4FFFE000008ull, 0,
                  0x00D4D4FFFE000009ull, {}, 7100000);
  }

  // ---- 8n: #85, the published path is the received one plus thisClock --
  //! Each probe wins BTCA outright from mastership with priority1 1, is
  //! graded against the pathTrace written out literally below, then
  //! degrades below us so mastership returns, as adopt_control does.
  void append_thisclock_to_each_received_path() {
    const uint64_t GM_D = 0x00E5E5FFFE000001ull;
    take_and_grade_a_path("#85 direct grandmaster", 30, GM_D, 0, GM_D,
                          {GM_D}, {GM_D, OUR_CID}, 7300000);
    const uint64_t GM_M = 0x00E6E6FFFE000001ull;
    const uint64_t B1 = 0x00E6E6FFFE0000B1ull;
    const uint64_t B2 = 0x00E6E6FFFE0000B2ull;
    const uint64_t B3 = 0x00E6E6FFFE0000B3ull;
    const uint64_t SRC_M = 0x00E6E6FFFE0000C4ull;
    take_and_grade_a_path("#85 multi-hop grandmaster", 32, GM_M, 4, SRC_M,
                          {GM_M, B1, B2, B3, SRC_M},
                          {GM_M, B1, B2, B3, SRC_M, OUR_CID}, 7500000);
    const uint64_t GM_7 = 0x00E7E7FFFE000001ull;
    const std::vector<uint64_t> seven = {GM_7, GM_7 + 1, GM_7 + 2, GM_7 + 3,
                                         GM_7 + 4, GM_7 + 5, GM_7 + 6};
    take_and_grade_a_path("#85 seven received entries", 34, GM_7, 6,
                          GM_7 + 6, seven,
                          {GM_7, GM_7 + 1, GM_7 + 2, GM_7 + 3, GM_7 + 4,
                           GM_7 + 5, GM_7 + 6, OUR_CID}, 7700000);
    const uint64_t GM_8 = 0x00E8E8FFFE000001ull;
    const std::vector<uint64_t> eight = {GM_8, GM_8 + 1, GM_8 + 2, GM_8 + 3,
                                         GM_8 + 4, GM_8 + 5, GM_8 + 6,
                                         GM_8 + 7};
    take_and_grade_a_path("#85 eight received entries", 36, GM_8, 7,
                          GM_8 + 7, eight, eight, 7900000);
    // #87: no TLV, so the {thisClock} the last degrade left stays
    const uint64_t GM_0 = 0x00E9E9FFFE000001ull;
    take_and_grade_a_path("#85 absent path", 38, GM_0, 0, GM_0, {}, {OUR_CID},
                          8100000);
    // #88: an empty pathSequence is qualified; d) appends thisClock to it
    const uint64_t GM_E = 0x00EAEAFFFE000001ull;
    take_and_grade_a_path("#88 empty path", 46, GM_E, 0, GM_E, {}, {OUR_CID},
                          8150000, true);
  }

  //! One 8n probe: `received` on the wire, `want` the published pathTrace.
  //! An empty `received` omits the TLV unless `empty_tlv` sends it empty.
  void take_and_grade_a_path(const char *tag, uint16_t seq, uint64_t gm,
                             uint16_t steps, uint64_t src,
                             const std::vector<uint64_t> &received,
                             const std::vector<uint64_t> &want, uint64_t rx,
                             bool empty_tlv = false) {
    char n[112];
    const size_t c0 = commit_snaps.size();
    send_announce(seq, 1, gm, steps, src, received, rx, empty_tlv);
    snprintf(n, sizeof n, "%s: elected", tag);
    expect(n, dut->pub_gm_id_o, gm);
    snprintf(n, sizeof n, "%s: count", tag);
    expect(n, dut->pub_path_count_o, want.size());
    snprintf(n, sizeof n, "%s: head", tag);
    expect(n, pub_path_head(), want[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      snprintf(n, sizeof n, "%s: tail %u", tag, k + 1);
      expect(n, pub_path_tail(k), k + 1 < want.size() ? want[k + 1] : 0);
    }
    const PubSnap *s = first_commit_since(c0);
    snprintf(n, sizeof n, "%s: its commit names the grandmaster and path", tag);
    expect(n, s && s->gm == gm && committed_path_is(*s, want), 1);
    send_announce(static_cast<uint16_t>(seq + 1), 250, gm, steps, src,
                  received, rx + 100000, empty_tlv);
    snprintf(n, sizeof n, "%s: the degraded grandmaster yields", tag);
    expect(n, dut->pub_gm_id_o == OUR_CID && (dut->pub_flags_o & FL_AMGM), 1);
  }

  // ---- 8o: #88, neither the path count nor its head disqualifies --------
  //! 802.1AS-2011 10.3.10.2.1 disqualifies an Announce only by its a) to c);
  //! N = stepsRemoved+1 is a NOTE to 10.5.3.3.4, and d) copies pathSequence
  //! as received. Every path below has a count other than stepsRemoved+1.
  //! A better grandmaster is elected and its path published from its
  //! received head, plus thisClock. a), b) and c) on such paths open phase
  //! 8c..8m; the issue's two shapes are phase 43.
  void defer_whatever_the_path_count() {
    // shorter, then longer, than stepsRemoved+1
    const uint64_t GM_T = 0x00F2F2FFFE000001ull;
    const uint64_t T1 = 0x00F2F2FFFE0000B1ull;
    take_and_grade_a_path("#88 two entries, stepsRemoved 5", 42, GM_T, 5, T1,
                          {GM_T, T1}, {GM_T, T1, OUR_CID}, 8500000);
    const uint64_t GM_L = 0x00F3F3FFFE000001ull;
    const uint64_t L1 = 0x00F3F3FFFE0000B1ull;
    const uint64_t L2 = 0x00F3F3FFFE0000C2ull;
    take_and_grade_a_path("#88 three entries, stepsRemoved 0", 44, GM_L, 0,
                          L2, {GM_L, L1, L2}, {GM_L, L1, L2, OUR_CID},
                          8700000);
  }

  //! One phase 43 issue shape: priority1 247 against our 248 from
  //! mastership. The plane elects the peer, publishes `path` from its
  //! received head plus thisClock in one commit, and stops its own Announce
  //! cadence for a whole interval; the degraded grandmaster then hands
  //! mastership back.
  void defer_to_a_better_grandmaster(const char *tag, uint16_t seq,
                                     uint64_t gm, uint16_t steps, uint64_t src,
                                     const std::vector<uint64_t> &path) {
    char n[112];
    const std::vector<uint64_t> want = path_trace_of(path);
    const size_t c0 = commit_snaps.size();
    const uint16_t d0 = dut->dbg_rx_drop_o;
    send_announce(seq, 247, gm, steps, src, path, phc() + 100);
    snprintf(n, sizeof n, "%s: elected", tag);
    expect(n, dut->pub_gm_id_o, gm);
    snprintf(n, sizeof n, "%s: parent", tag);
    expect(n, dut->pub_parent_id_o, src);
    snprintf(n, sizeof n, "%s: no longer master", tag);
    expect(n, dut->pub_flags_o & FL_AMGM, 0);
    snprintf(n, sizeof n, "%s: count", tag);
    expect(n, dut->pub_path_count_o, want.size());
    snprintf(n, sizeof n, "%s: entry 0 is the received head", tag);
    expect(n, pub_path_head(), path[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      snprintf(n, sizeof n, "%s: tail %u", tag, k + 1);
      expect(n, pub_path_tail(k), k + 1 < want.size() ? want[k + 1] : 0);
    }
    const PubSnap *s = first_commit_since(c0);
    snprintf(n, sizeof n, "%s: its commit names the grandmaster and path", tag);
    expect(n, s && s->gm == gm && committed_path_is(*s, want), 1);
    snprintf(n, sizeof n, "%s: parser accepts", tag);
    expect(n, dut->dbg_rx_drop_o, d0);
    run_svc(20000);                              // drain anything in flight
    const size_t before = txf.size();
    // 1.125 s, a whole interval: the parent's usable Sync every 125 ms
    for (int k = 0; k < 9; k++)
      s39_interval(SyncShape::usable, 250000, false, 1000, src);
    int anns = 0;
    for (size_t i = before; i < txf.size(); i++)
      if (type_of(txf[i]) == 0xB) anns++;
    snprintf(n, sizeof n, "%s: no Announce for one interval", tag);
    expect(n, anns, 0);
    send_announce(static_cast<uint16_t>(seq + 1), 250, gm, steps, src, path,
                  phc() + 100);
    snprintf(n, sizeof n, "%s: the degraded grandmaster yields", tag);
    expect(n, dut->pub_gm_id_o == OUR_CID && (dut->pub_flags_o & FL_AMGM), 1);
  }

  // ---- 8p: #87, no TLV leaves pathTrace as it was -----------------------
  //! 802.1AS-2011 10.3.10.2.1 d) writes pathTrace only from a present path
  //! trace TLV. From mastership, G1 is elected with its path; a better G2
  //! without a TLV is elected and G1's path stays, G1 at entry 0. G2's own
  //! empty TLV then makes pathTrace {thisClock}, its path headed elsewhere
  //! publishes that head at entry 0, and its TLV-less refresh keeps it. G2
  //! degrades and the mastership commit carries {thisClock} (10.3.12.1.4 i).
  void keep_the_previous_path_without_a_tlv() {
    const uint64_t G1 = 0x00F6F6FFFE000001ull;
    const uint64_t G1_B = 0x00F6F6FFFE0000B1ull;
    const uint64_t G1_S = 0x00F6F6FFFE0000C1ull;
    const uint64_t G2 = 0x00F7F7FFFE000001ull;
    const uint64_t G2_S = 0x00F7F7FFFE0000C1ull;
    const uint64_t G2_X = 0x00F7F7FFFE0000A1ull;
    const std::vector<uint64_t> g1_path = {G1, G1_B, G1_S, OUR_CID};
    grade_the_published_path("#87 G1 elected", G1, G1_S, g1_path,
                             [&] { send_announce(54, 10, G1, 2, G1_S,
                                                 {G1, G1_B, G1_S}, 8800000); });
    grade_the_published_path("#87 G1 to G2 without a TLV", G2, G2_S, g1_path,
                             [&] { send_announce(55, 5, G2, 1, G2_S, {},
                                                 8850000); });
    grade_the_published_path("#88 empty path from the parent", G2, G2_S,
                             {OUR_CID},
                             [&] { send_announce(56, 5, G2, 1, G2_S, {},
                                                 8900000, true); },
                             true);
    const std::vector<uint64_t> x_path = {G2_X, G2_S, OUR_CID};
    grade_the_published_path("#88 parent path headed elsewhere", G2, G2_S,
                             x_path,
                             [&] { send_announce(57, 5, G2, 1, G2_S,
                                                 {G2_X, G2_S}, 8950000); },
                             true);
    grade_the_published_path("#87 parent refresh without a TLV", G2, G2_S,
                             x_path,
                             [&] { send_announce(58, 5, G2, 1, G2_S, {},
                                                 9000000); });
    send_announce(59, 250, G2, 1, G2_S, {}, 9050000);
    expect("#87 the degraded G2 yields",
           dut->pub_gm_id_o == OUR_CID && (dut->pub_flags_o & FL_AMGM), 1);
    expect("#87 the degraded G2 yields with {thisClock}",
           dut->pub_path_count_o == 1 && pub_path_head() == OUR_CID, 1);
  }

  //! One 8p step: `step` sends its Announce, then the plane
  //! publishes `gm`, `parent` and exactly `path` from entry 0, in a commit
  //! that carries them together. `parser_canary` also grades no parser drop,
  //! for the #88 shapes the parser once refused.
  template <typename Step>
  void grade_the_published_path(const char *tag, uint64_t gm, uint64_t parent,
                                const std::vector<uint64_t> &path, Step step,
                                bool parser_canary = false) {
    char n[112];
    const size_t c0 = commit_snaps.size();
    const uint16_t d0 = dut->dbg_rx_drop_o;
    step();
    snprintf(n, sizeof n, "%s: elected", tag);
    expect(n, dut->pub_gm_id_o, gm);
    snprintf(n, sizeof n, "%s: parent", tag);
    expect(n, dut->pub_parent_id_o, parent);
    snprintf(n, sizeof n, "%s: count", tag);
    expect(n, dut->pub_path_count_o, path.size());
    snprintf(n, sizeof n, "%s: head", tag);
    expect(n, pub_path_head(), path[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      snprintf(n, sizeof n, "%s: tail %u", tag, k + 1);
      expect(n, pub_path_tail(k), k + 1 < path.size() ? path[k + 1] : 0);
    }
    const PubSnap *s = last_commit_since(c0);
    snprintf(n, sizeof n, "%s: its commit names the grandmaster and path", tag);
    expect(n, s && s->gm == gm && committed_path_is(*s, path), 1);
    if (parser_canary) {
      snprintf(n, sizeof n, "%s: parser accepts", tag);
      expect(n, dut->dbg_rx_drop_o, d0);
    }
  }

  // ---- 8q: #116, an Announce cut at its priority word keeps nothing reserved --
  //! The parser writes an Announce's priority word, bank word 8, on the
  //! clock after the priority2 octet, frame index 66, and that write
  //! reserves the engine's one frozen Announce context. A frame cut to 67
  //! octets ends one clock before that write; one cut to 68 octets ends on
  //! the same clock. Both are short of the 78 octets that a 64-octet
  //! Announce (802.1AS-2011 Table 10-7) takes with its Ethernet header, so
  //! the parser refuses them and raises no event. The context must still be
  //! released: while it is held, the engine drops every Announce, and BMCA
  //! never adopts a better master again (10.3.10.2.1, 10.3.11). Each case
  //! starts from mastership, sends a better master's Announce cut to each of
  //! its lengths and then whole, and ends with that master degraded, as
  //! adopt_control's controls do.
  void adopt_after_an_announce_cut_at_its_priority_word() {
    const uint64_t GM_Q = 0x00F9F9FFFE000001ull;
    adopt_after_cut_copies("#116 67 octets", 60, GM_Q, {67}, 9100000);
    adopt_after_cut_copies("#116 68 octets", 62, GM_Q, {68}, 9300000);
    adopt_after_cut_copies("#116 67 and 68 octets", 64, GM_Q, {67, 68},
                           9500000);
  }

  //! One 8q case. The directly attached grandmaster `gm` announces with
  //! priority1 1, which wins outright. Each copy cut to one of `cuts`
  //! octets is one parser drop and runs no Announce handler, whose first
  //! act is to publish the raw vector. Then the whole Announce must reach
  //! the event queue and be adopted.
  void adopt_after_cut_copies(const char *tag, uint16_t seq, uint64_t gm,
                              const std::vector<size_t> &cuts, uint64_t rx) {
    char n[96];
    for (size_t len : cuts) {
      Frame cut = announce_frame(seq, 1, gm, 0, gm, {gm});
      cut.b.resize(len);
      const uint16_t d0 = dut->dbg_rx_drop_o;
      const uint64_t annq0 = dut->pub_annq_o;
      send_frame(cut.b, rx);
      run_svc(6000);
      snprintf(n, sizeof n, "%s: the %zu-octet copy is one parser drop", tag,
               len);
      expect(n, dut->dbg_rx_drop_o, static_cast<uint16_t>(d0 + 1));
      snprintf(n, sizeof n, "%s: the %zu-octet copy publishes no vector", tag,
               len);
      expect(n, dut->pub_annq_o, annq0);
    }
    const uint16_t e0 = dut->dbg_ev_drop_o;
    adopt_control(tag, seq, gm, 0, gm, {gm}, rx);
    snprintf(n, sizeof n, "%s: the engine drops no Announce", tag);
    expect(n, dut->dbg_ev_drop_o, e0);
  }

  //! 8q's other side. Every captured frame arms the context release at its
  //! EOF, so the capture flag is all that keeps a chaser, a frame that
  //! started while the context was owned, from arming it too. A chaser's
  //! release would free the context three clocks after its EOF while the
  //! owner still waits in the queue, and the next Announce would then be
  //! captured over the owner's frozen context and commit as well: the mixed
  //! epoch the context exists to prevent (802.1AS-2011 10.3.10.2.1,
  //! 10.3.11). From mastership, with dispatch stalled behind a Pdelay
  //! response as in the overload phase, owner A is queued, chaser B follows
  //! it at once, and Announce D follows B after a gap longer than that
  //! countdown. Each comes from a different better master. Only A may be
  //! adopted; B and D are both counted drops, and no commit names D's
  //! grandmaster. A then degrades, as adopt_control's controls do.
  void hold_the_owner_s_context_past_a_chaser() {
    const uint64_t GM_A = 0x00FAFAFFFE00000Aull;
    const uint64_t GM_B = 0x00FAFAFFFE00000Bull;
    const uint64_t GM_D = 0x00FAFAFFFE00000Dull;
    //! longer than the three-clock release countdown (ann_fin_wait_r)
    constexpr uint64_t CHASER_GAP = 40;
    const uint16_t evd0 = dut->dbg_ev_drop_o;
    dut->tx_ready_i = 0;
    Frame q = ptp(0x2, 0x6D6D, 0, 0x0000, 20, PEER_CID);
    q.u64(0); q.u16(0); q.ts(0); q.b.resize(68);
    send_frame(q.b, phc() + 100);
    run(2000);  // response serializer is now non-idle and holds dispatch
    enqueue_announce(66, 1, GM_A, 0, GM_A, {GM_A}, phc() + 200);
    enqueue_announce(67, 1, GM_B, 0, GM_B, {GM_B}, phc() + 300);
    run(CHASER_GAP);
    enqueue_announce(68, 1, GM_D, 0, GM_D, {GM_D}, phc() + 400);
    const size_t c0 = commit_snaps.size();
    dut->tx_ready_i = 1;
    run(30000);
    expect("#116 a chaser, then a late Announce: both are counted drops",
           dut->dbg_ev_drop_o, static_cast<uint16_t>(evd0 + 2));
    expect("#116 a chaser, then a late Announce: the owner is adopted",
           dut->pub_gm_id_o, GM_A);
    bool d_committed = false;
    for (size_t k = c0; k < commit_snaps.size(); k++)
      d_committed |= commit_snaps[k].gm == GM_D;
    expect("#116 a chaser, then a late Announce: the late one never commits",
           d_committed, 0);
    send_announce(69, 250, GM_A, 0, GM_A, {GM_A}, phc() + 500);
    expect("#116 a chaser, then a late Announce: the degraded owner yields",
           dut->pub_gm_id_o == OUR_CID && (dut->pub_flags_o & FL_AMGM), 1);
  }

  // ---- 9: better announce -> adopt, sync stops --------------------------
  // a rogue Sync heard while still master would leave a stale ingress
  // stamp; adopt must void it so it cannot pair with a post-adopt FU
  void adopt_a_better_announce_and_hold_its_path() {
    {
      Frame f = ptp(0x0, 0x0101, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, 19000000000ull);
      run(2000);
    }
    GMID = 0x00AACCFFFE010203ull;
    const uint64_t PATH_A1 = 0x001122FFFE000011ull;
    const uint64_t PATH_A2 = 0x001122FFFE000022ull;
    const std::vector<uint64_t> PATH_A = {GMID, PATH_A1, PATH_A2, PEER_CID};
    send_announce(10, 100, GMID, 3, PEER_CID, PATH_A, 6000000);
    expect("adopted", dut->pub_flags_o & 3, FL_PRESENT);
    expect("adopt keeps capable", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    expect("gm is theirs", dut->pub_gm_id_o, GMID);
    expect("adopt publishes complete path count", dut->pub_path_count_o, 5);
    expect("adopt publishes path head", pub_path_head(), GMID);
    expect("adopt publishes path tail 1", pub_path_tail(0), PATH_A1);
    expect("adopt publishes path tail 2", pub_path_tail(1), PATH_A2);
    expect("adopt publishes path tail 3", pub_path_tail(2), PEER_CID);
    expect("adopt appends thisClock as path tail 4", pub_path_tail(3), OUR_CID);
    for (unsigned k = 4; k < PATH_TAIL_SLOTS; k++) {
      char n[64]; snprintf(n, sizeof(n), "adopt clears inactive tail %u", k);
      expect(n, pub_path_tail(k), 0);
    }

    // `they_win` is reachable even when this current Announce loses to the
    // already-selected best. Its path B must not replace path A merely because
    // the handler re-commits the retained best GM/parent publication.
    WORSE_GM = 0x00BBCCFFFE000099ull;
    WORSE_SRC = 0x00BBCCFFFE000088ull;
    PATH_B1 = 0x00BBCCFFFE000077ull;
    const uint64_t commits_before_worse = commits_seen;
    send_announce(11, 200, WORSE_GM, 1, WORSE_SRC,
                  {WORSE_GM, PATH_B1}, 6100000);
    expect("worse announce retains selected GM", dut->pub_gm_id_o, GMID);
    expect("worse announce retains selected parent", dut->pub_parent_id_o,
           PEER_CID);
    expect("worse announce reaches a commit", commits_seen,
           commits_before_worse + 1);
    expect("worse announce retains path A count", dut->pub_path_count_o, 5);
    expect("worse announce retains path A head", pub_path_head(), GMID);
    expect("worse announce retains path A tail 1", pub_path_tail(0), PATH_A1);
    expect("worse announce retains path A tail 2", pub_path_tail(1), PATH_A2);
    expect("worse announce retains path A tail 3", pub_path_tail(2), PEER_CID);
    expect("worse announce retains path A tail 4", pub_path_tail(3), OUR_CID);

    // The same losing contest with no PathTrace reports an absent TLV for the
    // current frame, but never executes BTCA `take`. The common `they_win`
    // COMMIT must therefore republish the complete already-selected nonzero
    // tuple, not stage zero or clear any tail from the unrelated candidate.
    const uint64_t commits_before_worse_tlvless = commits_seen;
    const uint16_t drops_before_worse_tlvless = dut->dbg_rx_drop_o;
    send_announce(0xA090, 200, WORSE_GM, 0, WORSE_SRC, {}, 6150000);
    expect("worse TLV-less announce reaches one retained-state commit",
           commits_seen, commits_before_worse_tlvless + 1);
    expect("worse TLV-less announce retains selected GM",
           dut->pub_gm_id_o, GMID);
    expect("worse TLV-less announce retains selected parent",
           dut->pub_parent_id_o, PEER_CID);
    expect("worse TLV-less announce retains path A count",
           dut->pub_path_count_o, 5);
    expect("worse TLV-less announce retains path A head",
           pub_path_head(), GMID);
    expect("worse TLV-less announce retains path A tail 1",
           pub_path_tail(0), PATH_A1);
    expect("worse TLV-less announce retains path A tail 2",
           pub_path_tail(1), PATH_A2);
    expect("worse TLV-less announce retains path A tail 3",
           pub_path_tail(2), PEER_CID);
    expect("worse TLV-less announce retains path A tail 4",
           pub_path_tail(3), OUR_CID);
    for (unsigned k = 4; k < PATH_TAIL_SLOTS; k++) {
      char n[88]; snprintf(n, sizeof n,
                           "worse TLV-less announce retains zero tail %u", k + 1);
      expect(n, pub_path_tail(k), 0);
    }
    expect("worse TLV-less announce parser accepts", dut->dbg_rx_drop_o,
           drops_before_worse_tlvless);
  }

  void clamp_a_deep_path_and_take_a_parent_refresh() {
    // The parser retains only eight identities but reports the true deeper
    // count. The public contract is explicitly bounded: preserve the first
    // eight entries, expose count eight, and never leak the unretained suffix.
    std::vector<uint64_t> PATH_DEEP = {GMID};
    for (unsigned k = 1; k < 11; k++)
      PATH_DEEP.push_back(0x00D000FFFE000000ull + k);
    PATH_DEEP.push_back(PEER_CID);
    send_announce(12, 100, GMID, 11, PEER_CID, PATH_DEEP, 6200000);
    expect("deep parent path clamps to eight", dut->pub_path_count_o, 8);
    expect("deep path retains its head", pub_path_head(), PATH_DEEP[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      char n[72]; snprintf(n, sizeof(n), "deep path retains tail %u", k + 1);
      expect(n, pub_path_tail(k), PATH_DEEP[k + 1]);
    }

    // A current-parent refresh is an unconditional BTCA take. Its shorter path
    // becomes the new selected snapshot and clears every inactive deep slot.
    PATH_C1 = 0x00CCD0FFFE000033ull;
    const std::vector<uint64_t> PATH_C = {GMID, PATH_C1, PEER_CID};
    send_announce(13, 100, GMID, 2, PEER_CID, PATH_C, 6300000);
    expect("parent refresh publishes path C count", dut->pub_path_count_o, 4);
    expect("parent refresh publishes path C head", pub_path_head(), GMID);
    expect("parent refresh publishes path C tail 1", pub_path_tail(0), PATH_C1);
    expect("parent refresh publishes path C tail 2", pub_path_tail(1), PEER_CID);
    expect("parent refresh appends thisClock", pub_path_tail(2), OUR_CID);
    for (unsigned k = 3; k < PATH_TAIL_SLOTS; k++) {
      char n[72]; snprintf(n, sizeof(n), "parent refresh clears old tail %u", k);
      expect(n, pub_path_tail(k), 0);
    }
  }

  Frame ann_wire(uint16_t seq, uint16_t steps,
                 const std::vector<uint64_t> &path) {
    const uint16_t suffix = path.empty() ? 0 :
                            static_cast<uint16_t>(4 + 8 * path.size());
    Frame a = ptp(0xB, seq, 0, 0x0008,
                  static_cast<uint16_t>(30 + suffix), PEER_CID);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(100); a.u32(OUR_CQ); a.u8(248);
    a.u64(GMID); a.u16(steps); a.u8(0xA0);
    if (!path.empty()) {
      a.u16(0x0008); a.u16(static_cast<uint16_t>(8 * path.size()));
      for (uint64_t hop : path) a.u64(hop);
    }
    return a;
  }

  void seal_ann_wire(Frame &a) {
    const uint16_t n = static_cast<uint16_t>(a.b.size() - 14);
    a.b[16] = static_cast<uint8_t>(n >> 8); a.b[17] = static_cast<uint8_t>(n);
  }

  void append_ann_tlv(Frame &a, uint16_t type,
                      const std::vector<uint8_t> &value) {
    a.u16(type); a.u16(static_cast<uint16_t>(value.size()));
    for (uint8_t b : value) a.u8(b);
    seal_ann_wire(a);
  }

  void append_ann_path(Frame &a, const std::vector<uint64_t> &path) {
    a.u16(0x0008); a.u16(static_cast<uint16_t>(8 * path.size()));
    for (uint64_t hop : path) a.u64(hop);
    seal_ann_wire(a);
  }

  void malformed_ann(const char *tag, Frame a, uint64_t rx) {
    const size_t c0 = commit_snaps.size();
    const uint16_t d0 = dut->dbg_rx_drop_o;
    const uint64_t gm0 = dut->pub_gm_id_o;
    const uint64_t parent0 = dut->pub_parent_id_o;
    const uint8_t count0 = dut->pub_path_count_o;
    const uint64_t tail0 = pub_path_tail(0);
    send_frame(a.b, rx); run_svc(6000);
    char n[96];
    snprintf(n, sizeof n, "%s: no commit", tag);
    expect(n, commit_snaps.size(), c0);
    snprintf(n, sizeof n, "%s: one parser drop", tag);
    expect(n, dut->dbg_rx_drop_o, static_cast<uint16_t>(d0 + 1));
    snprintf(n, sizeof n, "%s: GM unchanged", tag);
    expect(n, dut->pub_gm_id_o, gm0);
    snprintf(n, sizeof n, "%s: parent unchanged", tag);
    expect(n, dut->pub_parent_id_o, parent0);
    snprintf(n, sizeof n, "%s: count unchanged", tag);
    expect(n, dut->pub_path_count_o, count0);
    snprintf(n, sizeof n, "%s: tail unchanged", tag);
    expect(n, pub_path_tail(0), tail0);
  }

  // The selected-state boundary is the declared PTP message, not whatever
  // bytes happen to follow physically. A fixed Announce without PathTrace is
  // valid; from the current parent it runs BTCA `take`, yet without a TLV
  // 802.1AS-2011 10.3.10.2.1 d) writes no pathTrace, so the selected path
  // stays whole (#87). A declared suffix must instead contain complete TLVs,
  // a PathTrace among them identity-aligned, whose N need not be
  // stepsRemoved+1 and whose head need not be the grandmaster (#88, phase
  // 8o). Every malformed shape below targets the current parent, so
  // accepting it would unconditionally run BTCA `take`; no-commit plus a
  // counted parser refusal are the oracles.
  void walk_past_an_unknown_tlv_to_a_later_path_trace() {
    // A complete unknown TLV is ignored, but the walker must continue to a
    // later PathTrace. Both shapes target the current parent and therefore bind
    // the selected raw publication, not merely parser event generation.
    {
      const size_t c0 = commit_snaps.size();
      const uint16_t d0 = dut->dbg_rx_drop_o;
      Frame a = ann_wire(0xA0E0, 0, {});
      append_ann_tlv(a, 0x1234, {0xAA, 0x55});
      send_frame(a.b, 6330000); run_svc(6000);
      expect("unknown-only current parent: one commit",
             commit_snaps.size(), c0 + 1);
      // #87: path C, which the parent refresh above published, stays
      const std::vector<uint64_t> kept = {GMID, PATH_C1, PEER_CID, OUR_CID};
      expect("unknown-only current parent: keeps the previous count",
             dut->pub_path_count_o, kept.size());
      expect("unknown-only current parent: keeps the previous head",
             pub_path_head(), kept[0]);
      for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
        char n[80]; snprintf(n, sizeof n,
                             "unknown-only current parent: keeps tail %u", k + 1);
        expect(n, pub_path_tail(k), k + 1 < kept.size() ? kept[k + 1] : 0);
      }
      expect("unknown-only current parent: parser accepts",
             dut->dbg_rx_drop_o, d0);
    }
    const uint64_t PATH_U1 = 0x00CCDDFFFE000044ull;
    {
      const size_t c0 = commit_snaps.size();
      const uint16_t d0 = dut->dbg_rx_drop_o;
      Frame a = ann_wire(0xA0E1, 2, {});
      append_ann_tlv(a, 0x1234, {0x11, 0x22});
      append_ann_path(a, {GMID, PATH_U1, PEER_CID});
      send_frame(a.b, 6335000); run_svc(6000);
      expect("unknown before path current parent: one commit",
             commit_snaps.size(), c0 + 1);
      expect("unknown before path current parent: count",
             dut->pub_path_count_o, 4);
      expect("unknown before path current parent: head",
             pub_path_head(), GMID);
      expect("unknown before path current parent: tail 1",
             pub_path_tail(0), PATH_U1);
      expect("unknown before path current parent: tail 2",
             pub_path_tail(1), PEER_CID);
      expect("unknown before path current parent: tail 3",
             pub_path_tail(2), OUR_CID);
      expect("unknown before path current parent: parser accepts",
             dut->dbg_rx_drop_o, d0);
    }
    // Refill every retained entry immediately before the TLV-less refresh.
    // Keeping the previous path then proves all eight entries survive (#87),
    // not only the first four left active by the preceding short path.
    const std::vector<uint64_t> PATH_FULL = {
        GMID, 0x00F800FFFE000001ull, 0x00F800FFFE000002ull,
        0x00F800FFFE000003ull, 0x00F800FFFE000004ull,
        0x00F800FFFE000005ull, 0x00F800FFFE000006ull, PEER_CID};
    send_announce(0xA0E2, 100, GMID, 7, PEER_CID, PATH_FULL, 6340000);
    expect("full path before raw empty: count eight", dut->pub_path_count_o, 8);
    expect("full path before raw empty: head", pub_path_head(), PATH_FULL[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      char n[80]; snprintf(n, sizeof n,
                           "full path before raw empty: tail %u", k + 1);
      expect(n, pub_path_tail(k), PATH_FULL[k + 1]);
    }
  }

  //! #87: the eight entries the last PathTrace left, PATH_FULL of
  //! walk_past_an_unknown_tlv_to_a_later_path_trace, all still published
  void expect_the_full_path_kept(const char *tag) {
    const std::vector<uint64_t> full = {
        GMID, 0x00F800FFFE000001ull, 0x00F800FFFE000002ull,
        0x00F800FFFE000003ull, 0x00F800FFFE000004ull,
        0x00F800FFFE000005ull, 0x00F800FFFE000006ull, PEER_CID};
    char n[96];
    snprintf(n, sizeof n, "%s: keeps the previous count", tag);
    expect(n, dut->pub_path_count_o, 8);
    snprintf(n, sizeof n, "%s: keeps the previous head", tag);
    expect(n, pub_path_head(), full[0]);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      snprintf(n, sizeof n, "%s: keeps tail %u", tag, k + 1);
      expect(n, pub_path_tail(k), full[k + 1]);
    }
  }

  void refuse_a_malformed_announce_suffix() {
    {
      const size_t c0 = commit_snaps.size();
      const uint16_t d0 = dut->dbg_rx_drop_o;
      send_frame(ann_wire(0xA100, 0, {}).b, 6350000); run_svc(6000);
      expect("TLV-less current parent: one commit", commit_snaps.size(), c0 + 1);
      expect("TLV-less current parent: GM retained", dut->pub_gm_id_o, GMID);
      expect("TLV-less current parent: parent retained", dut->pub_parent_id_o,
             PEER_CID);
      expect_the_full_path_kept("TLV-less current parent");
      expect("TLV-less current parent: parser accepts",
             dut->dbg_rx_drop_o, d0);
    }
    {
      const size_t c0 = commit_snaps.size();
      const uint16_t d0 = dut->dbg_rx_drop_o;
      Frame a = ann_wire(0xA101, 1, {});              // messageLength stays 64
      a.u16(0x0008); a.u16(16); a.u64(GMID); a.u64(OUR_CID);
      send_frame(a.b, 6360000); run_svc(6000);
      expect("out-of-message fake PathTrace: one commit",
             commit_snaps.size(), c0 + 1);
      expect_the_full_path_kept("out-of-message fake PathTrace");
      expect("out-of-message fake PathTrace: parser accepts",
             dut->dbg_rx_drop_o, d0);
    }
    {
      Frame a = ann_wire(0xA106, 0, {});
      a.b[16] = 0; a.b[17] = 68;                     // header only, value absent
      a.u16(0x1234); a.u16(4);
      malformed_ann("unknown TLV crosses declaration", a, 6365000);
    }
    {
      Frame a = ann_wire(0xA107, 0, {});
      append_ann_tlv(a, 0x1234, {0xEE});              // generic length must be even
      malformed_ann("odd-length unknown TLV", a, 6367000);
    }
    {
      Frame a = ann_wire(0xA108, 0, {});
      append_ann_path(a, {GMID});
      a.u16(0x1234);                                  // incomplete next header
      seal_ann_wire(a);
      malformed_ann("partial TLV after valid PathTrace", a, 6369000);
    }
    {
      Frame a = ann_wire(0xA109, 0, {});
      append_ann_path(a, {GMID});
      append_ann_path(a, {GMID});
      malformed_ann("duplicate PathTrace", a, 6370000);
    }
    {
      Frame a = ann_wire(0xA102, 1, {GMID, PEER_CID});
      a.b[16] = 0; a.b[17] = 76;                      // second hop is padding
      malformed_ann("PathTrace crosses messageLength", a, 6370000);
    }
    {
      Frame a = ann_wire(0xA103, 1, {GMID, PEER_CID});
      a.b.resize(a.b.size() - 8);                     // declared 2, received 1
      malformed_ann("physically truncated PathTrace", a, 6380000);
    }
    {
      Frame a = ann_wire(0xA104, 0, {GMID});
      a.b[81] = 9;                                    // lengthField 9
      a.b[16] = 0; a.b[17] = 77;
      a.u8(0xEE);
      malformed_ann("non-identity-aligned PathTrace", a, 6390000);
    }
  }

  void copy_a_path_trace_whose_head_is_not_the_announced_gm() {
    // #88: pathSequence[0] need not be the announced grandmaster.
    // 802.1AS-2011 10.3.10.2.1 d) copies the sequence as received, so the
    // current parent's path headed elsewhere is published from that head,
    // never with the grandmaster identity put in its place.
    const uint64_t XHEAD = 0x00BAD0FFFE000001ull;
    const uint64_t commits_before = commits_seen;
    const uint16_t d0 = dut->dbg_rx_drop_o;
    send_announce(14, 100, GMID, 2, PEER_CID, {XHEAD, PATH_C1, PEER_CID},
                  6400000);
    expect("#88 current parent's path headed elsewhere: one commit",
           commits_seen, commits_before + 1);
    expect("#88 current parent's path headed elsewhere: GM retained",
           dut->pub_gm_id_o, GMID);
    expect("#88 current parent's path headed elsewhere: count",
           dut->pub_path_count_o, 4);
    expect("#88 current parent's path headed elsewhere: entry 0 is the "
           "received head", pub_path_head(), XHEAD);
    expect("#88 current parent's path headed elsewhere: tail 1",
           pub_path_tail(0), PATH_C1);
    expect("#88 current parent's path headed elsewhere: tail 2",
           pub_path_tail(1), PEER_CID);
    expect("#88 current parent's path headed elsewhere: tail 3",
           pub_path_tail(2), OUR_CID);
    expect("#88 current parent's path headed elsewhere: parser accepts",
           dut->dbg_rx_drop_o, d0);
  }

  void enqueue_announce(uint16_t seq, uint8_t p1, uint64_t gm,
                        uint16_t steps, uint64_t src,
                        const std::vector<uint64_t> &path,
                        uint64_t rx_ts) {
    send_frame(announce_frame(seq, p1, gm, steps, src, path).b, rx_ts);
    //! Literal EOF/SOF adjacency: the next helper call asserts SOF on the
    //! first byte clock after this EOF. The parser's deferred w12/event then
    //! overlaps that successor and must retain the owner's count epoch.
    run(0);
  }

  // Force three same-sequence Announces behind a stalled Pdelay response.
  // The first owns the one frozen Announce context until its handler ends;
  // the two chasers must be explicitly dropped/counted instead of reusing
  // either parser bank and tearing A. Once A releases the context, a fresh C
  // must be accepted normally.
  void hold_the_frozen_announce_context_under_overload() {
    const uint64_t Q_A1 = 0x00E100FFFE000011ull;
    const uint64_t Q_A2 = 0x00E100FFFE000022ull;
    Q_C1 = 0x00E300FFFE000033ull;
    const std::vector<uint64_t> Q_PATH_A = {GMID, Q_A1, Q_A2, PEER_CID};
    Q_PATH_C = {GMID, Q_C1, PEER_CID};
    const uint16_t queued_drop_base = dut->dbg_ev_drop_o;
    dut->tx_ready_i = 0;
    {
      Frame q = ptp(0x2, 0x6A6A, 0, 0x0000, 20, PEER_CID);
      q.u64(0); q.u16(0); q.ts(0); q.b.resize(68);
      send_frame(q.b, phc() + 100);
      run(2000);  // response serializer is now non-idle and holds dispatch
    }
    enqueue_announce(0x7A7A, 100, GMID, 3, PEER_CID, Q_PATH_A, phc() + 200);
    enqueue_announce(0x7A7A, 200, WORSE_GM, 1, WORSE_SRC,
                     {WORSE_GM, PATH_B1}, phc() + 300);
    enqueue_announce(0x7A7A, 100, GMID, 2, PEER_CID, Q_PATH_C, phc() + 400);
    const size_t queued_commit_base = commit_snaps.size();
    dut->tx_ready_i = 1;
    run(30000);
    expect("only frozen A commits under announce overload", commit_snaps.size(),
           queued_commit_base + 1);
    expect("two announce chasers counted as drops", dut->dbg_ev_drop_o,
           uint16_t(queued_drop_base + 2));
    if (commit_snaps.size() >= queued_commit_base + 1) {
      const PubSnap &qa = commit_snaps[queued_commit_base + 0];
      expect("frozen queued A GM coherent", qa.gm, GMID);
      expect("frozen queued A parent coherent", qa.parent, PEER_CID);
      expect("frozen queued A count coherent", qa.count, 5);
      expect("frozen queued A head coherent", qa.head, GMID);
      expect("frozen queued A tail 1 coherent", qa.tail[0], Q_A1);
      expect("frozen queued A tail 2 coherent", qa.tail[1], Q_A2);
    }
    const size_t released_commit_base = commit_snaps.size();
    send_announce(0x7A7A, 100, GMID, 2, PEER_CID, Q_PATH_C, phc() + 500);
    expect("post-release C commits", commit_snaps.size(),
           released_commit_base + 1);
    expect("post-release C GM coherent", dut->pub_gm_id_o, GMID);
    expect("post-release C parent coherent", dut->pub_parent_id_o, PEER_CID);
    expect("post-release C count coherent", dut->pub_path_count_o, 4);
    expect("post-release C head coherent", pub_path_head(), GMID);
    expect("post-release C tail coherent", pub_path_tail(0), Q_C1);
    expect("post-release C appends thisClock", pub_path_tail(2), OUR_CID);
    expect("post-release C clears inactive A tail", pub_path_tail(3), 0);
    // Repeat the literal EOF/SOF-adjacent stalled-dispatch overload with a
    // fixed no-PathTrace owner A and present-PathTrace chasers. The deferred
    // absent word 12 must belong to A, hold the frozen context until its
    // handler ends, keep post-release C's path on COMMIT (#87), and make both
    // chaser drops observable. Neither chaser's path is C's, so a chaser's
    // word 12 in A's epoch would publish a path C never had.
    {
      const uint64_t Q_D1 = 0x00E400FFFE000044ull;
      const uint16_t evd0 = dut->dbg_ev_drop_o;
      const uint16_t rxd0 = dut->dbg_rx_drop_o;
      dut->tx_ready_i = 0;
      Frame q = ptp(0x2, 0x6B6B, 0, 0x0000, 20, PEER_CID);
      q.u64(0); q.u16(0); q.ts(0); q.b.resize(68);
      send_frame(q.b, phc() + 600);
      run(2000);
      enqueue_announce(0x7B7B, 100, GMID, 0, PEER_CID, {}, phc() + 700);
      enqueue_announce(0x7B7B, 200, WORSE_GM, 1, WORSE_SRC,
                       {WORSE_GM, PATH_B1}, phc() + 800);
      enqueue_announce(0x7B7B, 100, GMID, 2, PEER_CID,
                       {GMID, Q_D1, PEER_CID}, phc() + 900);
      const size_t c0 = commit_snaps.size();
      dut->tx_ready_i = 1;
      run(30000);
      expect("raw-empty overload: only frozen A commits",
             commit_snaps.size(), c0 + 1);
      expect("raw-empty overload: two present chasers dropped",
             dut->dbg_ev_drop_o, static_cast<uint16_t>(evd0 + 2));
      expect("raw-empty overload: parser accepts every frame",
             dut->dbg_rx_drop_o, rxd0);
      if (commit_snaps.size() >= c0 + 1) {
        const PubSnap &qa = commit_snaps[c0];
        expect("raw-empty overload: frozen A GM", qa.gm, GMID);
        expect("raw-empty overload: frozen A parent", qa.parent, PEER_CID);
        expect("#87 raw-empty overload: frozen A keeps C's path",
               committed_path_is(qa, {GMID, Q_C1, PEER_CID, OUR_CID}), 1);
      }
      const size_t c1 = commit_snaps.size();
      send_announce(0x7B7B, 100, GMID, 2, PEER_CID,
                    Q_PATH_C, phc() + 1000);
      expect("raw-empty overload: post-release path commits",
             commit_snaps.size(), c1 + 1);
      expect("raw-empty overload: post-release count", dut->pub_path_count_o, 4);
      expect("raw-empty overload: post-release tail", pub_path_tail(0), Q_C1);
    }
  }

  //! Adoption also starts the 375 ms Sync receipt watch (#89), and phase 10's
  //! pair must be the first after it, so the window below is two Sync slots
  //! and ends inside that watch
  void stop_sync_transmission_after_adoption() {
    run_svc(10000);                              // drain anything in flight
    size_t before = txf.size();
    run_svc(500000);                             // 0.25 s: two sync slots
    int syncs = 0;
    for (size_t i = before; i < txf.size(); i++)
      if ((txf[i][14] & 0xF) == 0x0) syncs++;
    expect("sync TX stopped", syncs, 0);
    expect("still slave inside the Sync receipt watch",
           dut->pub_flags_o & 3, FL_PRESENT);
  }

  // ---- 10: as slave, peer sync -> offset; sync-ok rises -----------------
  // this is the plane's first synchronization after asCapable, a link-up
  // pair about 1 ms off: over #68's 20 us, so it re-bases the PHC -- one
  // step pulse of -offset, then one addend pulse with the bare integrator
  void steer_on_the_first_peer_sync() {
    const size_t s0 = steps_seen.size();
    const size_t a0 = adj_seen.size();
    p10_steps0 = s0;
    p10_rates0 = a0;
    // #107: until a peer's Sync is consumed, the only rates written are the
    // masterships', each this oscillator's, and nothing has stepped
    bool all_zero = true;
    for (const uint64_t a : adj_seen) all_zero &= a == 0;
    expect("before any peer Sync, every rate written is mastership's rate 0",
           all_zero && s0 == 0, 1);
    expect("sync-ok low before sync", dut->pub_flags_o & FL_SYNCOK, 0);
    TRX = 20000000000ull;
    ORIGIN = 19999000000ull;
    CORR_NS = 1000ull;
    {
      // an FU pairing with the pre-adopt rogue Sync must find nothing
      Frame g = follow_up(0x0101, CORR_NS << 16, ORIGIN - 1000000000ull);
      send_frame(g.b, TRX - 999999500ull);
      run(6000);
    }
    expect("rogue sync voided on adopt",
           static_cast<uint32_t>(dut->pub_offset_o), 0);
    {
      Frame f = ptp(0x0, 0x0102, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, TRX);
      run(2000);
      Frame g = follow_up(0x0102, CORR_NS << 16, ORIGIN);
      send_frame(g.b, TRX + 500);
      run(6000);
    }
    OFF = TRX - (ORIGIN + CORR_NS + static_cast<uint64_t>(pdm.d));
    expect("pub offset", static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF));
    expect("sync-ok rose", dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
    servo_mirror(static_cast<int64_t>(OFF), true);
    expect("big offset re-bases the phc",
           svm.stepped && steered_as_mirror(s0, a0), 1);
  }

  //! the step and rate pulses recorded when phase 10 starts
  size_t p10_steps0 = 0;
  size_t p10_rates0 = 0;

  // ---- 11: a Follow_Up later than 125 ms pairs with nothing -------------
  // the lone pair's origin is skewed -777 ns so a wrong pairing would
  // move the published offset instead of reproducing it
  void pair_nothing_with_a_late_follow_up() {
    {
      Frame f = ptp(0x0, 0x0103, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, TRX + 1000000000ull);
      run_svc(270000);                             // 135 ms: FU watch fires
      Frame g = follow_up(0x0103, CORR_NS << 16, ORIGIN + 999999223ull);
      send_frame(g.b, TRX + 1000000500ull);
      run(6000);
    }
    expect("late FU dropped", static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF));
    expect("late FU never steers", steps_seen.size() + adj_seen.size(),
           p10_steps0 + p10_rates0 + 2);           // phase 10's step + its -I
    TRX2 = TRX + 2000000000ull;
    ORIGIN2 = ORIGIN + 1999000000ull;
    {
      Frame f = ptp(0x0, 0x0104, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, TRX2);
      run(2000);
      Frame g = follow_up(0x0104, CORR_NS << 16, ORIGIN2);
      send_frame(g.b, TRX2 + 500);
      run(6000);
    }
    OFF2 =
        TRX2 - (ORIGIN2 + CORR_NS + static_cast<uint64_t>(pdm.d));
    expect("next pair lands", static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    servo_mirror(static_cast<int64_t>(OFF2), false);
  }

  // ---- 11b: a Sync + Follow_Up pair in a foreign domain never steers ---
  // the pair is otherwise perfect (matching sequenceId and source, the
  // origin skewed -777 ns so a wrong acceptance would move the published
  // offset by +777) but carries domainNumber 5: both frames drop at the
  // header, the offset and the PHC knobs are untouched, and the foreign
  // Sync left no pending slot, so a domain-0 Follow_Up with its sequence
  // pairs with nothing either (FPGA-gPTP #6)
  void never_steer_from_a_foreign_domain_sync_pair() {
    uint16_t drops = dut->dbg_rx_drop_o;
    size_t writes = steps_seen.size() + adj_seen.size();
    uint32_t flags = dut->pub_flags_o;
    const uint64_t TRXF = TRX2 + 500000000ull;
    const uint64_t ORGF = ORIGIN2 + 500000000ull - 777ull;
    Frame f = ptp(0x0, 0x0110, 0, 0x0208, 10);
    f.b[18] = 5;                                 // domainNumber, byte 4
    f.ts(0);
    send_frame(f.b, TRXF);
    run(2000);
    Frame g = follow_up(0x0110, CORR_NS << 16, ORGF);
    g.b[18] = 5;
    send_frame(g.b, TRXF + 500);
    run(6000);
    expect("foreign-domain pair: offset unmoved",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    expect("foreign-domain pair: never steers",
           steps_seen.size() + adj_seen.size(), writes);
    expect("foreign-domain pair: flags untouched", dut->pub_flags_o, flags);
    expect("foreign-domain pair: both dropped and counted",
           dut->dbg_rx_drop_o, static_cast<uint16_t>(drops + 2));
    Frame h = follow_up(0x0110, CORR_NS << 16, ORGF);   // domain 0
    send_frame(h.b, TRXF + 600);
    run(6000);
    expect("foreign Sync left no pending slot",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    expect("orphan Follow_Up never steers",
           steps_seen.size() + adj_seen.size(), writes);
  }

  // ---- 11c: a Follow_Up without its information TLV never steers --------
  // 802.1AS-2011 Table 11-9: a Follow_Up is 76 octets, the header, the
  // preciseOriginTimestamp and the information TLV that 11.4.4.3 makes a
  // field of the message; until #11 the parser's minimum was the 44-octet
  // header-and-timestamp shape, so a TLV-less Follow_Up dispatched, set
  // sync-ok and moved the offset. Against a valid pending Sync, three
  // malformed Follow_Ups in turn: messageLength 44 with 44 octets (the
  // issue's shape, refused at the messageLength byte ahead of every bank
  // write), messageLength 76 cut at 75 octets (refused at the end-of-
  // frame gate), and a 76-octet frame whose TLV type is 0x0008 (refused
  // at end of frame: the TLV is skipped and the chain holds no
  // information TLV, #98). Each carries the pairing sequence and source
  // with an origin skewed a further -777 ns, so a wrong acceptance would move
  // the published offset; each is counted and leaves the offset, the PHC
  // knobs and the flags unmoved; none consumes the pending Sync, so the
  // complete Follow_Up that follows pairs with it and lands an offset 333
  // ns from the previous one, then re-bases the PHC by its negation: a
  // locked pair about 2 ms off, over #68's 100 us
  void never_steer_from_a_follow_up_without_its_tlv() {
    uint16_t drops = dut->dbg_rx_drop_o;
    size_t writes = steps_seen.size() + adj_seen.size();
    const size_t s0 = steps_seen.size();
    const size_t a0 = adj_seen.size();
    uint32_t flags = dut->pub_flags_o;
    const uint64_t TRXM = TRX2 + 1000000000ull;
    const uint64_t ORGM = ORIGIN2 + 1000000000ull - 333ull;
    Frame f = ptp(0x0, 0x0111, 0, 0x0208, 10);
    f.ts(0);
    send_frame(f.b, TRXM);
    run(2000);
    Frame g = ptp(0x8, 0x0111, CORR_NS << 16, 0x0000, 10);   // 44 octets
    g.ts(ORGM - 777ull);
    send_frame(g.b, TRXM + 500);
    run(6000);
    expect("TLV-less Follow_Up: offset unmoved",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    expect("TLV-less Follow_Up: never steers",
           steps_seen.size() + adj_seen.size(), writes);
    expect("TLV-less Follow_Up: flags untouched", dut->pub_flags_o, flags);
    expect("TLV-less Follow_Up: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 1));
    Frame h = follow_up(0x0111, CORR_NS << 16, ORGM - 777ull);
    h.b.resize(89);                              // declared 76, cut at 75
    send_frame(h.b, TRXM + 600);
    run(6000);
    expect("cut Follow_Up: offset unmoved",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    expect("cut Follow_Up: never steers",
           steps_seen.size() + adj_seen.size(), writes);
    expect("cut Follow_Up: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 2));
    Frame k = follow_up(0x0111, CORR_NS << 16, ORGM - 777ull);
    k.b[59] = 0x08;                              // tlvType 0x0008: path trace
    send_frame(k.b, TRXM + 700);
    run(6000);
    expect("wrong-TLV Follow_Up: offset unmoved",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF2));
    expect("wrong-TLV Follow_Up: never steers",
           steps_seen.size() + adj_seen.size(), writes);
    expect("wrong-TLV Follow_Up: flags untouched", dut->pub_flags_o, flags);
    expect("wrong-TLV Follow_Up: dropped and counted", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 3));
    Frame m = follow_up(0x0111, CORR_NS << 16, ORGM);
    send_frame(m.b, TRXM + 800);
    run(6000);
    const uint64_t OFFM =
        TRXM - (ORGM + CORR_NS + static_cast<uint64_t>(pdm.d));
    expect("complete Follow_Up pairs with the surviving Sync",
           static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFFM));
    expect("complete Follow_Up: nothing further dropped", dut->dbg_rx_drop_o,
           static_cast<uint16_t>(drops + 3));
    servo_mirror(static_cast<int64_t>(OFFM), false);
    expect("complete Follow_Up re-bases the phc",
           svm.stepped && steered_as_mirror(s0, a0), 1);
  }

  // ---- 11d: a Sync padded to the Ethernet minimum still pairs ----------
  // a 44-octet Sync is a 58-byte frame, so every Sync a real link
  // delivers arrives padded to 60 bytes (IEEE 1588-2008 13.3.2.4 NOTE:
  // messageLength excludes the padding); an arm keyed on a byte past 57
  // that is not gated on the message type would refuse every one of
  // them while passing a suite that never pads (the #18 review's MR7).
  // Two shapes: the 60-byte minimum, and a Sync padded to 74 bytes, the
  // span of the former fixed Follow_Up TLV header arm (octets 44..59,
  // before #98) (octets past messageLength are padding to a receiver
  // whatever their count). Each is accepted
  // with no drop, its Follow_Up pairs with it, and the pair re-bases the
  // PHC by the negation of its own offset. The 74-byte shape is the one
  // an arm at byte 59 cannot hide from: a poison raised on a frame's eof
  // byte is not seen by the end-of-frame gate, which samples bad_r as
  // registered, so the 60-byte shape alone would pass MR7
  void pair_a_padded_sync() {
    struct Pad { const char *tag; uint16_t seq; size_t pad; uint64_t skew; };
    const Pad pads[] = { {"padded Sync (60)", 0x0112, 2, 555ull},
                         {"padded Sync (74)", 0x0113, 16, 999ull} };
    for (const Pad &p : pads) {
      char n[64];
      uint16_t drops = dut->dbg_rx_drop_o;
      const size_t s0 = steps_seen.size();
      const size_t a0 = adj_seen.size();
      const uint64_t TRXP =
          TRX2 + 1200000000ull + static_cast<uint64_t>(p.seq) * 1000ull;
      const uint64_t ORGP =
          ORIGIN2 + 1200000000ull + static_cast<uint64_t>(p.seq) * 1000ull
          - p.skew;
      Frame f = ptp(0x0, p.seq, 0, 0x0208, 10);
      f.ts(0);
      for (size_t i = 0; i < p.pad; i++) f.u8(0);   // the padding
      send_frame(f.b, TRXP);
      run(2000);
      snprintf(n, sizeof n, "%s: accepted, no drop", p.tag);
      expect(n, dut->dbg_rx_drop_o, drops);
      Frame g = follow_up(p.seq, CORR_NS << 16, ORGP);
      send_frame(g.b, TRXP + 500);
      run(6000);
      const uint64_t OFFP =
          TRXP - (ORGP + CORR_NS + static_cast<uint64_t>(pdm.d));
      snprintf(n, sizeof n, "%s pairs: offset", p.tag);
      expect(n, static_cast<uint32_t>(dut->pub_offset_o),
             static_cast<uint32_t>(OFFP));
      servo_mirror(static_cast<int64_t>(OFFP), false);
      snprintf(n, sizeof n, "%s pairs: re-bases the phc", p.tag);
      expect(n, svm.stepped && steered_as_mirror(s0, a0), 1);
    }
  }

  // ---- 11e: the Sync flag bits a receiver must ignore -------------------
  // 802.1AS-2011 Table 11-4 makes Sync's twoStepFlag "reserved as TRUE,
  // ignored on reception" and defines no other bit for Sync or Follow_Up,
  // and 11.4.1 makes reserved fields "ignored by the receiver". Three
  // pairs differing ONLY in that flags word must therefore steer alike:
  // the conformant 0x0200/0x0000 shapes, the same pair with the reserved
  // 0x0008 added, and the pair with twoStepFlag cleared and set on the
  // wrong message. A receiver that read those bits would refuse one of
  // them, or would pick a one-step path and steer from the Sync (#64).
  //
  // Each pair carries its own sequenceId, ingress stamp and origin skew,
  // so its offset is a value the previous pair cannot leave behind, and
  // the outcome tuple of every variant is compared against the conformant
  // one: same drop count, same pairing, same sync-ok, same PHC re-base.
  void pair_a_sync_whose_flag_bits_are_ignored() {
    struct Variant {
      const char *tag;
      uint16_t seq;
      uint16_t sync_flags;
      uint16_t fu_flags;
      uint64_t skew;
    };
    const std::array<Variant, 3> variants = {{
      {"sync flags 0200/0000", 0x0140, 0x0200, 0x0000, 444ull},
      {"sync flags 0208/0008", 0x0141, 0x0208, 0x0008, 666ull},
      {"sync flags 0000/0200", 0x0142, 0x0000, 0x0200, 888ull},
    }};
    //! {dropped nothing, paired exactly, sync-ok, re-based} per variant
    unsigned reference = 0;
    for (size_t i = 0; i < variants.size(); i++) {
      const Variant &v = variants[i];
      char n[96];
      const uint16_t drops = dut->dbg_rx_drop_o;
      const size_t s0 = steps_seen.size();
      const size_t a0 = adj_seen.size();
      const uint64_t TRXV =
          TRX2 + 1400000000ull + static_cast<uint64_t>(v.seq) * 1000ull;
      const uint64_t ORGV =
          ORIGIN2 + 1400000000ull + static_cast<uint64_t>(v.seq) * 1000ull
          - v.skew;
      Frame f = ptp(0x0, v.seq, 0, v.sync_flags, 10);
      f.ts(0);
      send_frame(f.b, TRXV);
      run(2000);
      Frame g = follow_up(v.seq, CORR_NS << 16, ORGV, PEER_CID, v.fu_flags);
      send_frame(g.b, TRXV + 500);
      run(6000);
      const uint64_t OFFV =
          TRXV - (ORGV + CORR_NS + static_cast<uint64_t>(pdm.d));
      servo_mirror(static_cast<int64_t>(OFFV), false);
      const unsigned outcome =
          (dut->dbg_rx_drop_o == drops ? 1u : 0u)
          | (static_cast<uint32_t>(dut->pub_offset_o)
                 == static_cast<uint32_t>(OFFV) ? 2u : 0u)
          | ((dut->pub_flags_o & FL_SYNCOK) ? 4u : 0u)
          | (svm.stepped && steered_as_mirror(s0, a0) ? 8u : 0u);
      snprintf(n, sizeof n, "%s: pairs and steers", v.tag);
      expect(n, outcome, 15u);
      if (i == 0) {
        reference = outcome;
      } else {
        snprintf(n, sizeof n, "%s: same outcome as conformant", v.tag);
        expect(n, outcome, reference);
      }
    }
  }

  //! syncReceiptTimeout, 3 x the 125 ms Sync interval (802.1AS-2011
  //! 10.6.3.1; Milan v1.2 Table 4.2), in 2 MHz cycles
  static constexpr uint64_t SYNC_RTO_CYC = 375ull * 2000ull;
  //! the timer's grain: a watch armed inside one millisecond expires on the
  //! tick that ends its 375th, so up to one millisecond early
  static constexpr uint64_t MS_CYC = 2000ull;
  //! the slack the takeover may add after it: one BMCA pass through BECOME
  //! to its commit, well under 2 ms
  static constexpr uint64_t BMCA_PASS_CYC = 2ull * 2000ull;

  //! The cycle of the last addend pulse, which every consumed pair writes:
  //! the instant its sync receipt watch restarted
  uint64_t last_pair_cyc() const { return adj_cyc.empty() ? 0 : adj_cyc.back(); }

  //! #89: the first commit since `mark` that makes this plane grandmaster
  const PubSnap *takeover_since(size_t mark) const {
    for (size_t k = mark; k < commit_snaps.size(); k++)
      if (commit_snaps[k].gm == OUR_CID && (commit_snaps[k].flags & FL_AMGM))
        return &commit_snaps[k];
    return nullptr;
  }

  //! #89: whether the takeover since `mark` landed in the window 802.1AS
  //! -2011 10.3.11 gives it: no earlier than syncReceiptTimeout after the
  //! last usable pair at `pair_cyc`, and no later than one BMCA pass after
  bool took_over_on_time(size_t mark, uint64_t pair_cyc) const {
    const PubSnap *t = takeover_since(mark);
    return t && t->cyc >= pair_cyc + SYNC_RTO_CYC - MS_CYC &&
           t->cyc <= pair_cyc + SYNC_RTO_CYC + BMCA_PASS_CYC;
  }

  // ---- 12: #89 -- syncReceiptTimeout (375 ms) ages the grandmaster ------
  // 802.1AS-2011 10.3.11 (Figure 10-13 as corrected by Cor1): CURRENT goes
  // to AGED when currentTime >= syncReceiptTimeoutTime && gmPresent, as on
  // announce receipt timeout. The grandmaster keeps announcing, so its 3 s
  // Announce watch never runs out; its Sync stopped at phase 11e's last
  // pair. The port ages that grandmaster and this plane, the best of what
  // remains, becomes grandmaster within syncReceiptTimeout plus one BMCA
  // pass, with asCapable held and sync-ok carried by mastership (#84)
  void age_the_grandmaster_at_the_sync_receipt_timeout() {
    const uint64_t pair = last_pair_cyc();
    const size_t c0 = commit_snaps.size();
    run_svc(400000);                             // 200 ms into the watch
    keep_the_gm_elected(0x02EF);                 // Announce continues
    expect("#89 Sync stops: the Announce leaves the grandmaster elected",
           dut->pub_flags_o & 3, FL_PRESENT);
    expect("#89 Sync stops: the plane takes mastership",
           wait_flags(FL_AMGM, FL_AMGM, 900000ull), 1);
    run(200);
    expect("#89 Sync stops: within syncReceiptTimeout and one BMCA pass",
           took_over_on_time(c0, pair), 1);
    expect("#89 Sync stops: the takeover names thisClock", dut->pub_gm_id_o,
           OUR_CID);
    expect("timeout keeps capable", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    expect("#89 Sync stops: mastership carries sync-ok",
           dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
  }

  //! The parent re-announces the adopted grandmaster, so the 3 s Announce
  //! receipt watch restarts. A refresh is not an identity change, so it
  //! leaves sync-ok and the lock alone, and it does not restart the Sync
  //! receipt watch either (#89)
  void keep_the_gm_elected(uint16_t seq) {
    announce(seq, 100, GMID, 0, PEER_CID);
  }

  //! #89: one usable Sync/Follow_Up pair heard while this plane is master.
  //! 802.1AS-2011 Figure 10-4 (Cor1) takes it on any asCapable port, so it
  //! restarts the port's sync receipt watch and clears an aged mark. It
  //! steers nothing: no PHC pulse and no published offset. True if so
  bool hear_a_pair_as_master(uint16_t seq, uint64_t local_rx,
                             uint64_t src = PEER_CID) {
    const size_t writes = steps_seen.size() + adj_seen.size();
    const uint32_t off = static_cast<uint32_t>(dut->pub_offset_o);
    const bool master = (dut->pub_flags_o & FL_AMGM) != 0;
    sync_pair(seq, local_rx, local_rx - static_cast<uint64_t>(pdm.d) - 7777,
              src);
    return master && steps_seen.size() + adj_seen.size() == writes &&
           static_cast<uint32_t>(dut->pub_offset_o) == off;
  }

  //! #89: the grandmaster this plane aged on a sync receipt timeout comes
  //! back. Its Sync recovers first (heard as master), and its next Announce
  //! elects it again, through `src`: a grandmaster change from thisClock,
  //! so sync-ok is low and the servo stays locked (#68). Uses Sync
  //! sequenceId `sseq` and Announce sequenceId `aseq`. True when the plane
  //! had become master, steered on nothing while master, and is a slave of
  //! `gm` again
  bool reelect_after_the_sync_receipt_timeout(uint16_t sseq, uint16_t aseq,
                                              uint64_t local_rx,
                                              uint64_t gm, uint16_t steps,
                                              uint64_t src) {
    const bool aged = wait_flags(FL_AMGM, FL_AMGM, 900000ull);
    run(200);
    const bool heard = hear_a_pair_as_master(sseq, local_rx, src);
    announce(aseq, 100, gm, steps, src);
    return aged && heard && (dut->pub_flags_o & 3) == FL_PRESENT &&
           dut->pub_gm_id_o == gm;
  }

  //! One asCapable fall and rise under the phase 10 grandmaster: a far
  //! exchange fails the delay threshold, so asCapable falls, and two good
  //! ones re-earn it (Milan 4.2.6.2.4). The grandmaster is re-announced
  //! around each edge, so its 3 s Announce watch never hands this plane
  //! mastership. Uses the three Announce sequenceIds from `aseq`. True
  //! when both edges were seen
  bool bounce_ascapable(uint16_t aseq) {
    keep_the_gm_elected(aseq);
    pd_mode = PD_FAR;
    const int base = pdm.count;
    const bool far = wait_exchanges(base + 1, 4000000ull);
    run(4000);
    const bool fell = far && (dut->pub_flags_o & FL_ASCAP) == 0;
    pd_mode = PD_NORMAL;
    keep_the_gm_elected(static_cast<uint16_t>(aseq + 1));
    const bool rose = wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull);
    keep_the_gm_elected(static_cast<uint16_t>(aseq + 2));
    return fell && rose;
  }

  // ---- 12b: #68 -- a receipt timeout leaves the servo locked ------------
  // phase 12's receipt timeout aged the grandmaster with asCapable held, and
  // this plane became master (#89). Its Sync recovers (heard as master) and
  // its next Announce elects it again: an identity change from thisClock,
  // so sync-ok is low. Only an asCapable rise re-arms the link-up (the
  // manager's ruling on #68), so the servo is still locked and the
  // threshold is still 100 us: the same grandmaster 50 us off -- over the
  // link-up 20 us -- slews with no step pulse. A second receipt timeout and
  // return, then 150 us off: over 100 us, one step pulse of -offset
  void stay_locked_across_a_receipt_timeout() {
    const uint64_t T12B = 25000000000ull;
    const size_t s0 = steps_seen.size();
    expect("receipt timeout, same GM: re-elected after Sync recovers",
           reelect_after_the_sync_receipt_timeout(0x0117, 0x02F0,
                                                  T12B - 500000000ull, GMID, 0,
                                                  PEER_CID), 1);
    expect("receipt timeout, same GM: asCapable held",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    expect_policy_pair("receipt timeout, same GM, +50 us", 0x0118, T12B,
                       50000, false, false, PEER_CID, 0);
    expect("receipt timeout, same GM, +50 us: no step pulse",
           steps_seen.size(), s0);
    expect("receipt timeout, same GM: the second timeout and return",
           reelect_after_the_sync_receipt_timeout(0x011A, 0x02F1,
                                                  T12B + 500000000ull, GMID, 0,
                                                  PEER_CID), 1);
    expect("receipt timeout, same GM: asCapable held again",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    expect_policy_pair("receipt timeout, same GM, +150 us", 0x0119,
                       T12B + 1000000000ull, 150000, false, true, PEER_CID, 0);
    expect("receipt timeout, same GM, +150 us: one step pulse",
           steps_seen.size(), s0 + 1);
  }

  //! One #68 probe: an offset, and whether the policy steps on it
  struct PolicyProbe { const char *tag; int64_t off; bool steps; };

  // ---- 13: #68 -- at link-up, 15 us slews and 25 us steps ---------------
  // phase 12b left the servo locked, and only an asCapable rise re-arms
  // the link-up. So each probe first bounces asCapable (bounce_ascapable);
  // the Sync receipt timeout runs out meanwhile, so sync-ok is low too.
  // The next pair is a link-up and the threshold is 20 us: +-15 us slew
  // (no step pulse), +-25 us step exactly once (-offset, then the bare
  // integrator); the threshold is "exceeds", so exactly +-20 us slews and
  // +-(20 us + 1 ns) steps
  void step_over_twenty_microseconds_at_link_up() {
    const size_t s0 = steps_seen.size();
    const uint64_t T13 = 30000000000ull;
    const std::array<PolicyProbe, 8> probes = {{
      {"link-up +15 us", 15000, false},
      {"link-up +25 us", 25000, true},
      {"link-up -15 us", -15000, false},
      {"link-up -25 us", -25000, true},
      {"link-up +20 us", 20000, false},
      {"link-up -20 us", -20000, false},
      {"link-up +20 us + 1 ns", 20001, true},
      {"link-up -20 us - 1 ns", -20001, true},
    }};
    for (size_t i = 0; i < probes.size(); i++) {
      const PolicyProbe &p = probes[i];
      char n[64];
      snprintf(n, sizeof n, "%s: asCapable falls and rises first", p.tag);
      expect(n, bounce_ascapable(static_cast<uint16_t>(0x0320 + 3 * i)), 1);
      const int64_t intg = svm.intg;
      expect_policy_pair(p.tag, static_cast<uint16_t>(0x0120 + i),
                         T13 + static_cast<uint64_t>(i) * 1000000000ull,
                         p.off, true, p.steps);
      if (p.steps) {
        snprintf(n, sizeof n, "%s: the step writes the bare estimate", p.tag);
        expect(n, last_adj(), adj_bits(-intg));
      }
    }
    expect("link-up: one step pulse per probe over 20 us", steps_seen.size(),
           s0 + 4);
  }

  // ---- 13b: #68 -- once locked, 90 us slews and 110 us steps ------------
  // phase 13's last pair locked the servo and the pairs below follow at
  // the Sync rate, so sync-ok stays high and each is a locked pair: the
  // threshold is 100 us. +-90 us slew (no step pulse; the addend is the
  // clamped PI output), +-110 us step exactly once each; exactly +-100 us
  // slews and +-(100 us + 1 ns) steps
  void step_over_a_hundred_microseconds_once_locked() {
    const size_t s0 = steps_seen.size();
    const uint64_t T13B = 40000000000ull;
    keep_the_gm_elected(0x0310);
    const std::array<PolicyProbe, 8> probes = {{
      {"locked +90 us", 90000, false},
      {"locked -90 us", -90000, false},
      {"locked +110 us", 110000, true},
      {"locked -110 us", -110000, true},
      {"locked +100 us", 100000, false},
      {"locked -100 us", -100000, false},
      {"locked +100 us + 1 ns", 100001, true},
      {"locked -100 us - 1 ns", -100001, true},
    }};
    for (size_t i = 0; i < probes.size(); i++) {
      const PolicyProbe &p = probes[i];
      expect_policy_pair(p.tag, static_cast<uint16_t>(0x0130 + i),
                         T13B + static_cast<uint64_t>(i) * 125000000ull,
                         p.off, false, p.steps);
    }
    expect("locked: one step pulse per probe over 100 us", steps_seen.size(),
           s0 + 4);
  }

  // ---- 14: a +5 us offset SLEWS: the PI addend matches the mirror -------
  void slew_on_a_five_microsecond_offset() {
    size_t steps_before = steps_seen.size();
    const uint64_t TRX4 = 31000000000ull;
    const uint64_t ORG4 =
        TRX4 - CORR_NS - static_cast<uint64_t>(pdm.d) - 5000ull;
    Frame f = ptp(0x0, 0x0106, 0, 0x0208, 10);
    f.ts(0);
    send_frame(f.b, TRX4);
    run(2000);
    Frame g = follow_up(0x0106, CORR_NS << 16, ORG4);
    send_frame(g.b, TRX4 + 500);
    run(6000);
    servo_mirror(5000, false);
    expect("slew addend matches the PI mirror",
           !adj_seen.empty() &&
               adj_seen.back() ==
                   static_cast<uint32_t>(static_cast<int32_t>(svm.addend)), 1);
    expect("a slew is not a step", steps_seen.size(), steps_before);
  }

  //! the closed-loop master of phases 15 and 15b: its time is
  //! cl_mst_base + 500.07 ns per cycle, 140 ppm faster than nominal, and
  //! cl_seq is the next Sync sequenceId it sends
  uint64_t cl_mst_base = 0;
  uint16_t cl_seq = 0x0200;

  //! One closed-loop interval: 125 ms of service, then one Sync/Follow_Up
  //! pair from that master stamped by our own PHC, mirrored as a locked
  //! pair: the loop never lets asCapable fall. Every eighth interval
  //! re-announces the grandmaster. Returns the offset the plane measured.
  int64_t closed_loop_pair(int k) {
    if ((k % 8) == 0) {                          // keep the GM elected
      Frame a = ptp(0xB, static_cast<uint16_t>(20 + (cl_seq & 0xFF)), 0,
                    0x0008, 42);
      for (int i = 0; i < 10; i++) a.u8(0);
      a.u16(0xFFC4); a.u8(0);
      a.u8(100); a.u32(OUR_CQ); a.u8(248);
      a.u64(GMID);
      a.u16(0); a.u8(0xA0);
      a.u16(0x0008); a.u16(8); a.u64(GMID);
      send_frame(a.b, phc() + 150);
      run(4000);
    }
    run_svc(250000);                             // one 125 ms interval
    const uint64_t origin = cl_mst_base + cyc * 500ull + cyc * 7ull / 100ull;
    const uint64_t local_rx = phc() + 150;
    Frame f = ptp(0x0, cl_seq, 0, 0x0208, 10);
    f.ts(0);
    send_frame(f.b, local_rx);
    run(1000);
    Frame g = follow_up(cl_seq, 0, origin);
    send_frame(g.b, local_rx + 500);
    run(4000);
    cl_seq++;
    const int64_t off =
        static_cast<int64_t>(local_rx - origin - static_cast<uint64_t>(pdm.d));
    servo_mirror(off, false);
    return off;
  }

  // ---- 15: closed loop -- a +140 ppm master converges to lock -----------
  // the master clock runs independent of our phc: 1.5 s ahead at start,
  // +0.07 ns per cycle faster. The receipt timeout ages the grandmaster
  // first (#89), and its return clears sync-ok but leaves the servo
  // locked, so the first pair is a locked one far over 100 us and steps
  // (#68); the PI then drives the measured offset to zero with the
  // integrator carrying the rate.
  void converge_the_closed_loop_on_a_fast_master() {
    expect("closed loop starts unsynchronized",
           reelect_after_the_sync_receipt_timeout(0x01FF, 0x02FF,
                                                  phc() + 150, GMID, 0,
                                                  PEER_CID) &&
               (dut->pub_flags_o & FL_SYNCOK) == 0, 1);
    size_t steps_before = steps_seen.size();
    int64_t intg_at_entry = svm.intg;            // phases 13..14's deposits
    cl_mst_base =
        phc() + 1500000000ull - cyc * 500ull - cyc * 7ull / 100ull;
    for (int k = 0; k < 24; k++) {
      // every pair of the loop is mirrored, so the integrator the later
      // #68 phases grade against is the one this loop leaves behind
      closed_loop_pair(k);
      char n[64];
      snprintf(n, sizeof n, "closed loop pair %d: addend matches the mirror",
               k);
      expect(n, last_adj(), adj_bits(svm.addend));
      if (k == 0) {
        // the one step: its addend write must be the surviving
        // integrator alone, and that integrator is nonzero here --
        // a step path that cleared it would write zero instead
        expect("integrator survives the step",
               intg_at_entry != 0 && !adj_seen.empty() &&
                   adj_seen.back() == static_cast<uint32_t>(
                       static_cast<int32_t>(-intg_at_entry)), 1);
      }
    }
    expect("one re-base then lock", steps_seen.size(), steps_before + 1);
    int32_t final_off = static_cast<int32_t>(dut->pub_offset_o);
    expect("measured offset converged",
           final_off > -200 && final_off < 200, 1);
    // ideal rate correction for +140 ppm at 2 MHz: +0.07 ns/tick
    // = +1,174,405 addend units. The target sits ABOVE half the
    // +-200 ppm integrator clamp on purpose: a clamp mutation to
    // ILIM/2 cannot carry this master and fails the lock
    int32_t final_adj = static_cast<int32_t>(phc_adj);
    expect("addend carries the master's rate",
           final_adj > 1056965 && final_adj < 1291846, 1);
  }

  // ---- 15b: #68 -- a locked servo slews a master jump inside +-200 ppm --
  // the phase 15 master, still 140 ppm fast and locked to, jumps 90 us
  // ahead: a locked pair under 100 us, so it slews. The integrator
  // already carries 140 ppm, so the loop asks for far more than the 200
  // ppm envelope and the written trim sits ON the clamp for many pairs
  // while 60 ppm of headroom closes the phase. Then 90 us back, which
  // drives the trim onto the opposite clamp. Every pair is locked, never
  // steps, matches the mirror, and no written addend leaves the
  // consumer's envelope; both rails are reached exactly, so a wider clamp
  // or none would show; and the loop settles back to lock
  void slew_a_locked_master_jump_inside_the_envelope() {
    const size_t s0 = steps_seen.size();
    const struct { const char *tag; int64_t jump; int pairs; } jumps[] = {
        {"long slew, master +90 us", 90000, 48},
        {"long slew, master -90 us", -90000, 40},
    };
    for (const auto &j : jumps) {
      const size_t edge0 = slew_edges.size();
      char n[96];
      cl_mst_base += static_cast<uint64_t>(j.jump);
      int64_t widest_pos = 0;
      int64_t widest_neg = 0;
      int64_t widest_off = 0;
      int on_rail = 0;
      int mismatches = 0;
      int unlocked = 0;
      int uncapable = 0;
      const int exchanges = pdm.count;
      for (int k = 0; k < j.pairs; k++) {
        if ((dut->pub_flags_o & FL_SYNCOK) == 0) unlocked++;
        if ((dut->pub_flags_o & FL_ASCAP) == 0) uncapable++;
        const int64_t off = closed_loop_pair(k);
        if (k == 0)
          expect("slew: real jump starts the level", dut->phc_slew_active_o, 1);
        if (k >= j.pairs - 8)
          expect("slew: ordinary frequency tracking stays inactive",
                 dut->phc_slew_active_o, 0);
        if (last_adj() != adj_bits(svm.addend)) mismatches++;
        const int64_t a = static_cast<int32_t>(last_adj());
        widest_pos = a > widest_pos ? a : widest_pos;
        widest_neg = a < widest_neg ? a : widest_neg;
        if (a == SV_AMAX || a == -SV_AMAX) on_rail++;
        const int64_t mag = off < 0 ? -off : off;
        widest_off = mag > widest_off ? mag : widest_off;
      }
      snprintf(n, sizeof n, "%s: every pair locked", j.tag);
      expect(n, unlocked, 0);
      // the slew outlasts allowedLostResponses + 1 Pdelay intervals, and
      // the peer delay keeps being measured all through it
      snprintf(n, sizeof n, "%s: asCapable holds throughout", j.tag);
      expect(n, uncapable, 0);
      snprintf(n, sizeof n, "%s: over 4 Pdelay exchanges complete", j.tag);
      expect(n, pdm.count - exchanges > 4 ? 1 : 0, 1);
      snprintf(n, sizeof n, "%s: every addend matches the mirror", j.tag);
      expect(n, mismatches, 0);
      snprintf(n, sizeof n, "%s: never more than 100 us, so never a step",
               j.tag);
      expect(n, widest_off <= SV_STEP_LOCKED_NS, 1);
      snprintf(n, sizeof n, "%s: the trim never exceeds +200 ppm", j.tag);
      expect(n, widest_pos <= SV_AMAX, 1);
      snprintf(n, sizeof n, "%s: the trim never exceeds -200 ppm", j.tag);
      expect(n, widest_neg >= -SV_AMAX, 1);
      snprintf(n, sizeof n, "%s: the trim rides its clamp", j.tag);
      expect(n, j.jump > 0 ? widest_pos : -widest_neg,
             static_cast<uint64_t>(SV_AMAX));
      snprintf(n, sizeof n, "%s: several pairs on the clamp", j.tag);
      expect(n, on_rail >= 3, 1);
      const int32_t final_off = static_cast<int32_t>(dut->pub_offset_o);
      snprintf(n, sizeof n, "%s: the loop settles back to lock", j.tag);
      expect(n, final_off > -200 && final_off < 200, 1);
      expect("slew: real correction has one uninterrupted interval",
             slew_edges.size() - edge0, 2);
      if (slew_edges.size() == edge0 + 2) {
        expect("slew: real correction clears on a rate write",
               slew_edges.back().active, 0);
        printf("SLEW TRACE %s: active for %llu cycles (2 MHz), final offset %d ns, trim %d\n",
               j.tag, static_cast<unsigned long long>(slew_edges.back().cycle -
                   slew_edges[edge0].cycle), final_off, phc_adj);
      }
    }
    expect("long slew: no step pulse", steps_seen.size(), s0);
  }

  // ---- 16: a Follow_Up with the wrong sequenceId pairs with nothing -----
  void pair_nothing_with_a_wrong_sequence_follow_up() {
    TRX6 = 40000000000ull;
    {
      uint32_t off_before = dut->pub_offset_o;
      Frame f = ptp(0x0, 0x0400, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, TRX6);
      run(2000);
      Frame g = follow_up(0x0401, 0, TRX6 - 5000);   // wrong seq
      send_frame(g.b, TRX6 + 500);
      run(6000);
      expect("mismatched seq dropped", dut->pub_offset_o, off_before);
      Frame h = follow_up(0x0400, 0, TRX6 - 5000);   // the right one
      send_frame(h.b, TRX6 + 600);
      run(6000);
      const uint64_t OFF6 = TRX6 - (TRX6 - 5000 + static_cast<uint64_t>(pdm.d));
      expect("matching FU still lands", static_cast<uint32_t>(dut->pub_offset_o),
             static_cast<uint32_t>(OFF6));
      servo_mirror(static_cast<int64_t>(OFF6), false);
      expect("matching FU steers as the mirror", last_adj(),
             adj_bits(svm.addend));
    }
  }

  // ---- 17: a Follow_Up from the wrong source pairs with nothing ---------
  void pair_nothing_with_a_follow_up_from_the_wrong_source() {
    const uint64_t IMPOSTOR = 0x00DEADFFFE000001ull;
    {
      uint32_t off_before = dut->pub_offset_o;
      Frame f = ptp(0x0, 0x0410, 0, 0x0208, 10);
      f.ts(0);
      send_frame(f.b, TRX6 + 1000000000ull);
      run(2000);
      Frame g = follow_up(0x0410, 0, TRX6 + 1000000000ull - 7000, IMPOSTOR);
      send_frame(g.b, TRX6 + 1000000500ull);
      run(6000);
      expect("impostor FU dropped", dut->pub_offset_o, off_before);
      Frame h = follow_up(0x0410, 0, TRX6 + 1000000000ull - 7000);
      send_frame(h.b, TRX6 + 1000000600ull);
      run(6000);
      const uint64_t OFF7 = 7000 - static_cast<uint64_t>(pdm.d);
      expect("paired FU still lands", static_cast<uint32_t>(dut->pub_offset_o),
             static_cast<uint32_t>(OFF7));
      servo_mirror(static_cast<int64_t>(OFF7), false);
      expect("paired FU steers as the mirror", last_adj(),
             adj_bits(svm.addend));
    }
  }

  // ---- 18: gmId tie -> stepsRemoved -> sourcePortIdentity ---------------
  // same GM and vector through a second announcer with a LOWER source
  // identity: the source tiebreak switches the parent; sync-ok and the
  // GM identity hold (no adoption flicker)
  void break_btca_ties_on_steps_then_source() {
    const uint64_t SRC2 = 0x0011223344556677ull;
    {
      expect("sync-ok up before the switch",
             dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
      announce(40, 100, GMID, 0, SRC2);
      expect("source tiebreak switches parent", dut->pub_parent_id_o, SRC2);
      expect("gm survives the switch", dut->pub_gm_id_o, GMID);
      expect("no flicker on the switch",
             dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
      // a LONGER path to the same GM loses on stepsRemoved
      announce(41, 100, GMID, 1, 0x00F0F0FFFE000001ull);
      expect("longer path rejected", dut->pub_parent_id_o, SRC2);
      // and a SHORTER path wins on stepsRemoved BEFORE the source
      // tiebreak: the parent re-roots deeper, then a higher-identity
      // announcer with fewer hops takes over
      announce(46, 100, GMID, 3, SRC2);
      const uint64_t SRC5 = 0x00F1F1FFFE000009ull;
      announce(47, 100, GMID, 1, SRC5);
      expect("shorter path wins", dut->pub_parent_id_o, SRC5);
    }
  }

  // ---- 18b: a delayed dispatch must not act on a torn epoch -------------
  // a pdelay-req occupies the uCPU; a worse announce and then a Sync
  // from the CURRENT PARENT arrive zero-gap. Sync frames never write
  // the announce bank words. A delayed handler that reads the live bank can
  // combine the announce's worse vector with the Sync's current-parent
  // source, turn it into an unconditional parent-update take, and wrongfully
  // seize mastership. The frozen Announce context makes that R8 failure
  // mode deterministic and impossible without relying on sequenceId.
  void read_a_complete_frozen_epoch_in_a_delayed_dispatch() {
    Frame q = ptp(0x2, 0x7777, 0, 0x0000, 20);
    q.u64(0); q.u16(0); q.ts(0);
    q.b.resize(68);
    send_frame(q.b, phc() + 150);
    Frame a = ptp(0xB, 60, 0, 0x0008, 42, 0x00A0A0FFFE000011ull);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(200); a.u32(OUR_CQ); a.u8(248);
    a.u64(0x00A0A0FFFE0000AAull);
    a.u16(0); a.u8(0xA0);
    a.u16(0x0008); a.u16(8); a.u64(0x00A0A0FFFE0000AAull);
    Frame sy = ptp(0x0, 0x7778, 0, 0x0208, 10, 0x00F1F1FFFE000009ull);
    sy.ts(0);
    send_frame(a.b, phc() + 300);
    send_frame(sy.b, phc() + 400);               // zero-gap, parent src
    run(20000);
    expect("no wrongful takeover", dut->pub_flags_o & FL_AMGM, 0);
    expect("gm undisturbed by the race", dut->pub_gm_id_o, GMID);
    expect("parent undisturbed by the race", dut->pub_parent_id_o,
           0x00F1F1FFFE000009ull);
  }

  // ---- 18c: #68 -- after a grandmaster change the servo stays locked ----
  // phase 18's parent announces a DIFFERENT grandmaster with the same
  // vector: a parent update, so it is taken, and a new identity, so it is
  // the full adoption that clears sync-ok. The servo was locked and stays
  // locked, so the threshold is still 100 us: the next pair, 50 us off --
  // over the link-up 20 us -- slews with no step pulse. A second identity
  // change, then a pair 5 ms behind: over 100 us, one step pulse
  void stay_locked_across_a_grandmaster_change() {
    const uint64_t SRC5 = 0x00F1F1FFFE000009ull;
    const uint64_t GM_B = 0x00B0B0FFFE00000Bull;
    const uint64_t GM_C = 0x00C0C0FFFE00000Cull;
    const uint64_t T18C = 50000000000ull;
    const size_t s0 = steps_seen.size();
    expect_policy_pair("GM change: the pair before it", 0x0600, T18C, 3000,
                       false, false, SRC5);
    announce(48, 100, GM_B, 1, SRC5);
    expect("GM change: new identity adopted", dut->pub_gm_id_o, GM_B);
    expect("GM change: same parent", dut->pub_parent_id_o, SRC5);
    expect("GM change: still slave", dut->pub_flags_o & 3, FL_PRESENT);
    expect_policy_pair("GM change, +50 us", 0x0601, T18C + 125000000ull,
                       50000, false, false, SRC5, 0);
    expect("GM change, +50 us: no step pulse", steps_seen.size(), s0);
    announce(49, 100, GM_C, 1, SRC5);
    expect("GM change again: new identity adopted", dut->pub_gm_id_o, GM_C);
    expect_policy_pair("GM change, -5 ms", 0x0602, T18C + 250000000ull,
                       -5000000ll, false, true, SRC5, 0);
    expect("GM change, -5 ms: one step pulse", steps_seen.size(), s0 + 1);
  }

  // ---- 18d: #68 -- a failover after a receipt timeout stays locked ------
  // the usual way a grandmaster disappears: its Syncs stop, the 375 ms
  // receipt timeout ages it with asCapable held and this plane becomes
  // master (#89), and the parent then carries a new grandmaster: its Sync
  // first (heard as master), then its Announce, which is adopted through
  // the same parent. Only an asCapable rise re-arms the link-up (the
  // manager's ruling on #68), so the servo is still locked: 50 us behind,
  // the first pair slews with no step pulse. A second failover the same
  // way, then 150 us ahead: over 100 us, one step pulse of -offset
  void stay_locked_across_a_failover_after_a_receipt_timeout() {
    const uint64_t SRC5 = 0x00F1F1FFFE000009ull;
    const uint64_t T18D = 52000000000ull;
    struct Failover {
      const char *tag;
      uint64_t from;
      uint64_t to;
      int64_t off;
      bool steps;
    };
    const std::array<Failover, 2> failovers = {{
      {"failover, -50 us", 0x00C0C0FFFE00000Cull, 0x00D0D0FFFE00000Dull,
       -50000, false},
      {"failover, +150 us", 0x00D0D0FFFE00000Dull, 0x00E0E0FFFE00000Eull,
       150000, true},
    }};
    for (size_t i = 0; i < failovers.size(); i++) {
      const Failover &f = failovers[i];
      char n[96];
      // the old grandmaster still announces; only its Syncs stop
      announce(static_cast<uint16_t>(50 + 2 * i), 100, f.from, 1, SRC5);
      snprintf(n, sizeof n, "%s: the receipt timeout comes first", f.tag);
      expect(n, wait_flags(FL_AMGM, FL_AMGM, 900000ull), 1);
      snprintf(n, sizeof n, "%s: asCapable held", f.tag);
      expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
      snprintf(n, sizeof n, "%s: the new grandmaster's Sync is heard", f.tag);
      expect(n, hear_a_pair_as_master(static_cast<uint16_t>(0x0618 + i),
                                      T18D - 500000000ull +
                                          static_cast<uint64_t>(i) *
                                              1000000000ull,
                                      SRC5), 1);
      announce(static_cast<uint16_t>(51 + 2 * i), 100, f.to, 1, SRC5);
      snprintf(n, sizeof n, "%s: new identity adopted", f.tag);
      expect(n, dut->pub_gm_id_o, f.to);
      snprintf(n, sizeof n, "%s: same parent", f.tag);
      expect(n, dut->pub_parent_id_o, SRC5);
      const size_t s0 = steps_seen.size();
      expect_policy_pair(f.tag, static_cast<uint16_t>(0x0610 + i),
                         T18D + static_cast<uint64_t>(i) * 1000000000ull,
                         f.off, false, f.steps, SRC5, 0);
      snprintf(n, sizeof n, "%s: %s", f.tag,
               f.steps ? "one step pulse" : "no step pulse");
      expect(n, steps_seen.size(), s0 + (f.steps ? 1u : 0u));
    }
  }

  // ---- 19: the parent degrades below us -> immediate takeover -----------
  // 10.3.5: a parent update replaces the best; ours now wins the
  // contest and become-master runs WITHOUT waiting any timeout. #84: the
  // grandmaster's own time is the domain's, so becoming grandmaster keeps
  // the sync-ok verdict phase 18d left high, in the commit that changes the
  // grandmaster to thisClock. That Announce waits behind a stalled Pdelay
  // response until the Sync receipt watch 18d's last pair armed has
  // expired, so the timeout's event is queued behind the takeover's. The
  // master it then meets has no received information to age (#89), so it
  // keeps sync-ok, and its own commit names thisClock with sync-ok again
  void take_mastership_when_the_parent_degrades() {
    expect("sync-ok high before the takeover",
           dut->pub_flags_o & FL_SYNCOK, FL_SYNCOK);
    const size_t c0 = commit_snaps.size();
    dut->tx_ready_i = 0;
    {
      Frame q = ptp(0x2, 0x6C6C, 0, 0x0000, 20, PEER_CID);
      q.u64(0); q.u16(0); q.ts(0); q.b.resize(68);
      send_frame(q.b, phc() + 100);
      run(2000);  // response serializer is now non-idle and holds dispatch
    }
    enqueue_announce(42, 250, 0xAABBCCFFFE010203ull, 0, 0x00F1F1FFFE000009ull,
                     {0xAABBCCFFFE010203ull}, 5000000);
    run(760000);  // 380 ms: past the 375 ms watch armed before this phase
    const size_t c_held = commit_snaps.size();
    dut->tx_ready_i = 1;
    run_svc(30000);
    expect("degraded parent yields NOW", dut->pub_flags_o & 3,
           FL_PRESENT | FL_AMGM);
    expect("gm is us again", dut->pub_gm_id_o, OUR_CID);
    expect("#84 takeover: nothing commits while dispatch is held",
           c_held, c0);
    // the takeover commit, and none from the queued timeout behind it
    size_t named = 0;
    size_t named_synced = 0;
    for (size_t k = c0; k < commit_snaps.size(); k++) {
      if (commit_snaps[k].gm != OUR_CID) continue;
      named++;
      if ((commit_snaps[k].flags & (FL_AMGM | FL_SYNCOK)) ==
          (FL_AMGM | FL_SYNCOK))
        named_synced++;
    }
    expect("#84 takeover: its commit names thisClock with sync-ok",
           c0 < commit_snaps.size() && commit_snaps[c0].gm == OUR_CID &&
               (commit_snaps[c0].flags & FL_SYNCOK),
           1);
    expect("#84 takeover: the queued receipt timeout commits after it",
           named >= 2, 1);
    expect("#84 takeover: a queued receipt timeout keeps sync-ok",
           named_synced == named &&
               (dut->pub_flags_o & (FL_AMGM | FL_SYNCOK)) ==
                   (FL_AMGM | FL_SYNCOK), 1);
  }

  // ---- 20: every two-step Sync carries a zero reserved body --------------
  void keep_the_two_step_sync_body_zero() {
    tx_seen = txf.size();
    std::vector<uint8_t> sy = wait_tx(0x0, 800000);
    if (!sy.empty()) {
      uint8_t reserved = 0;
      for (int i = 48; i < 58; i++) reserved |= sy[i];
      expect("later sync body stays zero", reserved, 0);
    }
  }

  // ---- 21: an asCapable fall stops sync consumption ---------------------
  // and, for #68, both sides of the link-up rule. Phase 19 made this plane
  // grandmaster with asCapable held, and only an asCapable rise re-arms
  // the link-up (the manager's ruling), so the servo is still locked on
  // the return from mastership: 50 us ahead, the first pair after the
  // re-adoption slews with no step pulse. The first pair after asCapable
  // falls and returns is a link-up: 25 us behind, it steps once. Phase
  // 19's queued receipt timeout found the master role, yet the port's
  // syncReceiptTimeoutTime had passed all the same (802.1AS-2011 10.3.11),
  // so the grandmaster's Announce is aged at once until its Sync is heard
  void stop_consuming_sync_when_ascapable_falls() {
    announce(0x042B, 100, GMID, 0, PEER_CID);
    expect("#89 takeover: the queued receipt timeout leaves the port aged",
           (dut->pub_flags_o & (FL_PRESENT | FL_AMGM)) ==
                   (FL_PRESENT | FL_AMGM) &&
               dut->pub_gm_id_o == OUR_CID, 1);
    hear_a_pair_as_master(0x04FF, TRX6 + 4500000000ull);
    announce(43, 100, GMID, 0, PEER_CID);        // adopt again
    expect("re-adopted", dut->pub_flags_o & 3, FL_PRESENT);
    expect("return from mastership: asCapable held",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    const size_t s0 = steps_seen.size();
    expect_policy_pair("return from mastership, +50 us", 0x0500,
                       TRX6 + 5000000000ull, 50000, false, false, PEER_CID, 0);
    expect("return from mastership, +50 us: no step pulse",
           steps_seen.size(), s0);
    const uint64_t OFF_A = 50000;
    pd_mode = PD_FAR;
    {
      int base = pdm.count;
      expect("far exchange ran", wait_exchanges(base + 1, 4000000ull), 1);
      run(4000);
    }
    expect("capable fell", dut->pub_flags_o & FL_ASCAP, 0);
    size_t writes = steps_seen.size() + adj_seen.size();
    sync_pair(0x0501, TRX6 + 6000000000ull, TRX6 + 6000000000ull - 9000);
    expect("uncapable pair dropped", static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(OFF_A));
    expect("uncapable pair never steers",
           steps_seen.size() + adj_seen.size(), writes);
    pd_mode = PD_NORMAL;
    announce(44, 100, GMID, 0, PEER_CID);        // keep the GM elected
    expect("capable again", wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    announce(45, 100, GMID, 0, PEER_CID);
    expect_policy_pair("link-up after asCapable returns, -25 us", 0x0502,
                       TRX6 + 9000000000ull, -25000, true, true);
  }

  // ---- 21b: become resets the best record -- no ghost GM ----------------
  // Sync and Announce silence ride out the receipt timeout (pdelay keeps
  // asCapable alive), the plane becomes master, and the DEAD parent's
  // record must be gone: a mediocre newcomer (worse than the ghost,
  // better than us) must be ADOPTED, not lose to a ghost. The Sync
  // receipt timeout aged the port (#89), so the newcomer's Sync comes
  // first, as a live grandmaster's does
  void reset_the_best_record_on_become() {
    NEWGM = 0x00BEEFFFFE000002ull;
    NEWSRC = 0x00BEEFFFFE000001ull;
    {
      expect("quiet ride to mastership",
             wait_flags(FL_AMGM, FL_AMGM, 8000000ull), 1);
      run(200);  // reach the PathTrace write and COMMIT after the flags write
      expect("gm is us after the quiet", dut->pub_gm_id_o, OUR_CID);
      expect("own-GM transition publishes count one", dut->pub_path_count_o, 1);
      expect("own-GM transition publishes thisClock at entry 0",
             pub_path_head(), OUR_CID);
      for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
        char n[72]; snprintf(n, sizeof(n), "own-GM transition clears tail %u", k);
        expect(n, pub_path_tail(k), 0);
      }
      expect("the newcomer's Sync is heard",
             hear_a_pair_as_master(0x0570, TRX6 + 12000000000ull, NEWSRC), 1);
      announce(70, 150, NEWGM, 0, NEWSRC);
      expect("newcomer adopted, no ghost", dut->pub_gm_id_o, NEWGM);
      expect("newcomer is the parent", dut->pub_parent_id_o, NEWSRC);
    }
  }

  // ---- 21c: the priority vector outranks the identity -------------------
  // worse pv, lower gmId: 10.3.5 compares the vector FIRST, so this
  // must be rejected -- a swapped compare order would adopt it
  void outrank_the_identity_with_the_priority_vector() {
    announce(71, 160, 0x0000000000000005ull, 0, 0x00C0FFEE00000001ull);
    expect("vector outranks identity", dut->pub_gm_id_o, NEWGM);
  }

  // ---- 21d: the queue epoch makes the delayed case PROCESS --------------
  // the same delayed-dispatch shape as 18b, but with a BETTER announce:
  // the Announce's complete enqueue-time words survive its successor, so the
  // plane ADOPTS instead of dropping or mixing a live-bank epoch
  void process_a_better_delayed_announce_from_its_epoch() {
    const uint64_t GMC = 0x00CAFEFFFE000003ull;
    {
      Frame q = ptp(0x2, 0x7779, 0, 0x0000, 20);
      q.u64(0); q.u16(0); q.ts(0);
      q.b.resize(68);
      send_frame(q.b, phc() + 150);
      Frame a = ptp(0xB, 72, 0, 0x0008, 42, 0x00CAFEFFFE000004ull);
      for (int i = 0; i < 10; i++) a.u8(0);
      a.u16(0xFFC4); a.u8(0);
      a.u8(80); a.u32(OUR_CQ); a.u8(248);
      a.u64(GMC);
      a.u16(0); a.u8(0xA0);
      a.u16(0x0008); a.u16(8); a.u64(GMC);
      Frame sy = ptp(0x0, 0x777A, 0, 0x0208, 10, NEWSRC);
      sy.ts(0);
      send_frame(a.b, phc() + 300);
      send_frame(sy.b, phc() + 400);               // zero-gap, parent src
      run(20000);
      expect("torn better announce adopts", dut->pub_gm_id_o, GMC);
      expect("its announcer is the parent", dut->pub_parent_id_o,
             0x00CAFEFFFE000004ull);
    }
  }

  // ---- 22: a negative pdelay inside Milan's -80..0 ns is accepted -------
  // Milan v1.2 4.2.6.2.7's minimum tolerance; since #120 every delay down
  // to -150 ns is (phases 62 and 63), and this one is published as computed
  void accept_a_negative_delay_inside_the_milan_floor() {
    pd_mode = PD_NEG;
    {
      int base = pdm.count;
      expect("neg exchange ran", wait_exchanges(base + 1, 4000000ull), 1);
      run(4000);
    }
    expect("neg pdelay published", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
    expect("neg pdelay inside Milan's tolerance",
           pdm.d < 0 && pdm.d >= -80, 1);
    expect("neg keeps capable", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
  }

  // ---- 23: over the 800 ns threshold -> asCapable falls -----------------
  void drop_ascapable_over_the_threshold() {
    pd_mode = PD_FAR;
    {
      int base = pdm.count;
      expect("far exchange ran", wait_exchanges(base + 1, 4000000ull), 1);
      run(4000);
    }
    expect("far pdelay published", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
    expect("far pdelay over thresh", pdm.d > 800, 1);
    expect("threshold clears capable", dut->pub_flags_o & FL_ASCAP, 0);
  }

  // ---- 24: recovery takes two good exchanges again ----------------------
  void recover_ascapable_in_two_good_exchanges() {
    pd_mode = PD_NORMAL;
    {
      int base = pdm.count;
      expect("recovery ex1 ran", wait_exchanges(base + 1, 4000000ull), 1);
      run(4000);
      expect("one good is not enough", dut->pub_flags_o & FL_ASCAP, 0);
      expect("recovery ex2 ran", wait_exchanges(base + 2, 4000000ull), 1);
      run(4000);
      expect("two goods recover", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    }
  }

  // ---- 25: #90/#91 -- lost responses clear asCapable at the FIFTH --------
  // 802.1AS-2011 11.2.15.3, Figure 11-8 as corrected by Cor1 and Cor2: an
  // interval that ends without a completed exchange is RESET, which
  // increments lostResponses while it is at most allowedLostResponses (3)
  // and only otherwise clears asCapable. The beat that sends request k + 1
  // judges request k, so k - 1 losses stand once the k-th request of a run
  // has gone out: four after the fifth (asCapable kept), five after the
  // sixth (asCapable cleared). Each shape runs from a completed exchange:
  // no response, a response without its Follow_Up, and (#91) a duplicated
  // response, which takes WAITING_FOR_PDELAY_RESP_FOLLOW_UP to RESET, and
  // three responses, whose third may not re-arm the reset exchange. A
  // pairing with a later response would publish a delay 60 ns longer
  struct LossShape { const char *tag; PdMode mode; };
  void clear_ascapable_at_the_fifth_lost_response() {
    const std::array<LossShape, 4> shapes = {{
      {"#90 no response", PD_OFF},
      {"#90 no follow-up", PD_NOFU},
      {"#91 duplicated response", PD_DUP},
      {"#91 three responses", PD_DUP3},
    }};
    for (size_t s = 0; s < shapes.size(); s++) {
      const LossShape &sh = shapes[s];
      char n[96];
      pd_mode = PD_NORMAL;
      snprintf(n, sizeof n, "%s: runs from a capable plane", sh.tag);
      expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
      snprintf(n, sizeof n, "%s: runs from a completed exchange", sh.tag);
      expect(n, wait_exchanges(pdm.count + 1, 4000000ull), 1);
      const uint32_t pd = dut->pub_pdelay_ns_o;
      pd_mode = sh.mode;
      const uint64_t mark = pd_reqs_sent;
      for (uint64_t k = 1; k <= 6; k++) {
        snprintf(n, sizeof n, "%s: request %llu goes out", sh.tag,
                 static_cast<unsigned long long>(k));
        expect(n, wait_requests(mark + k, 4000000ull), 1);
        run(2000);
        if (k == 2) {
          snprintf(n, sizeof n, "%s: one loss keeps asCapable", sh.tag);
          expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
        } else if (k == 5) {
          snprintf(n, sizeof n, "%s: four losses keep asCapable", sh.tag);
          expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
        } else if (k == 6) {
          snprintf(n, sizeof n, "%s: the fifth loss clears asCapable", sh.tag);
          expect(n, dut->pub_flags_o & FL_ASCAP, 0);
        }
      }
      // a duplicated exchange carries a Follow_Up a re-armed pairing
      // would complete, 60 ns longer
      if (sh.mode == PD_DUP || sh.mode == PD_DUP3) {
        snprintf(n, sizeof n, "%s: no exchange completes", sh.tag);
        expect(n, dut->pub_pdelay_ns_o, pd);
      }
    }
  }

  // ---- 26: a window wider than 2^32 ns must not update the ratio --------
  // the OFF span above left > 4.3 s between answered exchanges; the
  // first answer after it takes the staleness path in model and DUT
  void hold_the_ratio_across_a_stale_window() {
    pd_mode = PD_NORMAL;
    {
      int base = pdm.count;
      expect("post-gap exchange ran", wait_exchanges(base + 1, 4000000ull), 1);
      run(4000);
    }
    expect("gap took the stale path", pdm.stale_skip, 1);
    expect("stale window skips ratio", dut->pub_pdelay_ns_o,
           static_cast<uint32_t>(pdm.d));
  }

  // ---- 26b: a completed exchange cannot be completed again --------------
  // Figure 11-8 (Cor2-2015): after the pair, only the interval timer
  // leaves WAITING_FOR_PDELAY_INTERVAL_TIMER; a replayed Pdelay_Resp +
  // Follow_Up for the same sequenceId is not an exchange. asCapable is
  // down (phase 25) with ONE exchange in (phase 26), so a second
  // completion in this interval would raise it a request early (Milan
  // 4.2.6.2.4); a skewed replay (t4 + 2000: D 600 -> 1600) would
  // overwrite the genuine delay and clear the ladder (FPGA-gPTP #8)
  void refuse_to_complete_an_exchange_twice() {
    pd_mode = PD_SKIP;
    size_t rqi = 0;
    bool found = false;
    for (size_t i = txf.size(); i-- > 0;)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2 && txns[i]) {
        rqi = i;
        found = true;
        break;
      }
    expect("26b: the request phase 26 answered", found, 1);
    uint16_t seq = found ? fld16(txf[rqi], 44) : 0;
    uint64_t t1 = found ? txns[rqi] : 0;
    uint64_t t2 = peer_ns(t1 + 300), t3 = t2 + 20000, t4 = t1 + 21200;
    uint32_t pd0 = dut->pub_pdelay_ns_o;
    expect("26b: asCapable down, one exchange in",
           dut->pub_flags_o & FL_ASCAP, 0);
    for (int k = 0; k < 2; k++) {
      uint64_t skew = k ? 2000 : 0;          // the identical pair, then skewed
      Frame f = ptp(0x3, seq, 0, 0x0200, 20);
      f.ts(t2); f.u64(OUR_CID); f.u16(1);
      send_frame(f.b, t4 + skew);
      run(2000);
      Frame g = ptp(0xA, seq, 0, 0x0000, 20);
      g.ts(t3); g.u64(OUR_CID); g.u16(1);
      send_frame(g.b, t4 + skew + 1000);
      run(6000);
      const char *tag = k ? "skewed replay" : "replayed identical pair";
      char n[96];
      snprintf(n, 96, "%s: not a second exchange", tag);
      expect(n, dut->pub_flags_o & FL_ASCAP, 0);
      snprintf(n, 96, "%s: pdelay unmoved", tag);
      expect(n, dut->pub_pdelay_ns_o, pd0);
    }
    pd_seen = txf.size();
    pd_mode = PD_NORMAL;
  }

  // ---- 27: the multiple-responder cease rule (Milan 4.2.6.2.5) ----------
  // three successive requests each answered by two distinct identities
  // stop Pdelay_Req transmission and drop asCapable; the (bench-
  // shortened) resume timer restarts requests and the ladder re-earns
  void cease_on_multiple_responders_and_re_earn() {
    pd_mode = PD_NORMAL;                         // regain capable first
    expect("capable before the storm",
           wait_flags(FL_ASCAP, FL_ASCAP, 6000000ull), 1);
    pd_mode = PD_DUAL;
    expect("storm clears capable... eventually",
           wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    size_t mark = txf.size();
    run_svc(5000000);                            // 2.5 s of silence?
    int reqs = 0;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2) reqs++;
    expect("ceased: no requests", reqs, 0);
    // forged Resp+Resp_FU pairs echoing our identity must not climb
    // the ladder while ceased (the completion path is gated). A real
    // forger replays against the LAST genuine request: the engine pairs
    // on its sequenceId (11.2.15.3) and computes the turnaround from its
    // stored t1, so the forgery must reuse both or self-defeat before
    // the gate it is here to probe. The pair's t3 is skewed +2 us: a
    // completion behind a missing gate would publish -400 ns (once
    // completed, the request admits no second pair, so the delay is the
    // observable, not a second climb)
    uint64_t t1_last = 0;
    uint16_t seq_last = 0;
    for (size_t i = txf.size(); i-- > 0;)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2 && txns[i]) {
        t1_last = txns[i];
        seq_last = fld16(txf[i], 44);
        break;
      }
    expect("a genuine t1 to replay against", t1_last != 0, 1);
    uint32_t pd_cease = dut->pub_pdelay_ns_o;
    for (int k = 0; k < 2; k++) {
      uint64_t t1f = t1_last, t2f = peer_ns(t1f + 300),
               t3f = t2f + 20000 + 2000, t4f = t1f + 21200;
      Frame f = ptp(0x3, seq_last, 0, 0x0200, 20);
      f.ts(t2f); f.u64(OUR_CID); f.u16(1);
      send_frame(f.b, t4f);
      run(2000);
      Frame g = ptp(0xA, seq_last, 0, 0x0000, 20);
      g.ts(t3f); g.u64(OUR_CID); g.u16(1);
      send_frame(g.b, t4f + 1000);
      run(4000);
    }
    expect("forged pairs cannot climb mid-cease",
           dut->pub_flags_o & FL_ASCAP, 0);
    expect("forged pairs cannot publish mid-cease",
           dut->pub_pdelay_ns_o, pd_cease);
    pd_mode = PD_NORMAL;
    size_t mark2 = txf.size();
    bool resumed = false;
    for (int k = 0; k < 40 && !resumed; k++) {
      run_svc(200000);
      for (size_t i = mark2; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2) resumed = true;
    }
    expect("resume timer restarts requests", resumed, 1);
    expect("the ladder re-earns",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    // duplicates from the SAME identity are not a storm (4.2.6.2.5
    // says multiple CLOCK IDENTITIES): requests keep going out through
    // four dup-answered intervals. Each is a lost response (#91, phase
    // 25), and four losses leave capable standing
    pd_mode = PD_DUP;
    {
      const uint64_t mark = pd_reqs_sent;
      expect("#91 duplicates are not a storm: requests keep going out",
             wait_requests(mark + 5, 12000000ull), 1);
      run(4000);
    }
    expect("duplicates are not a storm",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    pd_mode = PD_NORMAL;
  }

  // ---- 27b: a late second identity still ceases --------------------------
  // the second identity answers AFTER the first responder's Follow_Up,
  // so the exchange has already completed when its Pdelay_Resp arrives:
  // the handler refuses to re-arm (26b) but must still count the
  // identity for the Milan 4.2.6.2.5 rule. Three such intervals cease
  // Pdelay_Req and drop asCapable, the countdown resumes them, the
  // ladder re-earns (the review's probe; a completed path sent to END
  // instead of the bookkeeping passes phase 27, whose second identity
  // answers before the Follow_Up, and fails here)
  void cease_on_a_late_second_identity() {
    pd_mode = PD_NORMAL;
    expect("27b: capable before the late-second storm",
           wait_flags(FL_ASCAP, FL_ASCAP, 6000000ull), 1);
    pd_mode = PD_DUAL_LATE;
    expect("27b: a late second identity still ceases",
           wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    size_t mark = txf.size();
    run_svc(5000000);                            // 2.5 s of silence?
    int reqs = 0;
    for (size_t i = mark; i < txf.size(); i++)
      if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2) reqs++;
    expect("27b: ceased, no requests", reqs, 0);
    pd_mode = PD_NORMAL;
    size_t mark2 = txf.size();
    bool resumed = false;
    for (int k = 0; k < 40 && !resumed; k++) {
      run_svc(200000);
      for (size_t i = mark2; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2) resumed = true;
    }
    expect("27b: the countdown resumes requests", resumed, 1);
    expect("27b: the ladder re-earns",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
  }

  // ---- 28: a warm reset during a cease still resumes ---------------------
  // scratch survives reset and the boot re-arms the cadence, so the
  // countdown completes; a timer-armed resume died with the reset and
  // stranded the cease until a bitstream reload (the review's finding)
  void resume_after_a_warm_reset_during_a_cease() {
    pd_mode = PD_DUAL;
    expect("second storm ceases",
           wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    run_svc(1000000);                            // eat into the countdown
    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    pd_mode = PD_NORMAL;
    size_t mark = txf.size();
    bool resumed = false;
    for (int k = 0; k < 50 && !resumed; k++) {
      run_svc(200000);
      for (size_t i = mark; i < txf.size(); i++)
        if (txf[i].size() > 14 && (txf[i][14] & 0xF) == 0x2) resumed = true;
    }
    expect("the cease survives reset and resumes", resumed, 1);
    expect("warm-reset deep-loop setup is capable",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    // #87: after the reset pathTrace is {thisClock} (10.3.12.1.1), and a
    // better grandmaster without a TLV writes none, so it stays
    const uint64_t WGM = 0x00C028FFFE000001ull;
    const size_t empty_c0 = commit_snaps.size();
    const uint16_t empty_d0 = dut->dbg_rx_drop_o;
    send_announce(0xC027, 1, WGM, 0, PEER_CID, {}, phc() + 50);
    bool empty_selected = false;
    bool empty_mixed = false;
    for (size_t i = empty_c0; i < commit_snaps.size(); i++) {
      if ((commit_snaps[i].gm == WGM) &&
          (commit_snaps[i].parent == PEER_CID)) {
        if (committed_path_is(commit_snaps[i], {OUR_CID}))
          empty_selected = true;
        else
          empty_mixed = true;
      }
    }
    expect("#87 post-warm-reset TLV-less selection commits {thisClock}",
           empty_selected, 1);
    expect("#87 post-warm-reset TLV-less epoch never mixes a path",
           empty_mixed, 0);
    expect("post-warm-reset raw-empty GM", dut->pub_gm_id_o, WGM);
    expect("#87 post-warm-reset TLV-less count", dut->pub_path_count_o, 1);
    expect("#87 post-warm-reset TLV-less head", pub_path_head(), OUR_CID);
    for (unsigned k = 0; k < PATH_TAIL_SLOTS; k++) {
      char n[80]; snprintf(n, sizeof n,
                           "post-warm-reset raw-empty tail %u zero", k + 1);
      expect(n, pub_path_tail(k), 0);
    }
    expect("post-warm-reset raw-empty parser accepts",
           dut->dbg_rx_drop_o, empty_d0);
    std::vector<uint64_t> path = {WGM};
    for (unsigned i = 1; i < 8; i++)
      path.push_back(0x00C0280000000000ull + i);
    path.push_back(OUR_CID);                        // ninth, beyond ABI cap
    const size_t c0 = commit_snaps.size();
    const uint16_t d0 = dut->dbg_rx_drop_o;
    const uint64_t gm0 = dut->pub_gm_id_o;
    send_announce(0xC028, 1, WGM, 8, PEER_CID, path, phc() + 100);
    bool selected = false;
    for (size_t i = c0; i < commit_snaps.size(); i++)
      if (commit_snaps[i].gm == WGM) selected = true;
    expect("warm-reset ninth-hop self: never selected", selected, 0);
    expect("warm-reset ninth-hop self: parser accepts", dut->dbg_rx_drop_o,
           d0);
    expect("warm-reset ninth-hop self: GM unchanged", dut->pub_gm_id_o, gm0);
  }

  // ---- 28b: #68 -- a warm reset makes the next pair a link-up -----------
  // phase 28 left this plane a capable slave of WGM. Two pairs lock the
  // servo (the second, 30 us off, is a locked slew), then a warm reset.
  // Scratch survives it, lock included, but the reset clears asCapable,
  // and the ladder's rise, the only re-arm, makes the first pair after
  // the reset a link-up: 25 us ahead, it steps once
  void link_up_again_after_a_warm_reset() {
    const uint64_t WGM = 0x00C028FFFE000001ull;
    const uint64_t T28B = 60000000000ull;
    expect("warm-reset link-up: WGM elected", dut->pub_gm_id_o, WGM);
    expect_policy_pair("warm-reset link-up: first pair", 0x0700, T28B, 3000,
                       true, false);
    expect_policy_pair("warm-reset link-up: locked +30 us", 0x0701,
                       T28B + 125000000ull, 30000, false, false);
    warm_reset();
    expect("warm-reset link-up: the reset clears asCapable",
           dut->pub_flags_o & (FL_ASCAP | FL_SYNCOK), 0);
    expect("warm-reset link-up: capable again",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    announce(0xC029, 1, WGM, 0, PEER_CID);
    expect("warm-reset link-up: WGM re-adopted", dut->pub_gm_id_o, WGM);
    expect("warm-reset link-up: still slave", dut->pub_flags_o & 3,
           FL_PRESENT);
    expect_policy_pair("warm-reset link-up: +25 us", 0x0702,
                       T28B + 5000000000ull, 25000, true, true);
  }

  // ---- 29: a chasing Follow_Up cannot steal the Resp's arrival ----------
  // resp and resp-FU sent BACK-TO-BACK (no gap): the resp's event
  // dispatches while the FU's sof is already latching -- a single
  // ingress-ts register hands the resp the FU's arrival time and skews
  // the delay by half the gap (the parent fabric bench's finding);
  // the per-bank stamp keeps each frame's own
  void refuse_a_chasing_follow_up_the_resp_arrival() {
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    std::vector<uint8_t> rq = wait_tx(0x2, 4000000);
    expect("a request to chase", !rq.empty(), 1);
    uint16_t seq = rq.empty() ? 0
                 : static_cast<uint16_t>((rq[44] << 8) | rq[45]);
    size_t rqi = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rqi] == 0; k++) tick();
    uint64_t t1 = txns[rqi];
    uint64_t t2 = peer_ns(t1 + 300), t3 = t2 + 20000, t4 = t1 + 21200;
    Frame f = ptp(0x3, seq, 0, 0x0200, 20);
    f.ts(t2); f.u64(OUR_CID); f.u16(1);
    Frame g = ptp(0xA, seq, 0, 0x0000, 20);
    g.ts(t3); g.u64(OUR_CID); g.u16(1);
    send_frame(f.b, t4);
    send_frame(g.b, t4 + 100000);        // the chaser, zero-gap
    run(6000);
    model_exchange(t1, t2, t3, t4);
    expect("chased resp keeps its own stamp",
           dut->pub_pdelay_ns_o, static_cast<uint32_t>(pdm.d));
    pd_mode = PD_NORMAL;
  }

  // ---- 30: a runt chaser cannot poison the predecessor's stamp ----------
  // (the review's probe): a valid resp followed zero-gap by a 1-byte
  // fragment with a wild rx_ts -- the parser drops the runt without an
  // event, so its eof would land before the resp's bank flip; the
  // length-qualified commit refuses it
  void refuse_a_runt_chaser_the_predecessor_stamp() {
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    std::vector<uint8_t> rq = wait_tx(0x2, 4000000);
    expect("a request for the runt test", !rq.empty(), 1);
    uint16_t seq = rq.empty() ? 0
                 : static_cast<uint16_t>((rq[44] << 8) | rq[45]);
    size_t rqi = tx_seen - 1;
    for (int k = 0; k < 400 && txns[rqi] == 0; k++) tick();
    uint64_t t1 = txns[rqi];
    uint64_t t2 = peer_ns(t1 + 300), t3 = t2 + 20000, t4 = t1 + 21200;
    Frame f = ptp(0x3, seq, 0, 0x0200, 20);
    f.ts(t2); f.u64(OUR_CID); f.u16(1);
    send_frame(f.b, t4);
    std::vector<uint8_t> runt = {0xEE, 0xEE};
    send_frame(runt, t4 + 100000);       // the poison attempt, zero-gap
    // (two bytes: a 1-byte fragment's commit would only rewrite the
    // stale staging value -- the 2-byte shape is the one that lands
    // the runt's own stamp without the length qualification)
    run(400);
    Frame g = ptp(0xA, seq, 0, 0x0000, 20);
    g.ts(t3); g.u64(OUR_CID); g.u16(1);
    send_frame(g.b, t4 + 1000);
    run(6000);
    model_exchange(t1, t2, t3, t4);
    expect("runt cannot poison the stamp",
           dut->pub_pdelay_ns_o, static_cast<uint32_t>(pdm.d));
    pd_mode = PD_NORMAL;
  }

  // ---- 31: reset cannot strand a pre-reset egress claim -----------------
  // Scratch deliberately survives warm reset for the Milan cease countdown,
  // but the frame/event pipelines do not. A request whose boundary return is
  // lost across reset must not leave S_TXQ_TMR suppressing every later Req
  // and Sync. The resettable validity beside the LUTRAM claim makes the old
  // word read as empty until a post-reset transmitter writes a new one.
  void recover_the_request_cadence_across_reset() {
    pd_mode = PD_SKIP;
    drain_automatic_results();
    auto_txts = true;
    tx_seen = txf.size();
    size_t pre_reset_idx = 0;
    std::vector<uint8_t> pre_reset_req =
        wait_tx(0x2, 4000000, &pre_reset_idx);
    auto_txts = false;
    auto_pend = -1;
    expect("reset claim: request sent", pre_reset_req.empty() ? 0 : 1, 1);
    if (!pre_reset_req.empty())
      expect("reset claim: stamp withheld", txns[pre_reset_idx], 0);

    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    dut->tx_ready_i = 1;
    auto_txts = true;
    tx_seen = txf.size();
    std::vector<uint8_t> post_reset_req = wait_tx(0x2, 4000000);
    expect("reset claim: cadence restarts", post_reset_req.empty() ? 0 : 1, 1);
    drain_automatic_results();
  }

  void recover_the_response_claim_across_reset() {
    // The responder claim/context is the other reset-surviving scratch word.
    // Lose one response's return across reset, then require a fresh request
    // to produce a complete response pair instead of waiting behind the
    // orphaned pre-reset owner.
    const uint16_t RQ1 = 0x31A1;
    const uint16_t RQ2 = 0x31A2;
    auto_txts = false;
    Frame reset_q1 = ptp(0x2, RQ1, 0, 0x0000, 20, NEAR_CID);
    reset_q1.u64(0); reset_q1.u16(0); reset_q1.ts(0);
    reset_q1.b.resize(68);
    size_t reset_resp_mark = txf.size();
    send_frame(reset_q1.b, phc() + 1000);
    int pre_reset_resp = -1;
    for (int k = 0; k < 200000 && pre_reset_resp < 0; k++) {
      tick();
      for (size_t i = reset_resp_mark; i < txf.size(); i++)
        if (type_of(txf[i]) == 0x3 && seq_of(txf[i]) == RQ1)
          pre_reset_resp = static_cast<int>(i);
    }
    expect("reset response claim: response sent",
           pre_reset_resp >= 0 ? 1 : 0, 1);
    if (pre_reset_resp >= 0)
      expect("reset response claim: stamp withheld", txns[pre_reset_resp], 0);

    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    dut->tx_ready_i = 1;
    auto_txts = true;
    Frame reset_q2 = ptp(0x2, RQ2, 0, 0x0000, 20, NEAR_CID);
    reset_q2.u64(0); reset_q2.u16(0); reset_q2.ts(0);
    reset_q2.b.resize(68);
    reset_resp_mark = txf.size();
    send_frame(reset_q2.b, phc() + 2000);
    int post_reset_resp = -1;
    int post_reset_fu = -1;
    for (int k = 0; k < 300000 && post_reset_fu < 0; k++) {
      tick();
      for (size_t i = reset_resp_mark; i < txf.size(); i++) {
        if (type_of(txf[i]) == 0x3 && seq_of(txf[i]) == RQ2)
          post_reset_resp = static_cast<int>(i);
        if (type_of(txf[i]) == 0xA && seq_of(txf[i]) == RQ2)
          post_reset_fu = static_cast<int>(i);
      }
    }
    expect("reset response claim: fresh response sent",
           post_reset_resp >= 0 ? 1 : 0, 1);
    expect("reset response claim: fresh Follow_Up sent",
           post_reset_fu >= 0 ? 1 : 0, 1);
    drain_automatic_results();
  }

  void recover_the_sync_cadence_across_reset() {
    // Exercise the other producer of S_TXQ_TMR independently. Re-earn
    // asCapable and mastership, then lose a Sync's boundary return across
    // reset. A later request proves that the shared cadence claim recovered.
    pd_seen = txf.size();
    pd_mode = PD_NORMAL;
    expect("reset Sync claim: capable setup",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    expect("reset Sync claim: master setup",
           wait_flags(FL_AMGM, FL_AMGM, 12000000ull), 1);
    drain_automatic_results();
    auto_txts = true;
    size_t pre_reset_sync_idx = 0;
    std::vector<uint8_t> pre_reset_sync =
        wait_tx(0x0, 1000000, &pre_reset_sync_idx);
    auto_txts = false;
    auto_pend = -1;
    expect("reset Sync claim: Sync sent", pre_reset_sync.empty() ? 0 : 1, 1);
    if (!pre_reset_sync.empty())
      expect("reset Sync claim: stamp withheld", txns[pre_reset_sync_idx], 0);

    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    dut->tx_ready_i = 1;
    auto_txts = true;
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    std::vector<uint8_t> post_sync_reset_req = wait_tx(0x2, 4000000);
    expect("reset Sync claim: cadence restarts",
           post_sync_reset_req.empty() ? 0 : 1, 1);
    drain_automatic_results();
  }

  // ---- 32: two response claims survive downstream backpressure ----------
  // The parent can commit complete frames into its TX FIFO while the lane is
  // stopped. Request 2 therefore reaches the donor before response 1's real
  // boundary stamp. Hold it at the event-queue head; the stamp has a direct
  // priority dispatch path, clears claim/context 1, builds Resp_FU 1, and
  // only then may request 2 overwrite the scratch context. This also drives
  // tx_ready low at a frame's first byte, in its body, for one cycle and for
  // many cycles; only valid/ready handshakes enter the captured frame.
  void hold_two_response_claims_under_backpressure() {
    pd_mode = PD_SKIP;
    drain_automatic_results();
    auto_txts = false;
    for (int k = 0; k < 20000 && (dut->dbg_busy_o || dut->tx_valid_o); k++)
      tick();

    Frame q1 = ptp(0x2, Q1, 0, 0x0000, 20, C1);
    q1.u64(0); q1.u16(0); q1.ts(0); q1.b.resize(68);
    Frame q2 = ptp(0x2, Q2, 0, 0x0000, 20, C2);
    q2.b[42] = static_cast<uint8_t>(P2 >> 8);
    q2.b[43] = static_cast<uint8_t>(P2);
    q2.u64(0); q2.u16(0); q2.ts(0); q2.b.resize(68);

    const size_t mark = txf.size();
    const uint16_t evdrop0 = dut->dbg_ev_drop_o;
    dut->tx_ready_i = 0;
    const uint64_t Q1_RX = phc() + 1000;
    send_frame(q1.b, Q1_RX);
    const uint64_t Q2_RX = phc() + 2000;
    send_frame(q2.b, Q2_RX);
    // Two accepted chasers consume both ping-pong banks while request 2 is
    // held behind response 1's claim. Its event-queue snapshot, not either
    // live bank, must still feed the second response and Follow_Up.
    Frame chase1 = ptp(0xC, 0xD00D, 0, 0x0000, 0);
    Frame chase2 = ptp(0xC, 0xBEEF, 0, 0x0000, 0);
    send_frame(chase1.b, phc() + 3000);
    send_frame(chase2.b, phc() + 4000);
    for (int k = 0; k < 20000 && !(dut->tx_valid_o && dut->tx_sof_o); k++)
      tick();
    expect("backpressure: first byte presented",
           (dut->tx_valid_o && dut->tx_sof_o) ? 1 : 0, 1);
    uint8_t start_data = dut->tx_data_o;
    size_t start_frames = txf.size();
    run(32);
    expect("backpressure: start valid holds", dut->tx_valid_o, 1);
    expect("backpressure: start sof holds", dut->tx_sof_o, 1);
    expect("backpressure: start byte holds", dut->tx_data_o, start_data);
    expect("backpressure: start accepts none", txf.size(), start_frames);

    dut->tx_ready_i = 1;
    for (int k = 0; k < 20000 && !(in_tx && cur.size() >= 12); k++) tick();
    expect("backpressure: body advances", (in_tx && cur.size() >= 12) ? 1 : 0,
           1);
    dut->tx_ready_i = 0;
    uint8_t mid_data = dut->tx_data_o;
    uint8_t mid_sof = dut->tx_sof_o;
    uint8_t mid_eof = dut->tx_eof_o;
    size_t mid_size = cur.size();
    run(32);
    expect("backpressure: mid valid holds", dut->tx_valid_o, 1);
    expect("backpressure: mid byte holds", dut->tx_data_o, mid_data);
    expect("backpressure: mid sof holds", dut->tx_sof_o, mid_sof);
    expect("backpressure: mid eof holds", dut->tx_eof_o, mid_eof);
    expect("backpressure: mid accepts none", cur.size(), mid_size);
    dut->tx_ready_i = 1;

    verify_both_response_claims_complete(mark, evdrop0,
                                        Q1_RX, Q2_RX);
  }

  void verify_both_response_claims_complete(
      size_t mark, uint16_t evdrop0, uint64_t Q1_RX,
      uint64_t Q2_RX) {
    auto find_frame = [&](uint8_t mt, uint16_t seq) -> int {
      for (size_t i = mark; i < txf.size(); i++)
        if (type_of(txf[i]) == mt && seq_of(txf[i]) == seq)
          return static_cast<int>(i);
      return -1;
    };

    int resp1 = -1;
    for (int k = 0; k < 200000 && resp1 < 0; k++) {
      tick();
      resp1 = find_frame(0x3, Q1);
    }
    expect("backpressure: response 1 sent", resp1 >= 0 ? 1 : 0, 1);
    if (resp1 >= 0) {
      expect("backpressure: response 1 requestReceiptTimestamp",
             fld48(txf[resp1], 48) * 1000000000ull +
                 fld32(txf[resp1], 54),
             Q1_RX);
      expect("backpressure: response 1 requester", fld64(txf[resp1], 58), C1);
      expect("backpressure: response 1 port", fld16(txf[resp1], 66), P1);
    }
    run(2000);
    expect("backpressure: response 2 waits", find_frame(0x3, Q2) < 0 ? 1 : 0,
           1);

    if (resp1 >= 0) txts_idx(static_cast<size_t>(resp1), TS1);
    for (int k = 0; k < 20000 && !dut->tx_valid_o; k++) tick();
    expect("backpressure: post-stamp frame starts", dut->tx_valid_o, 1);
    if (dut->tx_valid_o) {
      uint8_t one_data = dut->tx_data_o;
      uint8_t one_sof = dut->tx_sof_o;
      uint8_t one_eof = dut->tx_eof_o;
      dut->tx_ready_i = 0;
      tick();
      expect("backpressure: one-cycle byte holds", dut->tx_data_o, one_data);
      expect("backpressure: one-cycle sof holds", dut->tx_sof_o, one_sof);
      expect("backpressure: one-cycle eof holds", dut->tx_eof_o, one_eof);
      dut->tx_ready_i = 1;
    }

    int fu1 = -1;
    int resp2 = -1;
    for (int k = 0; k < 300000 && (fu1 < 0 || resp2 < 0); k++) {
      tick();
      fu1 = find_frame(0xA, Q1);
      resp2 = find_frame(0x3, Q2);
    }
    expect("backpressure: Follow_Up 1 sent", fu1 >= 0 ? 1 : 0, 1);
    expect("backpressure: response 2 sent", resp2 >= 0 ? 1 : 0, 1);
    if (fu1 >= 0) {
      expect("backpressure: Follow_Up 1 timestamp",
             fld48(txf[fu1], 48) * 1000000000ull + fld32(txf[fu1], 54), TS1);
      expect("backpressure: Follow_Up 1 requester", fld64(txf[fu1], 58), C1);
      expect("backpressure: Follow_Up 1 port", fld16(txf[fu1], 66), P1);
    }
    if (resp2 >= 0) {
      expect("backpressure: response 2 requestReceiptTimestamp",
             fld48(txf[resp2], 48) * 1000000000ull +
                 fld32(txf[resp2], 54),
             Q2_RX);
      expect("backpressure: response 2 requester", fld64(txf[resp2], 58), C2);
      expect("backpressure: response 2 port", fld16(txf[resp2], 66), P2);
      txts_idx(static_cast<size_t>(resp2), TS2);
    }

    int fu2 = -1;
    for (int k = 0; k < 200000 && fu2 < 0; k++) {
      tick();
      fu2 = find_frame(0xA, Q2);
    }
    expect("backpressure: Follow_Up 2 sent", fu2 >= 0 ? 1 : 0, 1);
    if (fu2 >= 0) {
      expect("backpressure: Follow_Up 2 timestamp",
             fld48(txf[fu2], 48) * 1000000000ull + fld32(txf[fu2], 54), TS2);
      expect("backpressure: Follow_Up 2 requester", fld64(txf[fu2], 58), C2);
      expect("backpressure: Follow_Up 2 port", fld16(txf[fu2], 66), P2);
    }
    expect("backpressure: event queue keeps both", dut->dbg_ev_drop_o, evdrop0);
    dut->tx_ready_i = 1;
    auto_txts = true;
    pd_mode = PD_NORMAL;
  }

  // =====================================================================
  //  FPGA-gPTP #31: the egress RESULT face, its message-scoped loss, the
  //  retained Pdelay pairing context and the three admission gates.
  //
  //  Everything below grades the plane through its own wire and publish
  //  faces: which frames it transmits, what timestamps they carry and what
  //  peer delay it publishes. Nothing reads a scratch word or a µPC, so a
  //  micro-code layout change cannot make these arms pass by accident, and
  //  an implementation that satisfies them has satisfied the protocol.
  // =====================================================================

  //! index of the first transmitted frame at or after `from` with this
  //! messageType and sequenceId, or -1
  int find_tx(size_t from, uint8_t mt, uint16_t seq) {
    for (size_t i = from; i < txf.size(); i++)
      if (type_of(txf[i]) == mt && seq_of(txf[i]) == seq)
        return static_cast<int>(i);
    return -1;
  }

  //! the PTP timestamp field every message of this plane carries at frame
  //! offset 48: 48-bit seconds then 32-bit nanoseconds
  uint64_t origin_ts(const std::vector<uint8_t> &f) {
    return fld48(f, 48) * 1000000000ull + fld32(f, 54);
  }

  //! A neighbour's Pdelay_Req addressed to us.
  void send_peer_request(uint16_t seq, uint64_t rx_ts,
                         uint64_t src = PEER_CID) {
    Frame q = ptp(0x2, seq, 0, 0x0000, 20, src);
    q.u64(0); q.u16(0); q.ts(0);
    q.b.resize(68);
    send_frame(q.b, rx_ts);
  }

  //! The neighbour's Pdelay_Resp for OUR request `seq`, carrying t2.
  void send_peer_response(uint16_t seq, uint64_t t2, uint64_t t4,
                          uint64_t src = PEER_CID) {
    Frame f = ptp(0x3, seq, 0, 0x0200, 20, src);
    f.ts(t2); f.u64(OUR_CID); f.u16(1);
    send_frame(f.b, t4);
    run(400);
  }

  //! Its Pdelay_Resp_Follow_Up, carrying t3.
  void send_peer_follow_up(uint16_t seq, uint64_t t3, uint64_t rx,
                           uint64_t src = PEER_CID) {
    Frame g = ptp(0xA, seq, 0, 0x0000, 20, src);
    g.ts(t3); g.u64(OUR_CID); g.u16(1);
    send_frame(g.b, rx);
    run(400);
  }

  //! Four accepted frames, each with its own ingress time. The message
  //! banks and the receive-timestamp banks both ping-pong on an accepted
  //! event, so four successors reuse each of them twice: any pairing
  //! operand still living in a bank rather than in its own scratch cell is
  //! destroyed by this traffic.
  void admit_successor_traffic(uint16_t tag) {
    for (int k = 0; k < 4; k++) {
      Frame s = ptp(0xC, static_cast<uint16_t>(tag + k), 0, 0x0000, 0);
      send_frame(s.b, phc() + 1000 + 137 * k);
      run(600);
    }
  }

  //! Re-earn asCapable and mastership before an arm that needs a Sync or
  //! an Announce cadence of our own.
  void settle_as_capable_master(const char *tag) {
    char n[96];
    dut->tx_ready_i = 1;
    dut->tx_credit_i = 1;
    auto_txts = true;
    pd_mode = PD_NORMAL;
    pd_seen = txf.size();
    snprintf(n, sizeof n, "%s: asCapable settled", tag);
    expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 20000000ull), 1);
    snprintf(n, sizeof n, "%s: grandmaster settled", tag);
    expect(n, wait_flags(FL_AMGM, FL_AMGM, 20000000ull), 1);
    drain_automatic_results();
  }

  //! Catch the next Sync and keep its result: the shared timer claim is
  //! then held by a real outstanding frame, which is the only way a second
  //! claimed frame can be outstanding at the same time. Returns its
  //! sequenceId, or 0xFFFF when no Sync came.
  uint16_t hold_a_sync_unstamped(const char *tag) {
    char n[96];
    auto_txts = true;
    tx_seen = txf.size();
    size_t idx = 0;
    std::vector<uint8_t> sync = wait_tx(0x0, 2000000, &idx);
    snprintf(n, sizeof n, "%s: Sync outstanding", tag);
    expect(n, sync.empty() ? 0 : 1, 1);
    if (sync.empty()) return 0xFFFF;
    withhold(0x0, seq_of(sync));
    auto_pend = -1;                       // discard its automatic result
    return seq_of(sync);
  }

  // ---- D1: two results at every separation, while dispatch is blocked ---
  // Issue #31 measured the defect as a sweep: two stamps arriving with a
  // separation shorter than the dispatch latency, and the first one lost.
  // The repaired face makes the separation irrelevant, so the sweep is kept
  // and the engine is held BUSY throughout it, which is the state the issue
  // could not bound: a response is stalled at its first byte, so dispatch
  // cannot pop anything until the stall is released.
  //
  // Two claimed frames are outstanding at once: a Sync, whose result is the
  // Follow_Up's preciseOriginTimestamp, and a Pdelay_Resp, whose result is
  // its Resp_FU's responseOriginTimestamp. Both companions are byte-exact
  // records of which value reached the micro-code, so an engine that let the
  // second result overwrite the first publishes the wrong time on the wire.
  void deliver_two_results_at_every_separation() {
    settle_as_capable_master("D1");
    const std::array<long, 9> gaps = {0, 1, 2, 3, 5, 8, 12, 20, 50};
    uint16_t qseq = 0xD100;
    uint64_t ts_resp = 40000000ull;
    for (long gap : gaps) {
      const uint16_t sync_seq = hold_a_sync_unstamped("D1");
      if (sync_seq == 0xFFFF) return;
      const uint64_t ts_sync = ts_resp + 7000ull;

      // stall the byte face first, so the response the peer request draws
      // stops at its own first byte and the dispatch gate stays shut
      dut->tx_ready_i = 0;
      const size_t mark = txf.size();
      withhold(0x3, qseq);
      send_peer_request(qseq, phc() + 1000);
      for (int k = 0; k < 40000 && !(dut->tx_valid_o && dut->tx_sof_o); k++)
        tick();
      expect("D1 response stalled at its first byte",
             (dut->tx_valid_o && dut->tx_sof_o) ? 1 : 0, 1);

      const uint64_t beats0 = ts_beats;
      offer_result(ts_resp, qseq, 0x3);
      tick();
      expect("D1 first result accepted while busy", ts_beats, beats0 + 1);
      expect("D1 face closes behind the accepted result",
             dut->txts_ready_o, 0);

      run(static_cast<uint64_t>(gap));
      offer_result(ts_sync, sync_seq, 0x0);
      run(64);
      expect("D1 second result waits for the first to dispatch",
             ts_offer ? 1 : 0, 1);
      expect("D1 face stays closed while a result is owed",
             dut->txts_ready_o, 0);

      dut->tx_ready_i = 1;
      int rfu = -1;
      int fu = -1;
      for (int k = 0; k < 400000 && (rfu < 0 || fu < 0); k++) {
        tick();
        rfu = find_tx(mark, 0xA, qseq);
        fu = find_tx(mark, 0x8, sync_seq);
      }
      expect("D1 response Follow_Up sent", rfu >= 0 ? 1 : 0, 1);
      expect("D1 Sync Follow_Up sent", fu >= 0 ? 1 : 0, 1);
      if (rfu >= 0)
        expect("D1 response keeps its own t3", origin_ts(txf[rfu]), ts_resp);
      if (fu >= 0)
        expect("D1 Sync keeps its own t1", origin_ts(txf[fu]), ts_sync);
      expect("D1 the held result was finally taken", ts_offer ? 1 : 0, 0);

      qseq++;
      ts_resp += 100000ull;
      release_withheld();
      auto_txts = true;
      pd_seen = txf.size();
    }
  }

  // ---- D2: an explicitly lost result retires its own claim, and only it -
  // A lost result carries no time. The three claimed message types must
  // each retire exactly their own claim: a lost Sync or Pdelay_Resp result
  // cannot cancel a requester exchange that is waiting for its own t1, and
  // a lost t1 must cancel that exchange rather than let a later Follow_Up
  // compute a delay from a time that was never measured.
  // The four arms run in this order and in no other: each opens from the
  // plane the one before it left behind, so each is its own member below
  // rather than a block a later edit could reorder silently.
  void retire_only_the_lost_result_s_own_claim() {
    retire_a_lost_response_beside_a_frozen_pair();
    retire_a_lost_sync_beside_a_recorded_t1();
    cancel_the_exchange_whose_own_t1_was_lost();
    retire_nothing_for_a_lost_result_no_claim_owns();
  }

  //! D2 (a): a lost Pdelay_Resp result, with a complete pair frozen.
  void retire_a_lost_response_beside_a_frozen_pair() {
    settle_as_capable_master("D2");
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = false;
    drain_automatic_results();

    const uint16_t our_seq = start_one_request_unstamped("D2a");
    const uint64_t t1 = 60000000ull;
    const uint64_t t2 = peer_ns(t1 + 300);
    const uint64_t t4 = t1 + 21200;
    const uint64_t t3 = t2 + 20600;               // its own residence
    const uint32_t delay_before = dut->pub_pdelay_ns_o;
    send_peer_response(our_seq, t2, t4);
    send_peer_follow_up(our_seq, t3, t4 + 1000);
    run(20000);
    expect("D2a the pair publishes nothing without its t1",
           dut->pub_pdelay_ns_o, delay_before);

    // a neighbour's request is answered while our pair waits; its own
    // result is then explicitly lost
    const uint16_t rq = 0xD2A1;
    size_t mark = txf.size();
    withhold(0x3, rq);
    send_peer_request(rq, phc() + 1000);
    int resp = -1;
    for (int k = 0; k < 200000 && resp < 0; k++) {
      tick();
      resp = find_tx(mark, 0x3, rq);
    }
    expect("D2a neighbour request answered", resp >= 0 ? 1 : 0, 1);
    deliver_result(static_cast<size_t>(resp), 0, false);
    run(20000);
    expect("D2a lost response builds no Follow_Up",
           find_tx(mark, 0xA, rq) < 0 ? 1 : 0, 1);

    // the response claim was retired, so a later request is still answered
    const uint16_t rq2 = 0xD2A2;
    size_t mark2 = txf.size();
    withhold(0x3, rq2);
    send_peer_request(rq2, phc() + 1000);
    int resp2 = -1;
    for (int k = 0; k < 200000 && resp2 < 0; k++) {
      tick();
      resp2 = find_tx(mark2, 0x3, rq2);
    }
    expect("D2a lost response retired its own claim", resp2 >= 0 ? 1 : 0, 1);
    if (resp2 >= 0) deliver_result(static_cast<size_t>(resp2),
                                   phc() + 500, true);
    run(20000);

    // our own t1 now arrives: the frozen pair is still this exchange's
    model_exchange(t1, t2, t3, t4);
    deliver_result_by_tag(t1, our_seq, 0x2, true);
    run(40000);
    expect_new_delay("D2a lost response left the frozen pair alone",
                     delay_before);
  }

  //! D2 (b): a lost Sync result, with a recorded t1 outstanding.
  void retire_a_lost_sync_beside_a_recorded_t1() {
    settle_as_capable_master("D2b");
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = false;
    drain_automatic_results();

    const uint16_t bseq = start_one_request_unstamped("D2b");
    const uint64_t b1 = 80000000ull;
    const uint64_t b2 = peer_ns(b1 + 300);
    const uint64_t b4 = b1 + 21200;
    const uint64_t b3 = b2 + 19800;               // its own residence
    const uint32_t before_b2 = dut->pub_pdelay_ns_o;
    deliver_result_by_tag(b1, bseq, 0x2, true);   // t1 recorded, claim free
    run(20000);

    const uint16_t sync_seq = hold_a_sync_unstamped("D2b");
    size_t smark = txf.size();
    if (sync_seq != 0xFFFF) {
      deliver_result_by_tag(0, sync_seq, 0x0, false);
      run(20000);
      expect("D2b lost Sync builds no Follow_Up",
             find_tx(smark, 0x8, sync_seq) < 0 ? 1 : 0, 1);
    }

    // the answer arrives after the lost Sync: the retained t1 must still be
    // this exchange's, so the delay computes at once
    model_exchange(b1, b2, b3, b4);
    send_peer_response(bseq, b2, b4);
    send_peer_follow_up(bseq, b3, b4 + 1000);
    run(40000);
    expect_new_delay("D2b lost Sync left the recorded t1 alone", before_b2);

    // the timer claim was retired: the Sync cadence continues
    auto_txts = true;
    tx_seen = txf.size();
    expect("D2b lost Sync retired its own claim",
           wait_tx(0x0, 2000000).empty() ? 0 : 1, 1);
    drain_automatic_results();
  }

  //! D2 (c): a lost t1 cancels its own exchange and nothing else.
  void cancel_the_exchange_whose_own_t1_was_lost() {
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = false;
    drain_automatic_results();

    const uint16_t cseq = start_one_request_unstamped("D2c");
    const uint64_t c2 = peer_ns(100000000ull);
    const uint64_t c4 = 100021200ull;
    const uint32_t delay_frozen = dut->pub_pdelay_ns_o;
    send_peer_response(cseq, c2, c4);
    send_peer_follow_up(cseq, c2 + 20000, c4 + 1000);
    run(20000);
    expect("D2c the pair publishes nothing without its t1",
           dut->pub_pdelay_ns_o, delay_frozen);
    size_t cmark = txf.size();
    // the lost result still carries the time the request left at, so a
    // plane taking it as t1 would complete the pair inside the #100 late
    // bound; a zero there would be refused as late and hide that defect
    deliver_result_by_tag(c4 - 21200, cseq, 0x2, false);
    run(60000);
    expect("D2c lost t1 publishes no delay",
           dut->pub_pdelay_ns_o, delay_frozen);
    expect("D2c lost t1 builds no companion",
           find_tx(cmark, 0x8, cseq) < 0 ? 1 : 0, 1);

    // a duplicate Follow_Up afterwards cannot resurrect the cancelled pair
    send_peer_follow_up(cseq, c2 + 20000, c4 + 2000);
    run(40000);
    expect("D2c cancelled pair stays cancelled",
           dut->pub_pdelay_ns_o, delay_frozen);
  }

  //! D2 (d): a lost result no claim owns retires nothing. It opens on the
  //! plane arm (c) left behind, which holds no claim of its own.
  void retire_nothing_for_a_lost_result_no_claim_owns() {
    const uint16_t dseq = start_one_request_unstamped("D2d");
    const uint32_t before_d = dut->pub_pdelay_ns_o;
    deliver_result_by_tag(0, static_cast<uint16_t>(dseq + 0x100), 0xA, false);
    run(20000);
    const uint64_t d1 = 120000000ull;
    const uint64_t d2 = peer_ns(d1 + 300);
    const uint64_t d4 = d1 + 21200;
    const uint64_t d3 = d2 + 20200;               // its own residence
    deliver_result_by_tag(d1, dseq, 0x2, true);
    run(20000);
    model_exchange(d1, d2, d3, d4);
    send_peer_response(dseq, d2, d4);
    send_peer_follow_up(dseq, d3, d4 + 1000);
    run(40000);
    expect_new_delay("D2d unclaimed lost result retires nothing", before_d);
    auto_txts = true;
    pd_seen = txf.size();
  }

  //! Wait for our own next Pdelay_Req and withhold its result, so the
  //! requester exchange it opens has no t1 yet. Returns its sequenceId.
  uint16_t start_one_request_unstamped(const char *tag) {
    char n[96];
    auto_txts = true;
    tx_seen = txf.size();
    size_t idx = 0;
    std::vector<uint8_t> req = wait_tx(0x2, 4000000, &idx);
    snprintf(n, sizeof n, "%s: request outstanding", tag);
    expect(n, req.empty() ? 0 : 1, 1);
    if (req.empty()) return 0;
    withhold(0x2, seq_of(req));
    auto_pend = -1;
    return seq_of(req);
  }

  //! An exchange must publish ITS OWN delay, so grade two things: that the
  //! value matches the independently computed model, and that it MOVED from
  //! the previous publication. Without the second half a handler that
  //! quietly publishes nothing passes on the previous exchange's number,
  //! which is why every arm below gives its exchange its own residence.
  void expect_new_delay(const char *what, uint32_t previous) {
    char n[96];
    snprintf(n, sizeof n, "%s value", what);
    expect(n, dut->pub_pdelay_ns_o, static_cast<uint32_t>(pdm.d));
    snprintf(n, sizeof n, "%s moved", what);
    expect(n, dut->pub_pdelay_ns_o != previous ? 1 : 0, 1);
  }

  // ---- 34: #68 -- no addend of the whole run leaves the consumer envelope
  // every addend pulse this run saw, from every phase, graded in tick()
  // against the envelope the parent's egress reconstruction derives: not
  // one outside it. The run must also have written many addends and put
  // some exactly on the envelope, or this check would prove nothing
  void keep_every_addend_inside_the_consumer_envelope() {
    expect("consumer envelope: no addend pulse outside +-200 ppm",
           adj_out_of_envelope, 0);
    expect("consumer envelope: the run wrote addends",
           adj_seen.size() >= 100 ? 1 : 0, 1);
    expect("consumer envelope: some addends sit exactly on it",
           adj_on_the_rail >= 10 ? 1 : 0, 1);
  }

  //! the last commit sampled at or after index `mark`, if one landed
  const PubSnap *last_commit_since(size_t mark) const {
    return commit_snaps.size() > mark ? &commit_snaps.back() : nullptr;
  }

  //! whether any commit sampled at or after index `mark` names `gm`
  bool a_commit_since_names(size_t mark, uint64_t gm) const {
    for (size_t i = mark; i < commit_snaps.size(); i++)
      if (commit_snaps[i].gm == gm) return true;
    return false;
  }

  // ---- 35: #82 -- a warm reset over an elected peer, then two newcomers --
  // A peer A wins from a clean start and publishes its own three-entry path
  // (802.1AS-2020 10.3.13.2.4 f 5). A warm reset taken while A is elected
  // leaves no port vector (10.3.12, BEGIN): the reset itself loads thisClock
  // and {thisClock}, with no tail of A's left behind, and commits that once
  // on the first clock edge out of reset. Scratch still holds A's record,
  // yet only a newly received Announce may compete: C, worse than this
  // plane, leaves thisClock selected, and B, better than this plane but
  // worse than the absent A, wins with its own path. Once B's Announces
  // stop while Pdelay still answers, the receipt timeout ages its vector
  // out and the mastership commit names thisClock and {thisClock} again
  // (10.3.13.2.4 b, i). Both self publications carry gmPresent (g)
  void return_to_thisclock_around_a_winning_peer() {
    const uint64_t GMA = 0x0082A0FFFE000001ull;
    const uint64_t HOPA = 0x0082A0FFFE000002ull;
    const uint64_t SRCA = 0x0082A0FFFE000003ull;
    const uint64_t GMB = 0x0082B0FFFE000001ull;
    const uint64_t SRCB = 0x0082B0FFFE000002ull;
    const uint64_t GMC = 0x0082C0FFFE000001ull;
    pd_mode = PD_NORMAL;
    pd_seen = txf.size();
    // Setup steps are not checks: a missed one fails the checks after it.
    warm_reset();                             // a known starting point
    wait_flags(FL_ASCAP, FL_ASCAP, 9000000);  // Announces need asCapable
    const size_t win0 = commit_snaps.size();
    send_announce(0x8201, 0, GMA, 2, SRCA, {GMA, HOPA, SRCA}, phc() + 100);
    const PubSnap *won = last_commit_since(win0);
    expect("#82 peer wins: its commit names the peer GM",
           won ? won->gm : 0, GMA);
    expect("#82 peer wins: its commit carries the peer path",
           won && committed_path_is(*won, {GMA, HOPA, SRCA, OUR_CID}), 1);

    const size_t warm0 = commit_snaps.size();
    const uint64_t release = cyc + 8;       // warm_reset holds 8 cycles
    warm_reset();                           // and then runs 4000 (2 ms)
    const PubSnap *w = first_commit_since(warm0);
    expect("#82 warm reset: one commit in the first 2 ms",
           commit_snaps.size() - warm0, 1);
    expect("#82 warm reset: that commit is the first edge after release",
           w ? w->cyc - release : ~0ull, 0);
    expect("#82 warm reset: it names thisClock, not the elected peer",
           w ? w->gm : 0, OUR_CID);
    expect("#82 warm reset: its path is {thisClock} with a zero tail",
           w && committed_path_is(*w, {OUR_CID}), 1);
    expect("#82 warm reset: its flags are gmPresent alone",
           w ? w->flags : ~0u, self_present);

    wait_flags(FL_ASCAP, FL_ASCAP, 9000000);
    const size_t worse0 = commit_snaps.size();
    send_announce(0x8202, 250, GMC, 0, GMC, {GMC}, phc() + 100);
    expect("#82 warm reset: a worse-than-local peer leaves thisClock",
           !a_commit_since_names(worse0, GMC) &&
               !a_commit_since_names(worse0, GMA) &&
               dut->pub_gm_id_o == OUR_CID, 1);
    const size_t live0 = commit_snaps.size();
    send_announce(0x8203, 2, GMB, 1, SRCB, {GMB, SRCB}, phc() + 100);
    const PubSnap *live = last_commit_since(live0);
    expect("#82 warm reset: the live worse peer wins, not the absent A",
           live ? live->gm : 0, GMB);
    expect("#82 warm reset: the live peer carries its own path",
           live && committed_path_is(*live, {GMB, SRCB, OUR_CID}), 1);

    const size_t quiet0 = commit_snaps.size();
    wait_flags(FL_AMGM, FL_AMGM, 9000000);    // 3 s receipt timeout
    run(200);  // the PathTrace write and COMMIT follow the flags write
    const PubSnap *gm = nullptr;
    for (size_t i = quiet0; i < commit_snaps.size() && !gm; i++)
      if (commit_snaps[i].flags & FL_AMGM) gm = &commit_snaps[i];
    expect("#82 peer leaves: the mastership commit names thisClock",
           gm ? gm->gm : 0, OUR_CID);
    expect("#82 peer leaves: the mastership commit path is {thisClock}",
           gm && committed_path_is(*gm, {OUR_CID}), 1);
    expect("#82 peer leaves: the mastership commit has gmPresent",
           gm ? gm->flags & FL_PRESENT : ~0u, self_present);
  }

  // ---- 36: #82 -- Pdelay stops while the elected peer keeps announcing --
  // The other way a peer departs: its port stops being asCapable (four lost
  // responses, 802.1AS-2011 11.2.12.4) while its Announces and Syncs still
  // arrive, so sync-ok is still set when asCapable falls. A port that is
  // not asCapable stops contributing its vector at once (802.1AS-2020
  // 10.3.12, DISABLED): within 2 ms of the commit that publishes the fall,
  // a commit names thisClock with {thisClock}. Its flags are those of any
  // self publication that is not master: gmPresent (10.3.13.2.4 g), with
  // sync-ok, mastership and asCapable clear. The Announces that keep
  // arriving on the incapable port elect nothing (10.3.11). Once Pdelay
  // answers again and no Announce arrives, the receipt watch still running
  // makes the port master within one receipt interval (10.3.12, AGED). A
  // live peer is then elected: E, worse than the silent D, proves that D's
  // record was dropped too
  void drop_a_peer_whose_pdelay_stops() {
    const uint64_t GMD = 0x0082D0FFFE000001ull;
    const uint64_t HOPD = 0x0082D0FFFE000002ull;
    const uint64_t SRCD = 0x0082D0FFFE000003ull;
    const uint64_t GME = 0x0082E0FFFE000001ull;
    const uint64_t SRCE = 0x0082E0FFFE000002ull;
    const std::vector<uint64_t> path_d = {GMD, HOPD, SRCD};
    uint16_t seq = 0x8401;
    uint16_t sseq = 0x8601;
    //! one Sync/Follow_Up pair from D, measured exactly on time
    auto d_sync = [&]() {
      const uint64_t local = phc() + 1000;
      sync_pair(sseq++, local, local - static_cast<uint64_t>(pdm.d), SRCD);
    };
    pd_mode = PD_NORMAL;
    wait_flags(FL_ASCAP, FL_ASCAP, 9000000);  // setup, as in phase 35
    send_announce(seq++, 1, GMD, 2, SRCD, path_d, phc() + 100);
    d_sync();

    pd_mode = PD_OFF;
    const size_t lost0 = commit_snaps.size();
    // a Sync every 125 ms keeps sync-ok inside its 375 ms receipt timeout,
    // an Announce every second keeps D's vector inside its 3 s one
    for (int n = 0; n < 64 && (dut->pub_flags_o & FL_ASCAP); n++) {
      run_svc(250000 - 8000);                 // sync_pair runs 8000 cycles
      d_sync();
      if (n % 8 == 7) send_announce(seq++, 1, GMD, 2, SRCD, path_d, phc() + 100);
    }
    run_svc(20000);
    const PubSnap *fell = nullptr;
    const PubSnap *self = nullptr;
    for (size_t i = lost0; i < commit_snaps.size(); i++) {
      if (!fell && !(commit_snaps[i].flags & FL_ASCAP)) fell = &commit_snaps[i];
      if (fell && !self && commit_snaps[i].gm == OUR_CID) self = &commit_snaps[i];
    }
    if (fell && self)
      printf("INFO #82 Pdelay loss: the fall commits flags %x, thisClock "
             "follows %llu cycles later with flags %x\n", fell->flags,
             static_cast<unsigned long long>(self->cyc - fell->cyc),
             self->flags);
    expect("#82 Pdelay loss: thisClock is committed within 2 ms of the fall",
           fell && self && self->cyc - fell->cyc <= 4000, 1);
    expect("#82 Pdelay loss: that commit carries {thisClock}",
           self && committed_path_is(*self, {OUR_CID}), 1);
    expect("#82 Pdelay loss: the drop commit's flags are gmPresent alone",
           self ? self->flags : ~0u, self_present);

    const size_t still0 = commit_snaps.size();
    // the first comes inside D's Sync receipt watch: once that runs out, the
    // aged mark refuses D's Announces as well (#89), so only this one shows
    // that the asCapable gate refuses them by itself
    send_announce(seq++, 1, GMD, 2, SRCD, path_d, phc() + 100);
    for (int beat = 0; beat < 3; beat++) {
      run_svc(2000000);
      send_announce(seq++, 1, GMD, 2, SRCD, path_d, phc() + 100);
    }
    expect("#82 Pdelay loss: Announces from the incapable port elect nothing",
           !a_commit_since_names(still0, GMD) &&
               dut->pub_gm_id_o == OUR_CID, 1);

    pd_mode = PD_NORMAL;
    pd_seen = txf.size();
    const size_t rise0 = commit_snaps.size();
    wait_flags(FL_ASCAP, FL_ASCAP, 9000000);
    wait_flags(FL_AMGM, FL_AMGM, 6100000);    // no Announce: the watch
    run(200);  // the PathTrace write and COMMIT follow the flags write
    const PubSnap *rose = nullptr;
    const PubSnap *master = nullptr;
    for (size_t i = rise0; i < commit_snaps.size(); i++) {
      if (!rose && (commit_snaps[i].flags & FL_ASCAP)) rose = &commit_snaps[i];
      if (rose && !master && (commit_snaps[i].flags & FL_AMGM))
        master = &commit_snaps[i];
    }
    if (rose && master)
      printf("INFO #82 Pdelay loss: mastership commits %llu cycles after "
             "asCapable rises\n",
             static_cast<unsigned long long>(master->cyc - rose->cyc));
    // the watch, re-armed at 3 s while the port was incapable, expires no
    // later than 3 s after the rise; 2 ms covers its tick and handler
    expect("#82 Pdelay loss: once capable, with no Announce, master in 3 s",
           rose && master && master->cyc - rose->cyc <= 6004000, 1);
    expect("#82 Pdelay loss: that mastership names thisClock, {thisClock}",
           master && master->gm == OUR_CID &&
               committed_path_is(*master, {OUR_CID}),
           1);
    expect("#82 Pdelay loss: that mastership commit has gmPresent",
           master ? master->flags & FL_PRESENT : ~0u, self_present);

    const size_t back0 = commit_snaps.size();
    send_announce(seq++, 2, GME, 1, SRCE, {GME, SRCE}, phc() + 100);
    const PubSnap *back = last_commit_since(back0);
    expect("#82 Pdelay loss: once capable, a live peer worse than D wins",
           back && back->gm == GME &&
               committed_path_is(*back, {GME, SRCE, OUR_CID}),
           1);
  }

  // ---- 39: #89, a grandmaster whose Sync fails is aged, and stays aged ----
  //! What each Sync interval of a scripted grandmaster carries: a usable
  //! pair, nothing, a Sync whose Follow_Up comes only after the next Sync,
  //! a Sync with no Follow_Up, or a Follow_Up naming the next sequenceId
  enum class SyncShape { usable, stopped, late_follow_up, no_follow_up,
                         next_sequence };
  //! the source, grandmaster and sequenceIds phase 39 sends with
  static constexpr uint64_t GMS = 0x0089A0FFFE000001ull;
  static constexpr uint64_t SRCS = 0x0089A0FFFE000002ull;
  uint16_t s39_sync_seq = 0x8901;
  uint16_t s39_ann_seq = 0x8A01;
  //! the late shape's Follow_Up still owed: its Sync's sequenceId and stamp
  bool s39_late_owed = false;
  uint16_t s39_late_seq = 0;
  uint64_t s39_late_local = 0;

  void s39_announce() {
    send_announce(s39_ann_seq++, 1, GMS, 1, SRCS, {GMS, SRCS}, phc() + 100);
  }

  //! One Sync interval, `period` cycles from its Sync to the next. A usable
  //! pair is measured exactly on time (offset zero); every other Follow_Up
  //! is skewed 777 ns, so one wrongly paired would publish that offset.
  //! An Announce of GMS closes the interval when `announce` is set. `src`
  //! sends both messages, SRCS unless another grandmaster's port is named
  void s39_interval(SyncShape shape, uint64_t period, bool announce,
                    uint64_t fu_after = 1000, uint64_t src = SRCS) {
    uint64_t spent = 0;
    if (shape != SyncShape::stopped) {
      const uint64_t local = phc() + 150;
      const uint16_t seq = s39_sync_seq++;
      Frame f = ptp(0x0, seq, 0, 0x0208, 10, src);
      f.ts(0);
      send_frame(f.b, local);
      run(1000);
      spent += 1000 + f.b.size();
      const uint64_t on_time = local - static_cast<uint64_t>(pdm.d);
      if (shape == SyncShape::late_follow_up && s39_late_owed) {
        // the previous Sync's Follow_Up, after this Sync
        Frame g = follow_up(s39_late_seq, 0, s39_late_local -
                            static_cast<uint64_t>(pdm.d) - 777, src);
        send_frame(g.b, local + 500);
        run(1000);
        spent += 1000 + g.b.size();
      }
      if (shape == SyncShape::usable || shape == SyncShape::next_sequence) {
        run_svc(fu_after);
        spent += fu_after;
        const bool usable = shape == SyncShape::usable;
        Frame g = follow_up(usable ? seq : static_cast<uint16_t>(seq + 1), 0,
                            usable ? on_time : on_time - 777, src);
        send_frame(g.b, local + fu_after * 500);
        run(1000);
        spent += 1000 + g.b.size();
      }
      s39_late_owed = shape == SyncShape::late_follow_up;
      s39_late_seq = seq;
      s39_late_local = local;
    }
    if (announce) {
      s39_announce();
      spent += 8000;
    }
    if (spent < period) run_svc(period - spent);
  }

  //! the last commit of the run naming `gm`, or null
  const PubSnap *last_commit_naming(uint64_t gm) const {
    for (size_t k = commit_snaps.size(); k-- > 0;)
      if (commit_snaps[k].gm == gm) return &commit_snaps[k];
    return nullptr;
  }

  //! the index just past the last commit of the run naming `gm`
  size_t index_after_commit_naming(uint64_t gm) const {
    for (size_t k = commit_snaps.size(); k-- > 0;)
      if (commit_snaps[k].gm == gm) return k + 1;
    return commit_snaps.size();
  }

  //! #89: from a master whose port is aged, `shape` keeps arriving with an
  //! Announce every second for `seconds`: no commit may elect GMS again
  bool hold_mastership_while(SyncShape shape, int seconds) {
    const size_t c0 = commit_snaps.size();
    for (int k = 0; k < 8 * seconds; k++)
      s39_interval(shape, 250000, k % 8 == 3);
    return !a_commit_since_names(c0, GMS) &&
           (dut->pub_flags_o & FL_AMGM) == FL_AMGM;
  }

  //! #89: Sync recovers. The first usable pair is heard as master and
  //! steers nothing; the next Announce elects GMS; usable Sync then keeps it
  //! elected through two seconds of Announces. Checks under `tag`
  void recover_from_the_aged_port(const char *tag) {
    char n[128];
    const size_t writes = steps_seen.size() + adj_seen.size();
    const uint32_t off = static_cast<uint32_t>(dut->pub_offset_o);
    s39_interval(SyncShape::usable, 250000, false);
    snprintf(n, sizeof n, "#89 %s: Sync recovery is heard as master and "
             "steers nothing", tag);
    expect(n, (dut->pub_flags_o & FL_AMGM) == FL_AMGM &&
                  steps_seen.size() + adj_seen.size() == writes &&
                  static_cast<uint32_t>(dut->pub_offset_o) == off, 1);
    s39_announce();
    snprintf(n, sizeof n, "#89 %s: the next Announce elects the grandmaster",
             tag);
    expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                  dut->pub_gm_id_o == GMS, 1);
    const size_t c0 = commit_snaps.size();
    const size_t a0 = adj_seen.size();
    for (int k = 0; k < 16; k++)
      s39_interval(SyncShape::usable, 250000, k % 8 == 5);
    snprintf(n, sizeof n, "#89 %s: usable Sync keeps it elected", tag);
    expect(n, !a_commit_since_names(c0, OUR_CID) &&
                  (dut->pub_flags_o & 3) == FL_PRESENT &&
                  adj_seen.size() == a0 + 16, 1);
  }

  // 802.1AS-2011 10.3.11 (Figure 10-13 as corrected by Cor1): CURRENT goes
  // to AGED on currentTime >= syncReceiptTimeoutTime && gmPresent. Figure
  // 10-4 (Cor1) refreshes that time on any Sync an asCapable port takes, so
  // an aged port stays aged until Sync returns, whatever its Announces do.
  // Phase 36 left GME just adopted from mastership, whose watch had run
  // out while the port was incapable, and GME sends no Sync at all: only
  // its adoption can start the watch. Then GMS's Sync fails in each shape
  // of the issue while its Announce continues: the plane takes over within
  // syncReceiptTimeout and one BMCA pass of the last usable pair, holds
  // mastership without oscillating while the shape lasts, and returns to
  // GMS once when Sync recovers. Sync every 250 ms keeps it deferring, and
  // a Follow_Up 60 ms after its Sync is used
  void age_a_grandmaster_whose_sync_fails() {
    const uint64_t GME = 0x0082E0FFFE000001ull;
    const uint64_t SRCE = 0x0082E0FFFE000002ull;
    pd_mode = PD_NORMAL;
    const PubSnap *adopt = last_commit_naming(GME);
    const size_t after_adopt = index_after_commit_naming(GME);
    expect("#89 never usable: phase 36 adopted the grandmaster",
           adopt != nullptr, 1);
    expect("#89 never usable: the grandmaster is aged",
           wait_flags(FL_AMGM, FL_AMGM, 900000ull), 1);
    run(200);
    expect("#89 never usable: within syncReceiptTimeout of its adoption",
           adopt && took_over_on_time(after_adopt, adopt->cyc), 1);
    {
      const size_t c0 = commit_snaps.size();
      uint16_t seq = 0x8501;
      for (int k = 0; k < 3; k++) {
        run_svc(2000000);
        send_announce(seq++, 2, GME, 1, SRCE, {GME, SRCE}, phc() + 100);
      }
      expect("#89 never usable: the aged port stays master while Announces "
             "continue", !a_commit_since_names(c0, GME) &&
                             (dut->pub_flags_o & FL_AMGM) == FL_AMGM, 1);
    }
    recover_from_the_aged_port("first grandmaster");

    struct Failure { const char *tag; SyncShape shape; };
    const std::array<Failure, 4> failures = {{
      {"Sync stops", SyncShape::stopped},
      {"no Follow_Up", SyncShape::no_follow_up},
      {"Follow_Up after the next Sync", SyncShape::late_follow_up},
      {"Follow_Up with the next sequenceId", SyncShape::next_sequence},
    }};
    for (const Failure &f : failures) {
      char n[128];
      const uint64_t pair = last_pair_cyc();
      const size_t c0 = commit_snaps.size();
      const uint32_t off = static_cast<uint32_t>(dut->pub_offset_o);
      for (int k = 0; k < 6; k++)
        s39_interval(f.shape, 250000, k == 1);   // Announce continues
      snprintf(n, sizeof n, "#89 %s: the plane takes mastership within "
               "syncReceiptTimeout and one BMCA pass", f.tag);
      expect(n, took_over_on_time(c0, pair), 1);
      // a Follow_Up that could be paired wrongly publishes its skew
      if (f.shape == SyncShape::late_follow_up ||
          f.shape == SyncShape::next_sequence) {
        snprintf(n, sizeof n, "#89 %s: no unusable pair is consumed",
                 f.tag);
        expect(n, static_cast<uint32_t>(dut->pub_offset_o), off);
      }
      snprintf(n, sizeof n, "#89 %s: the aged port stays master while "
               "Announces continue", f.tag);
      expect(n, hold_mastership_while(f.shape, 3), 1);
      recover_from_the_aged_port(f.tag);
    }

    {
      const size_t c0 = commit_snaps.size();
      const size_t a0 = adj_seen.size();
      for (int k = 0; k < 12; k++)
        s39_interval(SyncShape::usable, 500000, k % 4 == 1);
      expect("#89 Sync every 250 ms keeps the plane deferring",
             !a_commit_since_names(c0, OUR_CID) &&
                 (dut->pub_flags_o & 3) == FL_PRESENT &&
                 adj_seen.size() == a0 + 12, 1);
    }
    {
      const size_t c0 = commit_snaps.size();
      const size_t a0 = adj_seen.size();
      for (int k = 0; k < 8; k++)
        s39_interval(SyncShape::usable, 250000, k == 4, 120000);
      expect("#89 a Follow_Up 60 ms after its Sync is used",
             !a_commit_since_names(c0, OUR_CID) &&
                 (dut->pub_flags_o & 3) == FL_PRESENT &&
                 adj_seen.size() == a0 + 8 &&
                 static_cast<uint32_t>(dut->pub_offset_o) == 0, 1);
    }
  }

  //! #89: a usable pair heard as master clears the aged mark, its next
  //! Announce elects GMS, and usable Sync with an Announce keeps it elected
  void return_to_gms() {
    s39_interval(SyncShape::usable, 250000, false);
    s39_announce();
    for (int k = 0; k < 8; k++) s39_interval(SyncShape::usable, 250000, k == 5);
  }

  //! #89: from a slave of GMS, its Announces stop while usable Sync runs on
  //! until 125 ms before the 3 s Announce watch lapses, and then Sync stops
  //! too. BECOME takes mastership with the Sync watch still running, so its
  //! expiry 125 ms later marks the port and the next Announce elects
  //! nothing. Returns to GMS. True when the lapse made this plane master and
  //! that Announce elected nothing
  bool outlive_mastership_with_the_sync_watch() {
    s39_announce();                                     // its watch: 3 s
    for (int k = 0; k < 23; k++)
      s39_interval(SyncShape::usable, 250000, false);
    const bool slave = (dut->pub_flags_o & 3) == FL_PRESENT;
    const bool lapsed = wait_flags(FL_AMGM, FL_AMGM, 400000ull);
    run_svc(800000);                                    // the Sync watch ends
    const size_t c0 = commit_snaps.size();
    s39_announce();
    const bool aged = !a_commit_since_names(c0, GMS) &&
                      (dut->pub_flags_o & FL_AMGM) == FL_AMGM;
    return_to_gms();
    return slave && lapsed && aged;
  }

  //! #89: from a slave of GMS with usable Sync, a Sync parked 339 ms after
  //! the last usable pair still waits for its Follow_Up when the sync
  //! receipt timeout makes this plane master 36 ms later. That Follow_Up
  //! comes `fu_cyc` after its Sync, then GMS announces 100 ms later. 1 when
  //! that Announce elected GMS, 0 when it elected nothing, and -1 when the
  //! takeover did not land between the Sync and its Follow_Up
  int park_a_sync_across_the_takeover(uint64_t fu_cyc) {
    const uint64_t p0 = cyc;
    s39_interval(SyncShape::usable, 4000, false);       // the last usable pair
    run_svc(680000 - (cyc - p0));
    const uint64_t local = phc() + 150;
    const uint16_t seq = s39_sync_seq++;
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, SRCS);
    f.ts(0);
    const uint64_t sync_cyc = cyc;
    send_frame(f.b, local);
    run(1000);
    const bool slave = (dut->pub_flags_o & 3) == FL_PRESENT;
    const bool master = wait_flags(FL_AMGM, FL_AMGM, 200000ull);
    const bool before = master && cyc - sync_cyc < fu_cyc;
    if (before) run_svc(fu_cyc - (cyc - sync_cyc));
    Frame g = follow_up(seq, 0, local - static_cast<uint64_t>(pdm.d), SRCS);
    send_frame(g.b, local + (cyc - sync_cyc) * 500);
    run(1000);
    run_svc(200000);
    const size_t c0 = commit_snaps.size();
    s39_announce();
    if (!slave || !before) return -1;
    return a_commit_since_names(c0, GMS) ? 1 : 0;
  }

  // ---- 40: #89, a sync receipt timeout ages the port whatever role ------
  // 802.1AS-2011 10.3.11 (Figure 10-13 as corrected by Cor1) ages the
  // port's information whenever currentTime >= syncReceiptTimeoutTime &&
  // gmPresent, and only a received Sync moves that time, so the role the
  // port held when the time passed does not matter. From phase 39's slave of
  // GMS: Sync stops, a lone usable pair is heard as master and Sync stops
  // again, so GMS's Announce 624 ms after that pair is aged at once, while
  // one 124 ms after a lone pair elects GMS. Mastership won by an Announce
  // lapse leaves the watch running. A Sync parked when the timeout makes
  // this plane master keeps its 125 ms Follow_Up watch (11.2.13): a
  // Follow_Up 200 ms after it pairs with nothing, and one 60 ms after it is
  // heard as master and lets the next Announce elect GMS
  void age_the_port_whatever_role_the_timeout_finds() {
    pd_mode = PD_NORMAL;
    for (int k = 0; k < 4; k++) s39_interval(SyncShape::stopped, 250000, false);
    const size_t c0 = commit_snaps.size();
    s39_interval(SyncShape::usable, 250000, false);
    for (int k = 0; k < 4; k++) s39_interval(SyncShape::stopped, 250000, false);
    s39_announce();
    expect("#89 a lone pair heard as master: a later Announce elects nothing",
           !a_commit_since_names(c0, GMS) &&
               (dut->pub_flags_o & FL_AMGM) == FL_AMGM, 1);
    s39_interval(SyncShape::usable, 250000, false);
    s39_announce();
    expect("#89 a lone pair heard as master: an Announce inside its watch "
           "elects the grandmaster",
           (dut->pub_flags_o & 3) == FL_PRESENT && dut->pub_gm_id_o == GMS, 1);
    for (int k = 0; k < 8; k++) s39_interval(SyncShape::usable, 250000, k == 5);
    expect("#89 Announce lapse: a sync receipt timeout after mastership ages "
           "the next Announce", outlive_mastership_with_the_sync_watch(), 1);
    expect("#89 parked Sync: a Follow_Up 200 ms after it pairs with nothing",
           park_a_sync_across_the_takeover(400000), 0);
    return_to_gms();
    expect("#89 parked Sync: a Follow_Up 60 ms after it, after the takeover, "
           "is heard", park_a_sync_across_the_takeover(120000), 1);
    for (int k = 0; k < 16; k++)
      s39_interval(SyncShape::usable, 250000, k % 8 == 5);
  }

  // ---- 43: #88, after 40: the issue's two shapes defer a whole interval --
  // 802.1AS-2011 10.3.11 (Figure 10-13 as corrected by Cor1) ages an elected
  // grandmaster with no Sync within syncReceiptTimeout, so a whole interval
  // of deferring needs the parent's Sync. The phase runs where phase 40 left
  // usable Sync flowing, so the link-up pair of phase 10 stays the run's
  // first. A degraded GMS hands mastership back, then each shape wins from
  // mastership and its degrade hands it back again
  void defer_a_whole_interval_to_the_issue_shapes() {
    send_announce(s39_ann_seq++, 250, GMS, 1, SRCS, {GMS, SRCS}, phc() + 100);
    // The issue's first shape: stepsRemoved 3 and a one-entry path
    const uint64_t GM_I = 0x00F1F1FFFE000001ull;
    const uint64_t SRC_I = 0x00F1F1FFFE0000C3ull;
    defer_to_a_better_grandmaster("#88 issue shape", 40, GM_I, 3, SRC_I,
                                  {GM_I});
    // Its second: a path not headed by the grandmaster. Entry 0 is the
    // received head, never the grandmaster identity (#88)
    const uint64_t GM_H = 0x00F5F5FFFE000001ull;
    const uint64_t HEAD_H = 0x00F5F5FFFE0000A1ull;
    const uint64_t SRC_H = 0x00F5F5FFFE0000C1ull;
    defer_to_a_better_grandmaster("#88 head not the grandmaster", 52, GM_H, 1,
                                  SRC_H, {HEAD_H, SRC_H});
  }

  // ---- #94: portEnabled (802.1AS-2011 10.2.4.11) -------------------------
  //! the Pdelay_Req interval, 1 s (Milan v1.2 Table 4.1), in 2 MHz cycles
  static constexpr uint64_t INTERVAL_CYC = 1000ull * MS_CYC;
  //! a frame whose SEND preceded the fall may still start this many cycles
  //! after it: the registered port level and the serializer's first byte
  static constexpr uint64_t FALL_SLACK_CYC = 16;

  //! frames whose first byte left in cycles [from, to): complete frames of
  //! `mtype`, or, when it is negative, every accepted first byte, so a
  //! frame torn after it counts as well
  size_t frames_started_between(uint64_t from, uint64_t to, int mtype = -1) {
    size_t n = 0;
    if (mtype < 0) {
      for (const uint64_t c : txstarts) n += c >= from && c < to;
      return n;
    }
    for (size_t i = 0; i < txf.size(); i++)
      if (txsof[i] >= from && txsof[i] < to && type_of(txf[i]) == mtype)
        n++;
    return n;
  }

  //! the first-byte cycle of the `k`-th Pdelay_Req from frame `mark` on,
  //! or all ones when there is none
  uint64_t request_sof(size_t mark, size_t k) {
    for (size_t i = mark; i < txf.size(); i++)
      if (type_of(txf[i]) == 0x2 && k-- == 0) return txsof[i];
    return ~0ull;
  }

  //! commits sampled in cycles [from, to), and those of them that carry
  //! asCapable
  size_t commits_between(uint64_t from, uint64_t to, bool capable = false) {
    size_t n = 0;
    for (const PubSnap &s : commit_snaps)
      if (s.cyc >= from && s.cyc < to && (!capable || (s.flags & FL_ASCAP)))
        n++;
    return n;
  }

  //! the port falls for `span` cycles, the auto-peer serving, and rises.
  //! Returns the rise cycle; `fall` gets the fall cycle
  uint64_t toggle_the_port(uint64_t span, uint64_t *fall) {
    *fall = cyc;
    dut->port_enabled_i = 0;
    run_svc(span);
    dut->port_enabled_i = 1;
    return cyc;
  }

  //! Milan v1.2 4.2.6.2.4 after a portEnabled edge: one answered exchange
  //! leaves asCapable clear and the second raises it
  void re_earn_in_two_exchanges(const char *tag) {
    char n[112];
    pd_mode = PD_NORMAL;
    const bool one = wait_exchanges(pdm.count + 1, 3 * INTERVAL_CYC);
    run(4000);
    snprintf(n, sizeof n, "%s: one exchange after the rise leaves asCapable "
             "clear", tag);
    expect(n, one && (dut->pub_flags_o & FL_ASCAP) == 0, 1);
    const bool two = wait_exchanges(pdm.count + 1, 2 * INTERVAL_CYC);
    run(4000);
    snprintf(n, sizeof n, "%s: the second exchange after the rise raises "
             "asCapable", tag);
    expect(n, two && (dut->pub_flags_o & FL_ASCAP) == FL_ASCAP, 1);
  }

  // ---- 44: #94, a portEnabled toggle ends the Milan v1.2 4.2.6.2.5 cease --
  // Three requests answered by two identities cease Pdelay_Req (phase 27),
  // and asCapable falls with the cease. 1.3 s into its 3 s countdown the
  // port falls for 1.2 s, so one beat lands while it is down and the
  // countdown has not yet resumed. 802.1AS-2011 Figure 11-8 (Cor1, Cor2)
  // leaves NOT_ENABLED only through INITIAL_SEND_PDELAY_REQ, which sends
  // at once with lostResponses = 0, and the toggle ends the cease. Nothing
  // leaves the port while it is down. Unanswered, a request goes out every
  // interval, and only the fifth loss after the rise commits asCapable
  // FALSE again (Figure 11-8 RESET). Answered, asCapable takes two
  // exchanges (Milan v1.2 4.2.6.2.4)
  void end_the_cease_on_a_port_toggle() {
    pd_mode = PD_NORMAL;
    const bool capable = wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull);
    pd_mode = PD_DUAL;
    expect("#94 toggle: three multi-answered requests cease",
           capable && wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    const uint64_t r0 = pd_reqs_sent;
    run_svc(1300ull * MS_CYC);
    expect("#94 toggle: the cease sends no request", pd_reqs_sent, r0);
    pd_mode = PD_OFF;
    const size_t mark = txf.size();
    uint64_t fall = 0;
    const uint64_t rise = toggle_the_port(1200ull * MS_CYC, &fall);
    expect("#94 toggle: the first request comes within one interval of "
           "the rise", wait_requests(r0 + 1, INTERVAL_CYC), 1);
    std::array<uint64_t, 6> s{};
    s[0] = request_sof(mark, 0);
    expect("#94 toggle: the first request goes out at once after the rise",
           s[0] >= rise && s[0] - rise <= 2 * MS_CYC, 1);
    expect("#94 toggle: nothing is transmitted while the port is disabled",
           frames_started_between(fall + FALL_SLACK_CYC, rise), 0);
    wait_requests(r0 + s.size(), s.size() * INTERVAL_CYC);
    bool steady = true;
    for (size_t k = 1; k < s.size(); k++) {
      s[k] = request_sof(mark, k);
      steady &= s[k] != ~0ull && s[k] - s[k - 1] >= INTERVAL_CYC - MS_CYC &&
                s[k] - s[k - 1] <= INTERVAL_CYC + MS_CYC;
    }
    expect("#94 toggle: then one request every interval", steady, 1);
    // the beat that sends request k + 1 judges request k first
    expect("#94 toggle: lostResponses starts at zero: four losses commit "
           "nothing", steady && commits_between(s[0], s[4] + 1) == 0, 1);
    expect("#94 toggle: the fifth loss after the rise commits asCapable "
           "FALSE", steady && commits_between(s[4] + 1, s[5]) == 1 &&
                        commits_between(s[4] + 1, s[5], true) == 0, 1);
    re_earn_in_two_exchanges("#94 toggle");
  }

  // ---- 45: #94, a link loss drops asCapable at once ----------------------
  // From a capable master the port falls (MAC_Operational FALSE) for 6.5 s
  // while the peer sends a Pdelay_Req, a better Announce and a Sync pair.
  // asCapable falls with a commit within 2 ms of the fall, not at the fifth
  // lost response, 4 s on. The port transmits nothing while it is down:
  // no Sync, Announce, Pdelay_Req or response (802.1AS-2011 10.2.4.11,
  // 10.3.1: a DisabledPort). Nothing commits after the fall, and the beats
  // count no lost response. On the rise one request goes out at once and
  // asCapable takes two exchanges again
  void drop_ascapable_at_a_link_loss() {
    const uint64_t GML = 0x0094A0FFFE000001ull;
    pd_mode = PD_NORMAL;
    expect("#94 link loss: a capable master before the loss",
           wait_flags(FL_AMGM | FL_ASCAP, FL_AMGM | FL_ASCAP, 8000000ull), 1);
    run_svc(300ull * MS_CYC);                    // Sync and Announce flow
    const size_t c0 = commit_snaps.size();
    const uint64_t fall = cyc;
    dut->port_enabled_i = 0;
    run_svc(2 * MS_CYC);
    const PubSnap *f = first_commit_since(c0);
    expect("#94 link loss: asCapable falls at the falling edge",
           f != nullptr && (f->flags & FL_ASCAP) == 0 &&
               f->cyc - fall <= 2 * MS_CYC &&
               (dut->pub_flags_o & FL_ASCAP) == 0, 1);
    const uint64_t held_from = cyc;
    Frame q = ptp(0x2, 0x9451, 0, 0x0000, 20);   // the peer keeps talking
    q.u64(0); q.u16(0); q.ts(0);
    send_frame(q.b, phc());
    send_announce(0x9452, 1, GML, 0, PEER_CID, {}, phc() + 100);
    sync_pair(0x9453, phc() + 100, phc());
    const uint64_t r0 = pd_reqs_sent;
    run_svc(6500ull * MS_CYC);
    const size_t mark = txf.size();
    const uint64_t rise = cyc;
    dut->port_enabled_i = 1;
    expect("#94 link loss: the publication holds while the port is "
           "disabled", commits_between(held_from, rise), 0);
    expect("#94 link loss: the first request goes out at once after the "
           "rise", wait_requests(r0 + 1, 2 * MS_CYC) &&
               request_sof(mark, 0) - rise <= 2 * MS_CYC, 1);
    expect("#94 link loss: nothing is transmitted while the port is "
           "disabled", frames_started_between(fall + FALL_SLACK_CYC, rise), 0);
    re_earn_in_two_exchanges("#94 link loss");
  }

  // ---- 46: #94, a frame built across the fall is dropped unsent ----------
  // A peer's Pdelay_Req is answered (802.1AS-2011 11.2.16): the response's
  // first byte leaves a fixed time after the request's last. 1 s later,
  // when every cadence of this master is in the same phase, the same kind
  // of request comes and the port falls half-way through that time. The
  // handler builds the response after the fall, and it is not sent. Its
  // egress claim is gone too: after the rise the next request is answered
  // at once, not held behind a stamp the down port never owed
  void drop_a_frame_built_across_the_fall() {
    pd_mode = PD_NORMAL;
    expect("#94 built across the fall: a capable master first",
           wait_flags(FL_AMGM | FL_ASCAP, FL_AMGM | FL_ASCAP, 8000000ull), 1);
    // the auto-peer stays silent, so only this master's own cadences,
    // periodic in 1 s, share the engine with the two requests
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    wait_tx(0x2, 2 * INTERVAL_CYC);              // away from our own beat
    run(300ull * MS_CYC);
    Frame q = ptp(0x2, 0x9461, 0, 0x0000, 20);
    q.u64(0); q.u16(0); q.ts(0);
    send_frame(q.b, phc());
    const uint64_t e1 = cyc;
    size_t ri = 0;
    tx_seen = txf.size();
    const bool answered = !wait_tx(0x3, 4 * MS_CYC, &ri).empty();
    expect("#94 built across the fall: the request before it is answered",
           answered, 1);
    const uint64_t lat = answered ? txsof[ri] - e1 : 0;
    run(e1 + INTERVAL_CYC - q.b.size() - cyc);   // the same phase, 1 s on
    q = ptp(0x2, 0x9462, 0, 0x0000, 20);
    q.u64(0); q.u16(0); q.ts(0);
    send_frame(q.b, phc());
    const uint64_t e2 = cyc;
    run(lat / 2);
    dut->port_enabled_i = 0;
    run(200ull * MS_CYC);
    expect("#94 built across the fall: the response is not sent",
           answered && frames_started_between(e2, cyc, 0x3) == 0, 1);
    dut->port_enabled_i = 1;
    run(10ull * MS_CYC);
    q = ptp(0x2, 0x9463, 0, 0x0000, 20);
    q.u64(0); q.u16(0); q.ts(0);
    send_frame(q.b, phc());
    tx_seen = txf.size();
    expect("#94 built across the fall: a request after the rise is "
           "answered at once", !wait_tx(0x3, 2 * MS_CYC).empty(), 1);
    pd_mode = PD_NORMAL;
  }

  // ---- 47: #94, without a toggle the countdown exit is unchanged ---------
  // Milan v1.2 4.2.6.2.5's 5-minute exit is this image's 3 s (--cease-ms
  // 3000). The beat that ceases sends nothing, three beats count down, the
  // last of them resumes, and the next sends. So the first request after
  // the cease follows the last before it by the countdown and two beats:
  // 5 s here, 302 s at 5 minutes, as before #94
  void keep_the_countdown_exit() {
    pd_mode = PD_NORMAL;
    expect("#94 countdown: capable before the storm",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    pd_mode = PD_DUAL;
    const size_t mark = txf.size();
    expect("#94 countdown: three multi-answered requests cease",
           wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    uint64_t last = ~0ull;
    for (size_t i = mark; i < txf.size(); i++)
      if (type_of(txf[i]) == 0x2) last = txsof[i];
    pd_mode = PD_NORMAL;
    const size_t after = txf.size();
    const uint64_t r0 = pd_reqs_sent;
    const bool resumed = wait_requests(r0 + 1, 7 * INTERVAL_CYC);
    const uint64_t first = request_sof(after, 0);
    expect("#94 countdown: the first request after the cease follows the "
           "last by the countdown and two beats",
           resumed && last != ~0ull && first - last >= 5 * INTERVAL_CYC -
               MS_CYC && first - last <= 5 * INTERVAL_CYC + MS_CYC, 1);
    expect("#94 countdown: the ladder re-earns after the cease",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
  }

  //! the first commit since `c0` clears asCapable within 2 ms of `fall`,
  //! and the published flags carry it clear
  bool ascap_fell_at_once(size_t c0, uint64_t fall) {
    const PubSnap *f = first_commit_since(c0);
    return f != nullptr && (f->flags & FL_ASCAP) == 0 &&
           f->cyc - fall <= 2 * MS_CYC && (dut->pub_flags_o & FL_ASCAP) == 0;
  }

  //! the port rises: true when a Pdelay_Req's first byte leaves within 2 ms
  bool rise_sends_a_request_at_once() {
    const uint64_t r0 = pd_reqs_sent;
    const size_t mark = txf.size();
    const uint64_t rise = cyc;
    dut->port_enabled_i = 1;
    return wait_requests(r0 + 1, 2 * MS_CYC) &&
           request_sof(mark, 0) - rise <= 2 * MS_CYC;
  }

  //! a peer's Pdelay_Req whose response then waits at its first byte, ready
  //! held low (phase D5's stall)
  void stall_a_response_at_its_first_byte(uint16_t rq) {
    dut->tx_ready_i = 0;
    send_peer_request(rq, phc() + 1000);
    for (int j = 0; j < 200000 && !(dut->tx_valid_o && dut->tx_sof_o); j++)
      tick();
  }

  // ---- 48: #94, NOT_ENABLED completes no Pdelay exchange -----------------
  // 802.1AS-2011 Figure 11-8 leaves WAITING_FOR_PDELAY_RESP_FOLLOW_UP for
  // NOT_ENABLED on the fall, and NOT_ENABLED takes no Follow_Up. A capable
  // port's request is answered with a Pdelay_Resp before the fall, and
  //   0: its Follow_Up arrives 2 ms after the fall;
  //   1: the request's t1 is withheld, so the complete pair waits for it
  //      (#31), and the t1 is returned 2 ms after the fall;
  //   2: its Follow_Up arrives before the fall, but waits in the queue
  //      behind a response of ours stalled after its first byte, which
  //      completes when ready returns after the fall.
  // Each pairing would publish a delay 100 ns above the last. None
  // publishes or commits while the port is disabled, and after each rise
  // asCapable takes two fresh exchanges
  void complete_no_exchange_across_the_fall() {
    refuse_a_pair_across_the_fall(0, "#94 Follow_Up after the fall");
    refuse_a_pair_across_the_fall(1, "#94 t1 after the fall");
    refuse_a_pair_across_the_fall(2, "#94 Follow_Up queued before the fall");
  }

  void refuse_a_pair_across_the_fall(int how, const char *tag) {
    char n[120];
    pd_mode = PD_NORMAL;
    snprintf(n, sizeof n, "%s: a capable port first", tag);
    expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    pd_mode = PD_SKIP;
    tx_seen = txf.size();
    size_t ri = 0;
    const bool got = !wait_tx(0x2, 2 * INTERVAL_CYC, &ri).empty();
    uint16_t seq = got ? seq_of(txf[ri]) : 0;
    if (how == 1) {                     // the next request's t1 is withheld
      seq = static_cast<uint16_t>(seq + 1);
      withhold(0x2, seq);
      wait_tx(0x2, 2 * INTERVAL_CYC, &ri);
    }
    for (int k = 0; k < 4000 && how != 1 && txns[ri] == 0; k++) tick();
    const uint64_t t1 = how == 1 ? phc() + 200 : txns[ri];
    const uint64_t t2 = peer_ns(t1 + 300);
    const uint64_t t4 = t1 + 21200;
    const uint64_t t3 = t2 + 19800;
    send_peer_response(seq, t2, t4);
    if (how == 1) send_peer_follow_up(seq, t3, t4 + 1000);
    if (how == 2) {                     // one byte out, then held
      stall_a_response_at_its_first_byte(0x9450);
      dut->tx_ready_i = 1;
      tick();
      dut->tx_ready_i = 0;
      send_peer_follow_up(seq, t3, t4 + 1000);
    }
    const uint32_t pd0 = dut->pub_pdelay_ns_o;
    dut->port_enabled_i = 0;
    run(2 * MS_CYC);
    const size_t c1 = commit_snaps.size();
    if (how == 0) send_peer_follow_up(seq, t3, t4 + 1000);
    if (how == 1) {
      deliver_result_by_tag(t1, seq, 0x2, true);
      txns[ri] = t1;                    // so the auto-peer walks past it
    }
    dut->tx_ready_i = 1;
    run(4000);
    snprintf(n, sizeof n, "%s: nothing commits after NOT_ENABLED", tag);
    expect(n, commit_snaps.size() - c1, 0);
    snprintf(n, sizeof n, "%s: the delay holds", tag);
    expect(n, dut->pub_pdelay_ns_o, pd0);
    run_svc(500ull * MS_CYC);
    dut->port_enabled_i = 1;
    re_earn_in_two_exchanges(tag);
  }

  // ---- 49: #94, a frame stalled at its first byte is withdrawn ------------
  // A capable master's next frame waits at its first byte, ready held low,
  // and the port falls. Disable does not wait for the byte face: asCapable
  // falls with a commit within 2 ms, and the frame is withdrawn, so when
  // ready returns with the port still disabled, a beat included, no frame
  // starts (802.1AS-2011 10.2.4.11). No egress claim is stranded: on the
  // rise one request goes out at once and asCapable takes two exchanges
  void withdraw_a_frame_stalled_at_its_first_byte() {
    pd_mode = PD_NORMAL;
    expect("#94 stalled first byte: a capable master first",
           wait_flags(FL_AMGM | FL_ASCAP, FL_AMGM | FL_ASCAP, 8000000ull), 1);
    pd_mode = PD_SKIP;
    drain_automatic_results();
    dut->tx_ready_i = 0;
    for (uint64_t k = 0; k < 2 * INTERVAL_CYC && !dut->tx_valid_o; k++) tick();
    expect("#94 stalled first byte: a frame waits at its first byte",
           dut->tx_valid_o && dut->tx_sof_o, 1);
    const size_t c0 = commit_snaps.size();
    const uint64_t fall = cyc;
    dut->port_enabled_i = 0;
    run(2 * MS_CYC);
    expect("#94 stalled first byte: asCapable falls within 2 ms of the fall",
           ascap_fell_at_once(c0, fall), 1);
    expect("#94 stalled first byte: the frame is withdrawn", dut->tx_valid_o,
           0);
    dut->tx_ready_i = 1;
    run_svc(1200ull * MS_CYC);
    expect("#94 stalled first byte: no frame starts while the port is "
           "disabled", frames_started_between(fall, cyc), 0);
    expect("#94 stalled first byte: the first request goes out at once after "
           "the rise", rise_sends_a_request_at_once(), 1);
    re_earn_in_two_exchanges("#94 stalled first byte");
  }

  // ---- 50: #94, a frame started before the fall runs to its end ----------
  // A peer's Pdelay_Req is answered with ready held low. After k accepted
  // bytes of the 68-byte response, k = 1, 34 and 67, the stall is held
  // across the fall and a beat. The byte face has no abort, so the started
  // frame keeps its place and completes whole when ready returns, and
  // nothing else starts while the port is disabled. NOT_ENABLED does not
  // wait for it: at every k asCapable falls with a commit within 2 ms of
  // the fall, and on the rise one request goes out at once
  void finish_a_frame_started_before_the_fall() {
    char n[120];
    uint16_t rq = 0x9491;
    for (const int k : {1, 34, 67}) {
      pd_mode = PD_NORMAL;
      snprintf(n, sizeof n, "#94 stalled at byte %d: a capable port first",
               k);
      expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
      pd_mode = PD_SKIP;
      drain_automatic_results();
      for (int j = 0; j < 40000 && (dut->dbg_busy_o || dut->tx_valid_o); j++)
        tick();
      const size_t mark = txf.size();
      stall_a_response_at_its_first_byte(rq);
      for (int b = 0; b < k; b++) {
        dut->tx_ready_i = 1;
        tick();
        dut->tx_ready_i = 0;
      }
      const size_t c0 = commit_snaps.size();
      const uint64_t fall = cyc;
      dut->port_enabled_i = 0;
      run(2 * MS_CYC);
      snprintf(n, sizeof n, "#94 stalled at byte %d: asCapable falls within "
               "2 ms of the fall", k);
      expect(n, ascap_fell_at_once(c0, fall), 1);
      snprintf(n, sizeof n, "#94 stalled at byte %d: the started frame keeps "
               "its place", k);
      expect(n, dut->tx_valid_o, 1);
      run_svc(1100ull * MS_CYC);
      dut->tx_ready_i = 1;
      run_svc(10ull * MS_CYC);
      const int resp = find_tx(mark, 0x3, rq);
      snprintf(n, sizeof n, "#94 stalled at byte %d: the started frame "
               "completes whole", k);
      expect(n, resp >= 0 && txf[resp].size() == 68 && txsof[resp] < fall, 1);
      snprintf(n, sizeof n, "#94 stalled at byte %d: nothing else starts "
               "while the port is disabled", k);
      expect(n, frames_started_between(fall, cyc), 0);
      snprintf(n, sizeof n, "#94 stalled at byte %d: the first request goes "
               "out at once after the rise", k);
      expect(n, rise_sends_a_request_at_once(), 1);
      rq++;
    }
  }

  // ---- 51: #94, a warm reset taken with the port disabled ends the cease --
  // Scratch, and a Milan v1.2 4.2.6.2.5 cease with it, survives a warm reset
  // (phase 28). 802.1AS-2011 Figure 11-8 enters NOT_ENABLED at BEGIN, and
  // the port's rise leaves it through INITIAL_SEND_PDELAY_REQ whatever
  // scratch retained. So 1.3 s into the countdown the port falls with a
  // warm reset and stays disabled 1.3 s past its release, a boot beat
  // included. Its first rise sends a request at once instead of waiting
  // out the countdown, and asCapable takes two fresh exchanges
  void end_a_retained_cease_at_the_first_rise() {
    pd_mode = PD_NORMAL;
    const bool capable = wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull);
    pd_mode = PD_DUAL;
    expect("#94 disabled warm reset: three multi-answered requests cease",
           capable && wait_flags(FL_ASCAP, 0, 16000000ull), 1);
    run_svc(1300ull * MS_CYC);
    pd_mode = PD_OFF;
    dut->port_enabled_i = 0;
    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    run_svc(1300ull * MS_CYC);
    const uint64_t r0 = pd_reqs_sent;
    const size_t mark = txf.size();
    const uint64_t rise = cyc;
    dut->port_enabled_i = 1;
    expect("#94 disabled warm reset: the first request comes within one "
           "interval of the rise", wait_requests(r0 + 1, INTERVAL_CYC), 1);
    const uint64_t s0 = request_sof(mark, 0);
    expect("#94 disabled warm reset: the first request goes out at once "
           "after the rise", s0 != ~0ull && s0 - rise <= 2 * MS_CYC, 1);
    re_earn_in_two_exchanges("#94 disabled warm reset");
  }

  // ---- 41: #89, sync receipt ageing needs gmPresent (priority1 255 pass) ---
  // gmPresent is TRUE only while the grandmaster's priority1 is below 255
  // (802.1AS-2011 10.2.3.13, 10.3.12.1.4 g), and 10.3.11 ages on a sync
  // receipt timeout only with it. Phase 36 adopted GME, which sends no Sync,
  // so its port is aged and marked. A priority1 1 grandmaster's Announce
  // there is aged at once. A better priority1 255 peer, whose election
  // leaves gmPresent FALSE, is elected and stays elected through 4 s of
  // Announces without Sync. A priority1 1 Announce on that still-aged port
  // is aged at once again, and this plane becomes master
  void age_only_while_a_grandmaster_is_present() {
    const uint64_t G255 = 0x0000000000000101ull;
    const uint64_t S255 = 0x0000000000000102ull;
    const uint64_t GP = 0x0089B0FFFE000001ull;
    const uint64_t SP = 0x0089B0FFFE000002ull;
    uint16_t seq = 0x8B01;
    pd_mode = PD_NORMAL;
    wait_flags(FL_AMGM, FL_AMGM, 900000ull);
    run(200);
    size_t c0 = commit_snaps.size();
    send_announce(seq++, 1, GP, 1, SP, {GP, SP}, phc() + 100);
    expect("#89 gmPresent: a priority1 1 Announce on the aged port elects "
           "nothing", !a_commit_since_names(c0, GP) &&
                          (dut->pub_flags_o & FL_AMGM) == FL_AMGM, 1);
    send_announce(seq++, 255, G255, 1, S255, {G255, S255}, phc() + 100);
    expect("#89 gmPresent: the aged port elects a priority1 255 grandmaster",
           (dut->pub_flags_o & 3) == FL_PRESENT && dut->pub_gm_id_o == G255, 1);
    c0 = commit_snaps.size();
    for (int k = 0; k < 4; k++) {
      run_svc(2000000);
      send_announce(seq++, 255, G255, 1, S255, {G255, S255}, phc() + 100);
    }
    expect("#89 gmPresent: a priority1 255 grandmaster without Sync stays "
           "elected", !a_commit_since_names(c0, OUR_CID) &&
                          (dut->pub_flags_o & 3) == FL_PRESENT &&
                          dut->pub_gm_id_o == G255, 1);
    c0 = commit_snaps.size();
    send_announce(seq++, 1, GP, 1, SP, {GP, SP}, phc() + 100);
    run(200);
    expect("#89 gmPresent: a priority1 1 Announce on the aged port makes "
           "this plane master", !a_commit_since_names(c0, GP) &&
                                    (dut->pub_flags_o & FL_AMGM) == FL_AMGM &&
                                    dut->pub_gm_id_o == OUR_CID, 1);
  }

  // ---- 42: #89, sync-ok needs Sync under any grandmaster (p1 255 pass) ---
  // Under a priority1 255 grandmaster gmPresent is FALSE (802.1AS-2011
  // 10.2.3.13), so 10.3.11 ages nothing on a sync receipt timeout and the
  // peer stays elected. Its Sync has stopped all the same, so the expiry
  // clears sync-ok. From phase 41's mastership a better priority1 255 peer
  // is elected and sends a usable pair every 125 ms for 2 s, with an
  // Announce each second. Then its Sync stops while its Announces go on:
  // sync-ok stands 350 ms after the last pair, is clear 380 ms after it
  // with the peer still elected, and stays clear for 1 s more
  void clear_sync_ok_when_sync_stops_without_a_grandmaster_present() {
    const uint64_t G255 = 0x0000000000000103ull;
    const uint64_t S255 = 0x0000000000000104ull;
    uint16_t seq = 0x8C01;
    pd_mode = PD_NORMAL;
    wait_flags(FL_AMGM, FL_AMGM, 900000ull);
    run(200);
    send_announce(seq++, 255, G255, 1, S255, {G255, S255}, phc() + 100);
    const bool elected =
        (dut->pub_flags_o & 3) == FL_PRESENT && dut->pub_gm_id_o == G255;
    for (int k = 0; k < 16; k++) {
      if (k % 8 == 3)
        send_announce(seq++, 255, G255, 1, S255, {G255, S255}, phc() + 100);
      s39_interval(SyncShape::usable, 250000, false, 1000, S255);
    }
    expect("#89 gmPresent: a priority1 255 grandmaster's usable Sync raises "
           "sync-ok", elected && dut->pub_gm_id_o == G255 &&
                          (dut->pub_flags_o & (3 | FL_SYNCOK)) ==
                              (FL_PRESENT | FL_SYNCOK), 1);
    const size_t c0 = commit_snaps.size();
    s39_interval(SyncShape::usable, 4000, false, 1000, S255);  // the last pair
    const bool held = !wait_flags(FL_SYNCOK, 0, 700000ull);    // 350 ms
    const bool fell = wait_flags(FL_SYNCOK, 0, 60000ull);      // by 380 ms
    for (int k = 0; k < 8; k++) {
      if (k == 3)
        send_announce(seq++, 255, G255, 1, S255, {G255, S255}, phc() + 100);
      s39_interval(SyncShape::stopped, 250000, false);
    }
    expect("#89 gmPresent: when its Sync stops, sync-ok clears within "
           "syncReceiptTimeout and the peer stays elected",
           held && fell && !a_commit_since_names(c0, OUR_CID) &&
               dut->pub_gm_id_o == G255 &&
               (dut->pub_flags_o & (3 | FL_SYNCOK)) == FL_PRESENT, 1);
  }

  //! #82: every commit of the whole run that names thisClock, whatever
  //! phase made it, carries exactly {thisClock}: count one, thisClock at
  //! entry 0, no tail
  void hold_every_committed_path_coherent() {
    size_t self_bad = 0;
    for (const PubSnap &s : commit_snaps)
      if (s.gm == OUR_CID && !committed_path_is(s, {OUR_CID})) self_bad++;
    printf("INFO #82 %zu commits graded for the self path\n",
           commit_snaps.size());
    expect("#82 every commit naming thisClock carries {thisClock}",
           self_bad, 0);
  }

  // ---- 37: #84, the master role is synchronised -------------------------
  //! A grandmaster's own time is the domain's time: IEEE 1722-2016 4.4.4.7
  //! raises tu for a discontinuity, not for the role. Graded over the whole
  //! run: every cycle publishing the master bit publishes sync-ok, and every
  //! commit that hands mastership to a peer grandmaster clears it, on the
  //! grandmaster change that also arms the parent's Annex B.1.1 holdover.
  void keep_sync_ok_in_every_master_cycle() {
    size_t handed = 0;
    size_t handed_bad = 0;
    for (size_t k = 1; k < commit_snaps.size(); k++) {
      if (!(commit_snaps[k - 1].flags & FL_AMGM)) continue;
      if (commit_snaps[k].gm == OUR_CID) continue;
      handed++;
      if (commit_snaps[k].flags & (FL_AMGM | FL_SYNCOK)) handed_bad++;
    }
    printf("INFO #84 %llu master cycles graded, %zu handovers to a peer\n",
           static_cast<unsigned long long>(master_cycles), handed);
    expect("#84 master cycles were graded", master_cycles > 0, 1);
    expect("#84 every master cycle publishes sync-ok",
           master_unsynced_cycles, 0);
    expect("#84 the run hands mastership to a peer", handed > 0, 1);
    expect("#84 every handover to a peer grandmaster clears sync-ok",
           handed_bad, 0);
  }

  // ---- 38: #85, thisClock closes every peer path --------------------------
  //! Graded over every commit of the run that names a peer grandmaster: its
  //! path, from entry 0, has thisClock as its last entry and nowhere else,
  //! unless eight received entries filled the publication first. A path
  //! kept without a TLV ends the same way, {thisClock} included (#87).
  void end_every_peer_path_with_thisclock() {
    size_t graded = 0;
    size_t bad = 0;
    for (const PubSnap &s : commit_snaps) {
      if (s.gm == OUR_CID) continue;
      graded++;
      size_t seen = 0;
      size_t at = 0;
      for (unsigned k = 0; k < s.count && k <= PATH_TAIL_SLOTS; k++)
        if ((k == 0 ? s.head : s.tail[k - 1]) == OUR_CID) { seen++; at = k; }
      const bool appended = seen == 1 && at + 1 == s.count;
      const bool filled = seen == 0 && s.count == 8;
      if (!appended && !filled) bad++;
    }
    printf("INFO #85 %zu peer commits graded for thisClock last\n", graded);
    expect("#85 peer commits with a path were graded", graded > 0, 1);
    expect("#85 every peer path ends with thisClock", bad, 0);
  }

  //! A #75 policy probe uses wire frames and watches every output edge.
  //! The scripted band/settling verdict is supplied by the scenario, never
  //! read from an internal register, a pulse or the published sync flag.
  void slew_probe(const char *tag, int64_t off, bool active, bool step = false,
                  bool linkup = false) {
    const size_t e0 = slew_edges.size();
    const size_t a0 = adj_seen.size();
    const size_t s0 = steps_seen.size();
    const bool before = dut->phc_slew_active_o;
    const uint64_t local = phc() + 1000000;
    const uint16_t seq = slew_seq++;
    Frame sync = ptp(0x0, seq, 0, 0x0200, 10);
    sync.ts(0);
    send_frame(sync.b, local);
    run(2000);
    expect("slew: Sync alone cannot change the policy level",
           slew_edges.size(), e0);
    Frame fu = follow_up(seq, 0, local - static_cast<uint64_t>(pdm.d)
                                      - static_cast<uint64_t>(off));
    send_frame(fu.b, local + 500);
    const uint64_t decision_after = cyc;
    run(6000);
    servo_mirror(off, linkup);
    expect(tag, dut->phc_slew_active_o, active);
    expect("slew: probe offset consumed", dut->pub_offset_o,
           static_cast<uint32_t>(off));
    expect("slew: probe writes one rate", adj_seen.size(), a0 + 1);
    expect("slew: probe step count", steps_seen.size(), s0 + (step ? 1 : 0));
    expect("slew: arithmetic remains the PI policy", last_adj(), adj_bits(svm.addend));
    expect("slew: exactly the scripted transition",
           slew_edges.size() - e0, before != active ? 1 : 0);
    if (before != active && slew_edges.size() > e0 && adj_seen.size() > a0) {
      const auto &edge = slew_edges[e0];
      if (active) {
        expect("slew: decision asserts before its affected rate",
               edge.active && edge.cycle >= decision_after &&
                   edge.cycle < adj_cyc.back(), 1);
      } else {
        expect("slew: completion clears with its replacement rate",
               !edge.active && edge.cycle == adj_cyc.back(), 1);
      }
    }
    if (step && steps_seen.size() > s0)
      expect("slew: step retains only the pre-existing interval",
             slew_at_step.back(), before);
  }

  uint16_t slew_seq = 0x7500;

  // Each phase continues from the state left by its predecessor.
  void exercise_the_slew_level_contract() {
    start_slew_contract_with_inactive_tracking();
    keep_slew_inactive_across_idle_lapses();
    keep_slew_inactive_across_capability_loss();
    exercise_slew_boundaries_and_replacement_steps();
    hold_slew_across_missing_pairs_and_gm_change();
    retire_slew_on_mastership_and_resume_tracking();
    hold_slew_across_capability_loss();
    clear_slew_on_warm_reset();
  }

  void start_slew_contract_with_inactive_tracking() {
    pd_mode = PD_NORMAL;
    pd_seen = txf.size();
    warm_reset();
    expect("slew: reset starts inactive", dut->phc_slew_active_o, 0);
    expect("slew: lifecycle setup earns asCapable",
           wait_flags(FL_ASCAP, FL_ASCAP, 9000000), 1);
    announce(0x7500, 100, GMID, 0, PEER_CID);
    slew_probe("slew: link-up step never asserts", 25000, false, true, true);
    for (int64_t off : {0, 100, -100, 0})
      slew_probe("slew: tracking band never asserts", off, false);
    expect("slew: tracking includes a nonzero frequency trim", phc_adj != 0, 1);
  }

  void keep_slew_inactive_across_idle_lapses() {
    // An idle receipt lapse must not arm the completion qualifier. Check
    // both the lapse itself and fresh consumed pairs, including every edge.
    // The lapse ages the grandmaster (#89); its Sync and Announce then
    // elect it again, and nothing on that round trip may move the level.
    // #107: the mastership between writes one rate, this oscillator's
    const size_t idle_edges = slew_edges.size();
    const size_t idle_rates = adj_seen.size() + 1;
    run_svc(800000); // 400 ms exceeds the 375 ms Sync receipt watch
    expect("slew: idle timeout ages the grandmaster", dut->pub_flags_o & FL_AMGM,
           FL_AMGM);
    expect("slew: idle timeout stays asCapable", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    expect("slew: idle timeout stays inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle timeout has no level edge", slew_edges.size(), idle_edges);
    expect("slew: idle timeout writes only mastership's rate 0",
           adj_seen.size() == idle_rates && last_adj() == 0, 1);
    expect("slew: idle timeout's grandmaster returns",
           reelect_after_the_sync_receipt_timeout(slew_seq++, 0x750A,
                                                  phc() + 1000000, GMID, 0,
                                                  PEER_CID), 1);
    expect("slew: idle return stays inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle return has no level edge", slew_edges.size(), idle_edges);
    expect("slew: idle return writes no rate", adj_seen.size(), idle_rates);
    slew_probe("slew: in-band pair after idle timeout stays inactive", 0, false);
    slew_probe("slew: second pair after idle timeout stays inactive", 100, false);

    // Change identity while already inactive and still a capable slave.
    announce(0x7506, 100, GMID + 2, 0, PEER_CID);
    expect("slew: idle GM change selects the new identity", dut->pub_gm_id_o, GMID + 2);
    expect("slew: idle GM change clears sync-ok", dut->pub_flags_o & FL_SYNCOK, 0);
    expect("slew: idle GM change stays slave", dut->pub_flags_o & FL_AMGM, 0);
    expect("slew: idle GM change stays inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle GM change has no level edge", slew_edges.size(), idle_edges);
    slew_probe("slew: in-band pair after idle GM change stays inactive", -100, false);
    slew_probe("slew: second pair after idle GM change stays inactive", 0, false);
  }

  void keep_slew_inactive_across_capability_loss() {
    // Losing capability while tracking must also leave qualification unarmed.
    // Bad and good Pdelay exchanges drive the entire loss/recovery on the wire.
    // #107: the Sync receipt timeout of the interval makes this plane
    // master while it is still capable, which writes this oscillator's rate
    const size_t idle_cap_edges = slew_edges.size();
    const size_t idle_cap_rates = adj_seen.size() + 1;
    expect("slew: idle capability loss starts inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle capability loss starts asCapable",
           dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    pd_mode = PD_FAR;
    expect("slew: bad delay drops asCapable while inactive",
           wait_flags(FL_ASCAP, 0, 2500000), 1);
    run_svc(200000);
    expect("slew: idle incapable interval stays incapable", dut->pub_flags_o & FL_ASCAP, 0);
    expect("slew: idle incapable interval stays inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle incapable interval has no level edge", slew_edges.size(), idle_cap_edges);
    expect("slew: idle incapable interval writes only mastership's rate 0",
           adj_seen.size() == idle_cap_rates && last_adj() == 0, 1);
    pd_mode = PD_NORMAL;
    expect("slew: idle capability recovers",
           wait_flags(FL_ASCAP, FL_ASCAP, 5000000), 1);
    announce(0x7507, 100, GMID + 2, 0, PEER_CID);
    expect("slew: idle capability recovery selects slave duty", dut->pub_flags_o & FL_AMGM, 0);
    expect("slew: idle capability recovery stays inactive", dut->phc_slew_active_o, 0);
    expect("slew: idle capability recovery has no level edge", slew_edges.size(), idle_cap_edges);
    expect("slew: idle capability recovery writes no rate", adj_seen.size(), idle_cap_rates);
    slew_probe("slew: in-band pair after asCapable recovery stays inactive", 0, false, false, true);
    slew_probe("slew: second in-band pair after asCapable recovery stays inactive", 100, false);
    expect("slew: idle capability recovery pairs have no level edge", slew_edges.size(), idle_cap_edges);
  }

  void exercise_slew_boundaries_and_replacement_steps() {
    slew_probe("slew: policy decision starts at +101 ns", 101, true);
    const size_t held_edges = slew_edges.size();
    run_svc(250000);
    expect("slew: level covers the entire interval between pairs",
           slew_edges.size(), held_edges);
    expect("slew: high between pairs", dut->phc_slew_active_o, 1);
    slew_probe("slew: first in-band pair cannot clear", 100, true);
    slew_probe("slew: -101 ns restarts settling", -101, true);
    slew_probe("slew: zero crossing cannot clear early", 0, true);
    slew_probe("slew: second in-band pair completes", -100, false);
    slew_probe("slew: tracking continues after completion", 50, false);
    slew_probe("slew: policy decision starts at -101 ns", -101, true);
    slew_probe("slew: replacement step clears at its rate", -100001, false, true);
    slew_probe("slew: locked step never starts an interval", 100001, false, true);
    slew_probe("slew: exactly 100 us starts an interval", 100000, true);
    slew_probe("slew: first settled pair before lapse", 0, true);
  }

  void hold_slew_across_missing_pairs_and_gm_change() {
    // One unpaired Sync times out. Its late FU must neither replace the
    // held rate nor count as the second settled sample.
    const size_t lapse_edges = slew_edges.size();
    const size_t lapse_rates = adj_seen.size();
    const uint64_t local = phc() + 1000000;
    const uint16_t missing_seq = slew_seq++;
    Frame sync = ptp(0x0, missing_seq, 0, 0x0200, 10);
    sync.ts(0);
    send_frame(sync.b, local);
    run_svc(270000);
    Frame late = follow_up(missing_seq, 0, local - static_cast<uint64_t>(pdm.d));
    send_frame(late.b, local + 500);
    run(6000);
    expect("slew: missing Follow_Up holds the interval", slew_edges.size(), lapse_edges);
    expect("slew: late Follow_Up cannot retire the rate", adj_seen.size(), lapse_rates);
    // The Sync stays missing: the receipt timeout ages the grandmaster
    // (#89), and mastership retires the active correction exactly as a
    // degraded parent's does below: one rate, this oscillator's (#107), and
    // one falling edge
    run_svc(800000);
    expect("slew: missing Sync ages the grandmaster", dut->pub_flags_o & FL_AMGM,
           FL_AMGM);
    expect("slew: missing Sync retires the correction", dut->phc_slew_active_o, 0);
    expect("slew: missing Sync writes one replacement rate", adj_seen.size(),
           lapse_rates + 1);
    expect("slew: missing Sync runs on this oscillator", last_adj(), 0);
    expect("slew: missing Sync has one falling edge", slew_edges.size(),
           lapse_edges + 1);
    expect("slew: missing Sync's grandmaster returns",
           reelect_after_the_sync_receipt_timeout(slew_seq++, 0x750B,
                                                  phc() + 1000000, GMID, 0,
                                                  PEER_CID), 1);
    slew_probe("slew: return after the missing Sync stays inactive", 0, false);
    slew_probe("slew: second return pair stays inactive", 0, false);

    slew_probe("slew: next correction starts", -5000, true);
    slew_probe("slew: first settled pair before GM change", 0, true);
    announce(0x7501, 100, GMID + 1, 0, PEER_CID);
    expect("slew: GM identity change holds active", dut->phc_slew_active_o, 1);
    slew_probe("slew: GM change restarts completion qualification", 0, true);
    slew_probe("slew: new GM can complete correction", 0, false);
  }

  void retire_slew_on_mastership_and_resume_tracking() {
    slew_probe("slew: active before mastership", 5000, true);
    const size_t master_rates = adj_seen.size();
    const size_t master_edges = slew_edges.size();
    announce(0x7502, 250, GMID + 1, 0, PEER_CID);
    expect("slew: parent degradation returns to GM", dut->pub_flags_o & FL_AMGM, FL_AMGM);
    expect("slew: mastership retires the phase correction", dut->phc_slew_active_o, 0);
    expect("slew: mastership writes one replacement rate", adj_seen.size(), master_rates + 1);
    expect("slew: mastership runs on this oscillator", last_adj(), 0);
    expect("slew: mastership has one falling edge", slew_edges.size(), master_edges + 1);
    if (slew_edges.size() > master_edges && adj_seen.size() > master_rates)
      expect("slew: mastership clears with its rate", slew_edges.back().cycle, adj_cyc.back());
    run_svc(250000);
    expect("slew: GM duty remains inactive", dut->phc_slew_active_o, 0);

    announce(0x7503, 100, GMID, 0, PEER_CID);
    expect("slew: return from GM selects slave duty", dut->pub_flags_o & FL_AMGM, 0);
    expect("slew: return from GM starts inactive", dut->phc_slew_active_o, 0);
    slew_probe("slew: in-band return from GM stays inactive", 0, false);
    slew_probe("slew: second in-band return pair stays inactive", 0, false);
    slew_probe("slew: return from GM uses locked slew", 50000, true);
  }

  void hold_slew_across_capability_loss() {
    // Out-of-band pairs keep the correction active and the Sync receipt
    // watch fed (#89) until the bad delay's verdict drops asCapable
    pd_mode = PD_FAR;
    for (int k = 0; k < 12 && (dut->pub_flags_o & FL_ASCAP); k++) {
      slew_probe("slew: active slave pairs until asCapable falls", 5000, true);
      wait_flags(FL_ASCAP, 0, 200000);
    }
    expect("slew: bad delay drops asCapable", wait_flags(FL_ASCAP, 0, 2500000), 1);
    const size_t lost_edges = slew_edges.size();
    const size_t lost_rates = adj_seen.size();
    expect("slew: asCapable loss holds the correction", dut->phc_slew_active_o, 1);
    slew_probe_unconsumed();
    run_svc(200000);
    expect("slew: incapable interval has no falling edge", slew_edges.size(), lost_edges);
    expect("slew: incapable interval holds the rate", adj_seen.size(), lost_rates);
    pd_mode = PD_NORMAL;
    expect("slew: capability can recover", wait_flags(FL_ASCAP, FL_ASCAP, 5000000), 1);
    announce(0x7504, 100, GMID, 0, PEER_CID);
    slew_probe("slew: recovery pair retains active", 5000, true, false, true);
  }

  void clear_slew_on_warm_reset() {
    dut->rst_n = 0;
    tick();
    expect("slew: warm reset clears on its first clock", dut->phc_slew_active_o, 0);
    run(7);
    dut->rst_n = 1;
    run(4000);
    expect("slew: retained scratch cannot revive the level", dut->phc_slew_active_o, 0);
    expect("slew: after reset capability returns", wait_flags(FL_ASCAP, FL_ASCAP, 9000000), 1);
    announce(0x7505, 100, GMID, 0, PEER_CID);
    slew_probe("slew: post-reset link-up step stays inactive", 25000, false, true, true);
    slew_probe("slew: subsequent policy correction starts", -5000, true);
    slew_probe("slew: warm-reset qualification starts afresh", 0, true);
    slew_probe("slew: warm-reset qualification completes", 0, false);
    expect("slew: every change is clk-synchronous", slew_async_changes, 0);
    expect("slew: no clear precedes the replacement rate", slew_early_clears, 0);
  }

  void slew_probe_unconsumed() {
    const size_t a0 = adj_seen.size();
    const size_t s0 = steps_seen.size();
    const uint64_t local = phc() + 1000000;
    sync_pair(slew_seq++, local, local - static_cast<uint64_t>(pdm.d));
    expect("slew: incapable pair cannot complete correction", dut->phc_slew_active_o, 1);
    expect("slew: incapable pair writes no rate", adj_seen.size(), a0);
    expect("slew: incapable pair writes no step", steps_seen.size(), s0);
  }

  //! One warm reset, and the settling run behind it.
  void warm_reset() {
    dut->rst_n = 0;
    for (int i = 0; i < 8; i++) tick();
    dut->rst_n = 1;
    dut->tx_ready_i = 1;
    run(4000);
  }

  //! Offer one result named by its own tag rather than by a captured frame,
  //! and run until the engine takes it.
  void deliver_result_by_tag(uint64_t ns, uint16_t seq, uint8_t type,
                             bool ok, uint8_t gen = 1) {
    release_withheld(type, seq);
    offer_result(ns, seq, type, ok, gen);
    for (int n = 0; n < 200000 && ts_offer; n++) tick();
    if (ts_offer) expect("tagged result was accepted", 0, 1);
  }

  // ---- D3: a complete pair keeps its own operands until its own t1 ------
  // A Pdelay_Resp and its Follow_Up can both arrive before the requester's
  // own t1 comes back: the result path can be back-pressured, and the
  // parent can hold a result behind other frames. Before this repair the
  // tail simply ran with whatever S_T1 held, which is another request's
  // measurement. The exchange's identity, t2, t3 and t4 must therefore stay
  // this exchange's until its t1 arrives, survive successor traffic that
  // reuses every bank, refuse a later response's operands, and be cancelled
  // by the events that really do end the exchange.
  // The settle below opens all four arms, which then run in this order and
  // in no other: each opens from the plane the one before it left behind.
  void hold_a_complete_pair_until_its_own_t1() {
    settle_as_capable_master("D3");
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = false;
    drain_automatic_results();

    hold_the_pair_against_successors_and_a_later_response();
    complete_an_exchange_whose_own_t1_is_zero();
    invalidate_a_waiting_pair_across_a_warm_reset();
    cease_on_multiple_responders_behind_the_freeze();
  }

  //! D3 (a): successor traffic and a later response leave the pair alone.
  void hold_the_pair_against_successors_and_a_later_response() {
    const uint16_t s1 = start_one_request_unstamped("D3a");
    const uint64_t a1 = 140000000ull;
    const uint64_t a2 = peer_ns(a1 + 300);
    const uint64_t a4 = a1 + 21200;
    const uint64_t a3 = a2 + 20400;               // its own residence
    const uint32_t before_a = dut->pub_pdelay_ns_o;
    send_peer_response(s1, a2, a4);
    send_peer_follow_up(s1, a3, a4 + 1000);
    run(20000);
    expect("D3a the pair publishes nothing without its t1",
           dut->pub_pdelay_ns_o, before_a);
    admit_successor_traffic(0xD3A0);
    expect("D3a successor traffic publishes nothing either",
           dut->pub_pdelay_ns_o, before_a);
    // a later response for the same request, with different operands, and
    // its Follow_Up: neither may re-arm or overwrite the frozen pair
    send_peer_response(s1, a2 + 500000, a4 + 400000);
    send_peer_follow_up(s1, a3 + 500000, a4 + 401000);
    admit_successor_traffic(0xD3B0);
    model_exchange(a1, a2, a3, a4);
    deliver_result_by_tag(a1, s1, 0x2, true);
    run(60000);
    expect_new_delay("D3a the pair computes from its own operands", before_a);
  }

  //! D3 (b): a numeric-zero t1 is a measurement, not an absent one.
  void complete_an_exchange_whose_own_t1_is_zero() {
    const uint16_t s2 = start_one_request_unstamped("D3b");
    const uint64_t b1 = 0ull;
    const uint64_t b2 = peer_ns(b1 + 300);
    const uint64_t b4 = 21200ull;
    const uint64_t b3 = b2 + 20000ull;
    const uint32_t before_b = dut->pub_pdelay_ns_o;
    send_peer_response(s2, b2, b4);
    send_peer_follow_up(s2, b3, b4 + 1000);
    run(20000);
    expect("D3b the pair publishes nothing without its zero t1",
           dut->pub_pdelay_ns_o, before_b);
    admit_successor_traffic(0xD3C0);
    model_exchange(b1, b2, b3, b4);
    deliver_result_by_tag(b1, s2, 0x2, true);
    run(60000);
    expect_new_delay("D3b a zero t1 completes its exchange", before_b);
  }

  //! D3 (c): a warm reset invalidates a pair that is still waiting.
  //! Scratch is LUTRAM and survives, so the pair's operands are still
  //! sitting there after the reset. Only the reset-backed validity makes
  //! the engine read them as absent; without it the next request's t1
  //! would consume a pre-reset pair and publish a delay nobody measured.
  void invalidate_a_waiting_pair_across_a_warm_reset() {
    const uint16_t s3 = start_one_request_unstamped("D3c");
    const uint64_t c2 = peer_ns(160000000ull);
    const uint64_t c4 = 160021200ull;
    const uint32_t before_c = dut->pub_pdelay_ns_o;
    send_peer_response(s3, c2, c4);
    send_peer_follow_up(s3, c2 + 20000, c4 + 1000);
    run(20000);
    expect("D3c the pair publishes nothing before the reset",
           dut->pub_pdelay_ns_o, before_c);
    warm_reset();
    release_withheld();          // that request's result can never arrive
    expect("D3c reset clears the published delay", dut->pub_pdelay_ns_o, 0);

    // the next request's own t1, with no pair of its own waiting: a pair
    // left over in surviving scratch must not be consumed by it
    const uint16_t s4 = start_one_request_unstamped("D3c post");
    const uint64_t d1 = 180000000ull;
    deliver_result_by_tag(d1, s4, 0x2, true);
    run(60000);
    expect("D3c a pre-reset pair cannot complete after reset",
           dut->pub_pdelay_ns_o, 0);

    const uint64_t d2 = peer_ns(d1 + 300);
    const uint64_t d4 = d1 + 21200;
    const uint64_t d3 = d2 + 20500;               // its own residence
    model_exchange(d1, d2, d3, d4);
    send_peer_response(s4, d2, d4);
    send_peer_follow_up(s4, d3, d4 + 1000);
    run(60000);
    expect_new_delay("D3c a real exchange after reset still computes", 0);

    // the mirror case: a recorded t1 and an armed response, whose Follow_Up
    // only arrives after the reset. Both pairing cells survive in LUTRAM, so
    // the pair forms -- and must WAIT, because the t1 validity beside them
    // did not survive and the exchange's own t1 can never arrive again.
    const uint16_t s5 = start_one_request_unstamped("D3c armed");
    const uint64_t f1 = 300000000ull;
    const uint64_t f2 = peer_ns(f1 + 300);
    const uint64_t f4 = f1 + 21200;
    deliver_result_by_tag(f1, s5, 0x2, true);
    run(20000);
    send_peer_response(s5, f2, f4);
    warm_reset();
    release_withheld();
    send_peer_follow_up(s5, f2 + 20000, f4 + 1000);
    run(60000);
    expect("D3c a pre-reset t1 cannot pair after reset",
           dut->pub_pdelay_ns_o, 0);
  }

  //! D3 (d): the distinct-responder verdict still runs behind the freeze.
  //! Milan 4.2.6.2.5 counts a SECOND responder identity inside one request
  //! interval. The freeze refuses that response's OPERANDS, never its
  //! bookkeeping, so three successive multi-answered intervals must still
  //! cease the requester exactly as they do without a freeze.
  void cease_on_multiple_responders_behind_the_freeze() {
    for (int iv = 0; iv < 3; iv++) {
      char n[96];
      const uint16_t sq = start_one_request_unstamped("D3d");
      const uint64_t e1 = 200000000ull + 1000000ull * static_cast<uint64_t>(iv);
      const uint64_t e2 = peer_ns(e1 + 300);
      const uint64_t e4 = e1 + 21200;
      // one residence per interval, so an interval that publishes nothing
      // cannot pass on its predecessor's number
      const uint64_t e3 = e2 + 20000 - 100 * static_cast<uint64_t>(iv);
      const uint32_t before_e = dut->pub_pdelay_ns_o;
      send_peer_response(sq, e2, e4);
      send_peer_follow_up(sq, e3, e4 + 1000);
      // a second identity answers the same request while the pair is frozen
      send_peer_response(sq, e2 + 40, e4 + 80, NEAR_CID);
      run(20000);
      snprintf(n, sizeof n, "D3d interval %d waits for its own t1", iv);
      expect(n, dut->pub_pdelay_ns_o, before_e);
      model_exchange(e1, e2, e3, e4);
      deliver_result_by_tag(e1, sq, 0x2, true);
      run(60000);
      snprintf(n, sizeof n, "D3d interval %d keeps its frozen operands", iv);
      expect_new_delay(n, before_e);
    }
    // 4.2.6.2.5 stops Pdelay_Req transmission, which is the effect a lost
    // response can never produce, so the next whole interval must be silent
    auto_txts = true;
    pd_mode = PD_NORMAL;
    pd_seen = txf.size();
    const size_t cease_mark = txf.size();
    run_svc(2600000);
    int ceased_reqs = 0;
    for (size_t i = cease_mark; i < txf.size(); i++)
      if (type_of(txf[i]) == 0x2) ceased_reqs++;
    expect("D3d three multi-answered intervals cease the requester",
           ceased_reqs, 0);
    expect("D3d the cease clears the capability verdict",
           dut->pub_flags_o & FL_ASCAP, 0);
    settle_as_capable_master("D3 resume");
  }

  // ---- D4: admission credit postpones the three initiating beats -------
  // The parent withholds credit when its bounded result storage is full or
  // sealed. Only the legs that START an exchange may be postponed by it: a
  // Pdelay_Resp answers a neighbour's request, and both Follow_Up kinds
  // complete a frame that is already on the wire, so gating either would
  // drop mandatory service instead of deferring optional service. The gate
  // sits after each leg's own timer re-arm, so a withheld beat is retried
  // at the next cadence rather than lost.
  void postpone_only_the_initiating_beats_without_credit() {
    settle_as_capable_master("D4");
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = true;

    dut->tx_credit_i = 0;
    const size_t mark = txf.size();
    run(2600000);            // longer than one Announce and one Pdelay_Req beat
    int reqs = 0;
    int syncs = 0;
    int anns = 0;
    for (size_t i = mark; i < txf.size(); i++) {
      if (type_of(txf[i]) == 0x2) reqs++;
      if (type_of(txf[i]) == 0x0) syncs++;
      if (type_of(txf[i]) == 0xB) anns++;
    }
    expect("D4 Pdelay_Req beats are withheld", reqs, 0);
    expect("D4 Sync beats are withheld", syncs, 0);
    expect("D4 Announce beats are withheld", anns, 0);

    // mandatory service is untouched: a neighbour's request is answered and
    // its companion is built, all without credit and without a new request
    const uint16_t rq = 0xD401;
    const size_t rmark = txf.size();
    send_peer_request(rq, phc() + 1000);
    int resp = -1;
    for (int k = 0; k < 200000 && resp < 0; k++) {
      tick();
      resp = find_tx(rmark, 0x3, rq);
    }
    expect("D4 a neighbour request is answered without credit",
           resp >= 0 ? 1 : 0, 1);
    int rfu = -1;
    for (int k = 0; k < 200000 && rfu < 0; k++) {
      tick();
      rfu = find_tx(rmark, 0xA, rq);
    }
    expect("D4 the response companion is built without credit",
           rfu >= 0 ? 1 : 0, 1);
    if (rfu >= 0 && resp >= 0)
      expect("D4 the companion carries its own t3", origin_ts(txf[rfu]),
             txns[resp]);

    // each initiating leg retries at its own next beat once credit returns
    dut->tx_credit_i = 1;
    tx_seen = txf.size();
    expect("D4 the Sync beat retries", wait_tx(0x0, 800000).empty() ? 0 : 1, 1);
    drain_automatic_results();
    tx_seen = txf.size();
    expect("D4 the Announce beat retries",
           wait_tx(0xB, 2600000).empty() ? 0 : 1, 1);
    tx_seen = txf.size();
    expect("D4 the Pdelay_Req beat retries",
           wait_tx(0x2, 2600000).empty() ? 0 : 1, 1);
    drain_automatic_results();

    // the Sync companion is never gated either: withhold credit between the
    // Sync and its result, and the Follow_Up must still be built
    const uint16_t sseq = hold_a_sync_unstamped("D4");
    if (sseq != 0xFFFF) {
      dut->tx_credit_i = 0;
      const size_t smark = txf.size();
      const uint64_t sts = 240000000ull;
      deliver_result_by_tag(sts, sseq, 0x0, true);
      int fu = -1;
      for (int k = 0; k < 200000 && fu < 0; k++) {
        tick();
        fu = find_tx(smark, 0x8, sseq);
      }
      expect("D4 the Sync companion is built without credit",
             fu >= 0 ? 1 : 0, 1);
      if (fu >= 0)
        expect("D4 the Sync companion carries its own t1",
               origin_ts(txf[fu]), sts);
      dut->tx_credit_i = 1;
    }
    auto_txts = true;
    pd_seen = txf.size();
  }

  // ---- D5: a stalled byte face delivers each frame exactly once ---------
  // tx_eof_o is a LEVEL, held for as long as the final byte waits for
  // ready. A consumer that counts the level rather than the accepted beat
  // allocates twice for one frame, which is what the parent's ticket
  // allocation depends on not happening. Every byte of one frame is stalled
  // for a cycle on the way, and the final byte for many.
  void stall_every_byte_position_of_one_frame() {
    pd_mode = PD_SKIP;
    pd_seen = txf.size();
    auto_txts = true;
    drain_automatic_results();
    for (int k = 0; k < 40000 && (dut->dbg_busy_o || dut->tx_valid_o); k++)
      tick();

    const uint16_t rq = 0xD501;
    const size_t mark = txf.size();
    dut->tx_ready_i = 0;
    withhold(0x3, rq);
    send_peer_request(rq, phc() + 1000);
    for (int k = 0; k < 200000 && !(dut->tx_valid_o && dut->tx_sof_o); k++)
      tick();
    expect("D5 the first byte waits for ready",
           (dut->tx_valid_o && dut->tx_sof_o) ? 1 : 0, 1);

    // one accepted byte at a time: every intermediate byte is stalled for a
    // cycle, and the loop leaves the final byte presented but not accepted
    int guard = 0;
    while (!(dut->tx_valid_o && dut->tx_eof_o) && guard++ < 4000) {
      dut->tx_ready_i = 1;
      tick();
      dut->tx_ready_i = 0;
      tick();
    }
    expect("D5 the final byte is reached", guard < 4000 ? 1 : 0, 1);
    expect("D5 the final byte waits for ready",
           (dut->tx_valid_o && dut->tx_eof_o) ? 1 : 0, 1);

    const uint8_t last = dut->tx_data_o;
    const size_t frames0 = txf.size();
    int held = 0;
    for (int k = 0; k < 64; k++) {
      tick();
      if (dut->tx_valid_o && dut->tx_eof_o && dut->tx_data_o == last) held++;
    }
    expect("D5 the held final byte is stable", held, 64);
    expect("D5 a held end of frame delivers nothing", txf.size(), frames0);

    dut->tx_ready_i = 1;
    run(8);
    expect("D5 the released end of frame delivers one frame",
           txf.size(), frames0 + 1);
    const int resp = find_tx(mark, 0x3, rq);
    expect("D5 the delivered frame is the response", resp >= 0 ? 1 : 0, 1);
    if (resp >= 0) {
      expect("D5 the response is byte complete", txf[resp].size(), 68);
      expect("D5 the response requester", fld64(txf[resp], 58), PEER_CID);
    }
    run(2000);
    expect("D5 no second frame follows the held level",
           txf.size(), frames0 + 1);
    // leave the response claim retired behind this phase
    if (resp >= 0) deliver_result(static_cast<size_t>(resp), phc() + 200);
    run(20000);
    release_withheld();
    auto_txts = true;
    pd_seen = txf.size();
  }

  // ---- 33: the flags word of every frame this run transmitted -----------
  // The per-phase checks above grade one frame of each kind at one moment.
  // This grades EVERY frame the plane put on the wire during the whole
  // run, against a table written from the clauses rather than from the
  // generator, so a message built correctly in the phase that inspects it
  // and wrongly anywhere else still fails here.
  //
  // 11.4.2 takes the common header of 10.5.2 for the five Ethernet
  // messages of 11.4.1 "except as noted in the following subclauses", and
  // 11.4.2.3 is such a note for the whole flags field: Table 11-4 defines
  // twoStepFlag for Sync and Pdelay_Resp alone, and every bit it does not
  // define for a message type is FALSE. That override removes the
  // all-message ptpTimescale entry of Table 10-6 from those five, so each
  // transmits 0x0200 or 0x0000. Announce is not one of them and keeps the
  // common value. Cor1-2013 renumbers both bits without moving either
  // mask, under the 6.3.4.2 numbering where bit 1 is least significant.
  //
  // The reserved-bit arm is named separately from the value arm so the
  // transcript distinguishes "this message carries 0x0008" from "this
  // message carries some other wrong word" (#64).
  void hold_the_media_dependent_transmit_flags() {
    struct Rule {
      const char *name;
      uint8_t mtype;
      uint16_t flags;
      bool media_dependent;      // 11.4.1's five, whose octet 1 is FALSE
    };
    const std::array<Rule, 6> rules = {{
      {"Pdelay_Req TX",     0x2, 0x0000, true},
      {"Pdelay_Resp TX",    0x3, 0x0200, true},
      {"Pdelay_Resp_FU TX", 0xA, 0x0000, true},
      {"Sync TX",           0x0, 0x0200, true},
      {"Follow_Up TX",      0x8, 0x0000, true},
      {"Announce TX",       0xB, 0x0008, false},
    }};
    for (const Rule &r : rules) {
      char n[96];
      size_t seen = 0;
      size_t wrong = 0;
      size_t reserved = 0;
      uint16_t first_wrong = r.flags;
      for (const std::vector<uint8_t> &f : txf) {
        if (f.size() < 22 || (f[14] & 0xF) != r.mtype) continue;
        seen++;
        const uint16_t got = fld16(f, 20);
        if (got != r.flags) {
          if (!wrong) first_wrong = got;
          wrong++;
        }
        if (r.media_dependent && (got & 0x0008)) reserved++;
      }
      snprintf(n, sizeof n, "%s frames seen", r.name);
      expect(n, seen != 0, 1);
      snprintf(n, sizeof n, "%s flags", r.name);
      expect(n, first_wrong, r.flags);
      snprintf(n, sizeof n, "%s flags on every frame", r.name);
      expect(n, wrong, 0);
      if (r.media_dependent) {
        snprintf(n, sizeof n, "%s reserved bit 0x0008 clear", r.name);
        expect(n, reserved, 0);
      }
    }
  }

  // ==== #100, phases 52 to 56 ===============================================
  // 802.1AS-2011 10.2.8.2.1 j) to l), 10.2.9 and 11.4.4.3: the Follow_Up
  // information TLV of this plane's mastership; 10.3.9.1: the announce
  // receipt timeout from the received interval; and the three stricter
  // readings of 2026-11-05: an Announce at the timeout instant, late Pdelay
  // responses and the default clockAccuracy. Every check here is named
  // "#100 ...", and p100_mutants.py plants one or more defects for each.

  //! #100, phases 52 to 56, in file order
  void run_the_followup_tlv_phases() {
    carry_the_mastership_change_in_the_follow_up_tlv();
    time_the_announce_watch_from_the_received_interval();
    age_the_port_at_the_announce_timeout_instant();
    count_late_pdelay_responses_as_lost();
    announce_the_image_clock_accuracy();
  }

  //! the #100 grandmasters, each announcing from its own port
  static constexpr uint64_t P100_GM = 0x00A100FFFE000001ull;
  static constexpr uint64_t P100_SRC = 0x00A100FFFE000002ull;
  //! Follow_Up octets of the information TLV's last three fields
  static constexpr size_t FU_TBI_AT = 72;
  static constexpr size_t FU_PHASE_AT = 74;
  static constexpr size_t FU_FREQ_AT = 86;
  //! the #100 master's clock: p100_mst_base + 500.05 ns per cycle, 100 ppm
  //! fast, and the Sync and Announce sequenceIds it sends next
  uint64_t p100_mst_base = 0;
  uint16_t p100_seq = 0xA001;
  uint16_t p100_aseq = 0xA101;
  //! the source of the usable Sync the #100 runner sends, none when zero,
  //! and the cycle its next pair is due
  uint64_t p100_sync_src = 0;
  uint64_t p100_next_sync = 0;

  uint64_t p100_master_time() const {
    return p100_mst_base + cyc * 500ull + cyc / 20ull;
  }

  //! an Announce of `gm` from `src` with a path {gm, src}, its
  //! logMessageInterval `log`, built as send_announce builds one
  Frame p100_announce(uint8_t p1, uint64_t gm, uint64_t src, int8_t log) {
    Frame a = ptp(0xB, p100_aseq++, 0, 0x0008, 30 + 4 + 16, src);
    a.b[LOG_INTERVAL_AT] = static_cast<uint8_t>(log);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(p1); a.u32(OUR_CQ); a.u8(248);
    a.u64(gm);
    a.u16(1); a.u8(0xA0);
    a.u16(0x0008); a.u16(16); a.u64(gm); a.u64(src);
    return a;
  }

  //! one usable Sync/Follow_Up pair from `src`, measured exactly on time
  void p100_usable_pair(uint64_t src) {
    const uint64_t local = phc() + 150;
    const uint16_t seq = p100_seq++;
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, src);
    f.ts(0);
    send_frame(f.b, local);
    run(1000);
    Frame g = follow_up(seq, 0, local - static_cast<uint64_t>(pdm.d), src);
    send_frame(g.b, local + 500);
    run(1000);
  }

  //! Run to cycle `target` exactly, the auto-peer answering, with a usable
  //! pair from p100_sync_src every 125 ms. The last 6000 cycles carry no
  //! frame at all, so a frame sent at `target` starts on that cycle
  void p100_run_to(uint64_t target) {
    while (cyc + 6000 < target) {
      if (p100_sync_src != 0 && cyc >= p100_next_sync) {
        p100_next_sync = cyc + 250000;
        p100_usable_pair(p100_sync_src);
        continue;
      }
      uint64_t until = target - 6000;
      if (p100_sync_src != 0 && p100_next_sync < until) until = p100_next_sync;
      run_svc(until - cyc);
    }
    if (cyc < target) run(target - cyc);
  }

  //! Send `a` so its last octet arrives on cycle `eof`; returns `eof`
  uint64_t p100_send_eof_at(const Frame &a, uint64_t eof) {
    p100_run_to(eof + 1 - a.b.size());
    send_frame(a.b, phc() + 100);
    return eof;
  }

  //! the first cycle after `from` whose distance from the timer's last
  //! restart is `phase` modulo one millisecond
  uint64_t p100_at_phase(uint64_t from, uint64_t phase) const {
    const uint64_t at = (from - rst_release_cyc) % MS_CYC;
    return from + (phase + MS_CYC - at) % MS_CYC;
  }

  //! the first commit at or after commit index `mark` naming `gm`, or null
  const PubSnap *p100_commit_naming(size_t mark, uint64_t gm) const {
    for (size_t i = mark; i < commit_snaps.size(); i++)
      if (commit_snaps[i].gm == gm) return &commit_snaps[i];
    return nullptr;
  }

  //! the three information TLV fields of a Follow_Up this plane sent; all
  //! zero with `whole` clear for a frame too short to hold them, such as
  //! the empty one a timed-out wait_tx returns
  struct TlvFields {
    uint16_t tbi;
    uint32_t phase_hi;
    uint64_t phase_lo;
    int32_t freq;
    bool whole;
  };
  TlvFields tlv_of(const std::vector<uint8_t> &fu) {
    TlvFields t{};
    if (fu.size() < FU_FREQ_AT + 4) return t;
    t.whole = true;
    t.tbi = fld16(fu, FU_TBI_AT);
    t.phase_hi = fld32(fu, FU_PHASE_AT);
    t.phase_lo = fld64(fu, FU_PHASE_AT + 4);
    t.freq = static_cast<int32_t>(fld32(fu, FU_FREQ_AT));
    return t;
  }

  //! the last Follow_Up this plane sent before transmitted frame `mark`
  bool last_follow_up_before(size_t mark, TlvFields *out) {
    for (size_t i = mark; i-- > 0;)
      if (type_of(txf[i]) == 0x8 && txf[i].size() >= FU_FREQ_AT + 4) {
        *out = tlv_of(txf[i]);
        return true;
      }
    return false;
  }

  //! floor(units * CLK * 2^17 / 1e9) at 2 MHz, the exact rational 32768/125:
  //! a trim unit's fractional frequency scaled by 2^41 (11.4.4.3.9)
  static int64_t scaled_freq_of(int64_t units) {
    const int64_t num = units * 32768;
    return num >= 0 ? num / 125 : -((-num + 124) / 125);
  }

  // ---- 52: #100, the Follow_Up information TLV of a new mastership -------
  // 802.1AS-2011 10.2.8.2.1 j) to l) fill a grandmaster's Follow_Up from
  // its ClockSource; becoming grandmaster changes the time base. So the
  // first mastership after power-up carries indicator 1 with no phase or
  // frequency change; and each later one moves the indicator by one,
  // carries as lastGmPhaseChange the offset of the last Sync this plane
  // consumed as a slave (Figure 10-6, clockSourcePhaseOffset), and as
  // scaledLastGmFreqChange the change of the time base's frequency
  // (11.4.4.3.9). #107: a mastership runs on this oscillator, so that is
  // rate 0 less the rate estimate the slave held, and BECOME writes rate 0
  // whatever the slew level. It is zero while no slave rate has been
  // written since reset, when the PHC's rate is not known, or since the
  // last mastership, when the time base has not moved. A slave of a master
  // 100 ppm fast locks on it, so the estimate is that rate. It loses the
  // grandmaster settled 60 ns off, and again slewing 1,500 ns ahead of it.
  // Then it elects that grandmaster and loses it before any pair
  void carry_the_mastership_change_in_the_follow_up_tlv() {
    TlvFields first{};
    bool found = false;
    for (size_t i = 0; i < txf.size() && !found; i++)
      if (type_of(txf[i]) == 0x8) {
        first = tlv_of(txf[i]);
        found = true;
      }
    found = found && first.whole;
    expect("#100 TLV: the first mastership's Follow_Up carries indicator 1",
           found ? first.tbi : 0u, 1);
    expect("#100 TLV: the first mastership carries no phase change",
           found && first.phase_hi == 0 && first.phase_lo == 0, 1);
    expect("#100 TLV: the first mastership carries no frequency change",
           found ? static_cast<uint32_t>(first.freq) : ~0u, 0);
    pd_mode = PD_NORMAL;
    auto_txts = true;
    wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull);
    wait_flags(FL_AMGM, FL_AMGM, 8000000ull);
    tx_seen = txf.size();
    const TlvFields reset = tlv_of(wait_tx(0x8, 800000));
    // phase 51's warm reset cleared the offset and the engine's view of the
    // PHC rate, and no rate has been written since, so neither is known
    expect("#100 TLV: a mastership after a warm reset, no rate written since, "
           "carries no phase or frequency change",
           reset.whole && reset.phase_hi == 0 && reset.phase_lo == 0 &&
               reset.freq == 0, 1);
    p100_mst_base = phc() - cyc * 500ull - cyc / 20ull;
    lose_the_grandmaster_and_grade_the_tlv("#100 TLV settled", 24, 60);
    lose_the_grandmaster_and_grade_the_tlv("#100 TLV slewing", 4, -1500);
    lose_an_unfollowed_grandmaster_and_grade_the_tlv(-1500);
  }

  //! #107: from a master, the #100 master's usable pair and Announce
  //! elect it, and then it sends nothing: no pair is consumed as a slave,
  //! so no rate is written, and the Sync receipt timeout ages it. The time
  //! base never left this oscillator, so the mastership carries no
  //! frequency change, though the integrator still holds the 100 ppm
  //! estimate; the phase change is still the last offset, `last_off`
  void lose_an_unfollowed_grandmaster_and_grade_the_tlv(int64_t last_off) {
    const char *tag = "#107 TLV unfollowed";
    char n[128];
    TlvFields before{};
    const bool had = last_follow_up_before(txf.size(), &before);
    p100_usable_pair(P100_SRC);
    send_frame(p100_announce(50, P100_GM, P100_SRC, 0).b, phc() + 100);
    run_svc(6000);
    snprintf(n, sizeof n, "%s: the grandmaster is elected", tag);
    expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                  dut->pub_gm_id_o == P100_GM, 1);
    const size_t a0 = adj_seen.size();
    const size_t mark = txf.size();
    snprintf(n, sizeof n, "%s: the sync receipt timeout makes it master", tag);
    expect(n, wait_flags(FL_AMGM, FL_AMGM, 900000ull), 1);
    snprintf(n, sizeof n, "%s: BECOME writes rate 0, and only it", tag);
    expect(n, adj_seen.size() == a0 + 1 && last_adj() == 0, 1);
    printf("INFO %s: the integrator holds %lld trim units\n", tag,
           static_cast<long long>(svm.intg));
    snprintf(n, sizeof n, "%s: the integrator still holds an estimate", tag);
    expect(n, svm.intg != 0, 1);
    grade_the_tlv_of_this_mastership(tag, mark, had ? before.tbi + 1u : ~0u,
                                     last_off, 0);
  }

  //! From a master, the #100 master's usable pair clears any aged mark
  //! (#89), and its Announce elects it. Its clock moves 200 us back, so the
  //! first pair steps and its addend is the integrator alone, which the
  //! mirror then takes as its own; `pairs` closed-loop pairs follow, the
  //! last `last_off` ns off. Then its Sync and Announces stop, so the sync
  //! receipt timeout makes this plane master. Grades that mastership's TLV
  void lose_the_grandmaster_and_grade_the_tlv(const char *tag, int pairs,
                                              int64_t last_off) {
    char n[128];
    TlvFields before{};
    const bool had = last_follow_up_before(txf.size(), &before);
    p100_usable_pair(P100_SRC);
    send_frame(p100_announce(50, P100_GM, P100_SRC, 0).b, phc() + 100);
    run_svc(6000);
    snprintf(n, sizeof n, "%s: the grandmaster is elected", tag);
    expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                  dut->pub_gm_id_o == P100_GM, 1);
    const size_t s0 = steps_seen.size();
    p100_mst_base -= 200000;
    const int64_t first = p100_closed_loop_pair(0);
    svm.intg = -static_cast<int64_t>(static_cast<int32_t>(last_adj()));
    snprintf(n, sizeof n, "%s: the first pair steps", tag);
    expect(n, first > 100000 && steps_seen.size() == s0 + 1 &&
                  steps_seen.back() == static_cast<uint64_t>(-first), 1);
    bool mirrored = true;
    for (int k = 1; k <= pairs; k++) {
      if (k % 8 == 7)
        send_frame(p100_announce(50, P100_GM, P100_SRC, 0).b, phc() + 100);
      const int64_t off = p100_closed_loop_pair(k == pairs ? last_off : 0);
      servo_mirror(off, false);
      mirrored &= last_adj() == adj_bits(svm.addend);
      if (k + 4 > pairs)
        printf("INFO %s: pair %d off %lld\n", tag, k,
               static_cast<long long>(off));
    }
    snprintf(n, sizeof n, "%s: every pair's addend matches the mirror", tag);
    expect(n, mirrored, 1);
    snprintf(n, sizeof n, "%s: the last pair's offset is published", tag);
    expect(n, static_cast<uint32_t>(dut->pub_offset_o),
           static_cast<uint32_t>(last_off));
    const bool slewing = dut->phc_slew_active_o;
    snprintf(n, sizeof n, "%s: the slew level is as scripted", tag);
    expect(n, slewing, last_off < -100 || last_off > 100);
    // #107: rate 0 less the estimate -svm.intg, whatever the slew level
    const int64_t units = svm.intg;
    const size_t a0 = adj_seen.size();
    const size_t mark = txf.size();
    snprintf(n, sizeof n, "%s: the sync receipt timeout makes it master", tag);
    expect(n, wait_flags(FL_AMGM, FL_AMGM, 900000ull), 1);
    snprintf(n, sizeof n, "%s: BECOME writes rate 0, this oscillator", tag);
    expect(n, adj_seen.size() == a0 + 1 && last_adj() == 0, 1);
    grade_the_tlv_of_this_mastership(tag, mark, had ? before.tbi + 1u : ~0u,
                                     last_off, units);
  }

  //! One 125 ms interval of the #100 master: service, then a pair stamped
  //! by our own PHC. A nonzero `want` scripts the measured offset, the
  //! master's clock unmoved; zero measures the master's own. Returns it
  int64_t p100_closed_loop_pair(int64_t want) {
    run_svc(250000);
    const uint64_t local_rx = phc() + 150;
    const uint64_t clock = p100_master_time();
    const int64_t on = static_cast<int64_t>(local_rx - clock -
                                            static_cast<uint64_t>(pdm.d));
    const int64_t jump = want != 0 ? on - want : 0;
    const uint16_t seq = p100_seq++;
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, P100_SRC);
    f.ts(0);
    send_frame(f.b, local_rx);
    run(1000);
    send_frame(follow_up(seq, 0, clock + static_cast<uint64_t>(jump),
                         P100_SRC).b, local_rx + 500);
    run(4000);
    return on - jump;
  }

  //! the first three Follow_Ups from transmitted frame `mark` on carry
  //! indicator `tbi`, phase change `off` ns as ScaledNs and the frequency
  //! change of `units` trim units
  void grade_the_tlv_of_this_mastership(const char *tag, size_t mark,
                                        uint32_t tbi, int64_t off,
                                        int64_t units) {
    char n[128];
    const int64_t want = scaled_freq_of(units);
    const int64_t slack = 1 + (units < 0 ? -units : units) / 131072;
    int seen = 0;
    tx_seen = mark;
    bool same_tbi = true;
    bool same_phase = true;
    bool near_freq = true;
    for (int k = 0; k < 3; k++) {
      size_t idx = 0;
      const std::vector<uint8_t> fu = wait_tx(0x8, 800000, &idx);
      if (fu.size() < FU_FREQ_AT + 4 || idx < mark) continue;
      seen++;
      const TlvFields t = tlv_of(fu);
      same_tbi &= t.tbi == static_cast<uint16_t>(tbi);
      same_phase &= t.phase_hi == (off < 0 ? 0xFFFFFFFFu : 0u) &&
                    t.phase_lo == static_cast<uint64_t>(off) << 16;
      const int64_t d = t.freq - want;
      near_freq &= d <= slack && d >= -slack;
      if (k == 0)
        printf("INFO %s: indicator %u, scaledLastGmFreqChange %d, "
               "expected %lld\n", tag, t.tbi, t.freq,
               static_cast<long long>(want));
    }
    snprintf(n, sizeof n, "%s: three Follow_Ups of the mastership", tag);
    expect(n, seen, 3);
    snprintf(n, sizeof n, "%s: gmTimeBaseIndicator increments", tag);
    expect(n, same_tbi && tbi <= 0xFFFFu, 1);
    snprintf(n, sizeof n, "%s: lastGmPhaseChange is the last offset", tag);
    expect(n, same_phase, 1);
    snprintf(n, sizeof n, "%s: scaledLastGmFreqChange is rate 0 less the "
             "estimate", tag);
    expect(n, near_freq && (units == 0) == (want == 0), 1);
  }

  // ---- 53: #100, the announce receipt timeout from the received interval --
  // 802.1AS-2011 10.3.9.1: announceReceiptTimeout (3, 10.6.3.2) times the
  // announceInterval the received Announce's logMessageInterval states,
  // from its receipt (Figure 10-13). With its Sync usable throughout, a
  // grandmaster announcing logMessageInterval 1 (2 s) is aged 6 s after its
  // last Announce, and one announcing -1 (0.5 s) 1.5 s after it, each to
  // the engine's millisecond
  void time_the_announce_watch_from_the_received_interval() {
    const struct { const char *tag; int8_t log; uint64_t ms; } cases[] = {
        {"#100 logAnnounceInterval 1", 1, 6000},
        {"#100 logAnnounceInterval -1", -1, 1500},
    };
    for (const auto &c : cases) {
      char n[128];
      p100_sync_src = P100_SRC;
      p100_next_sync = cyc;
      const Frame a = p100_announce(50, P100_GM, P100_SRC, c.log);
      const uint64_t eof = p100_send_eof_at(a, cyc + 8000);
      run_svc(6000);
      snprintf(n, sizeof n, "%s: the grandmaster is elected", c.tag);
      expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                    dut->pub_gm_id_o == P100_GM, 1);
      const size_t c0 = commit_snaps.size();
      p100_run_to(eof + (c.ms - 2) * MS_CYC);
      snprintf(n, sizeof n, "%s: still slave %llu ms after the Announce",
               c.tag, static_cast<unsigned long long>(c.ms - 2));
      expect(n, !p100_commit_naming(c0, OUR_CID) &&
                    (dut->pub_flags_o & 3) == FL_PRESENT, 1);
      p100_run_to(eof + (c.ms + 2) * MS_CYC);
      const PubSnap *m = p100_commit_naming(c0, OUR_CID);
      if (m)
        printf("INFO %s: aged %llu cycles after the Announce\n", c.tag,
               static_cast<unsigned long long>(m->cyc - eof));
      snprintf(n, sizeof n, "%s: master within %llu ms of the Announce",
               c.tag, static_cast<unsigned long long>(c.ms + 2));
      expect(n, m && (m->flags & FL_AMGM) &&
                    m->cyc - eof > (c.ms - 1) * MS_CYC, 1);
      p100_sync_src = 0;
      run_svc(400000);
    }
  }

  // ---- 54: #100, an Announce at the receipt timeout instant -----------------
  // Annex D leaves unordered a timeout and an rcvdMsg of the same instant
  // (Figure 10-13); the board ages the port first (#100), inside Milan v1.2
  // Table 4.2's 2.7 to 4.5 s. With usable Sync throughout, Announces exactly
  // 3.0 s apart age the port each time, and the second re-elects the
  // grandmaster: with its last octet one and two clocks after the timer's
  // millisecond tick, where the engine runs the expiry ahead of an Announce
  // already queued, and nine clocks before a tick, where the handler that
  // started the watch ran after that tick. Announces 2.999 s apart never age
  // it, nor does one received 2 ms before the deadline whose handler a
  // stalled transmitter holds until 2 ms after it
  void age_the_port_at_the_announce_timeout_instant() {
    const struct { const char *tag; uint64_t phase; uint64_t gap; bool aged; }
        trials[] = {
            {"#100 3.0 s apart, a clock after the tick", 0, 3000, true},
            {"#100 3.0 s apart, two clocks after the tick", 1, 3000, true},
            {"#100 3.0 s apart, nine clocks before a tick", 1990, 3000, true},
            {"#100 2.999 s apart", 0, 2999, false},
        };
    p100_sync_src = P100_SRC;
    p100_next_sync = cyc;
    uint64_t prev = p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0),
                                     p100_at_phase(cyc + 8000, 0));
    for (const auto &t : trials) {
      char n[128];
      // restart the watch at the trial's phase, well inside it
      prev = p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0),
                              p100_at_phase(prev + 200 * MS_CYC, t.phase));
      run_svc(6000);
      const size_t c0 = commit_snaps.size();
      const uint64_t eof = p100_send_eof_at(
          p100_announce(50, P100_GM, P100_SRC, 0), prev + t.gap * MS_CYC);
      run_svc(20000);
      const PubSnap *m = p100_commit_naming(c0, OUR_CID);
      snprintf(n, sizeof n, "%s: %s", t.tag,
               t.aged ? "the port is aged" : "the port is not aged");
      expect(n, m != nullptr, t.aged);
      snprintf(n, sizeof n, "%s: the grandmaster is elected after it", t.tag);
      const PubSnap *g = last_commit_naming(P100_GM);
      expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                    dut->pub_gm_id_o == P100_GM && g != nullptr &&
                    g->cyc > (m ? m->cyc : 0), 1);
      prev = eof;
    }
    hold_an_announce_handler_past_the_deadline(prev);
    p100_sync_src = 0;
    run_svc(400000);
  }

  //! #100: an Announce received 2 ms before the watch's deadline, its
  //! dispatch held 4 ms behind a Pdelay_Resp stalled at its first octet,
  //! still refreshes the watch: the expiry queued behind it is discarded
  void hold_an_announce_handler_past_the_deadline(uint64_t prev) {
    const uint64_t deadline = prev + 3000 * MS_CYC;
    p100_run_to(deadline - 4 * MS_CYC);
    const size_t c0 = commit_snaps.size();
    dut->tx_ready_i = 0;
    Frame q = ptp(0x2, 0x5A5A, 0, 0x0000, 20, PEER_CID);
    q.u64(0); q.u16(0); q.ts(0);
    q.b.resize(68);
    send_frame(q.b, phc() + 1000);
    p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0),
                     deadline - 2 * MS_CYC);
    run(4 * MS_CYC);
    dut->tx_ready_i = 1;
    run_svc(20000);
    expect("#100 a stalled handler: an Announce received before the "
           "deadline refreshes the watch", !p100_commit_naming(c0, OUR_CID) &&
               (dut->pub_flags_o & 3) == FL_PRESENT &&
               dut->pub_gm_id_o == P100_GM, 1);
  }

  // ---- 55: #100, late Pdelay responses are lost responses -----------------
  // Milan v1.2 4.2.6.2.6 bounds the Pdelay turnaround at 15 ms and lets a
  // later response go unprocessed; the board counts one as lost (802.1AS-2011
  // 11.2.15.3), so the fifth in a row clears asCapable (LOST_CLEARS_AT_C).
  // A response P100_LATE_NS after its request is inside the bound: six in a
  // row keep asCapable and publish the modelled delay. Five 1 ns later, each
  // timed for a 650 ns delay, move nothing: four keep asCapable and the
  // fifth clears it
  void count_late_pdelay_responses_as_lost() {
    pd_mode = PD_NORMAL;
    expect("#100 late responses: runs from a capable plane",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull) &&
               wait_exchanges(pdm.count + 1, 4000000ull), 1);
    const size_t c0 = commit_snaps.size();
    pd_mode = PD_EDGE;
    const bool edge = wait_exchanges(pdm.count + 6, 7 * INTERVAL_CYC);
    run(4000);
    bool held = true;
    for (size_t i = c0; i < commit_snaps.size(); i++)
      held &= (commit_snaps[i].flags & FL_ASCAP) != 0;
    expect("#100 responses at the bound: six keep asCapable",
           edge && held && (dut->pub_flags_o & FL_ASCAP), 1);
    expect("#100 responses at the bound: the delay is published",
           static_cast<int32_t>(dut->pub_pdelay_ns_o),
           static_cast<int32_t>(pdm.d));
    const uint32_t pd = dut->pub_pdelay_ns_o;
    pd_mode = PD_LATE;
    const uint64_t mark = pd_reqs_sent;
    bool moved = false;
    for (uint64_t k = 1; k <= 6; k++) {
      const bool out = wait_requests(mark + k, 4000000ull);
      run(2000);
      moved |= dut->pub_pdelay_ns_o != pd;
      if (k == 5)
        expect("#100 late responses: four keep asCapable",
               out && (dut->pub_flags_o & FL_ASCAP), 1);
      if (k == 6)
        expect("#100 late responses: the fifth clears asCapable",
               out && (dut->pub_flags_o & FL_ASCAP) == 0, 1);
    }
    expect("#100 late responses: none moves the delay", moved, 0);
    re_earn_in_two_exchanges("#100 late responses");
  }

  // ---- 56: #100, the clockAccuracy every Announce of the image carries -----
  // 802.1AS-2011 8.6.2.3: the default is 0x22 (within 250 ns, #100), and
  // --clock-accuracy builds another: the fourth pass's image states 0xFE
  // (unknown). Graded over every Announce this run transmitted
  void announce_the_image_clock_accuracy() {
    const uint8_t want = self_present ? 0x22 : 0xFE;
    size_t seen = 0;
    size_t wrong = 0;
    for (const std::vector<uint8_t> &f : txf) {
      if (f.size() < 66 || type_of(f) != 0xB) continue;
      seen++;
      if (f[63] != want || f[62] != 0xF8 || fld16(f, 64) != 0x436A) wrong++;
    }
    expect(self_present ? "#100 the default image announces clockAccuracy 0x22"
                        : "#100 a --clock-accuracy 0xFE image announces 0xFE",
           seen != 0 && wrong == 0, 1);
  }

  // ======================= #106: mastership graded on the wire ============
  //! phases 57 and 58, in file order
  void run_the_mastership_wire_phases() {
    announce_at_every_timeout_instant();
    announce_each_second_from_regaining_mastership();
  }

  //! transmitted frame `i` is a master Announce of this plane: an Announce
  //! whose sourcePortIdentity and grandmasterIdentity are both thisClock
  bool is_our_master_announce(size_t i) {
    const std::vector<uint8_t> &f = txf[i];
    return f.size() >= 75 && type_of(f) == 0xB && fld64(f, 34) == OUR_CID &&
           fld64(f, 67) == OUR_CID;
  }

  //! the indices of this plane's master Announces whose first octet left
  //! on a cycle in [from, to]
  std::vector<size_t> master_announces_between(uint64_t from, uint64_t to) {
    std::vector<size_t> out;
    for (size_t i = 0; i < txf.size(); i++)
      if (txsof[i] >= from && txsof[i] <= to && is_our_master_announce(i))
        out.push_back(i);
    return out;
  }

  // ---- 57: #106, a master Announce on the wire at every timeout instant ----
  // Milan v1.2 4.2.6.2.3 Table 4.2 ages a port 2.7 to 4.5 s after its last
  // Announce, and the project rules that the timeout wins at the instant,
  // graded on the wire (#100). The aged port goes to UPDATE with newInfo
  // (802.1AS-2011 Figure 10-13), and Figure 10-15 then sends an Announce at
  // once (TRANSMIT_ANNOUNCE ahead of announceSendTime). So with usable Sync
  // throughout, when a better grandmaster announces 3.000 s to 3.010 s after
  // its previous Announce, at several phases against the millisecond tick,
  // this plane's master Announce leaves in every gap after the instant (its
  // first octet at least 2,999 ms after that previous Announce, the earliest
  // the millisecond watch ages it) and no later than 1 s after the next
  // Announce, which then re-elects the grandmaster. The commits alone, which
  // phase 54 grades, cannot show this: they name thisClock whether or not
  // the announcement ever reached the wire
  void announce_at_every_timeout_instant() {
    const struct { const char *tag; uint64_t phase; uint64_t gap; } gaps[] = {
        {"#106 3.0 s, a clock after the tick", 0, 3000 * MS_CYC},
        {"#106 3.0 s, two clocks after the tick", 1, 3000 * MS_CYC},
        {"#106 3.0 s, nine clocks before a tick", 1990, 3000 * MS_CYC},
        {"#106 3.00006 s, the lab's tie", 700, 3000 * MS_CYC + 120},
        {"#106 3.0003 s", 1500, 3000 * MS_CYC + 600},
        {"#106 3.0005 s", 300, 3000 * MS_CYC + 1000},
        {"#106 3.001 s", 1000, 3001 * MS_CYC},
        {"#106 3.002 s", 0, 3002 * MS_CYC},
        {"#106 3.005 s", 1700, 3005 * MS_CYC},
        {"#106 3.010 s", 900, 3010 * MS_CYC},
    };
    pd_mode = PD_NORMAL;
    auto_txts = true;
    expect("#106 timeout instants: runs from a capable plane",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    p100_sync_src = P100_SRC;
    p100_next_sync = cyc;
    for (const auto &g : gaps) {
      char n[128];
      // restart the watch at the trial's phase, from wherever the last
      // trial's one-second grading window left the run
      const uint64_t prev = p100_send_eof_at(
          p100_announce(50, P100_GM, P100_SRC, 0),
          p100_at_phase(cyc + 200 * MS_CYC, g.phase));
      run_svc(6000);
      snprintf(n, sizeof n, "%s: the grandmaster is elected first", g.tag);
      expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                    dut->pub_gm_id_o == P100_GM, 1);
      const size_t c0 = commit_snaps.size();
      const uint64_t eof = p100_send_eof_at(
          p100_announce(50, P100_GM, P100_SRC, 0), prev + g.gap);
      p100_run_to(eof + 1000 * MS_CYC + 1);
      snprintf(n, sizeof n, "%s: the port is aged", g.tag);
      expect(n, p100_commit_naming(c0, OUR_CID) != nullptr, 1);
      const std::vector<size_t> ours =
          master_announces_between(prev + 2999 * MS_CYC, eof + 1000 * MS_CYC);
      if (!ours.empty())
        printf("INFO %s: master Announce %lld cycles after the next "
               "Announce's last octet\n", g.tag,
               static_cast<long long>(txsof[ours.front()]) -
                   static_cast<long long>(eof));
      snprintf(n, sizeof n, "%s: a master Announce on the wire after the "
               "instant", g.tag);
      expect(n, ours.size(), 1);
      snprintf(n, sizeof n, "%s: the grandmaster is elected after it", g.tag);
      expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                    dut->pub_gm_id_o == P100_GM, 1);
    }
    p100_sync_src = 0;
    run_svc(400000);
  }

  // ---- 58: #106, Announces once a second from regaining mastership --------
  // 802.1AS-2011 Figure 10-15: a port whose role becomes MasterPort sends an
  // Announce at once and then one each announceInterval (1 s, Milan v1.2
  // Table 4.1), announceSendTime counting from that first one. The elected
  // grandmaster announces itself worse than this plane, from its own port,
  // and keeps announcing so once a second with its Sync usable: this plane's
  // first master Announce leaves within 1 ms of that Announce's last octet,
  // before the timer could serve any beat armed by it, and the next four
  // each 1 s after the one before, to the millisecond. Then the race a
  // millisecond timer loses: a better Announce 1 ms behind the worse one.
  // The master Announce still leaves first, and the better grandmaster is
  // then elected and this plane stops announcing
  void announce_each_second_from_regaining_mastership() {
    p100_sync_src = P100_SRC;
    p100_next_sync = cyc;
    p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0), cyc + 8000);
    run_svc(6000);
    expect("#106 regain: the grandmaster is elected first",
           (dut->pub_flags_o & 3) == FL_PRESENT &&
               dut->pub_gm_id_o == P100_GM, 1);
    p100_run_to(cyc + 700 * MS_CYC);
    const uint64_t worse = p100_send_eof_at(
        p100_announce(250, P100_GM, P100_SRC, 0), cyc + 8000);
    for (int k = 1; k <= 5; k++)
      p100_send_eof_at(p100_announce(250, P100_GM, P100_SRC, 0),
                       worse + static_cast<uint64_t>(k) * 1000 * MS_CYC);
    p100_run_to(worse + 4500 * MS_CYC);
    expect("#106 regain: this plane is master",
           (dut->pub_flags_o & FL_AMGM) == FL_AMGM &&
               dut->pub_gm_id_o == OUR_CID, 1);
    const std::vector<size_t> ours =
        master_announces_between(worse, worse + 4500 * MS_CYC);
    if (!ours.empty())
      printf("INFO #106 regain: first master Announce %llu cycles after the "
             "worse Announce\n",
             static_cast<unsigned long long>(txsof[ours.front()] - worse));
    expect("#106 regain: the first master Announce leaves at once",
           !ours.empty() && txsof[ours.front()] < worse + MS_CYC, 1);
    bool each_second = ours.size() == 5;
    for (size_t k = 1; k < ours.size(); k++) {
      const uint64_t gap = txsof[ours[k]] - txsof[ours[k - 1]];
      printf("INFO #106 regain: Announce %zu leaves %llu cycles after the one "
             "before\n", k, static_cast<unsigned long long>(gap));
      each_second &= gap + MS_CYC >= 1000 * MS_CYC &&
                     gap <= 1000 * MS_CYC + MS_CYC;
    }
    expect("#106 regain: four more master Announces, each 1 s after the one "
           "before", each_second, 1);
    // the race: re-elect, then a worse Announce with a better one 1 ms behind
    p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0), cyc + 8000);
    run_svc(6000);
    expect("#106 regain race: the grandmaster is elected again",
           (dut->pub_flags_o & 3) == FL_PRESENT &&
               dut->pub_gm_id_o == P100_GM, 1);
    p100_run_to(cyc + 600 * MS_CYC);
    const uint64_t flip = p100_send_eof_at(
        p100_announce(250, P100_GM, P100_SRC, 0), cyc + 8000);
    p100_send_eof_at(p100_announce(50, P100_GM, P100_SRC, 0), flip + MS_CYC);
    p100_run_to(flip + 2500 * MS_CYC);
    const std::vector<size_t> raced =
        master_announces_between(flip, flip + 2500 * MS_CYC);
    expect("#106 regain race: one master Announce leaves before the better "
           "one is taken", raced.size() == 1 &&
               txsof[raced.front()] < flip + MS_CYC, 1);
    expect("#106 regain race: the better grandmaster is elected after it",
           (dut->pub_flags_o & 3) == FL_PRESENT &&
               dut->pub_gm_id_o == P100_GM, 1);
    p100_sync_src = 0;
    run_svc(400000);
  }

  // ========================= #107: rates against this oscillator ===========
  //! phases 59 to 61, in file order
  void run_the_rate_phases() {
    follow_grandmasters_at_10_and_100_ppm();
    run_on_this_oscillator_after_a_takeover();
    report_the_frequency_change_of_the_time_base();
  }

  //! the #107 grandmaster, announcing from its own port
  static constexpr uint64_t P107_GM = 0x00A107FFFE000001ull;
  static constexpr uint64_t P107_SRC = 0x00A107FFFE000002ull;
  //! one ppm of this suite's 2 MHz clock in trim units, 2^24 * 1000 / 2e6
  static constexpr double UNITS_PER_PPM = 8388.608;
  //! The #107 master: its time is p107_base plus 500 ns per cycle, `rate`
  //! ppm fast against this plane's oscillator, plus a deterministic
  //! timestamp error of up to +-p107_noise ns on each origin
  uint64_t p107_base = 0;
  double p107_rate = 0.0;
  uint64_t p107_noise = 0;
  uint32_t p107_lcg = 12345u;
  uint16_t p107_seq = 0xB001;
  uint16_t p107_aseq = 0xB101;

  uint64_t p107_master_time() const {
    return p107_base + cyc * 500ull +
           static_cast<uint64_t>(llround(static_cast<double>(cyc) * 500.0 *
                                         p107_rate * 1e-6));
  }

  //! Start the #107 master `ppm` fast, 1.5 ms ahead of this plane's time,
  //! so its first pair steps
  void p107_start(double ppm) {
    p107_rate = ppm;
    p107_base = 0;
    p107_base = phc() + 1500000ull - p107_master_time() + p107_base;
  }

  //! One 125 ms interval of the #107 master: service, a fresh Announce every
  //! eighth pair, then a pair stamped by our own PHC. Returns the offset the
  //! plane measures (local minus master, less the modelled link delay)
  int64_t p107_pair(int k) {
    if (k % 8 == 0) {
      Frame a = ptp(0xB, p107_aseq++, 0, 0x0008, 30 + 4 + 16, P107_SRC);
      for (int i = 0; i < 10; i++) a.u8(0);
      a.u16(0xFFC4); a.u8(0);
      a.u8(50); a.u32(OUR_CQ); a.u8(248);
      a.u64(P107_GM);
      a.u16(1); a.u8(0xA0);
      a.u16(0x0008); a.u16(16); a.u64(P107_GM); a.u64(P107_SRC);
      send_frame(a.b, phc() + 100);
      run(4000);
    }
    run_svc(250000);
    const uint64_t local_rx = phc() + 150;
    int64_t err = 0;
    if (p107_noise != 0) {
      p107_lcg = p107_lcg * 1103515245u + 12345u;
      err = static_cast<int64_t>((p107_lcg >> 8) % (2 * p107_noise + 1)) -
            static_cast<int64_t>(p107_noise);
    }
    const uint64_t origin =
        p107_master_time() + static_cast<uint64_t>(err);
    const uint16_t seq = p107_seq++;
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, P107_SRC);
    f.ts(0);
    send_frame(f.b, local_rx);
    run(1000);
    send_frame(follow_up(seq, 0, origin, P107_SRC).b, local_rx + 500);
    run(4000);
    return static_cast<int64_t>(local_rx - origin -
                                static_cast<uint64_t>(pdm.d));
  }

  //! the mean trim of the addend pulses from index `from` on, in ppm
  double mean_trim_ppm_since(size_t from) const {
    double sum = 0.0;
    size_t n = 0;
    for (size_t i = from; i < adj_seen.size(); i++, n++)
      sum += static_cast<double>(static_cast<int32_t>(adj_seen[i]));
    return n ? sum / static_cast<double>(n) / UNITS_PER_PPM : 1e9;
  }

  //! Follow the #107 master for `pairs` pairs and grade the last 80 (10 s):
  //! the mean trim within 0.2 ppm of its rate, every offset within 1 us
  bool p107_follow(const char *tag, int pairs) {
    char n[128];
    size_t from = adj_seen.size();
    int64_t worst = 0;
    for (int k = 0; k < pairs; k++) {
      if (k == pairs - 80) {
        from = adj_seen.size();
        worst = 0;
      }
      const int64_t off = p107_pair(k);
      const int64_t mag = off < 0 ? -off : off;
      worst = mag > worst ? mag : worst;
    }
    const double mean = mean_trim_ppm_since(from);
    printf("INFO %s: master %+.3f ppm, mean trim over the last 10 s %+.4f ppm, "
           "worst offset %lld ns\n", tag, p107_rate, mean,
           static_cast<long long>(worst));
    snprintf(n, sizeof n, "%s: the grandmaster is elected", tag);
    expect(n, (dut->pub_flags_o & 3) == FL_PRESENT &&
                  dut->pub_gm_id_o == P107_GM, 1);
    snprintf(n, sizeof n, "%s: the trim settles within 0.2 ppm of it", tag);
    const bool settled = mean - p107_rate <= 0.2 && p107_rate - mean <= 0.2;
    expect(n, settled, 1);
    snprintf(n, sizeof n, "%s: its offset stays within 1 us", tag);
    expect(n, worst <= 1000, 1);
    return settled;
  }

  //! Stop the #107 master: no more Sync or Announce, so the Sync receipt
  //! timeout ages it and this plane takes the role. Returns whether it did
  bool p107_stop(const char *tag) {
    char n[128];
    snprintf(n, sizeof n, "%s: this plane is master after the timeout", tag);
    const bool m = wait_flags(FL_AMGM, FL_AMGM, 1200000ull);
    expect(n, m, 1);
    run_svc(20000);
    return m;
  }

  // ---- 59: #107, grandmasters 10 and 100 ppm from this oscillator --------
  // #107 asks for +-100 ppm. This plane's whole trim is clamped to the
  // envelope ppm_addend(RATE_PPM_C, clk), +-200.000048 ppm at this suite's
  // 2 MHz. 802.1AS-2020 B.1.1 bounds each LocalClock to +-100 ppm of TAI, so
  // a LocalClock 100 ppm slow following a grandmaster 100 ppm fast needs
  // +200.020002 ppm, just beyond that envelope; this phase does not grade
  // that corner (docs/INTEGRATION.md, Rate envelope). Against this plane's
  // oscillator, grandmasters at +10, -10, +100 and -100 ppm in turn, each
  // from mastership, each for 120 Sync pairs, grading the last 80 pairs: the
  // mean trim is within 0.2 ppm of the grandmaster's rate and the offset
  // within 1 us
  void follow_grandmasters_at_10_and_100_ppm() {
    const struct { const char *tag; double ppm; } cases[] = {
        {"#107 a grandmaster +10 ppm", 10.0},
        {"#107 a grandmaster -10 ppm", -10.0},
        {"#107 a grandmaster +100 ppm", 100.0},
        {"#107 a grandmaster -100 ppm", -100.0},
    };
    pd_mode = PD_NORMAL;
    auto_txts = true;
    expect("#107 follow: runs from a capable master",
           wait_flags(FL_ASCAP | FL_AMGM, FL_ASCAP | FL_AMGM, 8000000ull), 1);
    for (const auto &c : cases) {
      p107_start(c.ppm);
      p107_follow(c.tag, 120);
      p107_stop(c.tag);
    }
  }

  // ---- 60: #107, a mastership runs on this oscillator --------------------
  // A grandmaster without a ClockSource runs on its LocalClock (802.1AS-2020
  // 10.1.2.1, 10.2.4.14), so a plane that takes the role leaves the rate it
  // followed. The qual's board kept its +200 ppm rail instead: its slave was
  // still correcting a phase step when its grandmaster left, and the
  // integrator such a step winds is not the grandmaster's frequency. A test
  // machine that then follows the board, and derives a grandmaster 10 ppm
  // from its own clock, puts that grandmaster beyond the +-200 ppm trim.
  // Here this plane follows a grandmaster 60 ppm fast, which then jumps
  // 90 us ahead (a locked slew) and stops two pairs later: the rate of the
  // mastership is this oscillator's, within one trim unit, whatever the
  // integrator holds, and a grandmaster 10 ppm from this oscillator is then
  // followed within 0.2 ppm
  void run_on_this_oscillator_after_a_takeover() {
    const char *tag = "#107 takeover";
    char n[128];
    p107_start(60.0);
    p107_follow(tag, 120);
    p107_base += 90000;
    p107_pair(1);
    p107_pair(2);
    const size_t a0 = adj_seen.size();
    const size_t mark = txf.size();
    p107_stop(tag);
    const int64_t rate = static_cast<int32_t>(phc_adj);
    printf("INFO %s: the mastership's rate %+lld trim units (%zu rate "
           "writes at the takeover)\n", tag, static_cast<long long>(rate),
           adj_seen.size() - a0);
    snprintf(n, sizeof n, "%s: one rate write, this oscillator's within one "
             "trim unit", tag);
    expect(n, adj_seen.size() == a0 + 1 && rate <= 1 && rate >= -1, 1);
    // documented, not graded: the change reported is the integrator's,
    // which the jump wound (no anti-windup: #107, the servo unchanged)
    tx_seen = mark;
    size_t idx = 0;
    const std::vector<uint8_t> fu = wait_tx(0x8, 800000, &idx);
    if (fu.size() >= FU_FREQ_AT + 4 && idx >= mark)
      printf("INFO %s: scaledLastGmFreqChange %d (the integrator %+.4f ppm), "
             "the grandmaster's own change %lld\n", tag, tlv_of(fu).freq,
             -static_cast<double>(tlv_of(fu).freq) * 125.0 / 32768.0 /
                 UNITS_PER_PPM,
             static_cast<long long>(scaled_freq_of(
                 llround(-60.0 * UNITS_PER_PPM))));
    run_svc(2000000);
    p107_start(10.0);
    p107_follow("#107 takeover, then a grandmaster 10 ppm from this "
                "oscillator", 120);
    p107_stop("#107 takeover, then a grandmaster 10 ppm from this "
              "oscillator");
  }

  // ---- 61: #107, scaledLastGmFreqChange is the time base's change --------
  // 802.1AS-2011 10.2.2.3.12 and 10.2.3.6: as grandmaster, lastGmFreqChange
  // is the frequency of this plane's time base relative to the grandmaster
  // it replaced, and 11.4.4.3.9 carries it scaled by 2^41. With origins
  // that carry the board's timestamp error (+-8 ns, the 1 Gb/s symbol
  // period), this plane follows a grandmaster 10 ppm fast, then one 10 ppm
  // slow, then 10 ppm fast again,
  // each for 120 Sync pairs, grading the last 80 pairs, and replaces each.
  // Each time, the scaledLastGmFreqChange of three Follow_Ups of the new
  // mastership is within 50 % of 2^41 x (0 - the departed grandmaster's
  // rate), the grading the qual applies, or within 2,199 (1 ppb) of it
  void report_the_frequency_change_of_the_time_base() {
    const struct { const char *tag; double ppm; uint32_t seed; } cases[] = {
        {"#107 TLV after a grandmaster +10 ppm", 10.0, 7u},
        {"#107 TLV after a grandmaster -10 ppm", -10.0, 1234567u},
        {"#107 TLV after a grandmaster +10 ppm again", 10.0, 99991u},
    };
    for (const auto &c : cases) {
      char n[160];
      p107_noise = 8;
      p107_lcg = c.seed;
      p107_start(c.ppm);
      p107_follow(c.tag, 120);
      const size_t mark = txf.size();
      p107_stop(c.tag);
      const double want = -c.ppm * UNITS_PER_PPM * 32768.0 / 125.0;
      tx_seen = mark;
      int seen = 0;
      bool near = true;
      int32_t first = 0;
      for (int k = 0; k < 3; k++) {
        size_t idx = 0;
        const std::vector<uint8_t> fu = wait_tx(0x8, 800000, &idx);
        if (fu.size() < FU_FREQ_AT + 4 || idx < mark) continue;
        const TlvFields t = tlv_of(fu);
        if (seen++ == 0) first = t.freq;
        const double d = static_cast<double>(t.freq) - want;
        const double tol = 0.5 * (want < 0 ? -want : want);
        near &= (d <= tol && d >= -tol) || (d <= 2199.0 && d >= -2199.0);
      }
      printf("INFO %s: the grandmaster's change %+.0f, scaledLastGmFreqChange"
             " %d\n", c.tag, want, first);
      snprintf(n, sizeof n, "%s: three Follow_Ups of the new mastership",
               c.tag);
      expect(n, seen, 3);
      snprintf(n, sizeof n, "%s: scaledLastGmFreqChange is the change of the "
               "time base", c.tag);
      expect(n, near, 1);
      run_svc(2000000);
    }
    p107_noise = 0;
  }
  // ---- 62..64: #109 and #120, a negative computed link delay -------------
  //! #109 and #120, phases 62 to 64, in file order
  void run_the_negative_delay_phases() {
    use_a_small_negative_delay_exactly();
    clear_ascapable_below_the_lower_bound();
    judge_the_threshold_at_800_and_801();
  }

  //! the #109 grandmaster, announcing from its own port
  static constexpr uint64_t P109_GM = 0x00A109FFFE000001ull;
  static constexpr uint64_t P109_SRC = 0x00A109FFFE000002ull;
  //! Milan v1.2 4.2.6.1.1 neighborPropDelayThresh, the floor's magnitude
  static constexpr int64_t P109_THRESH = 800;
  //! #120: a computed delay below -P120_LOWER ns is a bad exchange
  static constexpr int64_t P120_LOWER = 150;
  uint16_t p109_seq = 0xC001;
  uint16_t p109_aseq = 0xC101;
  int p109_k = 0;

  //! the link delay the Sync path uses for a computed delay `d`: d itself,
  //! floored at -800 ns (the manager's ruling on #109)
  static int64_t p109_used(int64_t d) {
    return d < -P109_THRESH ? -P109_THRESH : d;
  }

  //! what one #109 Sync/Follow_Up pair did on the PHC face and the publish
  //! face: consumed is one addend pulse, stepped any step pulse
  struct P109Pair { bool consumed; bool stepped; int32_t off; };

  //! One #109 Sync/Follow_Up pair, received at our PHC's time less
  //! `rx_early` ns (an ingress latency constant over-stated by that much)
  //! and stamped so that the plane, subtracting the link delay `link`,
  //! measures `off`: origin = rx - link - off
  P109Pair p109_pair(int64_t link, int64_t off, int64_t rx_early = 0) {
    const size_t s0 = steps_seen.size();
    const size_t a0 = adj_seen.size();
    const uint64_t local_rx = phc() + 150 - static_cast<uint64_t>(rx_early);
    const uint64_t origin = local_rx - static_cast<uint64_t>(link) -
                            static_cast<uint64_t>(off);
    const uint16_t seq = p109_seq++;
    Frame f = ptp(0x0, seq, 0, 0x0208, 10, P109_SRC);
    f.ts(0);
    send_frame(f.b, local_rx);
    run(1000);
    send_frame(follow_up(seq, 0, origin, P109_SRC).b, local_rx + 500);
    run(4000);
    return {adj_seen.size() == a0 + 1, steps_seen.size() != s0,
            static_cast<int32_t>(dut->pub_offset_o)};
  }

  //! The #109 grandmaster's Announce, from its own port with the path
  //! {grandmaster, port}: it refreshes the 3 s Announce receipt watch
  void p109_announce() {
    Frame a = ptp(0xB, p109_aseq++, 0, 0x0008, 30 + 4 + 16, P109_SRC);
    for (int i = 0; i < 10; i++) a.u8(0);
    a.u16(0xFFC4); a.u8(0);
    a.u8(50); a.u32(OUR_CQ); a.u8(248);
    a.u64(P109_GM);
    a.u16(1); a.u8(0xA0);
    a.u16(0x0008); a.u16(16); a.u64(P109_GM); a.u64(P109_SRC);
    send_frame(a.b, phc() + 100);
    run(4000);
  }

  //! the offset of every #109 pair but a graded one, which measures 0, so
  //! a graded pair the plane does not use cannot leave its offset published
  static constexpr int64_t P109_BG_OFF = 11;

  //! One 125 ms interval of the #109 grandmaster: an Announce every eighth
  //! interval, service, then, unless `until` exchanges have completed by
  //! then, one pair built for the delay the plane should be using, at
  //! offset P109_BG_OFF
  void p109_interval(int until = 0x7FFFFFFF) {
    if (p109_k++ % 8 == 0) p109_announce();
    run_svc(250000);
    if (pdm.count < until) p109_pair(p109_used(pdm.d), P109_BG_OFF);
  }

  bool p109_elected() {
    return (dut->pub_flags_o & (FL_ASCAP | 3)) == (FL_ASCAP | FL_PRESENT) &&
           dut->pub_gm_id_o == P109_GM;
  }

  //! Bring the port to a capable slave of the #109 grandmaster after two
  //! ordinary exchanges (the second has an ordinary ratio window too), from
  //! wherever the previous trial left it, so that each trial is graded from
  //! the same state. True if so
  bool p109_ready() {
    pd_mode = PD_NORMAL;
    const int base = pdm.count;
    for (int k = 0; k < 120 && !(p109_elected() && pdm.count >= base + 2);
         k++)
      p109_interval();
    for (int k = 0; k < 8; k++) p109_interval();   // a settled servo
    return p109_elected() && pdm.count >= base + 2;
  }

  //! One #109 trial: from a capable slave, the peer's next response makes
  //! the plane compute `d` (PD_SET) or fold `t2w` (PD_WIRE); the
  //! intervals keep the grandmaster's Announce and Sync flowing until that
  //! exchange completes, and the peer answers normally afterwards. True if
  //! the exchange ran
  bool p109_exchange(const char *tag, PdMode mode, int64_t d,
                     WireTs t2w = {0, 0}) {
    char n[160];
    snprintf(n, sizeof n, "%s: runs from a capable slave", tag);
    expect(n, p109_ready(), 1);
    pd_target = d;
    pd_t2_wire = t2w;
    const int base = pdm.count;
    pd_mode = mode;
    for (int k = 0; k < 24 && pdm.count == base; k++)
      p109_interval(base + 1);
    pd_mode = PD_NORMAL;
    run(4000);
    snprintf(n, sizeof n, "%s: the exchange ran", tag);
    expect(n, pdm.count, base + 1);
    return pdm.count == base + 1;
  }

  //! The grades of a delay the plane must accept: asCapable kept, the
  //! published (engine) delay is the used one, the next Follow_Up is used
  //! with `want_link` and measures exactly `want_off` with no step pulse, and
  //! the grandmaster stays elected through its next Announce
  void p109_expect_kept(const char *tag, int64_t want_link, int64_t want_off,
                        int64_t rx_early = 0, int64_t built_link = INT64_MIN) {
    char n[160];
    snprintf(n, sizeof n, "%s: asCapable kept", tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    snprintf(n, sizeof n, "%s: the engine publishes the used delay", tag);
    expect(n, dut->pub_pdelay_ns_o, static_cast<uint32_t>(want_link));
    const P109Pair pr =
        p109_pair(built_link == INT64_MIN ? want_link : built_link, 0,
                  rx_early);
    snprintf(n, sizeof n, "%s: the next Follow_Up is used", tag);
    expect(n, pr.consumed, 1);
    snprintf(n, sizeof n, "%s: its offset uses the delay exactly", tag);
    expect(n, static_cast<uint32_t>(pr.off), static_cast<uint32_t>(want_off));
    snprintf(n, sizeof n, "%s: no PHC step", tag);
    expect(n, pr.stepped, 0);
    p109_announce();
    snprintf(n, sizeof n, "%s: the grandmaster stays elected", tag);
    expect(n, p109_elected(), 1);
  }

  // ---- 62: #109, a small negative delay is used exactly ------------------
  // Milan v1.2 4.2.6.2.7 requires -80..0 ns to keep asCapable, and #120
  // keeps every delay down to -150 ns. The delay enters the Sync path
  // signed (#109): the next Follow_Up's offset is
  // rx - (origin + correction + D), so -3, -80, -81, -149 and -150 ns each
  // keep asCapable and are subtracted exactly. Then a link of 100 ns whose
  // two latency constants are both over-stated by 200 ns: the plane
  // computes -100 ns, its Sync arrives stamped 200 ns early, and the true
  // offset, 0, is measured exactly; a delay clamped to 0 would leave a
  // 100 ns error
  void use_a_small_negative_delay_exactly() {
    pd_mode = PD_NORMAL;
    auto_txts = true;
    expect("#109 runs from a capable port",
           wait_flags(FL_ASCAP, FL_ASCAP, 8000000ull), 1);
    // each kept delay with the issue that grades it: #109's three, then
    // #120's two at its lower bound
    const struct { int64_t d; int issue; } ds[] = {
        {-3, 109}, {-80, 109}, {-81, 109},
        {-P120_LOWER + 1, 120}, {-P120_LOWER, 120}};
    for (const auto &[d, issue] : ds) {
      char tag[64];
      snprintf(tag, sizeof tag, "#%d D %lld", issue,
               static_cast<long long>(d));
      const size_t mark = commit_snaps.size();
      if (!p109_exchange(tag, PD_SET, d)) continue;
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes it", tag);
      expect(n, static_cast<uint64_t>(pdm.d), static_cast<uint64_t>(d));
      p109_expect_kept(tag, d, 0);
      p120_expect_committed(tag, mark, d, true);
    }
    // the over-stated constants: true link L = 100 ns, each of the egress
    // and ingress constants 200 ns too large, so t4 - t1 is 400 ns short
    // and the computed delay is L - 200; the true offset is 0
    const char *tag = "#109 latency constants over-stated by 200 ns";
    const int64_t L = 100;
    const int64_t E = 200;
    if (p109_exchange(tag, PD_SET, L - E)) {
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes L - 200", tag);
      expect(n, static_cast<uint64_t>(pdm.d), static_cast<uint64_t>(L - E));
      // the Sync's true arrival is phc() + 150; it is stamped E early, and
      // the master's origin is true arrival - L (offset 0): built as the
      // stamped arrival less (L - E), the computed delay
      p109_expect_kept(tag, L - E, 0, E, L - E);
    }
  }

  // ---- 63: #120, a delay below -150 ns clears asCapable -----------------
  // #120: a computed delay below -150 ns is a bad exchange; this supersedes
  // #109's rule that every negative delay is good. The engine has no
  // filter, so -151, -263, -300, -800, -801 and -5 ms each clear asCapable
  // at that exchange, and so does the most negative delay the wire can give
  // beside an ordinary t3: t2's seconds field 0x80000000 (the fold takes its
  // low 32 bits signed). A t3 that far off is a step of the neighbor's clock,
  // whose exchange is lost (#126, phase 65). The stored and published value
  // is still floored at -neighborPropDelayThresh (#109), and the next
  // Follow_Up is not used.
  // Recovery is the ladder's: one good exchange is not enough, the second
  // restores asCapable (ASCAP_UP_C = 2)
  void clear_ascapable_below_the_lower_bound() {
    const int64_t ds[] = {-P120_LOWER - 1, -263, -300, -800, -801, -5000000};
    for (const int64_t d : ds) {
      char tag[64];
      snprintf(tag, sizeof tag, "#120 D %lld", static_cast<long long>(d));
      const size_t mark = commit_snaps.size();
      if (!p109_exchange(tag, PD_SET, d)) continue;
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes it", tag);
      expect(n, static_cast<uint64_t>(pdm.d), static_cast<uint64_t>(d));
      p120_expect_cleared(tag, p109_used(d), mark);
    }
    const char *tag = "#120 the most negative delay of the wire";
    const WireTs t2w{0x80000000ull, 0u};
    const size_t mark = commit_snaps.size();
    if (p109_exchange(tag, PD_WIRE, 0, t2w)) {
      printf("INFO %s: computed %lld ns\n", tag,
             static_cast<long long>(pdm.d));
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes below -2^59 ns", tag);
      expect(n, pdm.d < -(1ll << 59), 1);
      p120_expect_cleared(tag, -P109_THRESH, mark);
    }
  }

  //! #120: the first commit since `mark` that publishes `used`, as a
  //! consumer sampling only commits sees the exchange: its asCapable is
  //! `capable`, and it still names the peer's grandmaster and parent, so a
  //! later commit (the peer's removal after a fall) cannot stand in for it
  void p120_expect_committed(const char *tag, size_t mark, int64_t used,
                             bool capable) {
    char n[160];
    const PubSnap *c =
        first_commit_with_delay(mark, static_cast<uint32_t>(used));
    snprintf(n, sizeof n, "%s: the commit publishing it %s asCapable", tag,
             capable ? "keeps" : "clears");
    expect(n, c != nullptr && ((c->flags & FL_ASCAP) != 0) == capable, 1);
    snprintf(n, sizeof n, "%s: that commit names the peer grandmaster",
             tag);
    expect(n, c != nullptr && c->gm == P109_GM && c->parent == P109_SRC, 1);
  }

  //! One exchange the peer answers normally, from wherever the port is,
  //! with the #109 grandmaster's intervals flowing. True if it ran
  bool p120_good_exchange() {
    pd_mode = PD_NORMAL;
    const int base = pdm.count;
    for (int k = 0; k < 24 && pdm.count == base; k++)
      p109_interval(base + 1);
    run(4000);
    return pdm.count == base + 1;
  }

  //! The grades of a delay below the lower bound: asCapable falls at that
  //! exchange, and the first commit since `mark` that publishes the used
  //! delay `used` carries it clear, as a consumer sampling only commits
  //! sees it; the engine publishes `used`, the next Follow_Up is not used
  //! and steps nothing; then one good exchange leaves asCapable clear and
  //! the second restores it
  void p120_expect_cleared(const char *tag, int64_t used, size_t mark) {
    char n[160];
    snprintf(n, sizeof n, "%s: asCapable falls", tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, 0);
    p120_expect_committed(tag, mark, used, false);
    snprintf(n, sizeof n, "%s: the engine publishes the used delay", tag);
    expect(n, dut->pub_pdelay_ns_o, static_cast<uint32_t>(used));
    const P109Pair pr = p109_pair(used, 0);
    snprintf(n, sizeof n, "%s: the next Follow_Up is not used", tag);
    expect(n, pr.consumed || pr.stepped, 0);
    snprintf(n, sizeof n, "%s: a first good exchange runs", tag);
    expect(n, p120_good_exchange(), 1);
    snprintf(n, sizeof n, "%s: one good exchange does not restore asCapable",
             tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, 0);
    snprintf(n, sizeof n, "%s: a second good exchange runs", tag);
    expect(n, p120_good_exchange(), 1);
    snprintf(n, sizeof n, "%s: two good exchanges restore asCapable", tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
  }

  // ---- 64: #109, the +800 ns threshold is unchanged ----------------------
  // 800 ns keeps asCapable and is used; 801 ns exceeds
  // neighborPropDelayThresh (Milan v1.2 4.2.6.1.1), so the exchange is bad:
  // asCapable falls, and the next Follow_Up is not used and steps nothing.
  // So is the most positive delay the wire can give beside an ordinary t3,
  // the mirror of phase 63's (t2 the largest fold): the verdict reads the
  // sign of the whole 64-bit D - 801, and a narrower one would judge such a
  // delay good
  void judge_the_threshold_at_800_and_801() {
    {
      const char *tag = "#109 D 800";
      if (p109_exchange(tag, PD_SET, P109_THRESH)) {
        char n[160];
        snprintf(n, sizeof n, "%s: the plane computes it", tag);
        expect(n, static_cast<uint64_t>(pdm.d), 800);
        p109_expect_kept(tag, P109_THRESH, 0);
      }
    }
    const char *tag = "#109 D 801";
    if (p109_exchange(tag, PD_SET, P109_THRESH + 1)) {
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes it", tag);
      expect(n, static_cast<uint64_t>(pdm.d), 801);
      snprintf(n, sizeof n, "%s: asCapable falls", tag);
      expect(n, dut->pub_flags_o & FL_ASCAP, 0);
      const P109Pair pr = p109_pair(P109_THRESH + 1, 0);
      snprintf(n, sizeof n, "%s: the next Follow_Up is not used", tag);
      expect(n, pr.consumed || pr.stepped, 0);
    }
    expect("#109 capable again after 801", p109_ready(), 1);
    judge_the_most_positive_delay_of_the_wire();
  }

  //! #109: the most positive delay the wire can give beside an ordinary t3
  //! is a bad exchange
  void judge_the_most_positive_delay_of_the_wire() {
    const char *tag = "#109 the most positive delay of the wire";
    const WireTs t2w{0x7FFFFFFFull, 0xFFFFFFFFu};
    if (p109_exchange(tag, PD_WIRE, 0, t2w)) {
      printf("INFO %s: computed %lld ns\n", tag,
             static_cast<long long>(pdm.d));
      char n[160];
      snprintf(n, sizeof n, "%s: the plane computes above 2^59 ns", tag);
      expect(n, pdm.d > (1ll << 59), 1);
      snprintf(n, sizeof n, "%s: asCapable falls", tag);
      expect(n, dut->pub_flags_o & FL_ASCAP, 0);
      const P109Pair pr = p109_pair(P109_THRESH, 0);
      snprintf(n, sizeof n, "%s: the next Follow_Up is not used", tag);
      expect(n, pr.consumed || pr.stepped, 0);
    }
    expect("#109 capable again after the most positive delay", p109_ready(),
           1);
  }


  //! #126: run until `n` more pairs have been answered, refused ones included
  bool p126_answers(int n) {
    const int until = pdm.answers + n;
    for (int k = 0; k < 24 * n && pdm.answers < until; k++) p109_interval();
    run(4000);
    return pdm.answers == until;
  }

  //! #126: every commit since `mark` keeps asCapable and publishes 600 ns,
  //! to the nanosecond the integer ratio can round away
  void p126_expect_held(const char *tag, size_t mark) {
    char n[160];
    bool capable = commit_snaps.size() > mark;
    int64_t worst = 600;
    for (size_t k = mark; k < commit_snaps.size(); k++) {
      const PubSnap &c = commit_snaps[k];
      capable = capable && (c.flags & FL_ASCAP) != 0;
      const int64_t d = static_cast<int32_t>(c.pdelay);
      if (std::abs(d - 600) > std::abs(worst - 600)) worst = d;
    }
    snprintf(n, sizeof n, "%s: asCapable stands in every commit", tag);
    expect(n, capable, 1);
    snprintf(n, sizeof n, "%s: every published delay is the true one", tag);
    expect(n, static_cast<uint64_t>(std::abs(worst - 600) <= 1 ? 600 : worst),
           600);
  }

  // ---- 65: #126, a step of the neighbor's clock is no rate ----------------
  // The neighbor steps by 1 ms to 70,000 s, both ways, between two exchanges
  // or between its t2 and t3, and answers after 21.2 us or 10 ms. The one
  // exchange whose ratio window holds the step is lost: the port stays
  // capable, and every delay it publishes is the true 600 ns. Seven answers
  // follow a step of 1 s. The next window starts after the step: with an older
  // start the ratios after it hold the step too, so more exchanges are lost
  void hold_ascapable_across_a_neighbor_step() {
    constexpr int64_t MS = 1000000;
    const int64_t steps[] = {MS,        -MS,        10 * MS, -10 * MS,
                             1000 * MS, -1000 * MS, 70000000 * MS,
                             -70000000 * MS};
    for (const uint64_t turn : {uint64_t{21200}, uint64_t{10000000}}) {
      expect("#126 capable before the steps", p109_ready(), 1);
      pd_turn = turn;
      expect("#126 the slower answers run", p126_answers(2), 1);
      for (const int64_t step : steps) {
        for (const bool within : {false, true}) {
          char tag[96];
          snprintf(tag, sizeof tag, "#126 step %lld us %s, answer in %llu us",
                   static_cast<long long>(step / 1000),
                   within ? "inside an exchange" : "between exchanges",
                   static_cast<unsigned long long>(turn / 1000));
          const size_t mark = commit_snaps.size();
          const int refusals = pdm.refusals;
          (within ? peer_step_inside : peer_step) += step;
          char n[160];
          snprintf(n, sizeof n, "%s: the exchanges run", tag);
          expect(n, p126_answers(step == 1000 * MS ? 7 : 2), 1);
          snprintf(n, sizeof n, "%s: one ratio is refused", tag);
          expect(n, pdm.refusals - refusals, 1);
          p126_expect_held(tag, mark);
        }
      }
    }
    pd_turn = 21200;
  }

  // ---- 66: #126, every rate two sound clocks can have is a ratio ----------
  // 100 ppm for each clock and 200 ppm for this clock's own trim make
  // 400 ppm. The neighbor's ordinary rate is +122 ppm, so +278 and -522 ppm
  // beside it are the two ends: no ratio is refused, and the delay stays
  // right with answers after 10 ms, where 400 ppm are 2 us
  void take_every_rate_of_two_sound_clocks() {
    pd_turn = 10000000;
    for (const int64_t ppm : {278, -522}) {
      char tag[64];
      snprintf(tag, sizeof tag, "#126 a neighbor at %lld ppm",
               static_cast<long long>(ppm + 122));
      expect("#126 capable before the rate", p109_ready(), 1);
      set_peer_rate(ppm);
      p126_answers(1);             // the window that holds the change
      expect("#126 settled at the rate", p109_ready(), 1);
      const size_t mark = commit_snaps.size();
      const int refusals = pdm.refusals;
      char n[160];
      snprintf(n, sizeof n, "%s: the exchanges run", tag);
      expect(n, p126_answers(6), 1);
      snprintf(n, sizeof n, "%s: no ratio is refused", tag);
      expect(n, pdm.refusals - refusals, 0);
      p126_expect_held(tag, mark);
      set_peer_rate(0);
    }
    pd_turn = 21200;
  }

  // ---- 67: #126, a clock that stays wrong is not hidden -------------------
  // At +-600 ppm every ratio is refused, so every exchange is a lost
  // response (802.1AS-2011 Figure 11-8): four keep asCapable, the fifth
  // clears it, and it stays clear. Back at its ordinary rate the neighbor
  // earns it again
  void clear_ascapable_on_a_rate_no_sound_clock_has() {
    for (const int64_t ppm : {478, -722}) {
      char tag[64];
      snprintf(tag, sizeof tag, "#126 a neighbor at %lld ppm",
               static_cast<long long>(ppm + 122));
      char n[160];
      expect("#126 capable before the wrong rate", p109_ready(), 1);
      set_peer_rate(ppm);
      const uint64_t mark = pd_reqs_sent;
      for (uint64_t k = 1; k <= 9; k++) {
        expect("#126 a request goes out", wait_requests(mark + k, 4000000ull),
               1);
        run(2000);
        if (k == 5) {
          snprintf(n, sizeof n, "%s: four exchanges keep asCapable", tag);
          expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
        } else if (k == 6 || k == 9) {
          snprintf(n, sizeof n, "%s: asCapable is clear %s", tag,
                   k == 6 ? "at the fifth" : "and stays clear");
          expect(n, dut->pub_flags_o & FL_ASCAP, 0);
        }
      }
      set_peer_rate(0);
      snprintf(n, sizeof n, "%s: asCapable returns with the rate", tag);
      expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 12000000ull), 1);
    }
  }

  // ---- 68: #126, first contact with a neighbor that steps ------------------
  // From power-up, so no ratio exists yet. A step between the first two
  // exchanges loses the second one. A step inside the first exchange makes
  // its delay wrong, and with no ratio nothing but the delay limits can
  // judge it: a bad exchange. Either way asCapable takes one exchange longer
  // and rises with the true delay
  void meet_a_neighbor_that_steps(bool inside) {
    const char *tag = inside ? "#126 first contact, step inside"
                             : "#126 first contact, step between";
    char n[160];
    bring_the_engine_out_of_reset();
    txts_idx(our_req_idx, T1);
    auto_txts = true;
    pd_seen = txf.size();
    pd_mode = PD_NORMAL;
    if (inside) peer_step_inside = 1000000000;
    snprintf(n, sizeof n, "%s: the first exchange runs", tag);
    expect(n, wait_exchanges(1, 6000000ull), 1);
    run(4000);
    if (!inside) peer_step += 1000000000;
    while (pdm.answers < 2 && wait_requests(pd_reqs_sent + 1, 4000000ull))
      run_svc(4000);
    snprintf(n, sizeof n, "%s: not capable after two answers", tag);
    expect(n, pdm.answers == 2 && (dut->pub_flags_o & FL_ASCAP) == 0, 1);
    snprintf(n, sizeof n, "%s: asCapable rises", tag);
    expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 6000000ull), 1);
    snprintf(n, sizeof n, "%s: at the third answer", tag);
    expect(n, pdm.answers, 3);
    snprintf(n, sizeof n, "%s: with the true delay", tag);
    expect(n, std::abs(static_cast<int32_t>(dut->pub_pdelay_ns_o) - 600) <= 1,
           1);
  }

  //! #126, first contact again: t2 is the wire's far fold and t3 lies 2^60 ns
  //! ahead. No ratio exists yet, so the delay limits alone judge it: a bad
  //! exchange, and the next ratio is refused
  void meet_a_neighbor_with_far_stamps() {
    const char *tag = "#126 first contact, far t2 and far t3";
    char n[160];
    bring_the_engine_out_of_reset();
    txts_idx(our_req_idx, T1);
    auto_txts = true;
    pd_seen = txf.size();
    pd_mode = PD_WIRE;
    pd_t2_wire = WireTs{0x80000000ull, 0u};
    peer_step_inside = int64_t{1} << 60;
    snprintf(n, sizeof n, "%s: the first exchange runs", tag);
    expect(n, wait_exchanges(1, 6000000ull), 1);
    pd_mode = PD_NORMAL;
    run(4000);
    snprintf(n, sizeof n, "%s: the delay is out of its limits", tag);
    expect(n, std::abs(pdm.d) > (int64_t{1} << 57), 1);
    snprintf(n, sizeof n, "%s: not capable", tag);
    expect(n, dut->pub_flags_o & FL_ASCAP, 0);
    snprintf(n, sizeof n, "%s: asCapable rises", tag);
    expect(n, wait_flags(FL_ASCAP, FL_ASCAP, 12000000ull), 1);
    snprintf(n, sizeof n, "%s: with the true delay", tag);
    expect(n, std::abs(static_cast<int32_t>(dut->pub_pdelay_ns_o) - 600) <= 1,
           1);
  }

  // ---- 69: #126, a refused exchange keeps the last good delay and ratio ----
  // The kept delay is the one the Sync path subtracts: a pair built for it
  // measures offset 0
  void use_the_kept_delay() {
    expect("#126 capable before the kept delay", p109_ready(), 1);
    const int64_t kept = pdm.d;
    const int refusals = pdm.refusals;
    const int until = pdm.answers + 1;
    peer_step += 1000000000;
    for (int k = 0; k < 24 && pdm.answers < until; k++) p109_interval();
    run_svc(250000);
    expect("#126 the kept delay: the ratio is refused",
           pdm.refusals - refusals, 1);
    const P109Pair pr = p109_pair(kept, 0);
    expect("#126 the kept delay: the Sync pair is used",
           pr.consumed && !pr.stepped, 1);
    expect("#126 the kept delay: the offset uses it",
           static_cast<uint32_t>(pr.off), 0);
  }

  // The kept ratio is used when the next answer can form none: the refused
  // exchange and four lost responses leave a window over 2^32 ns, and with an
  // answer after 10 ms a ratio of 1 in its place would be 610 ns off (the
  // ordinary rate, +122 ppm)
  void use_the_kept_ratio() {
    expect("#126 capable before the kept ratio", p109_ready(), 1);
    pd_turn = 10000000;
    expect("#126 the kept ratio: the slower answers run", p126_answers(2), 1);
    peer_step += 1000000000;
    expect("#126 the kept ratio: the stepped answer runs", p126_answers(1), 1);
    expect("#126 the kept ratio: its ratio is refused", pdm.refused, 1);
    const uint64_t sent = pd_reqs_sent;
    pd_mode = PD_OFF;
    for (int k = 0; k < 80 && pd_reqs_sent < sent + 4; k++) p109_interval();
    pd_mode = PD_NORMAL;
    expect("#126 the kept ratio: an answer after four lost ones",
           p126_answers(1), 1);
    expect("#126 the kept ratio: it can form no ratio", pdm.stale_skip, 1);
    expect("#126 the kept ratio: its delay is the true one",
           std::abs(static_cast<int32_t>(dut->pub_pdelay_ns_o) - 600) <= 1, 1);
    pd_turn = 21200;
    expect("#126 capable again after the kept ratio", p109_ready(), 1);
  }

  // ---- 70: milan-fpga #1337, a step between t2 and t3 of our answer -------
  uint16_t p1337_seq = 0x7000;

  std::vector<uint8_t> p1337_request(uint16_t seq) {
    Frame f = ptp(0x2, seq, 0, 0x0000, 20);
    f.u64(0); f.u16(0); f.ts(0);
    f.b.resize(68);
    return f.b;
  }

  //! how many frames of `type` with this sequence went out since `from`
  unsigned p1337_sent(size_t from, int type, uint16_t seq) {
    unsigned n = 0;
    for (size_t i = from; i < txf.size(); i++)
      n += type_of(txf[i]) == type && seq_of(txf[i]) == seq;
    return n;
  }

  //! wait for our Pdelay_Resp to `seq` and return its index, or fail
  size_t p1337_response(size_t from, uint16_t seq) {
    for (int k = 0; k < 40000; k++) {
      for (size_t i = from; i < txf.size(); i++)
        if (type_of(txf[i]) == 0x3 && seq_of(txf[i]) == seq) return i;
      tick();
    }
    expect("#1337 the request is answered", 0, 1);
    return txf.size();
  }

  //! the turnaround on the wire of an answer that is complete
  int64_t p1337_turn(size_t from, uint16_t seq) {
    uint64_t t[2] = {0, 0};
    for (size_t i = from; i < txf.size(); i++)
      for (int k = 0; k < 2; k++)
        if (type_of(txf[i]) == (k ? 0xA : 0x3) && seq_of(txf[i]) == seq)
          t[k] = fld48(txf[i], 48) * 1000000000ull + fld32(txf[i], 54);
    return static_cast<int64_t>(t[1] - t[0]);
  }

  //! one request, answered, with the PHC stepped `at` clocks after its first
  //! octet, or before it. The result is offered 40 clocks after the frame
  void p1337_exchange(int at) {
    char n[120];
    const uint16_t seq = ++p1337_seq;
    const std::vector<uint8_t> req = p1337_request(seq);
    const size_t from = txf.size();
    withhold(0x3, seq);
    if (at < 0) { foreign_step = true; tick(); run(4); }
    const uint64_t begin = cyc;
    const uint64_t t2 = phc();
    dut->rx_ts_i = t2;
    dut->rx_ts_stale_i = 0;
    uint64_t launched = 0;
    uint64_t taken = 0;
    uint64_t stepped = 0;
    size_t resp = 0;
    for (unsigned c = 0; c < 6000; c++) {
      if (at >= 0 && c == static_cast<unsigned>(at)) {
        foreign_step = true;
        stepped = cyc;
      }
      dut->rx_valid_i = c < req.size();
      dut->rx_sof_i = c == 0;
      dut->rx_eof_i = c + 1 == req.size();
      dut->rx_data_i = c < req.size() ? req[c] : 0;
      const uint64_t beats = ts_beats;
      tick();
      if (launched && !taken && ts_beats != beats) taken = cyc - 1;
      if (!launched)
        for (size_t i = from; i < txf.size(); i++)
          if (type_of(txf[i]) == 0x3 && seq_of(txf[i]) == seq) {
            launched = cyc;
            resp = i;
          }
      if (launched && cyc == launched + 40) {
        release_withheld(0x3, seq);
        offer_result(phc(), seq, 0x3);
      }
    }
    dut->rx_valid_i = 0; dut->rx_sof_i = 0; dut->rx_eof_i = 0;
    snprintf(n, sizeof n, "#1337 step at %d: answered and stamped", at);
    expect(n, launched && taken && resp < txf.size(), 1);
    const bool crossed = at >= 0 && stepped >= begin && stepped < taken;
    p1337_crossed += crossed;
    p1337_taken = static_cast<int>(taken - begin);
    snprintf(n, sizeof n, "#1337 step at %d: Follow_Ups sent", at);
    expect(n, p1337_sent(from, 0xA, seq), crossed ? 0 : 1);
    if (!crossed) {
      snprintf(n, sizeof n, "#1337 step at %d: the turnaround is true", at);
      const int64_t real = static_cast<int64_t>((launched + 40 - begin) * 500);
      expect(n, std::llabs(p1337_turn(from, seq) - real) <= 1000, 1);
    }
  }
  unsigned p1337_crossed = 0;
  int p1337_taken = 0;         // the clock in which the result was taken

  void withhold_the_answer_a_step_falls_into() {
    expect("#1337 capable before the steps", p109_ready(), 1);
    auto_txts = true;
    //! every clock of the request, every seventh of the rest, and well past
    //! the result
    int last = 0;
    for (int at = 0; at < 1200; at += (at < 80 ? 1 : 7)) {
      const unsigned before = p1337_crossed;
      p1337_exchange(at);
      if (p1337_crossed != before) last = at;
      //! the claim is free again: a request with no step beside it is whole
      if (at % 50 == 0) p1337_exchange(-1);
    }
    expect("#1337 the sweep starts inside the exchange", p1337_crossed > 80, 1);
    expect("#1337 the sweep ends after the result", last < 1100, 1);
    p1337_exchange(-1);
    //! the clock in which the engine takes the result, and its neighbours:
    //! the time it takes there is from before the step
    const int edge = p1337_taken;
    for (int at = edge - 3; at <= edge + 3; at++) p1337_exchange(at);
    expect("#1337 the result is always taken in one clock", p1337_taken, edge);
  }

  // ---- 71: milan-fpga #1337, the requests that wait, and many steps -------
  void withhold_the_answers_of_waiting_requests() {
    expect("#1337 capable before the waiting requests", p109_ready(), 1);
    //! the parent held the frame while the PHC stepped, or it did not
    for (const bool stale : {false, true}) {
      const uint16_t seq = ++p1337_seq;
      const size_t from = txf.size();
      withhold(0x3, seq);
      send_frame(p1337_request(seq), phc(), stale);
      const size_t resp = p1337_response(from, seq);
      deliver_result(resp, phc());
      run(4000);
      expect(stale ? "#1337 a step in the parent: Follow_Ups"
                   : "#1337 no step in the parent: Follow_Ups",
             p1337_sent(from, 0xA, seq), stale ? 0 : 1);
    }
    //! two requests with no clock between them, the first from before the
    //! step: the second one's first octet comes before the first is queued
    const uint16_t old_time = ++p1337_seq;
    const uint16_t new_time = ++p1337_seq;
    const size_t pair = txf.size();
    withhold(0x3, old_time);
    withhold(0x3, new_time);
    send_frame(p1337_request(old_time), phc(), true);
    send_frame(p1337_request(new_time), phc());
    for (const uint16_t seq : {old_time, new_time}) {
      const size_t resp = p1337_response(pair, seq);
      deliver_result(resp, phc());
      run(4000);
      expect(seq == old_time ? "#1337 back to back, before the step: Follow_Ups"
                             : "#1337 back to back, after the step: Follow_Ups",
             p1337_sent(pair, 0xA, seq), seq == old_time ? 0 : 1);
    }
    //! any number of steps in one exchange: a count of them would wrap
    for (const int steps : {1, 2, 3, 4, 8, 16, 64, 256}) {
      char n[120];
      const uint16_t seq = ++p1337_seq;
      const size_t from = txf.size();
      withhold(0x3, seq);
      send_frame(p1337_request(seq), phc());
      for (int k = 0; k < steps; k++) { foreign_step = true; tick(); }
      const size_t resp = p1337_response(from, seq);
      deliver_result(resp, phc());
      run(4000);
      snprintf(n, sizeof n, "#1337 %d steps in one exchange: Follow_Ups",
               steps);
      expect(n, p1337_sent(from, 0xA, seq), 0);
    }
    //! three requests before the step, one after it. Each waits for the
    //! result of the one before it
    const uint16_t first = p1337_seq + 1;
    const size_t from = txf.size();
    for (int k = 0; k < 4; k++) {
      const uint16_t seq = ++p1337_seq;
      withhold(0x3, seq);
      if (k == 3) { foreign_step = true; tick(); }
      send_frame(p1337_request(seq), phc());
      run(100);
    }
    for (int k = 0; k < 4; k++) {
      char n[120];
      const uint16_t seq = static_cast<uint16_t>(first + k);
      const size_t resp = p1337_response(from, seq);
      deliver_result(resp, phc());
      run(4000);
      snprintf(n, sizeof n, "#1337 waiting request %d: Follow_Ups", k);
      expect(n, p1337_sent(from, 0xA, seq), k == 3 ? 1 : 0);
    }
    expect("#1337 asCapable stands", dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
  }

  // ---- 72: milan-fpga #1343, software sets our clock in our own exchange --
  //! clocks from the request's first octet to its answer's, 10 ms: there a
  //! ratio that is wrong by 400 ppm moves the delay by 2 us
  static constexpr int P1343_RESP = 20000;
  static constexpr int P1343_FU = P1343_RESP + 200;
  static constexpr int P1343_FU_LAST = P1343_FU + 67;
  static constexpr int P1343_END = P1343_FU + 1200;
  //! the clock in which the engine saves the exchange's pair of times, from
  //! which the next rate window starts: a settime in it must still count
  static constexpr int P1343_SAVE = P1343_FU_LAST + 159;
  static constexpr int P1343_NEVER = -1;
  int64_t p1343_set = 0;               // the sum of the settimes, ns
  int64_t p1343_kept = 0;              // the delay of the last measurement
  int64_t p1343_ppm = 100;             // the neighbor's rate beside ours
  int64_t p1343_ahead = 5000000;       // the neighbor's clock less ours, ns

  int64_t p1343_peer(int64_t t) {
    return t + t * p1343_ppm / 1000000 + p1343_ahead;
  }

  std::vector<uint8_t> p1343_answer(int type, uint16_t seq, uint64_t t) {
    Frame f = ptp(type, seq, 0, type == 0x3 ? 0x0200 : 0x0000, 20);
    f.ts(t); f.u64(OUR_CID); f.u16(1);
    f.b.resize(68);
    return f.b;
  }

  //! Drive octet `k` of a received frame; its arrival time at the first one
  void p1343_octet(const std::vector<uint8_t> &f, int k) {
    const bool on = k >= 0 && k < static_cast<int>(f.size());
    dut->rx_valid_i = on;
    dut->rx_sof_i = k == 0;
    dut->rx_eof_i = on && k + 1 == static_cast<int>(f.size());
    dut->rx_data_i = on ? f[static_cast<size_t>(k)] : 0;
    if (k != 0) return;
    dut->rx_ts_i = phc();
    dut->rx_ts_stale_i = 0;
  }

  //! The next exchange of our own, with a neighbor whose clock runs as ours
  //! would without the settimes, over a link of `d` ns. The PHC is set by
  //! `step` ns, `at` clocks after the request's first octet. With `late`
  //! the request's own time comes that many clocks after the first octet
  //! instead of at once. True if the exchange ran
  bool p1343_exchange(int64_t d, int at, int64_t step, int late = 0) {
    for (int k = 0; k < 4000000 && !(cur.size() == 15 && in_tx &&
                                     type_of(cur) == 0x2); k++)
      tick();
    const size_t req = txf.size();
    const uint64_t first = cur_sof;
    std::vector<uint8_t> resp;
    std::vector<uint8_t> fu;
    int64_t t1 = 0;
    uint64_t held = 0;
    for (int c = static_cast<int>(cyc - first); c < P1343_END;
         c = static_cast<int>(cyc - first)) {
      const int64_t set = p1343_set;
      if (c == P1343_RESP && t1 != 0) {
        const int64_t t4 = static_cast<int64_t>(phc()) - set;
        const uint16_t seq = seq_of(txf[req]);
        resp = p1343_answer(0x3, seq,
                            static_cast<uint64_t>(p1343_peer(t1 + d)));
        fu = p1343_answer(0xA, seq, static_cast<uint64_t>(p1343_peer(t4 - d)));
      }
      if (late && in_tx && cur.size() == 46) withhold(0x2, seq_of(cur));
      if (late && txf.size() > req && held == 0) {
        held = phc();
        t1 = static_cast<int64_t>(held) - set;
      }
      if (late && c == late) {
        release_withheld();
        offer_result(held, seq_of(txf[req]), 0x2);
      }
      p1343_octet(c < P1343_FU ? resp : fu,
                  c - (c < P1343_FU ? P1343_RESP : P1343_FU));
      if (c == at) {
        foreign_step_ns = step;
        foreign_step = true;
        p1343_set += step;
      }
      tick();
      if (t1 == 0 && txf.size() > req && txns[req] != 0)
        t1 = static_cast<int64_t>(txns[req]) - set;
    }
    return !fu.empty();
  }

  int64_t p1343_delay() {
    return static_cast<int32_t>(dut->pub_pdelay_ns_o);
  }

  //! An exchange no settime falls into measures its own link
  void p1343_measures(const char *after, int64_t d) {
    char n[160];
    snprintf(n, sizeof n, "#1343 after %s: the exchange runs", after);
    expect(n, p1343_exchange(d, P1343_NEVER, 0), 1);
    snprintf(n, sizeof n, "#1343 after %s: the delay is measured", after);
    expect(n, std::llabs(p1343_delay() - d) <= 1, 1);
    snprintf(n, sizeof n, "#1343 after %s: asCapable", after);
    expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    p1343_kept = p1343_delay();
  }

  void keep_the_delay_across_our_own_settime() {
    char n[160];
    bring_the_engine_out_of_reset();
    txts_idx(our_req_idx, T1);
    auto_txts = true;
    pd_mode = PD_OFF;
    expect("#1343 a first exchange runs",
           p1343_exchange(600, P1343_NEVER, 0), 1);
    p1343_measures("two good exchanges", 600);
    //! one settime in each of nine exchanges in a row: were they lost
    //! responses, the fifth would clear asCapable
    const struct { int at; int64_t ns; } in[] = {
        {16, 500}, {60, -500}, {90, 2000}, {5000, -500},
        {P1343_RESP - 1, 500}, {P1343_RESP + 1, 100000}, {P1343_FU - 1, 500},
        {P1343_FU + 1, 400000}, {P1343_FU_LAST, -500}};
    for (const auto &i : in) {
      snprintf(n, sizeof n, "#1343 settime at %d: the exchange runs", i.at);
      expect(n, p1343_exchange(640, i.at, i.ns), 1);
      snprintf(n, sizeof n, "#1343 settime at %d: the delay stays", i.at);
      expect(n, static_cast<uint32_t>(p1343_delay()),
             static_cast<uint32_t>(p1343_kept));
      snprintf(n, sizeof n, "#1343 settime at %d: asCapable stays", i.at);
      expect(n, dut->pub_flags_o & FL_ASCAP, FL_ASCAP);
    }
    p1343_measures("nine settimes", 620);
    //! the time of our request comes after the Follow_Up, and the settime
    //! before it: the exchange ends with that time
    for (const int at : {0, 5000, P1343_FU + 300}) {
      snprintf(n, sizeof n, "#1343 a late t1, settime at %d: it runs", at);
      expect(n, p1343_exchange(640, at ? at : P1343_NEVER, 500, P1343_FU + 400),
             1);
      snprintf(n, sizeof n, "#1343 a late t1, settime at %d: the delay", at);
      if (at == 0) p1343_kept = p1343_delay();
      expect(n, at ? p1343_delay() == p1343_kept
                   : std::llabs(p1343_delay() - 640) <= 1, 1);
    }
    //! a settime after the Follow_Up: before, while and after the engine
    //! judges the exchange, which has all its times. It may count or not.
    //! Every twelfth clock, and each one around the saving of the pair
    for (int at = P1343_FU_LAST + 1; at <= P1343_FU_LAST + 192;
         at += at >= P1343_SAVE - 7 && at < P1343_SAVE + 6 ? 1 : 12) {
      const int64_t step = at % 2 ? 400000 : -400000;
      const int64_t d = p1343_kept > 610 ? 600 : 620;
      snprintf(n, sizeof n, "#1343 settime at %d: the exchange runs", at);
      expect(n, p1343_exchange(d, at, step), 1);
      snprintf(n, sizeof n, "#1343 settime at %d: a true delay", at);
      expect(n, p1343_delay() == p1343_kept ||
                    std::llabs(p1343_delay() - d) <= 1, 1);
      snprintf(n, sizeof n, "a settime at %d", at);
      p1343_measures(n, d == 600 ? 620 : 600);
    }
    //! the rate is measured again after them all: with the ratio of before,
    //! 200 ppm less would show as a delay that is wrong by 1 us
    const int64_t now = static_cast<int64_t>(phc()) - p1343_set;
    const int64_t before = p1343_peer(now);
    p1343_ppm = -100;
    p1343_ahead += before - p1343_peer(now);
    p1343_measures("a new rate of the neighbor", 600);
  }
};

}  // namespace

int main(int argc, char **argv) {
  Verilated::commandArgs(argc, argv);
  GptpEngineHarness harness(
      Verilated::commandArgsPlusMatch("not-gm-capable")[0] != '\0');
  return harness.run_suite();
}
