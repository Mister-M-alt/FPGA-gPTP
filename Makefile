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
# parent's pin, so the parent's index must record this commit first. The gate
# reads the checkout, so the checkout must also be exactly that commit: no
# skip-worktree or assume-unchanged flag, an index equal to HEAD, a checkout
# equal to the index, and no C or C++ file that HEAD lacks.
#
# PARENT is resolved once, physically, and every check and the gate use only
# that path. The parent must be a worktree root that tracks the gate's two
# scripts and a .gitmodules mapping both project processors. This is a local
# convenience; the parent's CI stays the authoritative gate. The target never
# edits the parent's index; it prints the step instead.
PARENT ?= ..
export PARENT
# C and C++ files on disk but not in HEAD, untracked or ignored, are refused:
# the gate reads some of them from disk (the shared harness header).
PARENT_IDIOM_SOURCES = '*.c' '*.cc' '*.cpp' '*.h' '*.hh' '*.hpp'

parent-idiom:
	@here=$$(pwd -P); \
	parent=$$(cd -P -- "$${PARENT}" 2>/dev/null && pwd -P) || parent=; \
	no_parent() { echo "parent-idiom: PARENT is not a milan-fpga worktree root: $$1" >&2; exit 2; }; \
	[ -n "$$parent" ] || no_parent "it is not a directory"; \
	[ "$$(git -C "$$parent" rev-parse --show-toplevel 2>/dev/null)" = "$$parent" ] || \
	  no_parent "it is not the root of a Git worktree"; \
	git -C "$$parent" ls-files --error-unmatch -- scripts/check_cpp_idiom.py \
	  scripts/code_quality_scope.py .gitmodules > /dev/null 2>&1 || \
	  no_parent "it does not track the C and C++ idiom gate"; \
	for sub in gptp-processor protocol-processor; do \
	  [ "$$(git -C "$$parent" config -f .gitmodules --get "submodule.$$sub.path")" = "$$sub" ] || \
	    no_parent "its .gitmodules does not map $$sub"; \
	done; \
	[ "$$(cd -P -- "$$parent/gptp-processor" 2>/dev/null && pwd -P)" = "$$here" ] || \
	  { echo "parent-idiom: run it in the parent's gptp-processor checkout, not here" >&2; exit 2; }; \
	dirty() { echo "parent-idiom: the gate reads the checkout, so it must be exactly HEAD: $$1" >&2; exit 2; }; \
	! git ls-files -v | grep -q '^[a-zS]' || dirty "clear every skip-worktree and assume-unchanged flag"; \
	git diff --cached --quiet HEAD -- || dirty "commit or unstage every staged change"; \
	git -c core.fsmonitor=false diff --quiet -- || dirty "commit or stash every change"; \
	extra=$$( { git ls-files --others -- $(PARENT_IDIOM_SOURCES); \
	  git ls-files --others --ignored --exclude-standard -- $(PARENT_IDIOM_SOURCES); } | sort -u); \
	[ -z "$$extra" ] || { echo "parent-idiom: the gate can read C and C++ files that HEAD lacks;" \
	  "remove or move these untracked or ignored files (make clean removes build outputs):" >&2; \
	  printf '%s\n' "$$extra" | sed 's/^/  /' >&2; exit 2; }; \
	[ -z "$$(git -C "$$parent" ls-files -u -- gptp-processor)" ] || \
	  { echo "parent-idiom: the parent's gptp-processor entry is conflicted; resolve it first" >&2; exit 2; }; \
	link=$$(git -C "$$parent" ls-files -s -- gptp-processor); \
	set -- $$link; \
	[ "$$1 $$3" = "160000 0" ] && [ "$$2" = "$$(git rev-parse HEAD)" ] || \
	  { echo "parent-idiom: stage this commit first: git -C .. add gptp-processor" >&2; exit 2; }; \
	cd -P -- "$$parent" && exec python3 scripts/check_cpp_idiom.py

ooc:
	python3 syn/ooc/check_ooc_clock.py --selftest
	syn/ooc/run.sh

clean:
	$(MAKE) -C tb/verilator/ucpu clean
	$(MAKE) -C tb/verilator/parser clean
	$(MAKE) -C tb/verilator/engine clean
	$(MAKE) -C bench/arty clean
	rm -rf syn/ooc/work
