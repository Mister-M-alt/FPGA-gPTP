# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0
"""The milan-fpga #1337 controls of the engine mutation arm (`mutants.py`).

milan-fpga #1337: t2 and t3 of our answer to a Pdelay_Req are times of one
clock only if that clock took no step between them. A count of the PHC's
steps follows t2 from the parent through the event queue to the open answer.
An answer whose result comes at another count gets no Follow_Up. Each control
here lists every named check it must fail. `mutants.py` runs them with the
rest of the arm.

The table lives in its own module so that the arm stays under the parent
repository's module length ratchet. It is data only.
"""

ENGINE = "top/KL_gptp_engine.sv"

#: a step in the middle of the exchange, and one before the request
INSIDE = "#1337 step at 100: Follow_Ups sent"
#: requests that waited: in the parent, and in the engine's event queue
PARENT = "#1337 1 steps in the parent: Follow_Ups"
QUEUED = "#1337 waiting request 1: Follow_Ups"
AFTER = "#1337 waiting request 3: Follow_Ups"

#: (name, file under hdl/, pattern, replacement, the checks it must fail)
P1337_MUTATIONS = [
    # the defect #1337 repairs: a step between t2 and t3 goes out in the answer
    ("an answer across a step is completed", ENGINE,
     "txts_pend_ok_r  <= txts_ok_i && !resp_stepped_w;",
     "txts_pend_ok_r  <= txts_ok_i;",
     f"{INSIDE} | {PARENT} | {QUEUED}"),
    # the engine's own count at the frame's first octet misses the steps that
    # fell while the parent held the frame
    ("the count is taken when the frame comes, not with its time", ENGINE,
     "rxsc_stage_r <= rx_step_cnt_i;", "rxsc_stage_r <= phc_step_cnt_r;",
     PARENT),
    # the newest frame's count instead of the one queued with the request: a
    # request after the step makes the older ones look whole
    ("the count does not wait in the event queue", ENGINE,
     "resp_step_cnt_r <= evq_pd_ctx_r[evq_rp_r][145:144];",
     "resp_step_cnt_r <= rxsc_commit_r;",
     QUEUED),
    # a count that never moves sees no step
    ("no step is counted", ENGINE,
     "if (phc_step_eff_i) phc_step_cnt_r <= phc_step_cnt_r + 2'd1;",
     "",
     f"{INSIDE} | {QUEUED}"),
    # one bit takes two steps for none
    ("the count of steps has one bit", ENGINE,
     "(resp_step_cnt_r != phc_step_cnt_r)",
     "(resp_step_cnt_r[0] != phc_step_cnt_r[0])",
     "#1337 2 steps in the parent: Follow_Ups"),
    # the count of the last answer stays: every later answer is refused
    ("the open answer keeps the last one's count", ENGINE,
     "if (ev_head_w[39:32] == EV_RX_PDREQ_C)\n"
     "          resp_step_cnt_r",
     "if (1'b0)\n"
     "          resp_step_cnt_r",
     AFTER),
]
