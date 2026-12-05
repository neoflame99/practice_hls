SHELL := /bin/bash
.DEFAULT_GOAL := rtl
.DELETE_ON_ERROR:
.SECONDARY:
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
OUT ?= $(ROOT)
HEADER ?= $(ROOT)/../src/jbfifo.h
XLS_BIN ?= /opt/xls
XLSCC ?= $(XLS_BIN)/xlscc
OPT_MAIN ?= $(XLS_BIN)/opt_main
CODEGEN ?= $(HOME)/xls/bazel-bin/xls/tools/codegen_main
YOSYS ?= $(XLS_BIN)/yosys
STA ?= $(XLS_BIN)/sta
OPENROAD ?= openroad
CLOCK_PERIOD_PS ?= 1000
DELAY_MODEL ?= asap7_rvt
LIBERTY ?= $(XLS_BIN)/pdk/asap7/lib/asap7-sc7p5t_rev28_rvt-ccs_ss_SS.lib
USE_FDO ?= false
SRAM_ACCESS ?= simple
ifeq ($(filter $(SRAM_ACCESS),simple skid),)
$(error SRAM_ACCESS must be simple or skid)
endif
FDO_ITERATIONS ?= 2
export DONT_USE_ARGS ?=
WORK := $(OUT)/build

MEM_TYPE := $(shell python3 "$(ROOT)/memory_type.py" "$(HEADER)")
ifeq ($(MEM_TYPE),singleport)
RAM_SOURCE := jbfifo_ram_1rw.cc
RAM_CLASS := JbFifoRam1RwPorts
RAM_CONFIG := mem:1RW:request:response:write_done
MEMORY := singleport
else ifeq ($(MEM_TYPE),1R1W)
RAM_SOURCE := jbfifo_ram_1r1w.cc
RAM_CLASS := JbFifoRam1R1WPorts
RAM_CONFIG := mem:1R1W:read_request:response:write_request:write_done
MEMORY := 1r1w
else
$(error Invalid hls_mem pragma in $(HEADER))
endif

MEMORY_TEMPLATE := $(ROOT)/memory/$(MEMORY)$(if $(filter simple,$(SRAM_ACCESS)),_simple,).sv

.PHONY: rtl synth sta openroad-sta verify fdo FORCE
rtl: $(OUT)/fifo_control.sv $(OUT)/ram_ports.sv $(OUT)/jbfifo_memory.sv $(OUT)/jbfifo_top.sv

$(WORK):
	mkdir -p "$@"

$(WORK)/settings: FORCE | $(WORK)
	@printf '%s\n' '$(MEM_TYPE)' '$(SRAM_ACCESS)' '$(CLOCK_PERIOD_PS)' '$(DELAY_MODEL)' '$(USE_FDO)' '$(LIBERTY)' '$(XLSCC)' '$(OPT_MAIN)' '$(CODEGEN)' '$(YOSYS)' '$(STA)' '$(FDO_ITERATIONS)' > "$@.tmp"
	@cmp -s "$@.tmp" "$@" && rm "$@.tmp" || mv "$@.tmp" "$@"

$(WORK)/control.ir: $(ROOT)/xlscc/jbfifo_control.cc $(WORK)/settings
	cd "$(ROOT)" && "$(XLSCC)" "$<" > "$@"
$(WORK)/ram.ir: $(ROOT)/xlscc/$(RAM_SOURCE) $(HEADER) $(WORK)/settings
	cd "$(ROOT)" && "$(XLSCC)" "$<" --block_from_class=$(RAM_CLASS) --block_pb="$(WORK)/ram.block.pb" > "$@"
$(WORK)/%.opt.ir: $(WORK)/%.ir
	"$(OPT_MAIN)" "$<" > "$@"

$(OUT)/fifo_control.sv: $(WORK)/control.opt.ir $(ROOT)/Makefile
	"$(CODEGEN)" "$<" --generator=combinational --module_name=JbFifoControl --use_system_verilog=true --output_verilog_path="$@"
ifeq ($(SRAM_ACCESS),skid)
$(OUT)/ram_ports.sv: $(WORK)/ram.opt.ir $(ROOT)/Makefile
	"$(CODEGEN)" "$<" --module_name=$(RAM_CLASS) --delay_model=$(DELAY_MODEL) \
	  --clock_period_ps=$(CLOCK_PERIOD_PS) --pipeline_stages=2 \
	  --flop_inputs=false --flop_outputs=false --reset=rstn \
	  --reset_active_low=true --reset_asynchronous=true --use_system_verilog=true \
	  --ram_configurations=$(RAM_CONFIG) --use_fdo=$(USE_FDO) \
	  --alsologtostderr --vmodule=iterative_sdc_scheduler=1 \
	  --fdo_iteration_number=$(FDO_ITERATIONS) --fdo_synthesizer_name=yosys \
	  --fdo_yosys_path="$(YOSYS)" --fdo_sta_path="$(STA)" --fdo_synthesis_libraries="$(LIBERTY)" \
	  --output_schedule_path="$(WORK)/ram.schedule.textproto" \
	  --output_signature_path="$(WORK)/ram.signature.textproto" \
	  --output_verilog_path="$@" > "$(WORK)/codegen.log" 2>&1 || { cat "$(WORK)/codegen.log"; exit 1; }
else
$(OUT)/ram_ports.sv: $(WORK)/settings $(ROOT)/Makefile
	@printf '%s\n' '// Simple SRAM mode uses direct ports in JbFifoMemory.' > "$@"
	rm -f "$(WORK)/ram.ir" "$(WORK)/ram.opt.ir" "$(WORK)/ram.block.pb" "$(WORK)/ram.schedule.textproto" "$(WORK)/ram.signature.textproto" "$(WORK)/codegen.log"
endif
$(OUT)/jbfifo_memory.sv: $(MEMORY_TEMPLATE) $(WORK)/settings
	cp "$<" "$@"

$(OUT)/jbfifo_top.sv: $(ROOT)/memory/$(MEMORY)_top.sv $(WORK)/settings
	cp "$<" "$@"

synth sta openroad-sta:
	$(MAKE) -C "$(ROOT)/../syn" RTL_OUT="$(OUT)" HEADER="$(HEADER)" CLOCK_PERIOD_PS=$(CLOCK_PERIOD_PS) LIBERTY="$(LIBERTY)" USE_FDO=$(USE_FDO) SRAM_ACCESS=$(SRAM_ACCESS) YOSYS="$(YOSYS)" STA="$(STA)" OPENROAD="$(OPENROAD)" $@
fdo:
	$(MAKE) -f "$(ROOT)/Makefile" OUT="$(OUT)" HEADER="$(HEADER)" USE_FDO=true rtl
verify:
	cmake -S "$(ROOT)/../rtlveri" -B "$(WORK)/verification" -DCMAKE_BUILD_TYPE=Release -DJBFIFO_SRAM_ACCESS=$(SRAM_ACCESS) -DJBFIFO_CLOCK_PERIOD_PS=$(CLOCK_PERIOD_PS) -DJBFIFO_USE_FDO=$(USE_FDO) -DJBFIFO_SYSTEMC_HEADER="$(HEADER)"
	cmake --build "$(WORK)/verification" -j 4
	ctest --test-dir "$(WORK)/verification" --output-on-failure
