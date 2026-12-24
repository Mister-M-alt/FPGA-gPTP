# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0
"""The #109 and #120 controls of the engine mutation arm (`mutants.py`).

FPGA-gPTP #109: the stored and published link delay keeps a negative
computed value signed, floored at -NPD_HI_C; the parent's public bank
is the only clamp to 0. #120: a delay below -NPD_LO_C = -150 ns is a bad
exchange, which clears asCapable at once (Milan v1.2 4.2.6.2.7 requires
-80..0 ns to keep it); it supersedes #109's rule that a negative delay of
any magnitude is good. Each control here lists, after its issue number,
every named check it must fail. `mutants.py` runs them with the rest of
the arm.

The table lives in its own module so that the arm stays under the parent
repository's module length ratchet. It is data only.
"""

from receipt_mutants import GENERATOR

#: the floor of the stored and published delay, D = max(D, -NPD_HI_C)
FLOOR = ("    p.emit(\"ALU\", rd=RT, ra=RD_, rb=0, cnd=ALU_ADD, imm=NPD_HI_C)\n"
         "    p.emit(\"ALU\", rd=RU, ra=RT, rb=0, cnd=ALU_SAR, imm=63)\n"
         "    p.emit(\"ALU\", rd=RT, ra=RT, rb=RU, cnd=ALU_AND)\n"
         "    p.emit(\"ALU\", rd=RD_, ra=RD_, rb=RT, cnd=ALU_SUB)\n")
#: the two writes of the floored delay: the Sync path's, then the publication
USED = "    p.emit(\"WRST\", ra=RD_, imm=RG_SCR | S_PDELAY, fmt=FMT_Q)\n"
PUB = "    p.emit(\"WRST\", ra=RD_, imm=RG_PUB | 3, fmt=FMT_Q)\n"
#: the threshold verdict: bad iff D - (NPD_HI_C + 1) is not negative
VERDICT = ("    p.emit(\"ALU\", rd=RT, ra=RD_, rb=0, cnd=ALU_SUB,"
           " imm=NPD_HI_C + 1)\n"
           "    p.emit(\"ALU\", rd=RT, ra=RT, rb=0, cnd=ALU_SHR, imm=63)\n"
           "    p.emit(\"CMP\", ra=RT, rb=0, fmt=FMT_D, imm=0)\n"
           "    p.emit(\"BRS\", cnd=BRS_Z, label=\"bad\")"
           "            # D - 801 >= 0\n")
#: #120's lower test: bad iff the sign of D + NPD_LO_C is set
LOWER = ("    p.emit(\"ALU\", rd=RT, ra=RD_, rb=0, cnd=ALU_ADD, imm=NPD_LO_C)\n"
         "    p.emit(\"ALU\", rd=RT, ra=RT, rb=0, cnd=ALU_SHR, imm=63)\n"
         "    p.emit(\"CMP\", ra=RT, rb=0, fmt=FMT_D, imm=1)\n"
         "    p.emit(\"BRS\", cnd=BRS_Z, label=\"bad\")"
         "            # D + NPD_LO_C < 0\n")
#: a bad exchange restarts the asCapable ladder
LADDER = ("    p.label(\"bad\")\n"
          "    p.emit(\"WRST\", ra=0, imm=RG_SCR | S_PDOK, fmt=FMT_Q)\n")


def kept(*ds: str) -> str:
    """The asCapable checks of the trials named by `ds`, each with its
    issue number."""
    return " | ".join(f"{d}: asCapable kept" for d in ds)


def falls(*ds: str) -> str:
    """The asCapable checks of the #120 trials below the lower bound."""
    return " | ".join(f"#120 {d}: asCapable falls" for d in ds)


def published(*ds: str) -> str:
    """The publication checks of the #120 trials below the lower bound."""
    return " | ".join(f"#120 {d}: the engine publishes the used delay"
                      for d in ds)


OVER = "#109 latency constants over-stated by 200 ns"
#: the trials kept between -150 and -81 ns, which a lower bound at -80 ns, the
#: defect #109 repaired, must fail
BELOW_80 = ("#109 D -81", "#120 D -149", "#120 D -150", OVER)
EXACT = "its offset uses the delay exactly"
WIRE_MIN = "the most negative delay of the wire"

