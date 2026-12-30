/*
 * SPDX-FileCopyrightText: 2026 Kebag Logic
 * SPDX-License-Identifier: CERN-OHL-W-2.0
 */
//---------------------------------------------------------------------------//
//  File        : KL_gptp_engine.sv
//  Project     : 802.1AS gPTP protocol processor (time-sync plane)
//
//  Description : The time-sync plane, one clock domain, one byte in / one
//                byte out — the KL_pp_shadow integration shape. Contains:
//
//                  KL_gptp_rx_parser  802.1AS receive -> message bank
//                  KL_gptp_ucpu       micro-coded handlers (grown ISA)
//                  KL_gptp_tx_slot    PDU build slot + byte serializer
//                  KL_gptp_timer      ms deadline service, 8 slots
//
//                and the engine-owned state the µCPU reaches through its
//                one state port, region-selected by st_addr[19:16]:
//
//                  0  message bank      RO  (parser-written, PING-PONG
//                                            2 x 32 x 64: each accepted
//                                            frame lands in the bank its
//                                            event names, so a handler
//                                            delayed behind another never
//                                            reads a successor's frame)
//                  1  timestamp regs    RO  (0 ingress ts, 1 egress ts,
//                                            2 transmit admission credit,
//                                            low while the port is
//                                            disabled)
//                  2  scratch RAM       RW  (64 x 64, protocol state)
//                  3  publish bank      RW  (0 gm id, 1 parent id, 2 flags,
//                                            3 pdelay ns, 6 path count, 7..14
//                                            path entries 0..7 (a write to 7
//                                            stages the taken path), 15
//                                            thisClock RO)
//                  4  PHC control       RW  (0 rate, 1 step, 2 slew verdict,
//                                            3 mastership rate and change)
//                  5  timer arm         WO  (slot = addr, delta ms = data)
//                  6  Follow_Up TLV     RO  (#100: 0..2, the information
//                                            TLV after its rate offset)
//
//                gather: free-running millisecond time.
//
//                The publish bank IS the software contract this plane
//                retires (GM identity, asCapable/sync verdicts, peer
//                delay): previously polled state becomes direct fabric wires
//                becomes wires, latched by OP_COMMIT.
//
//                Parser and timer events dispatch through a 4-deep queue;
//                parser wins a same-cycle push and the timer waits on its
//                ready. One egress timestamp RESULT pends on a priority
//                side path, taken from the producer on a valid/ready beat
//                and held whole until that dispatch consumes it.
//                A later Pdelay_Req stays queued while a response owns the
//                only requester context, but that owner's stamp bypasses it
//                and releases the claim before the later request dispatches.
//                Dispatch is gated on the serializer being idle so a handler
//                never builds into a slot still on the wire. The portEnabled
//                NOT_ENABLED leg alone goes ahead of every other event and
//                skips that wait: it builds and sends nothing (#94).
//                r14 carries the frame's ingress timestamp (or the
//                egress stamp for EV_TX_TS).
//---------------------------------------------------------------------------//
`default_nettype none

module KL_gptp_engine
  import gptp_ucpu_pkg::*;
#(
    parameter string       UCODE_HEX_P = "gptp_ucode.hex",
    parameter int unsigned CLK_HZ_P    = 100_000_000
) (
    input  wire         clk_i,
    input  wire         rst_n,

    //! RX byte face: pre-classified 0x88F7 frames, DA first, FCS-checked
    input  wire         rx_valid_i,
    input  wire  [7:0]  rx_data_i,
    input  wire         rx_sof_i,
    input  wire         rx_eof_i,
    input  wire         rx_err_i,
    input  wire  [63:0] rx_ts_i,       //! ingress timestamp, stable at sof
    //! high when the PHC has stepped since rx_ts_i was taken from it: a step
    //! in any clock from that one to the clock before sof
    input  wire         rx_ts_stale_i,

    //! TX byte face
    output logic        tx_valid_o,
    output logic [7:0]  tx_data_o,
    output logic        tx_sof_o,
    output logic        tx_eof_o,
    input  wire         tx_ready_i,

    //! egress timestamp result return, identified by the stamped PTP header.
    //! valid/ready: the producer offers the WHOLE tuple and holds it until
    //! txts_ready_o is high in the same cycle. The engine refuses a new
    //! offer while one accepted result is still owed to the µcode, so an
    //! accepted result keeps its own value, tag, outcome and generation
    //! until its own dispatch consumes it (FPGA-gPTP #31). txts_ok_i low is
    //! an explicit lost result: it retires its own claim and nothing else.
    input  wire         txts_valid_i,
    output logic        txts_ready_o,
    input  wire  [63:0] txts_ns_i,
    input  wire  [15:0] txts_seq_i,
    input  wire   [3:0] txts_type_i,
    input  wire         txts_ok_i,
    input  wire   [3:0] txts_gen_i,

    //! transmit admission credit, a level. Low postpones the Pdelay_Req,
    //! Sync and Announce initiating beats to their next cadence; mandatory
    //! responses and both Follow_Up companions are never gated.
    input  wire         tx_credit_i,

    //! portEnabled (802.1AS-2011 10.2.4.11): MAC_Operational and the port
    //! administratively enabled, a level synchronous to clk_i. While it is
    //! low the port is NOT_ENABLED (Figure 11-8): it starts no frame, owes
    //! no egress stamp and completes no Pdelay exchange. Each change after
    //! the first sample since reset clears asCapable and the Milan v1.2
    //! 4.2.6.2.5 cease; a rise also sends a Pdelay_Req at once (#94).
    input  wire         port_enabled_i,

    //! PHC face (the parent timestamp_counter's knobs)
    output logic        phc_addend_we_o,
    output logic [31:0] phc_addend_o,
    output logic        phc_step_we_o,
    output logic [63:0] phc_step_o,
    //! high in the clock at whose end the PHC takes a step, whoever asked
    //! for it: an adjtime or a settime. The next clock reads the new time.
    input  wire         phc_step_eff_i,
    //! Policy correction level; rises on its decision, clears with the
    //! completing/replacement rate. Holds across missing Sync/asCapable loss.
    output logic        phc_slew_active_o,

    //! publish bank as wires — the retired software contract
    output logic [63:0] pub_gm_id_o,
    output logic [63:0] pub_parent_id_o,
    output logic [31:0] pub_flags_o,   //! asCapable, sync ok, gm present…
    output logic [31:0] pub_pdelay_ns_o,
    output logic [31:0] pub_offset_o,  //! last sync offset, ns (signed)
    output logic [63:0] pub_annq_o,    //! last received announce vector, raw
    //! pathTrace (802.1AS-2011 10.3.8.21) as entries 0..7: entry k in bits
    //! 64*k +: 64, the count the number of entries published, 1..8, and
    //! every inactive entry zero. A path trace TLV's pathSequence copied as
    //! received, its head included, plus thisClock (10.3.10.2.1 d), #85,
    //! #88); without a TLV the previous pathTrace stays (#87). After reset
    //! or a departed peer: {thisClock} (10.3.12.1.1, 10.3.12.1.4 i), #82).
    output logic  [3:0] pub_path_count_o,
    output logic [8*64-1:0] pub_path_o,
    output logic        pub_commit_o,

    //! reserved effect strobes (base-ISA compat, unused by gPTP µcode)
    output logic        eff_nvm_stb_o,
    output logic  [7:0] eff_nvm_mark_o,
    output logic        eff_notify_stb_o,
    output logic  [3:0] eff_notify_class_o,

    //! diagnostics
    output logic [15:0] dbg_rx_drop_o,
    output logic [15:0] dbg_ev_drop_o,
    output logic        dbg_busy_o,
    output logic  [4:0] dbg_status_o
);

  // -------------------------------------------------------- portEnabled
  //! #94. port_en_r is the level every gate below reads: the transmit
  //! credit word, the serializer's unstarted frame and the egress claims.
  //! Received frames still raise events; what they would send is withdrawn
  //! before its first byte. port_ref_r marks the first sample since reset
  //! as the reference level, so only a later change is an edge: a port
  //! enabled at release raises nothing, the boot cadence serving it, and a
  //! port disabled at release raises both events at its rise (Figure 11-8:
  //! BEGIN enters NOT_ENABLED whatever scratch retained). Each edge owes a
  //! slot-6 timer event, the microcode's NOT_ENABLED leg, which dispatches
  //! ahead of every other event; a rise then owes the queue a slot-0 one,
  //! the request beat (INITIAL_SEND_PDELAY_REQ).
  localparam logic [2:0] PE_SLOT_C = 3'd6;
  logic port_en_r, port_ref_r;
  logic pe_noten_r, pe_beat_r, pe_push_w, pe_pop_w;

  // ---------------------------------------------------------- RX parser
  logic        bank_we_w;
  logic [4:0]  bank_addr_w;
  logic [63:0] bank_wdata_w;
  logic        pev_valid_w;
  logic [7:0]  pev_code_w;
  logic [15:0] pev_seq_w;
  //! The generated image writes its clockIdentity once during cold init and
  //! scratch retains it across warm reset. Mirror that write in a dedicated
  //! register so the streaming parser can compare every PathTrace identity,
  //! including identities beyond the eight retained public slots, without
  //! adding a second read port (and a LUTRAM replica) to scratch_r.
  //! FPGA configuration establishes the cold-invalid state. These mirrors
  //! deliberately have no warm-reset assignment: scratch is warm-retentive,
  //! so the write-snooped identity must be as well. Avoiding a reset-time
  //! scratch read preserves scratch_r's single-read-port LUTRAM inference.
  /* verilator lint_off PROCASSINIT */
  logic [63:0] local_clock_id_r = 64'd0;
  logic        local_clock_valid_r = 1'b0;
  /* verilator lint_on PROCASSINIT */

  //! thisClock as configuration (#82). The generator stores it in two fixed
  //! ROM words, high half then low half (ROM_CID_HI_C and ROM_CID_LO_C in
  //! gen_gptp_ucode.py). Read them from the image the µCPU executes, so
  //! reset can publish thisClock before any handler runs and the init leg
  //! installs this same value as S_CID (publish bank word 15). Only those
  //! two words of this copy are read; it is never written.
  localparam int unsigned ROM_CID_HI_C = 1022;
  localparam int unsigned ROM_CID_LO_C = 1023;
  logic [UCODE_W_C-1:0] cid_img_r [0:(1<<UPC_W_C)-1];
  initial $readmemh(UCODE_HEX_P, cid_img_r);
  wire [63:0] rom_clock_id_w = {cid_img_r[ROM_CID_HI_C][31:0],
                                cid_img_r[ROM_CID_LO_C][31:0]};
  //! Bit 32 of the high word (ROM_GMCAP_BIT_C): thisClock's priority1 is
  //! below 255. gmPriority is never worse than thisClock's own vector, so
  //! then a grandmaster is always present (802.1AS-2020 10.3.13.2.4 g).
  wire        rom_gm_capable_w = cid_img_r[ROM_CID_HI_C][32];

  KL_gptp_rx_parser u_parser (
      .clk_i        (clk_i),
      .rst_n        (rst_n),
      .rx_valid_i   (rx_valid_i),
      .rx_data_i    (rx_data_i),
      .rx_sof_i     (rx_sof_i),
      .rx_eof_i     (rx_eof_i),
      .rx_err_i     (rx_err_i),
      .local_clock_id_i (local_clock_id_r),
      .local_clock_valid_i (local_clock_valid_r),
      .bank_we_o    (bank_we_w),
      .bank_addr_o  (bank_addr_w),
      .bank_wdata_o (bank_wdata_w),
      .ev_valid_o   (pev_valid_w),
      .ev_code_o    (pev_code_w),
      .ev_seq_o     (pev_seq_w),
      .drop_cnt_o   (dbg_rx_drop_o)
  );

  // -------------------------------------------------- engine state RAMs
  //! the message bank ping-pongs: bank_sel_r flips as each accepted
  //! frame's event is pushed, so the frame a handler's event names
  //! survives ONE in-flight successor. A third frame within two handler
  //! latencies reuses the first bank. Announce has the frozen single-owner
  //! context below; accepted Pdelay_Req events snapshot every handler input
  //! into the event-queue slot below, because a
  //! live response claim can deliberately hold one behind arbitrary
  //! accepted traffic.
  (* ram_style = "distributed" *) logic [63:0] bank_r    [0:63];
  (* ram_style = "distributed" *) logic [63:0] scratch_r [0:63];
  logic bank_sel_r;

  //! Hold the just-parsed source identity and port without adding read ports
  //! to bank_r. An event pushes two cycles after its frame's EOF, whereas a
  //! zero-gap successor cannot reach these header fields in fewer than 42
  //! byte clocks, so they still belong to the event being enqueued.
  logic [63:0] frame_cid_r;
  logic [15:0] frame_pn_r;

  //! One complete frozen Announce context, written by the parser's existing
  //! single bank-write stream and read serially by the µCPU. Keeping the
  //! original 5-bit bank addresses makes this one compact 32x64 LUTRAM rather
  //! than a wide register snapshot or a multi-read replica of bank_r.
  (* ram_style = "distributed" *) logic [63:0] ann_ctx_r [0:31];
  //! Publication needs the selected path in one state-port transaction. Keep
  //! only that payload beside the serial-read context: w12's presence and
  //! count, and w16..w23, the first eight received entries. Inactive words
  //! may remain stale here; address 7 count-gates and zeroes them in the raw
  //! publish bank. No reset/initial value is required: a qualified frame
  //! always writes w12 and every entry its count makes active before its
  //! handler can read them.
  logic [7:0] ann_pub_count_r;
  logic ann_pub_present_r;
  logic [8*64-1:0] ann_pub_path_r;
  logic ann_ctx_busy_r, ann_frame_capture_r, ann_event_capture_r;
  logic [2:0] ann_fin_wait_r;
  logic ann_reject_w, ann_deferred_capture_w, evq_full_w, push_w;
  logic disp_announce_r;
  logic ucpu_done_w;

  //! w12 and the parser event are deliberately deferred together until all
  //! final identity writes have settled. Bind that word to the accepted EOF
  //! qualification, not to ann_frame_capture_r: a legal successor SOF may
  //! already have changed the latter by the time this write reaches us.
  assign ann_deferred_capture_w = bank_we_w && (bank_addr_w == 5'd12) &&
                                  pev_valid_w &&
                                  (pev_code_w == EV_RX_ANNOUNCE_C) &&
                                  ann_event_capture_r;

  //! Scratch survives a warm reset, but an egress claim cannot: the frame
  //! and timestamp pipelines reset, so a pre-reset return may never arrive.
  //! Keep resettable validity beside the two LUTRAM claim words. Reads see
  //! zero until post-reset µcode writes a new pending claim; the other
  //! protocol state (notably the Milan cease countdown) still survives.
  logic tmr_claim_valid_r, resp_claim_valid_r;

  //! The same idiom for the requester's own pairing state, scratch words 37
  //! (S_T1V) and 38 (S_PDWAIT) in gen_gptp_ucode.py. S_T1 may legitimately
  //! be numeric zero, so "have we a t1" cannot be read off its value, and a
  //! warm reset skips the µcode init leg entirely: without resettable
  //! validity the retained LUTRAM contents would present a pre-reset t1 or
  //! a pre-reset deferred pair as live. Validity is bit 0 of the write.
  logic t1v_valid_r, pdwait_valid_r;

  //! Our own exchange, t1 to t4, across a step of the PHC, scratch words 44
  //! (S_PDSTEP) and 12 (S_NR3) in gen_gptp_ucode.py. The servo writes both
  //! for its own steps; a settime by software never passes the µcode. So
  //! phc_step_eff_i sets both flags for every step. Word 44 reads as the
  //! flag, which the next request clears: the exchange measures nothing.
  //! Word 12 reads 0, no rate window, until a pair without a step is saved.
  logic pdstep_r, nr3_void_r;

  //! The same idiom for the BTCA best record, scratch words 2 (S_BESTPV),
  //! 3 (S_BESTID) and 20 (S_BESTSRC). A reset leaves no port vector
  //! (802.1AS-2020 10.3.12, BEGIN), so a record retained in LUTRAM must not
  //! outrank a live peer after it (#82). Until its first write since reset,
  //! each cell reads all ones: the worst possible vector, which any received
  //! Announce displaces before BTCA weighs this plane's own vector against
  //! it. A constant keeps the scratch read address equal to the write's.
  logic best_pv_valid_r, best_id_valid_r, best_src_valid_r;

  //! LUTRAM has no reset; the bitstream's initial state is the reset.
  //! µcode's init-once flag (scratch S_INIT) DEPENDS on this being zero.
  initial begin : ram_poweron
    for (int i = 0; i < 64; i++) begin
      bank_r[i]    = '0;
      scratch_r[i] = '0;
      if (i < 32) ann_ctx_r[i] = '0;
    end
  end

  always_ff @(posedge clk_i) begin : bank_write
    if (!rst_n) begin
      bank_sel_r  <= 1'b0;
      frame_cid_r <= '0;
      frame_pn_r  <= '0;
      ann_frame_capture_r <= 1'b0;
      ann_event_capture_r <= 1'b0;
      ann_ctx_busy_r      <= 1'b0;
      ann_fin_wait_r      <= '0;
    end else begin
      //! A frame that starts while the one Announce context is owned stays
      //! rejected even if the prior handler finishes in its middle; accepting
      //! a suffix would create exactly the mixed epoch this context prevents.
      if (rx_valid_i && rx_sof_i)
        ann_frame_capture_r <= !ann_ctx_busy_r;
      //! Preserve the completed frame's qualification across a zero-gap
      //! successor SOF. The parser presents its event two clocks after EOF.
      if (rx_valid_i && rx_eof_i) begin
        ann_event_capture_r <= ann_frame_capture_r;
        //! Every captured frame arms the release countdown at its EOF,
        //! reserved or not (#116). The reservation is the frame's word-8
        //! write, one clock after its priority2 octet (frame index 66), so a
        //! frame cut to 67 octets reserves one clock after its EOF, and one
        //! cut to 68 octets on its EOF clock. The parser refuses both and no
        //! event follows, so only this countdown can release them; a context
        //! left reserved would drop every later Announce, and BMCA would
        //! never adopt a better master (802.1AS-2011 10.3.10.2.1, 10.3.11).
        //! A captured frame found the context free at its SOF, so if it
        //! reserved nothing its release finds the context still free: the
        //! next frame's word-8 write comes no sooner than 67 clocks after its
        //! SOF. A chaser, a frame that started while the context was owned,
        //! must not arm: the owner may still wait in the queue behind a
        //! stalled dispatch, and a release three clocks after the chaser's
        //! EOF would let the next Announce be captured over the owner's
        //! frozen context and commit as well.
        //! Known exception (#118): a one-octet frame raises SOF and EOF on
        //! one beat, and this arm reads the capture flag before the SOF
        //! assignment above updates it, so it judges that frame by its
        //! predecessor's flag. Arriving after an accepted Announce's event
        //! and before its handler ends, such a frame therefore arms a release
        //! of the context that Announce still owns. A parent that drops
        //! frames shorter than 9 octets ahead of this face never presents
        //! one.
        if (ann_frame_capture_r)
          ann_fin_wait_r <= 3'd3;
      end else if (ann_fin_wait_r != 3'd0) begin
        ann_fin_wait_r <= ann_fin_wait_r - 3'd1;
        //! A frame may be poisoned after its Announce-specific words were
        //! staged. If no accepted parser event follows its EOF, release the
        //! early reservation; the zero-gap successor remains conservatively
        //! refused because its per-frame qualification was already false.
        if (ann_fin_wait_r == 3'd1) ann_ctx_busy_r <= 1'b0;
      end
      if (bank_we_w) begin
        bank_r[{bank_sel_r, bank_addr_w}] <= bank_wdata_w;
        if (bank_addr_w == 5'd2) frame_cid_r <= bank_wdata_w;
        if (bank_addr_w == 5'd3) frame_pn_r  <= bank_wdata_w[15:0];
        if (ann_frame_capture_r || ann_deferred_capture_w) begin
          ann_ctx_r[bank_addr_w] <= bank_wdata_w;
          if (bank_addr_w == 5'd12) begin
            ann_pub_count_r   <= bank_wdata_w[7:0];
            ann_pub_present_r <= bank_wdata_w[63];
          end
          if ((bank_addr_w >= 5'd16) && (bank_addr_w <= 5'd23))
            ann_pub_path_r[64*(bank_addr_w-5'd16) +: 64] <= bank_wdata_w;
          //! Reserve at the first Announce-only bank word, before the EOF of
          //! any frame long enough to be accepted, so a zero-gap successor
          //! cannot overwrite source/path staging in the two cycles before
          //! the deferred event appears. A shorter frame's write may land on
          //! or after its EOF; the countdown its EOF armed releases it.
          if (bank_addr_w == 5'd8) ann_ctx_busy_r <= 1'b1;
        end
      end
      if (pev_valid_w && (pev_code_w == EV_RX_ANNOUNCE_C)) begin
        //! Only the frame that acquired this context may release a failed
        //! enqueue. A deliberately rejected chaser has event_capture=false
        //! and must not unlock or overwrite the still-queued owner.
        if (ann_event_capture_r) begin
          ann_fin_wait_r <= '0;
          if (!push_w) ann_ctx_busy_r <= 1'b0;
        end
      end
      if (ucpu_done_w && disp_announce_r) ann_ctx_busy_r <= 1'b0;
      if (pev_valid_w && !evq_full_w && !ann_reject_w)
        bank_sel_r <= !bank_sel_r;
    end
  end

  //! the ingress timestamp ping-pongs WITH the message bank: a single
  //! register loses the race when the next frame's sof lands before the
  //! previous frame's event dispatches (a fabric FIFO delivers frames
  //! back-to-back; the parent integration found the resp's handler
  //! reading the chasing follow-up's arrival time). Two steps: the sof
  //! stamp STAGES, and the frame's own EOF commits it into the bank the
  //! frame occupies. The eof is strictly earlier than any successor's
  //! sof on a byte face, and strictly earlier than the event push (fin
  //! settles a cycle late), so the commit can never read a chaser's
  //! stamp and the event's bank bit names the committed slot.
  //! ...and the commit is qualified on frame length >= 3 bytes: a 1-2
  //! byte runt's eof can land inside the two-cycle window before the
  //! PREDECESSOR's bank flip (the parser drops runts without an event,
  //! so no flip follows) and would poison the predecessor's stamp. No
  //! event-carrying frame is ever that short, and a >= 3-byte frame's
  //! eof always postdates the flip window.
  //! The last qualified EOF remains current through the event push: the
  //! shortest successor that can replace it takes three byte clocks, while
  //! the predecessor's event enters the queue after two.
  logic [63:0] rxts_stage_r;
  logic [63:0] rxts_commit_r;
  logic [63:0] rxts_bank_r [0:1];
  logic [63:0] txts_r;
  logic [1:0]  rxts_len_r;

  //! t2 and t3 of our answer to a Pdelay_Req are times of one clock only if
  //! that clock took no step between them: t3 - t2 is wrong by a step in
  //! between, and nothing in the frames shows it (milan-fpga #1337). So a
  //! flag follows t2 from the parent through the event queue to the open
  //! answer, and any step on the way sets it: it cannot wrap, as a count of
  //! the steps would. An egress result for a flagged answer is one without a
  //! time. The TXLOST leg then retires the claim and sends no Follow_Up: one
  //! lost response for the neighbour, which 802.1AS allows. A step after the
  //! launch and before its result refuses a good answer too.
  logic        rxts_stage_stale_r;
  logic        rxts_commit_stale_r;
  logic [3:0]  evq_stale_r;          //! beside evq_pd_ctx_r
  logic        resp_stale_r;         //! the open answer's t2
  localparam logic [3:0] MT_PDRESP_C = 4'h3;

  //! The accepted egress result tuple. Its five fields are written by ONE
  //! condition, txts_accept_w, so an accepted result is atomic; ready stays
  //! low from that edge until the dispatch that consumes it, so a later
  //! offer waits at the producer instead of replacing an earlier result.
  //! Ready is also low through reset: a transfer the engine would not
  //! record must not look accepted to the producer.
  logic        txts_pend_r;
  logic [15:0] txts_pend_seq_r;
  logic  [3:0] txts_pend_type_r;
  logic        txts_pend_ok_r;
  logic  [3:0] txts_pend_gen_r;
  logic        txts_accept_w;
  assign txts_ready_o  = !txts_pend_r && rst_n;
  assign txts_accept_w = txts_valid_i && txts_ready_o;

  always_ff @(posedge clk_i) begin : ts_latch
    if (!rst_n) begin
      rxts_stage_r   <= '0;
      rxts_commit_r  <= '0;
      rxts_bank_r[0] <= '0;
      rxts_bank_r[1] <= '0;
      txts_r         <= '0;
      rxts_len_r     <= 2'd0;
      rxts_stage_stale_r  <= 1'b0;
      rxts_commit_stale_r <= 1'b0;
    end else begin
      if (phc_step_eff_i) begin
        rxts_stage_stale_r  <= 1'b1;
        rxts_commit_stale_r <= 1'b1;
      end
      if (rx_valid_i) begin
        if (rx_sof_i)                rxts_len_r <= 2'd1;
        else if (rxts_len_r != 2'd3) rxts_len_r <= rxts_len_r + 2'd1;
      end
      if (rx_valid_i && rx_sof_i) begin
        rxts_stage_r <= rx_ts_i;
        rxts_stage_stale_r <= rx_ts_stale_i || phc_step_eff_i;
      end
      if (rx_valid_i && rx_eof_i && !rx_sof_i && (rxts_len_r >= 2'd2)) begin
        rxts_bank_r[bank_sel_r] <= rxts_stage_r;
        rxts_commit_r           <= rxts_stage_r;
        rxts_commit_stale_r     <= rxts_stage_stale_r || phc_step_eff_i;
      end
      //! one field of the accepted tuple; the tag fields are written from
      //! the same condition beside the pending flag below
      if (txts_accept_w)          txts_r <= txts_ns_i;
    end
  end

  // ------------------------------------------------------------- timer
  logic        tmr_arm_we_w;
  logic [2:0]  tmr_arm_slot_w;
  logic [31:0] tmr_arm_delta_w;
  logic [31:0] ms_now_w;
  logic        tev_valid_w;
  logic [2:0]  tev_slot_w;
  logic        tev_ready_w;

  KL_gptp_timer #(
      .CLK_HZ_P (CLK_HZ_P),
      .SLOTS_P  (8)
  ) u_timer (
      .clk_i          (clk_i),
      .rst_n          (rst_n),
      .arm_we_i       (tmr_arm_we_w),
      .arm_slot_i     (tmr_arm_slot_w),
      .arm_delta_ms_i (tmr_arm_delta_w),
      .ms_now_o       (ms_now_w),
      .ev_valid_o     (tev_valid_w),
      .ev_slot_o      (tev_slot_w),
      .ev_ready_i     (tev_ready_w)
  );

  // ------------------------------------ #100 announce receipt watch
  //! The watch is timer slot 2. 802.1AS-2011 10.3.9.1 makes its interval
  //! announceReceiptTimeout (3, 10.6.3.2) times the announceInterval of
  //! the port at the other end, from logMessageInterval of the received
  //! Announce, and Figure 10-13 starts it when that Announce is received.
  //! So a nonzero slot-2 arm made by an Announce's own handler (BTCA's)
  //! becomes ANN_RTO_MS_C scaled by 2^logMessageInterval, counted from
  //! the Announce's last octet; every other arm (boot, init, BECGATE and
  //! the asCapable fall) keeps its own delta, counted from the arm.
  //!
  //! Which of an expiry and an Announce comes first is decided by time,
  //! not by queue order. Annex D leaves unordered a timeout and an rcvdMsg
  //! raised in the same instant (Figure 10-13); the board takes the
  //! expiry first, which Milan v1.2 Table 4.2's 2.7 to 4.5 s allows:
  //!  - an Announce received at or after the deadline is dispatched after
  //!    the expiry. If the timer's own event is not ahead of it in the
  //!    queue, the engine dispatches the expiry first;
  //!  - an expiry whose watch has since been re-armed, stopped or taken
  //!    is discarded at the queue head, so an Announce received before
  //!    the deadline still refreshes the watch however late its handler.
  //! An Announce received before the deadline is always queued ahead of
  //! the expiry: its event follows its last octet by two clocks, and the
  //! timer cannot raise an expiry sooner than four clocks after the
  //! deadline's tick.
  //!
  //! The mirror below is the watch: armed, and its deadline. The timer is
  //! only the alarm, and its deadline is never earlier than the mirror's.
  //! ANN_RTO_MS_C mirrors the 3000 BTCA arms (gen_gptp_ucode.py).
  localparam logic [31:0] ANN_RTO_MS_C = 32'd3000;
  logic        w2_armed_r;
  logic [31:0] w2_dl_r;
  logic        tmr_arm_anchor_r;
  logic [31:0] tmr_arm_anchor_dl_r;
  logic [31:0] ann_arr_ms_r;    //! the context Announce's last octet, ms
  logic  [7:0] ann_log_r;       //! its logMessageInterval (bank w0[7:0])
  logic        t2_take_w;

  //! 3 s x 2^logMessageInterval in ms, for intervals 2^-11 s to 2^19 s:
  //! a shorter one gives 1 ms (0 would disarm the slot), a longer one the
  //! 2^19 s value (the timer's wrap-safe compare spans 2^31 ms). Shorter
  //! intervals round down to whole milliseconds.
  function automatic logic [31:0] ann_rto_ms(input logic [7:0] lg);
    if ($signed(lg) >= 8'sd19)
      ann_rto_ms = ANN_RTO_MS_C << 19;
    else if ($signed(lg) >= 8'sd0)
      ann_rto_ms = ANN_RTO_MS_C << lg[4:0];
    else if ($signed(lg) >= -8'sd11)
      ann_rto_ms = ANN_RTO_MS_C >> (5'(-$signed(lg)));
    else
      ann_rto_ms = 32'd1;
  endfunction

  wire [31:0] ann_dl_w  = ann_arr_ms_r + ann_rto_ms(ann_log_r);
  wire [31:0] ann_rem_w = ann_dl_w - ms_now_w;
  wire        w2_due_w  = w2_armed_r && ($signed(ms_now_w - w2_dl_r) >= 0);
  wire        w2_late_w = w2_armed_r &&
                          ($signed(ann_arr_ms_r - w2_dl_r) >= 0);

  always_ff @(posedge clk_i) begin : ann_watch
    if (!rst_n) begin
      w2_armed_r <= 1'b0;
      w2_dl_r    <= '0;
    end else begin
      if (t2_take_w) w2_armed_r <= 1'b0;
      //! The arm the timer takes on this edge; its deadline is
      //! ms_now_w + tmr_arm_delta_w, so a delta arm equals it exactly
      if (tmr_arm_we_w && (tmr_arm_slot_w == 3'd2)) begin
        w2_armed_r <= (tmr_arm_delta_w != 32'd0);
        w2_dl_r    <= tmr_arm_anchor_r ? tmr_arm_anchor_dl_r
                                       : ms_now_w + tmr_arm_delta_w;
      end
    end
  end

  //! The context Announce's arrival and interval, written as ann_ctx_r is,
  //! by the frame that holds the context: a frame that starts while the
  //! context is owned is not captured, so both stay that Announce's own
  //! until its handler ends.
  always_ff @(posedge clk_i) begin : ann_arrival
    if (!rst_n) begin
      ann_arr_ms_r <= '0;
      ann_log_r    <= '0;
    end else begin
      if (rx_valid_i && rx_eof_i && ann_frame_capture_r)
        ann_arr_ms_r <= ms_now_w;
      if (bank_we_w && (bank_addr_w == 5'd0) && ann_frame_capture_r)
        ann_log_r <= bank_wdata_w[7:0];
    end
  end

  // ------------------------------------------------------- event queue
  //! 4 deep, {code, seq, aux}; parser wins a same-cycle queue push and the
  //! timer waits on its own ready. TX timestamps use the priority side
  //! channel below: a queued second Pdelay_Req must not sit ahead of the
  //! stamp that releases the first response's claim/context (#40).
  logic [39:0] evq_r [0:3];
  //! A queued Pdelay_Req can wait longer than the two-bank lifetime while
  //! an earlier response owns S_TXQ_RESP. Preserve the request's complete
  //! handler input beside its event until dispatch. This array shares the
  //! event queue's write/read pointers; non-Pdelay slots are don't-care.
  (* ram_style = "distributed" *) logic [143:0] evq_pd_ctx_r [0:3];
  //! Announce qualification, BMCA and public PathTrace consume the frozen
  //! write-stream context above. At most one Announce may own it: later
  //! Announces are explicitly dropped and counted until the accepted handler
  //! completes, while unrelated events continue to use this queue. Milan's
  //! one-Hz Announce cadence makes overload exceptional; an explicit drop is
  //! safe, bounded and observable, unlike parser-bank ABA or a mixed epoch.
  logic [1:0]  evq_wp_r, evq_rp_r;
  logic [2:0]  evq_lvl_r;
  logic [15:0] ev_drop_r;
  //! the accepted result tuple is declared beside the timestamp it carries

  logic evq_empty_w;
  assign evq_full_w  = (evq_lvl_r == 3'd4);
  assign evq_empty_w = (evq_lvl_r == 3'd0);

  logic disp_ready_w;
  logic ser_idle_w;
  logic disp_valid_r;
  logic txts_pop_w;

  logic [39:0] push_data_w;
  always_comb begin : push_arb
    push_w      = 1'b0;
    push_data_w = '0;
    tev_ready_w = 1'b0;
    pe_push_w   = 1'b0;
    ann_reject_w = pev_valid_w &&
                   (pev_code_w == EV_RX_ANNOUNCE_C) &&
                   !ann_event_capture_r;
    if (pev_valid_w) begin
      push_w      = !evq_full_w && !ann_reject_w;
      push_data_w = {pev_code_w, pev_seq_w, 15'd0, bank_sel_r};
    end else if (tev_valid_w) begin
      push_w      = !evq_full_w;
      push_data_w = {EV_TMR_C, 16'd0, 13'd0, tev_slot_w};
      tev_ready_w = !evq_full_w;
    end else if (pe_beat_r) begin
      //! the rise's request beat (#94), in timer form. NOT_ENABLED does
      //! not queue: it dispatches ahead of the queue, so it runs first
      push_w      = !evq_full_w;
      pe_push_w   = !evq_full_w;
      push_data_w = {EV_TMR_C, 16'd0, 13'd0, 3'd0};
    end
  end

  logic pop_w;

  always_ff @(posedge clk_i) begin : evq
    if (!rst_n) begin
      evq_wp_r        <= '0;
      evq_rp_r        <= '0;
      evq_lvl_r       <= '0;
      ev_drop_r       <= '0;
      txts_pend_r     <= 1'b0;
      txts_pend_seq_r <= '0;
      txts_pend_type_r <= '0;
      txts_pend_ok_r  <= 1'b0;
      txts_pend_gen_r <= '0;
      evq_stale_r     <= '0;
    end else begin
      if (phc_step_eff_i) evq_stale_r <= '1;
      if (push_w) begin
        evq_r[evq_wp_r] <= push_data_w;
        evq_stale_r[evq_wp_r] <= rxts_commit_stale_r || phc_step_eff_i;
        if (pev_valid_w && (pev_code_w == EV_RX_PDREQ_C)) begin
          evq_pd_ctx_r[evq_wp_r] <= {frame_cid_r, frame_pn_r,
                                      rxts_commit_r};
        end
        evq_wp_r        <= evq_wp_r + 2'd1;
      end
      if (pop_w) evq_rp_r <= evq_rp_r + 2'd1;
      evq_lvl_r <= evq_lvl_r + (push_w ? 3'd1 : 3'd0)
                             - (pop_w  ? 3'd1 : 3'd0);

      if (pev_valid_w && (evq_full_w || ann_reject_w))
        ev_drop_r <= ev_drop_r + 16'd1;


      //! An offer is taken only on an accepted beat, and the pending flag
      //! keeps ready low until the dispatch below pops it: a second result
      //! offered meanwhile waits at the producer and cannot replace this
      //! one. The pop cycle still reads ready low, so the result the
      //! dispatch samples is the one that was accepted (FPGA-gPTP #31).
      if (txts_accept_w) begin
        txts_pend_r     <= 1'b1;
        txts_pend_seq_r <= txts_seq_i;
        txts_pend_type_r <= txts_type_i;
        txts_pend_ok_r  <= txts_ok_i &&
                           !((txts_type_i == MT_PDRESP_C) && resp_stale_r);
        txts_pend_gen_r <= txts_gen_i;
      end else if (txts_pop_w) begin
        txts_pend_r <= 1'b0;
      end
    end
  end

  assign dbg_ev_drop_o = ev_drop_r;

  // --------------------------------------------------------- dispatch
  logic [39:0] ev_head_w;
  assign ev_head_w = evq_r[evq_rp_r];

  //! S_TXQ_RESP is scratch slot 41 in gen_gptp_ucode.py. While its pending
  //! bit stands, the bank/context belongs to the response already queued
  //! downstream. Hold a later Pdelay_Req at the event-queue head until the
  //! matching type-3 timestamp handler clears that claim. Timestamp returns
  //! bypass the held head through txts_pop_w, so this cannot deadlock.
  logic pdreq_block_w;
  assign pdreq_block_w = !evq_empty_w &&
                         (ev_head_w[39:32] == EV_RX_PDREQ_C) &&
                         resp_claim_valid_r;

  //! TX events repack the complete claim tag into aux[19:0]:
  //! {messageType, sequenceId}. The handler compares it in one masked read.
  //! The outcome and the producer's generation ride ABOVE that tag, at bit
  //! 23 and bits 27:24, outside TXQ_MASK_C in gen_gptp_ucode.py, so the
  //! masked claim compare is untouched by either field.
  logic [39:0] txts_ev_w;
  assign txts_ev_w = {EV_TX_TS_C, 4'd0, txts_pend_gen_r, txts_pend_ok_r,
                      3'd0, txts_pend_type_r, txts_pend_seq_r};

  //! µPC entry table — matches hdl/ucode/gen_gptp_ucode.py
  logic [UPC_W_C-1:0] entry_w;
  always_comb begin : entry_table
    unique case (ev_head_w[39:32])
      EV_RX_SYNC_C:     entry_w = UPC_W_C'(16);
      EV_RX_FOLLOWUP_C: entry_w = UPC_W_C'(64);
      EV_RX_ANNOUNCE_C: entry_w = UPC_W_C'(128);
      EV_RX_PDREQ_C:    entry_w = UPC_W_C'(192);
      EV_RX_PDRESP_C:   entry_w = UPC_W_C'(256);
      EV_RX_PDRFU_C:    entry_w = UPC_W_C'(320);
      EV_RX_SIGNAL_C:   entry_w = UPC_W_C'(384);
      EV_TX_TS_C:       entry_w = UPC_W_C'(448);
      //! EV_TMR_C, and structurally every code no arm above claims.
      //! The three push sources are the parser's ev_code_o, the literal
      //! EV_TX_TS_C and the literal EV_TMR_C, and since the parser
      //! refuses an unlisted messageType at its type byte its ev_map's
      //! own default can no longer be latched (FPGA-gPTP #22), so
      //! EV_TMR_C is the only code that reaches this arm. Left as a
      //! catch-all rather than narrowed: a no-op default would need a
      //! ROM entry of its own, and the hazard is closed at the source
      default:          entry_w = UPC_W_C'(512);
    endcase
  end

  //! one pop per accepted dispatch: the µCPU acknowledges by leaving
  //! IDLE (disp_ready falls) one cycle after valid — popping again while
  //! valid is still up would clobber the preload operands mid-handshake
  //! and silently eat the second event (the bug the 44-check engine
  //! suite caught: become-master ran with a TX-timestamp event's
  //! operands and the timestamp event vanished)
  //! #94: NOT_ENABLED goes ahead of the result and the queue, so no event
  //! dispatched after an edge runs before its leg, and it skips the
  //! serializer wait: the leg builds and sends nothing, so a frame stalled
  //! on the wire cannot hold asCapable up on a disabled port
  //! #100: the announce receipt watch at the queue head (see ann_watch).
  //! A slot-2 expiry whose watch is no longer due is popped and not
  //! dispatched. An Announce received at or after a deadline still armed
  //! stays at the head while the expiry dispatches in its place.
  wire head_t2_w   = !evq_empty_w && (ev_head_w[39:32] == EV_TMR_C) &&
                     (ev_head_w[2:0] == 3'd2);
  wire t2_stale_w  = head_t2_w && !w2_due_w;
  wire ann_force_w = !evq_empty_w &&
                     (ev_head_w[39:32] == EV_RX_ANNOUNCE_C) && w2_late_w;
  logic t2_force_w;
  assign pe_pop_w   = pe_noten_r && disp_ready_w && !disp_valid_r;
  assign txts_pop_w = txts_pend_r && !pe_noten_r && disp_ready_w &&
                      ser_idle_w && !disp_valid_r;
  assign pop_w = !txts_pend_r && !pe_noten_r && !evq_empty_w &&
                 !pdreq_block_w && !ann_force_w &&
                 disp_ready_w && ser_idle_w && !disp_valid_r;
  assign t2_force_w = !txts_pend_r && !pe_noten_r && ann_force_w &&
                      ser_idle_w && disp_ready_w && !disp_valid_r;
  assign t2_take_w  = t2_force_w || (pop_w && head_t2_w && !t2_stale_w);

  logic [UPC_W_C-1:0] disp_upc_r;
  logic [63:0] disp_ev_r, disp_ts0_r;
  logic        disp_bank_r;
  logic        disp_pdreq_r;
  logic [63:0] disp_pd_cid_r;
  logic [15:0] disp_pd_pn_r;

  always_ff @(posedge clk_i) begin : dispatch
    if (!rst_n) begin
      disp_valid_r <= 1'b0;
      disp_upc_r   <= '0;
      disp_ev_r    <= '0;
      disp_ts0_r   <= '0;
      disp_bank_r  <= 1'b0;
      disp_pdreq_r <= 1'b0;
      disp_announce_r <= 1'b0;
      disp_pd_cid_r <= '0;
      disp_pd_pn_r <= '0;
      resp_stale_r <= 1'b0;
    end else begin
      if (phc_step_eff_i) resp_stale_r <= 1'b1;
      if (txts_pop_w || (pop_w && !t2_stale_w) || pe_pop_w || t2_force_w)
        disp_valid_r <= 1'b1;
      else if (!disp_ready_w)  disp_valid_r <= 1'b0;   // accepted
      if (pe_pop_w) begin
        //! the timer entry, slot 6: the table's default arm, which
        //! EV_TMR_C reaches
        disp_upc_r   <= UPC_W_C'(512);
        disp_bank_r  <= 1'b0;
        disp_pdreq_r <= 1'b0;
        disp_announce_r <= 1'b0;
        disp_ev_r    <= {24'd0, EV_TMR_C, 16'd0, 13'd0, PE_SLOT_C};
        disp_ts0_r   <= {32'd0, ms_now_w};
      end else if (t2_force_w) begin
        //! #100: the announce receipt expiry, slot 2, ahead of the
        //! Announce received at or after its deadline
        disp_upc_r   <= UPC_W_C'(512);
        disp_bank_r  <= 1'b0;
        disp_pdreq_r <= 1'b0;
        disp_announce_r <= 1'b0;
        disp_ev_r    <= {24'd0, EV_TMR_C, 16'd0, 13'd0, 3'd2};
        disp_ts0_r   <= {32'd0, ms_now_w};
      end else if (txts_pop_w) begin
        disp_upc_r  <= UPC_W_C'(448);
        disp_bank_r <= 1'b0;
        disp_pdreq_r <= 1'b0;
        disp_announce_r <= 1'b0;
        disp_ev_r   <= {24'd0, txts_ev_w};
        disp_ts0_r  <= txts_r;
      end else if (pop_w && !t2_stale_w) begin
        disp_upc_r   <= entry_w;
        disp_bank_r  <= ev_head_w[0];
        disp_pdreq_r <= (ev_head_w[39:32] == EV_RX_PDREQ_C);
        disp_announce_r <= (ev_head_w[39:32] == EV_RX_ANNOUNCE_C);
        disp_pd_cid_r <= evq_pd_ctx_r[evq_rp_r][143:80];
        disp_pd_pn_r  <= evq_pd_ctx_r[evq_rp_r][79:64];
        //! no request is dispatched while an answer is open (pdreq_block_w),
        //! so the flag stays the open answer's own
        if (ev_head_w[39:32] == EV_RX_PDREQ_C)
          resp_stale_r <= evq_stale_r[evq_rp_r] || phc_step_eff_i;
        disp_ev_r    <= {24'd0, ev_head_w};
        disp_ts0_r   <= (ev_head_w[39:32] == EV_TX_TS_C) ? txts_r
                      : (ev_head_w[39:32] == EV_TMR_C)
                          ? {32'd0, ms_now_w}
                          : (ev_head_w[39:32] == EV_RX_PDREQ_C)
                              ? evq_pd_ctx_r[evq_rp_r][63:0]
                              : rxts_bank_r[ev_head_w[0]];
      end
    end
  end

  // ------------------------------------------------------------- µCPU
  logic        st_req_w, st_we_w, st_name_w;
  logic [19:0] st_addr_w;
  logic [63:0] st_wdata_w;
  logic  [7:0] st_wstrb_w;
  logic        st_rvalid_r;
  logic [63:0] st_rdata_r;
  logic        gx_req_w;
  logic  [7:0] gx_sel_w;
  logic        gx_valid_r;
  logic [63:0] gx_data_r;
  logic        rb_we_w;
  logic  [9:0] rb_addr_w;
  logic [31:0] rb_wdata_w;
  logic  [3:0] rb_wstrb_w;
  logic        rb_ready_w;
  logic        resp_send_w;
  logic [10:0] resp_len_w;
  logic  [4:0] resp_status_w;
  logic        ucpu_tx_ready_w;
  logic [UPC_W_C-1:0] ucpu_dbg_upc_w;
  logic        ucpu_dbg_ovf_w;
  logic        ucpu_commit_w;

  KL_gptp_ucpu #(
      .UCODE_HEX_P (UCODE_HEX_P)
  ) u_ucpu (
      .clk_i              (clk_i),
      .rst_n              (rst_n),
      .disp_valid_i       (disp_valid_r),
      .disp_ready_o       (disp_ready_w),
      .disp_upc_i         (disp_upc_r),
      .disp_ev_i          (disp_ev_r),
      .disp_ts0_i         (disp_ts0_r),
      .st_req_o           (st_req_w),
      .st_we_o            (st_we_w),
      .st_name_o          (st_name_w),
      .st_addr_o          (st_addr_w),
      .st_wdata_o         (st_wdata_w),
      .st_wstrb_o         (st_wstrb_w),
      .st_ready_i         (1'b1),
      .st_rvalid_i        (st_rvalid_r),
      .st_rdata_i         (st_rdata_r),
      .st_err_i           (1'b0),
      .gx_req_o           (gx_req_w),
      .gx_sel_o           (gx_sel_w),
      .gx_valid_i         (gx_valid_r),
      .gx_data_i          (gx_data_r),
      .lock_held_i        (1'b0),
      .lock_ctlr_i        (64'd0),
      .rb_we_o            (rb_we_w),
      .rb_addr_o          (rb_addr_w),
      .rb_wdata_o         (rb_wdata_w),
      .rb_wstrb_o         (rb_wstrb_w),
      .rb_ready_i         (rb_ready_w),
      .resp_send_o        (resp_send_w),
      .resp_len_o         (resp_len_w),
      .resp_status_o      (resp_status_w),
      .tx_ready_i         (ucpu_tx_ready_w),
      .eff_commit_o       (ucpu_commit_w),
      .eff_nvm_mark_o     (eff_nvm_mark_o),
      .eff_nvm_stb_o      (eff_nvm_stb_o),
      .eff_notify_class_o (eff_notify_class_o),
      .eff_notify_stb_o   (eff_notify_stb_o),
      .busy_o             (dbg_busy_o),
      .done_o             (ucpu_done_w),
      .dbg_upc_o          (ucpu_dbg_upc_w),
      .dbg_status_o       (dbg_status_o),
      .dbg_ovf_o          (ucpu_dbg_ovf_w)
  );

  // -------------------------------------------- state port region map
  logic [63:0] pub_gm_r, pub_parent_r, pub_annq_r;
  logic [31:0] pub_flags_r, pub_pdelay_r, pub_offset_r;
  logic  [3:0] pub_path_count_r;
  logic [8*64-1:0] pub_path_r;
  //! Path state is staged directly into the raw publish bank on BTCA `take`.
  //! The wrapper samples that bank only on COMMIT, just as it already does for
  //! GM/parent. If the local vector wins, BECOME overwrites it with
  //! {thisClock} before the handler's sole COMMIT; a worse Announce never
  //! executes `take` and therefore cannot disturb the selected record. Every
  //! reset loads the self publication, thisClock and {thisClock}, and
  //! invalidates the best record below, so only a newly received Announce
  //! competes with the local vector (#82); outward wires stay gated to
  //! canonical zero while the raw GM is zero.
  //! The raw public ABI is bounded to eight entries, from entry 0.
  //! 802.1AS-2011 10.3.10.2.1 d): a present path trace TLV's pathSequence is
  //! copied to pathTrace and thisClock appended (#85). The copy keeps the
  //! received head, whichever grandmasterIdentity the Announce names (#88),
  //! and an empty pathSequence gives {thisClock}. A received path of up to
  //! seven entries publishes them and thisClock; eight or more publish the
  //! first eight received entries, which are also pathTrace's first eight.
  //! Without a TLV, d) writes nothing, so the previous pathTrace stays:
  //! {thisClock} after reset or mastership (10.3.12.1.1, 10.3.12.1.4 i)),
  //! else the last path copied from a TLV (#87).
  wire [3:0] ann_pub_count_clamped_w = (ann_pub_count_r > 8'd8)
      ? 4'd8 : ann_pub_count_r[3:0];
  wire       path_append_w = (ann_pub_count_clamped_w != 4'd8);
  wire [3:0] path_trace_count_w = ann_pub_count_clamped_w +
                                  {3'd0, path_append_w};
  //! {thisClock}: entry 0 thisClock, every other entry zero
  wire [8*64-1:0] self_path_w = {{7*64{1'b0}}, rom_clock_id_w};

  //! Policy-owned completion qualifier: remaining in-band pairs, 0..2.
  //! Separate from the exported level: a zero verdict stages completion,
  //! but the old PHC rate remains affected until its replacement is written.
  logic [1:0] phc_slew_left_r;

  //! #100: an Announce handler's nonzero slot-2 arm counts from its
  //! Announce (see ann_watch); the timer gets the time still to run
  wire        ann_anchor_w = disp_announce_r && (st_addr_w[2:0] == 3'd2) &&
                             (st_wdata_w[31:0] != 32'd0);
  wire [31:0] tmr_wr_delta_w = !ann_anchor_w ? st_wdata_w[31:0]
                             : ($signed(ann_rem_w) > 32'sd0) ? ann_rem_w
                             : 32'd1;

  // ------------------------------- #100 Follow_Up information TLV values
  //! What this plane's Follow_Up carries while it is grandmaster
  //! (802.1AS-2011 10.2.8.2.1 j) to l), 11.4.4.3.7 to 11.4.4.3.9), read
  //! by the Follow_Up leg from region 6. BECOME's PHC word-3 write is the
  //! plane's one entry into mastership (gen_gptp_ucode.py prog_become), so
  //! that write is where the grandmaster's time base changes:
  //!  - gmTimeBaseIndicator counts it. Like the clockIdentity mirror it
  //!    has no warm-reset assignment, so a mastership after a warm reset
  //!    still moves it.
  //!  - lastGmPhaseChange is clockSourcePhaseOffset (10.2.9, Figure 10-6):
  //!    this plane's time minus the grandmaster's at the last Sync it
  //!    consumed as a slave, the offset publish word 4 records, kept
  //!    whole here (pub_offset_o carries its low 32 bits). A master
  //!    publishes no offset, so it holds through the mastership. Zero
  //!    after a reset, as is the offset.
  //!  - scaledLastGmFreqChange is the frequency of the time base,
  //!    relative to the grandmaster it leaves (#107). A mastership runs on
  //!    this oscillator, so the change is the rate 0 less the slave's
  //!    estimate, which word 3 carries in its high word (prog_become).
  //!    Zero when no slave rate has been written since reset or since the
  //!    last mastership: the time base has then not left this oscillator,
  //!    or its rate before a reset is not known.
  //! A trim unit adds 2^-24 ns per clock, CLK_HZ_P * 2^-24 * 1e-9 of
  //! frequency, which the TLV scales by 2^41 (11.4.4.3.9): one unit is
  //! CLK_HZ_P * 2^17 / 1e9, here TLV_K_C / 2^16, rounded to the nearest.
  //! The product is floored ("the next smaller signed integer"). The
  //! estimate lies within RATE_PPM_C, so the change fits 25 bits and the
  //! result 31.
  localparam longint unsigned TLV_K_C =
      ((64'(CLK_HZ_P) << 33) + 64'd500_000_000) / 64'd1_000_000_000;
  /* verilator lint_off PROCASSINIT */
  logic [15:0] tlv_tbi_r = 16'd0;
  /* verilator lint_on PROCASSINIT */
  logic [31:0] pub_offset_hi_r;
  logic        slave_rate_seen_r;
  logic        tlv_mul_r;
  logic signed [24:0] tlv_dlt_r;
  logic signed [31:0] tlv_freq_r;
  wire  [63:0] tlv_off_w = {pub_offset_hi_r, pub_offset_r};
  //! lastGmPhaseChange, ScaledNs: the offset in units of 2^-16 ns
  wire  [95:0] tlv_phase_w = {{16{tlv_off_w[63]}}, tlv_off_w, 16'd0};
  wire         tlv_become_w = st_req_w && st_we_w &&
                              (st_addr_w[19:16] == 4'd4) &&
                              (st_addr_w[1:0] == 2'd3);
  //! a slave's rate write, PHC word 0 (a step's rate tail included)
  wire         tlv_rate_w = st_req_w && st_we_w &&
                            (st_addr_w[19:16] == 4'd4) &&
                            (st_addr_w[1:0] == 2'd0);
  wire signed [63:0] tlv_prod_w = 64'(tlv_dlt_r) *
                                  $signed({1'b0, TLV_K_C[31:0]});

  always_ff @(posedge clk_i) begin : tlv_become
    if (tlv_become_w) tlv_tbi_r <= tlv_tbi_r + 16'd1;
    if (!rst_n) begin
      pub_offset_hi_r   <= '0;
      slave_rate_seen_r <= 1'b0;
      tlv_mul_r         <= 1'b0;
      tlv_dlt_r         <= '0;
      tlv_freq_r        <= '0;
    end else begin
      if (st_req_w && st_we_w && (st_addr_w[19:16] == 4'd3) &&
          (st_addr_w[3:0] == 4'd4))
        pub_offset_hi_r <= st_wdata_w[63:32];
      if (tlv_rate_w) slave_rate_seen_r <= 1'b1;
      else if (tlv_become_w) slave_rate_seen_r <= 1'b0;
      tlv_mul_r <= tlv_become_w;
      if (tlv_become_w)
        tlv_dlt_r <= !slave_rate_seen_r ? 25'sd0
                   : 25'(st_wdata_w[63:32]);
      if (tlv_mul_r) tlv_freq_r <= 32'(tlv_prod_w >>> 16);
    end
  end

  logic [63:0] st_rd_mux_w;
  always_comb begin : st_read_mux
    unique case (st_addr_w[19:16])
      4'd0: begin
        if (disp_pdreq_r) begin
          unique case (st_addr_w[4:0])
            5'd0: st_rd_mux_w = {8'd0, 4'd0, 4'h2,
                                  disp_ev_r[31:16], 32'd0};
            5'd2: st_rd_mux_w = disp_pd_cid_r;
            5'd3: st_rd_mux_w = {48'd0, disp_pd_pn_r};
            default: st_rd_mux_w = bank_r[{disp_bank_r, st_addr_w[4:0]}];
          endcase
        end else if (disp_announce_r) begin
          //! Complete frozen Announce epoch at the same addresses as bank_r;
          //! fixed-vector and BMCA reads therefore cannot mix parser epochs.
          st_rd_mux_w = ann_ctx_r[st_addr_w[4:0]];
        end else begin
          st_rd_mux_w = bank_r[{disp_bank_r, st_addr_w[4:0]}];
        end
      end
      //! word 0 ingress, word 1 egress, word 2 the transmit admission
      //! credit. The credit arm is selected by addr[1] alone, so neither
      //! timestamp read moves off its original one-bit select. A disabled
      //! port has no credit, so all three initiating beats skip (#94).
      4'd1: begin
        if (st_addr_w[1])
          st_rd_mux_w = {63'd0, tx_credit_i && port_en_r};
        else
          st_rd_mux_w = st_addr_w[0] ? txts_r
                                     : rxts_bank_r[disp_bank_r];
      end
      4'd2: begin
        if ((st_addr_w[5:0] == 6'd18) && !tmr_claim_valid_r)
          st_rd_mux_w = 64'd0;
        else if ((st_addr_w[5:0] == 6'd41) && !resp_claim_valid_r)
          st_rd_mux_w = 64'd0;
        else if ((st_addr_w[5:0] == 6'd37) && !t1v_valid_r)
          st_rd_mux_w = 64'd0;
        else if ((st_addr_w[5:0] == 6'd38) && !pdwait_valid_r)
          st_rd_mux_w = 64'd0;
        else if (st_addr_w[5:0] == 6'd44)
          st_rd_mux_w = {63'd0, pdstep_r};
        else if ((st_addr_w[5:0] == 6'd12) && nr3_void_r)
          st_rd_mux_w = 64'd0;
        else if (((st_addr_w[5:0] == 6'd2) && !best_pv_valid_r) ||
                 ((st_addr_w[5:0] == 6'd3) && !best_id_valid_r) ||
                 ((st_addr_w[5:0] == 6'd20) && !best_src_valid_r))
          st_rd_mux_w = '1;
        else
          st_rd_mux_w = scratch_r[st_addr_w[5:0]];
      end
      4'd3: begin
        unique case (st_addr_w[3:0])
          4'd0: st_rd_mux_w = pub_gm_r;
          4'd1: st_rd_mux_w = pub_parent_r;
          4'd2: st_rd_mux_w = {32'd0, pub_flags_r};
          4'd3: st_rd_mux_w = {32'd0, pub_pdelay_r};
          4'd4: st_rd_mux_w = {32'd0, pub_offset_r};
          4'd5: st_rd_mux_w = pub_annq_r;
          4'd6: st_rd_mux_w = {60'd0, pub_path_count_r};
          4'd7, 4'd8, 4'd9, 4'd10, 4'd11, 4'd12, 4'd13, 4'd14:
            st_rd_mux_w = pub_path_r[64*(st_addr_w[3:0]-4'd7) +: 64];
          4'd15: st_rd_mux_w = rom_clock_id_w;
          default: st_rd_mux_w = 64'd0;
        endcase
      end
      4'd4: st_rd_mux_w = {62'd0, phc_slew_left_r};
      //! #100: the Follow_Up information TLV after cumulativeScaledRateOffset
      4'd6: begin
        unique case (st_addr_w[1:0])
          2'd0: st_rd_mux_w = {tlv_tbi_r, tlv_phase_w[95:48]};
          2'd1: st_rd_mux_w = {tlv_phase_w[47:0], tlv_freq_r[31:16]};
          default: st_rd_mux_w = {48'd0, tlv_freq_r[15:0]};
        endcase
      end
      default: st_rd_mux_w = 64'd0;
    endcase
  end

  //! Timer bootstrap: nothing arms a timer before µcode runs, and no µcode
  //! runs before an event. Arm the Pdelay cadence and Announce receipt watch
  //! once after every reset. Cold init re-arms slot 2 when slot 0 first runs;
  //! on a warm reset S_INIT skips that leg, so the hardware arm is what lets
  //! an asCapable port regain mastership and its Sync cadence.
  logic       boot_done_r;
  logic [7:0] boot_cnt_r;
  //! Boot publication (#82). The shadow consumer copies the bank only on
  //! pub_commit_o, so the self publication reset loads needs a commit too.
  //! It pulses once, on the first clock edge after release: no event can
  //! have dispatched yet, so no handler sits between staging and COMMIT.
  logic       boot_pub_pend_r, boot_pub_commit_r;
`ifndef SYNTHESIS
  //! Address 7 may change raw path state before publication, but the BTCA
  //! contest must always resolve through address 6 before any COMMIT. This
  //! assertion makes a µcode mutation that exposes the transient fatal.
  logic path_stage_pending_r;
