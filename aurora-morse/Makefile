include ../config.mk

TARGET   = aurora-morse
APP_TYPE = BOOT_SRAM

CPP_SOURCES = main.cpp

C_INCLUDES += -I$(AURORA_SDK_DIR)/include/

LIBDAISY_DIR ?= $(AURORA_SDK_DIR)/libs/libDaisy
DAISYSP_DIR  ?= $(AURORA_SDK_DIR)/libs/DaisySP

SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile
