.DEFAULT_GOAL := sta

XLS_BIN ?= $(if $(XLS_HOME),$(XLS_HOME),/opt/xls)
YOSYS ?= $(XLS_BIN)/yosys
STA ?= $(XLS_BIN)/sta
BUILD_DIR ?= build
LIBERTY ?= $(XLS_BIN)/pdk/asap7/lib/asap7-sc7p5t_rev28_lvt-ccs_ss_SS.lib

# Nominal periods in ps and factors from rtl/constraint/const_asyncfifo.md.
export WCLK_NOMINAL_PS ?= 1000
export RCLK_NOMINAL_PS ?= 800
export DERATING_FACTOR ?= 0.7
export IN_DELAY_FACTOR ?= 0.35
export OUT_DELAY_FACTOR ?= 0.35

export ASYNCFIFO_LIBERTY := $(abspath $(LIBERTY))
export ASYNCFIFO_NETLIST := $(abspath $(BUILD_DIR)/AsyncFifo_mapped.v)
export ASYNCFIFO_AREA := $(abspath $(BUILD_DIR)/area.rpt)
export ASYNCFIFO_RTL := ../rtl/AsyncFifo.sv

.PHONY: rtl synth sta
rtl:
	$(MAKE) -C ../rtl

synth: rtl
	mkdir -p "$(BUILD_DIR)"
	"$(YOSYS)" -c synth.tcl > "$(BUILD_DIR)/yosys.log" 2>&1 || { tail -60 "$(BUILD_DIR)/yosys.log"; exit 1; }

sta: synth
	"$(STA)" -exit sta.tcl > "$(BUILD_DIR)/timing.rpt" 2>&1 || { cat "$(BUILD_DIR)/timing.rpt"; exit 1; }