`endif

  always_ff @(posedge clk_i) begin : st_port
    if (!rst_n) begin
      st_rvalid_r     <= 1'b0;
      st_rdata_r      <= '0;
      gx_valid_r      <= 1'b0;
      gx_data_r       <= '0;
      //! 802.1AS-2020 10.3.13.2.4 b), i): no port vector, so thisClock is
      //! the grandmaster and {thisClock} the path. Parent and flags keep
      //! their reset values.
      pub_gm_r        <= rom_clock_id_w;
      pub_parent_r    <= '0;
      pub_flags_r     <= '0;
      pub_pdelay_r    <= '0;
      pub_offset_r    <= '0;
      pub_annq_r      <= '0;
      pub_path_count_r <= 4'd1;
      pub_path_r       <= self_path_w;
      boot_done_r     <= 1'b0;
      boot_cnt_r      <= '0;
      boot_pub_pend_r   <= 1'b1;
      boot_pub_commit_r <= 1'b0;
      phc_addend_we_o <= 1'b0;
      phc_addend_o    <= '0;
      phc_step_we_o   <= 1'b0;
      phc_step_o      <= '0;
      phc_slew_active_o <= 1'b0;
      phc_slew_left_r   <= 2'd0;
      tmr_arm_we_w    <= 1'b0;
      tmr_arm_slot_w  <= '0;
      tmr_arm_delta_w <= '0;
      tmr_arm_anchor_r    <= 1'b0;
      tmr_arm_anchor_dl_r <= '0;
      tmr_claim_valid_r  <= 1'b0;
      resp_claim_valid_r <= 1'b0;
      t1v_valid_r        <= 1'b0;
      pdwait_valid_r     <= 1'b0;
      pdstep_r           <= 1'b0;
      nr3_void_r         <= 1'b0;
      best_pv_valid_r    <= 1'b0;
      best_id_valid_r    <= 1'b0;
      best_src_valid_r   <= 1'b0;
`ifndef SYNTHESIS
      path_stage_pending_r <= 1'b0;
