# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0
"""The #116 controls of the engine mutation arm (`mutants.py`).

FPGA-gPTP #116: an Announce reserves the engine's one frozen Announce
context with its word-8 write, one clock after its priority2 octet (frame
octet 66). A frame cut to 67 octets ends one clock before that write, a
frame cut to 68 octets on the same clock. The parser refuses both, so only
the release countdown armed at the frame's EOF can free the context;
otherwise every later Announce is dropped and BMCA never adopts a better
master (802.1AS-2011 10.3.10.2.1, 10.3.11). The other side of the same
condition is pinned too: a chaser, a frame that started while the context
was owned, must not arm a release, or the next Announce is captured over an
owner still queued and commits as well. Each control here lists, after its
issue number, every named check it must fail. `mutants.py` runs them with
the rest of the arm.

The table lives in its own module so that the arm stays under the parent
repository's module length ratchet. It is data only.
"""

ENGINE = "top/KL_gptp_engine.sv"
#: the EOF arm of the release countdown, on every captured frame since #116
ARM = ("        if (ann_frame_capture_r)\n"
       "          ann_fin_wait_r <= 3'd3;\n")
#: the word-8 write, the reservation, as the engine sees it
W8 = "(bank_we_w && (bank_addr_w == 5'd8))"


def lost(*cases: str) -> str:
    """The checks of the 8q cases named by `cases` that a context left
    reserved fails: the better master's whole Announce is dropped, so it
    is not adopted."""
    return " | ".join(f"#116 {c}: {check}" for c in cases
                      for check in ("adopted", "the engine drops no Announce"))


#: (name, file under hdl/, pattern, replacement, the checks it must fail)
P116_MUTATIONS = [
    # the defect #116 repairs: the countdown is armed only if the context is
    # already reserved at EOF, which neither cut frame's is
    ("the release countdown waits for a reserved context", ENGINE,
     ARM, ARM.replace("if (ann_frame_capture_r)",
                      "if (ann_ctx_busy_r && ann_frame_capture_r)"),
     lost("67 octets")),
    # the half that writes one clock after EOF: 67 octets stay reserved
    ("the release countdown misses a reservation after its EOF", ENGINE,
     ARM, ARM.replace("if (ann_frame_capture_r)",
                      f"if ((ann_ctx_busy_r || {W8}) && ann_frame_capture_r)"),
     lost("67 octets")),
    # the half that writes on the EOF clock: 68 octets stay reserved
    ("the release countdown misses a reservation on its EOF clock", ENGINE,
     ARM, ARM.replace("if (ann_frame_capture_r)",
                      f"if (ann_frame_capture_r && !{W8})"),
     lost("68 octets")),
    # over-release: a chaser's EOF arms the release too, so the late Announce
    # behind it is captured over the queued owner's context and commits
    ("the release countdown arms on every EOF", ENGINE,
     ARM, ARM.replace("if (ann_frame_capture_r)", "if (1'b1)"),
     " | ".join(f"#116 a chaser, then a late Announce: {check}" for check in (
         "both are counted drops", "the owner is adopted",
         "the late one never commits"))),
]