#: (name, file under hdl/, pattern, replacement, the checks it must fail);
#: a replacement of None makes the pattern a list of pairs
P109_MUTATIONS = [
    # word-neutral: the defect #109 repairs, a delay below -80 ns is a bad
    # exchange. (D + 80) u< 881 on the low 32 bits, as 1213ac5b judged it
    ("a delay below -80 ns is a bad exchange", GENERATOR,
     VERDICT,
     "    p.emit(\"ALU\", rd=RT, ra=RD_, rb=0, cnd=ALU_ADD, imm=80)\n"
     "    p.emit(\"CMP\", ra=RT, rb=0, fmt=FMT_D, imm=NPD_HI_C + 80 + 1)\n"
     "    p.emit(\"BRS\", cnd=BRS_LT, label=\"good\")\n"
     "    p.emit(\"BR\", label=\"bad\")\n",
     kept(*BELOW_80)),
    # the Sync path clamps a negative delay to 0; the publication stays
    # signed. Over-stated latency constants then leave their error in full.
    # The clamp takes the floor's words, as the ROM has no room for both;
    # every named check is on a delay the -800 ns floor leaves alone
    ("the Sync path uses a negative delay as 0", GENERATOR,
     FLOOR + USED,
     "    p.emit(\"ALU\", rd=RT, ra=RD_, rb=0, cnd=ALU_SAR, imm=63)\n"
     "    p.emit(\"ALU\", rd=RT, ra=RD_, rb=RT, cnd=ALU_AND)\n"
     "    p.emit(\"ALU\", rd=RT, ra=RD_, rb=RT, cnd=ALU_SUB)\n"
     "    p.emit(\"WRST\", ra=RT, imm=RG_SCR | S_PDELAY, fmt=FMT_Q)\n",
     f"#109 D -3: {EXACT} | #109 D -81: {EXACT} | #120 D -150: {EXACT}"
     f" | {OVER}: {EXACT}"),
    # word-neutral: the floor at 0 instead of -800, for both writes; the
    # verdict then reads 0 for every negative delay, so none is bad
    ("a negative delay is floored at 0", GENERATOR,
     FLOOR,
     FLOOR.replace("imm=NPD_HI_C)", "imm=0)"),
     f"#109 D -3: the engine publishes the used delay | #109 D -3: {EXACT}"
     f" | {OVER}: {EXACT} | {falls('D -151')}"),
    # the floor is missing: the verdict still clears asCapable, but the
    # publication carries the unfloored delay
    ("a negative delay has no floor", GENERATOR,
     FLOOR,
     "",
     published("D -801", "D -5000000", WIRE_MIN)),
    # word-neutral: the floor 1 ns short, at -799
    ("the floor is -799 ns", GENERATOR,
     FLOOR,
     FLOOR.replace("imm=NPD_HI_C)", "imm=NPD_HI_C - 1)"),
     published("D -800")),
    # word-neutral: the publication precedes the floor, so a delay below
    # -2^31 ns reaches the parent's 32-bit word with an arbitrary sign
    ("the engine publishes the unfloored delay", GENERATOR,
     FLOOR + USED + PUB,
     PUB + FLOOR + USED,
     published("D -5000000", WIRE_MIN)),
    # #120, word-neutral: the lower bound 1 ns too high, at -149
    ("the lower bound is -149 ns", GENERATOR,
     LOWER,
     LOWER.replace("imm=NPD_LO_C)", "imm=NPD_LO_C - 1)"),
     kept("#120 D -150")),
    # #120, word-neutral: the lower bound 1 ns too low, at -151
    ("the lower bound is -151 ns", GENERATOR,
     LOWER,
     LOWER.replace("imm=NPD_LO_C)", "imm=NPD_LO_C + 1)"),
     falls("D -151")),
    # #120: no lower test, the #109 rule: every negative delay is good
    ("a delay below -150 ns is a good exchange", GENERATOR,
     LOWER,
     "",
     falls("D -151", "D -263", "D -5000000", WIRE_MIN)),
    # #120, word-neutral: the lower test reads the sign arithmetically, so
    # RT is all ones, never 1, and no delay is bad
    ("the lower bound reads the sign of D + 150 arithmetically", GENERATOR,
     LOWER,
     LOWER.replace("cnd=ALU_SHR, imm=63)", "cnd=ALU_SAR, imm=63)"),
     falls("D -151", "D -800")),
    # #120: a bad exchange keeps the ladder's count, so one good exchange
    # after it restores asCapable
    ("a bad exchange keeps the asCapable ladder", GENERATOR,
     LADDER,
     "    p.label(\"bad\")\n",
     "#120 D -151: one good exchange does not restore asCapable"),
    # #120: the publication bank holds back every commit while it reads a
    # delay below -150 ns, so a consumer that samples only commits keeps
    # the old asCapable; the raw outputs still move (150 is NPD_LO_C)
    ("a delay below the lower bound is never committed",
     "top/KL_gptp_engine.sv",
     "  assign pub_commit_o     = ucpu_commit_w || boot_pub_commit_r;",
     "  assign pub_commit_o     = (ucpu_commit_w &&\n"
     "      !($signed(pub_pdelay_r) < -32'sd150)) || boot_pub_commit_r;",
     "#120 D -151: the commit publishing it clears asCapable"
     " | #120 D -263: the commit publishing it clears asCapable"),
    # #120: the commit of an accepted delay at the lower bound is held back,
    # so a consumer that samples only commits never sees -150 ns accepted
    # (150 is NPD_LO_C)
    ("the commit at the lower bound is lost", "top/KL_gptp_engine.sv",
     "  assign pub_commit_o     = ucpu_commit_w || boot_pub_commit_r;",
     "  assign pub_commit_o     = (ucpu_commit_w &&\n"
     "      !($signed(pub_pdelay_r) == -32'sd150)) || boot_pub_commit_r;",
     "#120 D -150: the commit publishing it keeps asCapable"),
    # word-neutral: the threshold boundary, both ways
    ("801 ns is a good exchange", GENERATOR,
     VERDICT,
     VERDICT.replace("imm=NPD_HI_C + 1)", "imm=NPD_HI_C + 2)"),
     "#109 D 801: asCapable falls | #109 D 801: the next Follow_Up is not"
     " used"),
    ("800 ns is a bad exchange", GENERATOR,
     VERDICT,
     VERDICT.replace("imm=NPD_HI_C + 1)", "imm=NPD_HI_C)"),
     kept("D 800")),
    # word-neutral: the verdict tests D - 801 >> 31 for zero, not its sign,
    # so a delay of 2^31 + 801 ns or more is a good exchange
    ("the verdict reads D - 801 from bit 31", GENERATOR,
     VERDICT,
     VERDICT.replace("cnd=ALU_SHR, imm=63)", "cnd=ALU_SHR, imm=31)"),
     "#109 the most positive delay of the wire: asCapable falls"
     " | #109 the most positive delay of the wire: the next Follow_Up is"
     " not used"),
]
