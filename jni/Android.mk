LOCAL_PATH := $(call my-dir)

# The libretro Android build-bot drives ndk-build here (it does not use the desktop
# Makefile). CORE_DIR points back at the repo root so the single source-of-truth file
# list in Makefile.common can be reused verbatim — no second copy to drift out of sync.
CORE_DIR := $(abspath $(LOCAL_PATH)/..)

include $(CLEAR_VARS)
include $(CORE_DIR)/Makefile.common

# The built-in BIOS and sound BIOS, as C array contents (the Makefile does the same)
BUILTIN_DIR := $(CORE_DIR)/obj/jni-builtin
BUILTIN_ERR := $(shell mkdir -p $(BUILTIN_DIR) && \
   od -An -v -tu1 $(CORE_DIR)/bios/gloopy_bios.bin | tr -s ' \n' ',' | sed 's/^,//' > $(BUILTIN_DIR)/builtin_bios.inc && \
   od -An -v -tu1 $(CORE_DIR)/soundbank/gloopy_soundbank.bin | tr -s ' \n' ',' | sed 's/^,//' > $(BUILTIN_DIR)/builtin_soundbank.inc || echo failed)
ifneq ($(BUILTIN_ERR),)
$(error could not prepare the built-in BIOS files)
endif

LOCAL_MODULE       := retro
LOCAL_SRC_FILES    := $(SOURCES_CXX)
LOCAL_C_INCLUDES   := $(CORE_DIR)/src $(CORE_DIR)/libretro-common/include $(BUILTIN_DIR)
# -DNDEBUG is load-bearing: the core marks unimplemented hardware with assert(0), which
# would abort the whole app; it must be compiled out of release builds (see Makefile).
LOCAL_CXXFLAGS     := -O2 -DNDEBUG -D__LIBRETRO__ -std=c++17
LOCAL_CPP_FEATURES := exceptions
LOCAL_LDFLAGS      := -Wl,--version-script=$(CORE_DIR)/link.T

include $(BUILD_SHARED_LIBRARY)
