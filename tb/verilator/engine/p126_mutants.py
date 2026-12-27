# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0
"""The #126 controls of the engine mutation arm (`mutants.py`).

FPGA-gPTP #126: a neighborRateRatio further from 1 than two sound clocks can
be is a step of the neighbor's clock. Its exchange is a lost response: the
last good ratio and delay stay, the next window starts after the step, and a
neighbor whose ratio stays outside loses asCapable at the fifth exchange.
Each control here lists, after its issue number, every named check it must
fail. `mutants.py` runs them with the rest of the arm.

The table lives in its own module so that the arm stays under the parent
repository's module length ratchet. It is data only.
"""

from receipt_mutants import GENERATOR

#: this pair opens the next window, before anything judges its ratio
SAVE = ("    p.emit(\"WRST\", ra=RC, imm=RG_SCR | S_NR3, fmt=FMT_Q)\n"
        "    p.emit(\"WRST\", ra=RD_, imm=RG_SCR | S_NR4, fmt=FMT_Q)\n")
#: a ratio outside the band ends the exchange
LOST = ("    p.emit(\"END\")"
        "                                    # a step: lost\n")
#: where an exchange that is not lost goes on
NO_RATIO = "    p.label(\"no_ratio\")\n"
#: the band, and the assertion that derives it
SHIFT = "NRR_SHIFT_C = 20\n"
DERIVED = "assert ((1 << (NRR_SHIFT_C - 2)) * 1_000_000_000 >> 30) <"
UNCHECKED = "assert True or ((1 << (NRR_SHIFT_C - 2)) * 1_000_000_000 >> 30) <"

HELD = ": asCapable stands in every commit"
TRUE = ": every published delay is the true one"
FIFTH = ("#126 a neighbor at 600 ppm: asCapable is clear at the fifth"
         " | #126 a neighbor at -600 ppm: asCapable is clear at the fifth")


def steps(check: str, answer: str = "10000 us") -> str:
    """`check` of the 1 s steps, both ways, between exchanges and inside
    one, answered after `answer`."""
    return " | ".join(
        f"#126 step {way}1000000 us {where}, answer in {answer}{check}"
        for way in ("", "-") for where in ("between exchanges",
                                           "inside an exchange"))


#: (name, file under hdl/, pattern, replacement, the checks it must fail);
#: a replacement of None makes the pattern a list of pairs
P126_MUTATIONS = [
    # the defect #126 repairs: every ratio is taken
    ("a step of the neighbor's clock is taken as a rate", GENERATOR,
     LOST, "    p.emit(\"BR\", label=\"a_ratio\")\n",
     f"{steps(HELD)} | {steps(TRUE)}"),
    # the exchange is judged with the last good ratio instead of lost: a
    # clock that stays wrong keeps asCapable for ever
    ("a refused ratio still completes its exchange", GENERATOR,
     LOST, "    p.emit(\"BR\", label=\"no_ratio\")\n", FIFTH),
    # a refused ratio is a bad exchange: asCapable falls at the first step
    ("a refused ratio clears asCapable at once", GENERATOR,
     LOST, "    p.emit(\"BR\", label=\"bad\")\n", steps(HELD)),
    # a refused exchange must leave the last good ratio and delay alone
    ("a refused ratio clears the last good ratio", GENERATOR,
     LOST, "    p.emit(\"WRST\", ra=0, imm=RG_SCR | S_NRR, fmt=FMT_Q)\n" + LOST,
     "#126 the kept ratio: its delay is the true one"),
    ("a refused ratio is stored all the same", GENERATOR,
     LOST, "    p.emit(\"WRST\", ra=RV, imm=RG_SCR | S_NRR, fmt=FMT_Q)\n" + LOST,
     "#126 the kept ratio: its delay is the true one"),
    ("a refused ratio clears the delay the Sync path uses", GENERATOR,
     LOST,
     "    p.emit(\"WRST\", ra=0, imm=RG_SCR | S_PDELAY, fmt=FMT_Q)\n" + LOST,
     "#126 the kept delay: the offset uses it"),
    # the window keeps its start from before the step, so the next ratios hold
    # the step as well: more exchanges are lost than the one of the step
    ("the window does not start again after a step", GENERATOR,
     [(SAVE, ""), (NO_RATIO, NO_RATIO + SAVE)], None,
     "#126 step 10000 us between exchanges, answer in 10000 us" + HELD),
    # half the band refuses a neighbor two sound clocks can have
    ("the ratio band is 244 ppm", GENERATOR,
     [(SHIFT, "NRR_SHIFT_C = 19\n"), (DERIVED, UNCHECKED)], None,
     f"#126 a neighbor at 400 ppm{HELD} | #126 a neighbor at -400 ppm{HELD}"),
    # twice the band takes a rate no sound clock has
    ("the ratio band is 977 ppm", GENERATOR,
     [(SHIFT, "NRR_SHIFT_C = 21\n"), (DERIVED, UNCHECKED)], None, FIFTH),
]
