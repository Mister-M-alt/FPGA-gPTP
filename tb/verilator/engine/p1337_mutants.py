# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0
"""The milan-fpga #1337 and #1343 controls of the engine mutation arm (`mutants.py`).

milan-fpga #1337: t2 and t3 of our answer to a Pdelay_Req are times of one
clock only if that clock took no step between them. A flag follows t2 from
the parent through the event queue to the open answer, and any step on the
way sets it. A flagged answer gets no Follow_Up.

milan-fpga #1343: t1 and t4 of our own exchange need the same, and so does
the window of the rate ratio. The servo marks its own steps in the µcode; the
engine marks every step, also a settime by software.

Each control here lists every named check it must fail. `mutants.py` runs
them with the rest of the arm.

The table lives in its own module so that the arm stays under the parent
repository's module length ratchet. It is data only.
"""

ENGINE = "top/KL_gptp_engine.sv"

#: a step in the first octet of the request, late in it, and after it
FIRST = "#1337 step at 0: Follow_Ups sent"
BODY = "#1337 step at 60: Follow_Ups sent"
INSIDE = "#1337 step at 101: Follow_Ups sent"
#: requests that waited: in the parent, and in the engine's event queue
PARENT = "#1337 a step in the parent: Follow_Ups"
QUEUED = "#1337 waiting request 1: Follow_Ups"
AFTER = "#1337 waiting request 3: Follow_Ups"
BACK = "#1337 back to back, before the step: Follow_Ups"

#: our own exchange: settimes inside it, after it, and none
OWN = "#1343 settime at 5000: the delay stays"
LATE_T1 = "#1343 a late t1, settime at 5000: the delay"
CLEAN = "#1343 after two good exchanges: the delay is measured"
RATE = "#1343 after a new rate of the neighbor: the delay is measured"

#: (name, file under hdl/, pattern, replacement, the checks it must fail)
P1337_MUTATIONS = [
    # the defect #1337 repairs: a step between t2 and t3 goes out in the answer
    ("an answer across a step is completed", ENGINE,
     "txts_ok_i &&\n"
     "                           !((txts_type_i == MT_PDRESP_C) && resp_stale_r);",
     "txts_ok_i;",
     f"{INSIDE} | {PARENT} | {QUEUED}"),
    # what the parent says of the time it held is not heard
    ("a step while the frame waited in the parent is lost", ENGINE,
     "rxts_stage_stale_r <= rx_ts_stale_i || phc_step_eff_i;",
     "rxts_stage_stale_r <= phc_step_eff_i;",
     PARENT),
    # the parent cannot know of a step in the frame's first clock
    ("a step in the first octet's clock is lost", ENGINE,
     "rxts_stage_stale_r <= rx_ts_stale_i || phc_step_eff_i;",
     "rxts_stage_stale_r <= rx_ts_stale_i;",
     FIRST),
    ("a step while the frame comes in is lost", ENGINE,
     "        rxts_stage_stale_r  <= 1'b1;\n", "",
     BODY),
    # the next frame's first octet comes before this one is queued
    ("the event queue takes the flag of the frame coming in", ENGINE,
     "<= rxts_commit_stale_r || phc_step_eff_i;\n        if (pev_valid_w",
     "<= rxts_stage_stale_r || phc_step_eff_i;\n        if (pev_valid_w",
     BACK),
    # the parent's flag counts at the first octet only
    ("the parent's flag is read at the last octet", ENGINE,
     "rxts_commit_stale_r     <= rxts_stage_stale_r || phc_step_eff_i;",
     "rxts_commit_stale_r     <= rx_ts_stale_i || phc_step_eff_i;",
     PARENT),
    # the flag of the newest frame instead of the one queued with the request
    ("the flag does not wait in the event queue", ENGINE,
     "resp_stale_r <= evq_stale_r[evq_rp_r] || phc_step_eff_i;",
     "resp_stale_r <= rxts_commit_stale_r || phc_step_eff_i;",
     QUEUED),
    ("a step does not reach the event queue", ENGINE,
     "if (phc_step_eff_i) evq_stale_r <= '1;", "",
     QUEUED),
    ("a step does not reach the open answer", ENGINE,
     "if (phc_step_eff_i) resp_stale_r <= 1'b1;", "",
     INSIDE),
    # what a count does when it wraps: an even number of steps is none
    ("two steps undo each other", ENGINE,
     "if (phc_step_eff_i) resp_stale_r <= 1'b1;",
     "if (phc_step_eff_i) resp_stale_r <= !resp_stale_r;",
     "#1337 4 steps in one exchange: Follow_Ups"),
    # the flag of the last answer stays: every later answer is refused
    ("the open answer keeps the last one's flag", ENGINE,
     "if (ev_head_w[39:32] == EV_RX_PDREQ_C)\n"
     "          resp_stale_r",
     "if (1'b0)\n"
     "          resp_stale_r",
     AFTER),

    # milan-fpga #1343: the defect it repairs: the µcode's mark alone, which
    # no settime by software sets
    ("a settime does not mark our own exchange", ENGINE,
     "        pdstep_r   <= 1'b1;\n", "",
     f"{OWN} | {LATE_T1}"),
    ("the mark outlives its exchange", ENGINE,
     "pdstep_r <= st_wdata_w[0];", "pdstep_r <= 1'b1;",
     CLEAN),
    # the next window reaches back over the step
    ("a settime does not end the rate window", ENGINE,
     "        nr3_void_r <= 1'b1;\n", "",
     "#1343 after a settime at 20268: the delay is measured"),
    # a step between the mark's reading and the saving of the pair
    ("a pair from before the step starts a rate window", ENGINE,
     "nr3_void_r <= pdstep_r;", "nr3_void_r <= 1'b0;",
     "#1343 after a settime at 20412: the delay is measured"),
    # the one clock in which the pair is saved
    ("a settime loses against the saving of the pair", ENGINE,
     "        nr3_void_r <= 1'b1;\n",
     "        if (!(st_we_w && (st_addr_w[5:0] == 6'd12))) nr3_void_r <= 1'b1;\n",
     "#1343 after a settime at 20426: the delay is measured"),
    ("no rate window ever starts again", ENGINE,
     "nr3_void_r <= pdstep_r;", "nr3_void_r <= nr3_void_r;",
     RATE),
]
