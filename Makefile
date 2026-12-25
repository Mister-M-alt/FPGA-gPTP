# SPDX-FileCopyrightText: 2026 Kebag Logic
# SPDX-License-Identifier: CERN-OHL-W-2.0

.PHONY: all contract tb lint docs diagrams-check parent-idiom ooc clean

all: contract tb lint docs

contract:
	python3 tb/check_phc_contract.py

tb:
	$(MAKE) -C tb/verilator/ucpu
	$(MAKE) -C tb/verilator/parser
	$(MAKE) -C tb/verilator/engine
	$(MAKE) -C tb/verilator/gaskets
	$(MAKE) -C tb/tsngen
	$(MAKE) -C bench/arty test

lint:
	verilator --lint-only -Wall -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL \
	  -Wno-UNUSEDPARAM -Wno-WIDTHEXPAND -Wno-WIDTHTRUNC \
	  --top-module KL_gptp_engine \
	  hdl/ucpu/gptp_ucpu_pkg.sv hdl/ucpu/KL_gptp_ucpu.sv \
	  hdl/wire/KL_gptp_rx_parser.sv hdl/wire/KL_gptp_tx_slot.sv \
	  hdl/common/KL_gptp_timer.sv hdl/top/KL_gptp_engine.sv
	$(MAKE) -C bench/arty lint

docs: diagrams-check
	python3 scripts/check_docs.py
	python3 scripts/check_docs.py --selftest
	python3 scripts/check_source_evidence.py
	python3 scripts/check_source_evidence.py --selftest

diagrams-check:
	python3 scripts/generate_diagrams.py --check
	python3 scripts/generate_diagrams.py --selftest

# The parent milan-fpga's C and C++ idiom gate also scans this repository,
# its gptp-processor submodule. That gate refuses a submodule that is off the
# parent's pin, so the parent's index must record this commit first. This
# target checks that and prints the step; it never edits the parent's index.
PARENT ?= ..

parent-idiom:
	@test -f "$(PARENT)/scripts/check_cpp_idiom.py" || \
	  { echo "parent-idiom: PARENT=$(PARENT) is not a milan-fpga checkout" >&2; exit 2; }
	@test "$$(cd "$(PARENT)/gptp-processor" 2>/dev/null && pwd -P)" = "$$(pwd -P)" || \
	  { echo "parent-idiom: run it in $(PARENT)/gptp-processor, not here" >&2; exit 2; }
	@test "$$(git -C "$(PARENT)" rev-parse :gptp-processor)" = "$$(git rev-parse HEAD)" || \
	  { echo "parent-idiom: stage this commit first: git -C $(PARENT) add gptp-processor" >&2; exit 2; }
	cd "$(PARENT)" && python3 scripts/check_cpp_idiom.py

ooc:
	python3 syn/ooc/check_ooc_clock.py --selftest
	syn/ooc/run.sh

clean:
	$(MAKE) -C tb/verilator/ucpu clean
	$(MAKE) -C tb/verilator/parser clean
	$(MAKE) -C tb/verilator/engine clean
	$(MAKE) -C bench/arty clean
	rm -rf syn/ooc/work