`endif
    end else begin
      phc_addend_we_o <= 1'b0;
      phc_step_we_o   <= 1'b0;
      tmr_arm_we_w    <= 1'b0;
      tmr_arm_anchor_r <= 1'b0;
      boot_pub_commit_r <= boot_pub_pend_r;
      boot_pub_pend_r   <= 1'b0;
`ifndef SYNTHESIS
      if (local_clock_valid_r &&
          (local_clock_id_r != scratch_r[6'd25]))
        $error("PathTrace local clock mirror differs from ucode S_CID");
      if (local_clock_valid_r && (local_clock_id_r != rom_clock_id_w))
        $error("ucode S_CID differs from the ROM thisClock words");
      if (pub_commit_o && path_stage_pending_r)
        $error("PathTrace COMMIT before BTCA path contest resolved");
      if (pub_commit_o && (pub_path_count_r == 4'd0) &&
          (pub_path_r != '0))
        $error("Empty pathTrace committed with a nonzero entry");
`endif

      if (!boot_done_r) begin
        boot_cnt_r <= boot_cnt_r + 8'd1;
        if (boot_cnt_r == 8'd254) begin
          tmr_arm_we_w    <= 1'b1;
          tmr_arm_slot_w  <= 3'd2;
          tmr_arm_delta_w <= 32'd3000;
        end
        if (boot_cnt_r == 8'd255) begin
          boot_done_r     <= 1'b1;
          tmr_arm_we_w    <= 1'b1;
          tmr_arm_slot_w  <= 3'd0;
          tmr_arm_delta_w <= 32'd1200;
        end
      end

      // one-shot read completion
      st_rvalid_r <= st_req_w && !st_we_w && !st_rvalid_r;
      if (st_req_w && !st_we_w) st_rdata_r <= st_rd_mux_w;

      // writes: single-cycle, full-width (µcode contract; the byte
      // strobes exist for the base ISA's sake and are not honoured here)
      if (st_req_w && st_we_w) begin
        unique case (st_addr_w[19:16])
          4'd2: begin
            scratch_r[st_addr_w[5:0]] <= st_wdata_w;
            // Slot 25 mirrors generator S_CID.
            if (st_addr_w[5:0] == 6'd25)
              begin
                local_clock_id_r    <= st_wdata_w;
                local_clock_valid_r <= 1'b1;
              end
            // Slots mirror S_TXQ_TMR=18 and S_TXQ_RESP=41 in the generator.
            // Bit 20 is TXP_PEND_C, so a handler's zero write consumes the
            // resettable validity together with the LUTRAM claim.
            if (st_addr_w[5:0] == 6'd18)
              tmr_claim_valid_r <= st_wdata_w[20];
            if (st_addr_w[5:0] == 6'd41)
              resp_claim_valid_r <= st_wdata_w[20];
            // Slots mirror S_T1V=37 and S_PDWAIT=38 in the generator. Both
            // cells are written 0 or 1, so bit 0 of the write IS the flag
            // and carries the resettable validity with it.
            if (st_addr_w[5:0] == 6'd37)
              t1v_valid_r <= st_wdata_w[0];
            if (st_addr_w[5:0] == 6'd38)
              pdwait_valid_r <= st_wdata_w[0];
            // Slots mirror S_PDSTEP=44, written 0 or 1, and S_NR3=12. A time
            // saved while the flag stands may be from before the step.
            if (st_addr_w[5:0] == 6'd44)
              pdstep_r <= st_wdata_w[0];
            if (st_addr_w[5:0] == 6'd12)
              nr3_void_r <= pdstep_r;
            // Slots mirror S_BESTPV=2, S_BESTID=3 and S_BESTSRC=20.
            if (st_addr_w[5:0] == 6'd2)
              best_pv_valid_r <= 1'b1;
            if (st_addr_w[5:0] == 6'd3)
              best_id_valid_r <= 1'b1;
            if (st_addr_w[5:0] == 6'd20)
              best_src_valid_r <= 1'b1;
          end
          4'd3: begin
            unique case (st_addr_w[3:0])
              4'd0: pub_gm_r     <= st_wdata_w;
              4'd1: pub_parent_r <= st_wdata_w;
              4'd2: begin
                pub_flags_r <= st_wdata_w[31:0];
                //! A lapse in trustworthy measurements breaks settling
                //! qualification, but leaves the applied correction active.
                if (phc_slew_active_o &&
                    (!st_wdata_w[2] || !st_wdata_w[3]))
                  phc_slew_left_r <= 2'd2;
                //! #82: a port that stops being asCapable stops contributing
                //! its vector (802.1AS-2020 10.3.12, DISABLED). Whichever
                //! handler clears bit 2, expire the Announce receipt watch
                //! (slot 2) now; its leg then drops an elected peer. No µcode
                //! timer write can share this cycle's single state write.
                if (pub_flags_r[2] && !st_wdata_w[2]) begin
                  tmr_arm_we_w    <= 1'b1;
                  tmr_arm_slot_w  <= 3'd2;
                  tmr_arm_delta_w <= 32'd1;
                end
              end
              4'd3: pub_pdelay_r <= st_wdata_w[31:0];
              4'd4: pub_offset_r <= st_wdata_w[31:0];
              4'd5: pub_annq_r   <= st_wdata_w;
              //! Address 6 selects the already-staged best path (zero, hence
              //! no write) or overwrites it with the self-master path
              //! {thisClock} (nonzero; 10.3.12.1.4 i)). The handler has no
              //! COMMIT between address 7 and this own-vs-best contest, so
              //! raw transients are private.
              4'd6: begin
`ifndef SYNTHESIS
                path_stage_pending_r <= 1'b0;
`endif
                if (st_wdata_w[3:0] != 4'd0) begin
                  pub_path_count_r <= 4'd1;
                  pub_path_r       <= self_path_w;
                end
              end
              //! Address 7 stages the current frozen Announce payload only
              //! after BTCA `take`. With a TLV, copy every active received
              //! entry from entry 0, append thisClock (#85) and clear every
              //! inactive entry on this one edge, so a following COMMIT
              //! cannot expose parser-stale data from a prior longer
              //! PathTrace. Without one, the previous pathTrace stays (#87).
              4'd7: begin
`ifndef SYNTHESIS
                path_stage_pending_r <= 1'b1;
`endif
                if (ann_pub_present_r) begin
                  pub_path_count_r <= path_trace_count_w;
                  for (int unsigned pk = 0; pk < 8; pk++) begin
                    if (4'(pk + 1) <= ann_pub_count_clamped_w)
                      pub_path_r[64*pk +: 64] <=
                          ann_pub_path_r[64*pk +: 64];
                    else if (path_append_w &&
                             (4'(pk) == ann_pub_count_clamped_w))
                      pub_path_r[64*pk +: 64] <= rom_clock_id_w;
                    else
                      pub_path_r[64*pk +: 64] <= 64'd0;
                  end
                end
              end
              default: ;
            endcase
          end
          4'd4: begin
            unique case (st_addr_w[1:0])
              2'd0: begin
                phc_addend_we_o <= 1'b1;
                phc_addend_o    <= st_wdata_w[31:0];
                phc_slew_active_o <= (phc_slew_left_r != 2'd0);
              end
              2'd1: begin
                phc_step_we_o <= 1'b1;
                phc_step_o    <= st_wdata_w;
                //! Keep an existing level until the step's rate tail.
                phc_slew_left_r <= 2'd0;
              end
              2'd2: begin
                phc_slew_left_r <= st_wdata_w[1:0];
                if (st_wdata_w[1:0] != 2'd0)
                  phc_slew_active_o <= 1'b1;
              end
              2'd3: begin
                //! Mastership retires the slave's correction (#107): the
                //! low word, BECOME's rate 0, always applies, so the time
                //! base runs on this oscillator. The high word is the
                //! Follow_Up TLV's (tlv_become).
                phc_addend_we_o <= 1'b1;
                phc_addend_o    <= st_wdata_w[31:0];
                phc_slew_left_r   <= 2'd0;
                phc_slew_active_o <= 1'b0;
              end
            endcase
          end
          4'd5: begin
            tmr_arm_we_w    <= 1'b1;
            tmr_arm_slot_w  <= st_addr_w[2:0];
            tmr_arm_delta_w <= tmr_wr_delta_w;
            //! #100: an Announce's watch, anchored at its arrival
            tmr_arm_anchor_r    <= ann_anchor_w;
            tmr_arm_anchor_dl_r <= ann_dl_w;
          end
          default: ;
        endcase
      end

      //! #94: a disabled port owes no egress stamp. Both claims read zero
      //! while it is disabled and after, until written again, so a stamp
      //! the down link never returns cannot block a later beat, and a late
      //! one builds no companion. After the writes above, so it wins.
      if (!port_en_r) begin
        tmr_claim_valid_r  <= 1'b0;
        resp_claim_valid_r <= 1'b0;
      end

      //! Our own exchange and a step: after the writes above, so it wins.
      if (phc_step_eff_i) begin
        pdstep_r   <= 1'b1;
        nr3_void_r <= 1'b1;
      end

      // gather: atomic millisecond snapshot
      gx_valid_r <= gx_req_w && !gx_valid_r;
      if (gx_req_w) begin
        gx_data_r <= {32'd0, ms_now_w};
      end
    end
  end

  //! #94: the portEnabled level and the events its edges owe. The first
  //! sample after release is the reference, whatever its level. A later
  //! edge re-raises NOT_ENABLED; a fall withdraws an owed beat.
  always_ff @(posedge clk_i) begin : port_enable
    if (!rst_n) begin
      port_en_r   <= 1'b0;
      port_ref_r  <= 1'b0;
      pe_noten_r  <= 1'b0;
      pe_beat_r   <= 1'b0;
    end else begin
      port_en_r   <= port_enabled_i;
      port_ref_r  <= 1'b1;
      if (pe_pop_w)  pe_noten_r <= 1'b0;
      if (pe_push_w) pe_beat_r  <= 1'b0;
      if (port_ref_r && (port_enabled_i != port_en_r)) begin
        pe_noten_r <= 1'b1;
        pe_beat_r  <= port_enabled_i;
      end
    end
  end

  assign pub_gm_id_o     = pub_gm_r;
  assign pub_parent_id_o = pub_parent_r;
  //! gmPresent (#82): the µcode's bit 0 marks an elected peer; a
  //! grandmaster-capable thisClock is present whenever none is
  assign pub_flags_o     = {pub_flags_r[31:1],
                            pub_flags_r[0] | rom_gm_capable_w};
  assign pub_pdelay_ns_o = pub_pdelay_r;
  assign pub_offset_o    = pub_offset_r;
  assign pub_annq_o      = pub_annq_r;
  assign pub_path_count_o = (pub_gm_r == 64'd0) ? 4'd0
                                                 : pub_path_count_r;
  assign pub_path_o       = (pub_gm_r == 64'd0) ? '0 : pub_path_r;
  assign pub_commit_o     = ucpu_commit_w || boot_pub_commit_r;

  // ------------------------------------------------------------ TX slot
  KL_gptp_tx_slot u_txslot (
      .clk_i      (clk_i),
      .rst_n      (rst_n),
      .rb_we_i    (rb_we_w),
      .rb_addr_i  (rb_addr_w),
      .rb_wdata_i (rb_wdata_w),
      .rb_wstrb_i (rb_wstrb_w),
      .rb_ready_o (rb_ready_w),
      .send_i     (resp_send_w),
      .send_len_i (resp_len_w),
      //! #94: a disabled port starts no frame. One whose first byte still
      //! waits for ready is withdrawn, so is one SENT while disabled
      .cancel_i   (!port_en_r),
      .ser_idle_o (ser_idle_w),
      .tx_valid_o (tx_valid_o),
      .tx_data_o  (tx_data_o),
      .tx_sof_o   (tx_sof_o),
      .tx_eof_o   (tx_eof_o),
      .tx_ready_i (tx_ready_i)
  );

  assign ucpu_tx_ready_w = ser_idle_w && rb_ready_w;

  //! resp_status is engine-local bookkeeping; nothing on the wire face
  //! consumes it (a gPTP PDU carries no status field)
  logic [4:0] unused_status_w;
  assign unused_status_w = resp_status_w;
  logic unused_name_w;
  assign unused_name_w = st_name_w;
  logic [2:0] unused_strb_w;
  assign unused_strb_w = st_wstrb_w[2:0];
  logic unused_dbg_w;
  assign unused_dbg_w = ucpu_done_w ^ (^ucpu_dbg_upc_w) ^ ucpu_dbg_ovf_w;

endmodule : KL_gptp_engine
`default_nettype wire
