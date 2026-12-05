SHELL := /bin/bash
.DEFAULT_GOAL := sta
.DELETE_ON_ERROR:
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
RTL_ROOT := $(abspath $(ROOT)/../rtl)
RTL_OUT ?= $(RTL_ROOT)
HEADER ?= $(ROOT)/../src/jbfifo.h
BUILD_DIR ?= $(ROOT)/build
XLS_BIN ?= /opt/xls
YOSYS ?= $(XLS_BIN)/yosys
STA ?= $(XLS_BIN)/sta
OPENROAD ?= openroad
CLOCK_PERIOD_PS ?= 1000
IO_DELAY_PERCENT ?= 40
LIBERTY ?= $(XLS_BIN)/pdk/asap7/lib/asap7-sc7p5t_rev28_rvt-ccs_ss_SS.lib
USE_FDO ?= false
SRAM_ACCESS ?= simple
export DONT_USE_ARGS ?=

export XLS_RTL := $(RTL_ROOT)/jbfifo.sv $(RTL_OUT)/fifo_control.sv $(RTL_OUT)/ram_ports.sv $(RTL_OUT)/jbfifo_memory.sv $(RTL_ROOT)/jbfifo_sram_clock_gate.sv
export XLS_LIBERTY := $(LIBERTY)
export XLS_PERIOD_PS := $(CLOCK_PERIOD_PS)
export XLS_IO_DELAY_PERCENT := $(IO_DELAY_PERCENT)
export XLS_NETLIST := $(BUILD_DIR)/JbFifo_mapped.v
export XLS_AREA_REPORT := $(BUILD_DIR)/area.rpt

.PHONY: rtl synth sta openroad-sta
rtl:
	$(MAKE) -C "$(RTL_ROOT)" OUT="$(RTL_OUT)" HEADER="$(HEADER)" CLOCK_PERIOD_PS=$(CLOCK_PERIOD_PS) LIBERTY="$(LIBERTY)" USE_FDO=$(USE_FDO) SRAM_ACCESS=$(SRAM_ACCESS) rtl
synth: rtl
	mkdir -p "$(BUILD_DIR)"
	"$(YOSYS)" -c "$(ROOT)/synth.tcl" > "$(BUILD_DIR)/yosys.log" 2>&1 || { tail -60 "$(BUILD_DIR)/yosys.log"; exit 1; }
sta: synth
	"$(STA)" -exit "$(ROOT)/sta.tcl" > "$(BUILD_DIR)/timing.rpt" 2>&1
	cat "$(BUILD_DIR)/timing.rpt"
openroad-sta: synth
	"$(OPENROAD)" -exit "$(ROOT)/sta.tcl" > "$(BUILD_DIR)/openroad_timing.rpt" 2>&1
	cat "$(BUILD_DIR)/openroad_timing.rpt"
