# Copyright (c) 2026, DevKotX

# Environment Variables

## Source Vars
export MXPF_ROOT_PATH := $(CURDIR)
export MXPF_CODE_PATH := $(MXPF_ROOT_PATH)/Code
export MXPF_TEST_PATH := $(MXPF_ROOT_PATH)/Test

## Build Var
export MXPF_BIN_PATH   := $(MXPF_ROOT_PATH)/.build/bin
export MXPF_CACHE_PATH := $(MXPF_ROOT_PATH)/.build/cache

# Commands
Help:
	@echo =========================
	@echo Help: \ write make commands
	@echo Test: \ test library functions
	@echo Build: build cmake library
	@echo Clean: clear output build
	@echo =========================
Test:
Build:
Clean:
