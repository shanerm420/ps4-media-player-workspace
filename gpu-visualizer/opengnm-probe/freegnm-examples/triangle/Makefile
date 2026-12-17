# Package metadata.
TITLE=FreeGNM Triangle Sample
VERSION=1.00
TITLE_ID=FGNM00000
CONTENT_ID=IV0000-FGNM00000_00-TRIANGLESAMPLE00

# Root toolchain directory
TOOLCHAIN=$(OO_PS4_TOOLCHAIN)
# Shared source files directory path
SHARED_PATH=../shared
OPENGNM_PATH?=../../opengnm
FREEGNM_PATH?=../../freegnm
USE_OPENGNM?=0

# Tools to be used
CC=clang
LD=ld.lld
GLSLC=glslc
PSBC=psbc
MKFSELF?=$(TOOLCHAIN)/bin/linux/create-fself
MKGP4?=$(TOOLCHAIN)/bin/linux/create-gp4
PKGTOOL?=$(TOOLCHAIN)/bin/linux/PkgTool.Core

# Objects to build
SRCS=\
	$(SHARED_PATH)/src/u/fs.c \
	$(SHARED_PATH)/src/u/utility.c \
	$(SHARED_PATH)/src/displayctx.c \
	$(SHARED_PATH)/src/memalloc.c \
	$(SHARED_PATH)/src/misc.c \
	src/main.c
OBJS=$(SRCS:%.c=%.o)
EXE=tri

VERT_SRCS=\
	assets/misc/tri.vert.glsl
FRAG_SRCS=\
	assets/misc/clear.frag.glsl \
	assets/misc/tri.frag.glsl
VERT_SPVS=$(VERT_SRCS:%.glsl=%.spv)
VERT_PSBS=$(VERT_SPVS:%.spv=%.sb)
FRAG_SPVS=$(FRAG_SRCS:%.glsl=%.spv)
FRAG_PSBS=$(FRAG_SPVS:%.spv=%.sb)

# Custom tools flags
# cglm needs CGLM_ALL_UNALIGNED
# because buffers that use its objects may not be aligned
BASE_CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -D_BSD_SOURCE \
	-DCGLM_ALL_UNALIGNED \
	-DCGLM_FORCE_LEFT_HANDED -DCGLM_FORCE_DEPTH_ZERO_TO_ONE \
	-I$(SHARED_PATH)/src
BASE_LDFLAGS=-lc -lkernel -lSceGnmDriver -lSceVideoOut

ifeq ($(USE_OPENGNM),1)
OPENGNM_LIB=$(OPENGNM_PATH)/libopengnm.a
CFLAGS=$(BASE_CFLAGS) -DUSE_OPENGNM -I$(OPENGNM_PATH)/include -I$(FREEGNM_PATH)
LDFLAGS=$(BASE_LDFLAGS) $(OPENGNM_LIB)
else
CFLAGS=$(BASE_CFLAGS)
LDFLAGS=$(BASE_LDFLAGS) -lgnm
endif

# Asset and module directories.
ASSETS=\
	$(VERT_PSBS) \
	$(FRAG_PSBS)
RUNTIME_MODULE_DIR?=$(TOOLCHAIN)/bin/data/modules
RUNTIME_MODULES=sce_module/libc.prx sce_module/libSceFios2.prx
PKG_FILES=eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(RUNTIME_MODULES) $(ASSETS)

all: $(CONTENT_ID).pkg

# compiler
%.o: %.c
	$(CC) --target=x86_64-ps4-elf -fPIC -c -isysroot $(TOOLCHAIN) \
		-isystem $(TOOLCHAIN)/include $(CFLAGS) -o $@ $<
# linker
$(EXE): $(OBJS) $(if $(filter 1,$(USE_OPENGNM)),$(OPENGNM_LIB))
	$(LD) -o $@ $(OBJS) -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x \
		--eh-frame-hdr -L$(TOOLCHAIN)/lib $(LDFLAGS) $(TOOLCHAIN)/lib/crt1.o \
		$(TOOLCHAIN)/lib/crti.o $(TOOLCHAIN)/lib/crtn.o

$(OPENGNM_LIB):
	cp $(OPENGNM_PATH)/config.orbis.mak $(OPENGNM_PATH)/config.mak
	$(MAKE) -C $(OPENGNM_PATH) lib

# GLSL shader compiler
%.vert.spv: %.vert.glsl
	$(GLSLC) -fshader-stage=vertex $< -o $@
%.frag.spv: %.frag.glsl
	$(GLSLC) -fshader-stage=fragment $< -o $@
# PSB/GCN shader compiler
%.vert.sb: %.vert.spv
	$(PSBC) -s vertex -f $< -o $@
%.frag.sb: %.frag.spv
	$(PSBC) -s fragment -f $< -o $@

# eboot creation
eboot.bin: $(EXE)
	$(MKFSELF) -in=$(EXE) -out=$(EXE).oelf -eboot=eboot.bin --paid 0x3800000000000011

sce_module:
	mkdir -p $@

sce_sys:
	mkdir -p sce_sys/about

sce_sys/icon0.png: ../videoout-linear/sce_sys/icon0.png | sce_sys
	cp $< $@

sce_sys/about/right.sprx: ../videoout-linear/sce_sys/about/right.sprx | sce_sys
	cp $< $@

sce_module/libc.prx: $(RUNTIME_MODULE_DIR)/libc.prx | sce_module
	cp $< $@

sce_module/libSceFios2.prx: $(RUNTIME_MODULE_DIR)/libSceFios2.prx | sce_module
	cp $< $@

sce_sys/param.sfo: Makefile | sce_sys
	$(PKGTOOL) sfo_new $@
	$(PKGTOOL) sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKGTOOL) sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKGTOOL) sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(PKGTOOL) sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKGTOOL) sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKGTOOL) sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKGTOOL) sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

pkg.gp4: $(PKG_FILES)
	$(MKGP4) -out=$@ -content-id=$(CONTENT_ID) -files "$(PKG_FILES)"

# final application package
$(CONTENT_ID).pkg: pkg.gp4
	$(PKGTOOL) pkg_build $< .

clean:
	rm -f $(CONTENT_ID).pkg pkg.gp4 sce_sys/param.sfo eboot.bin $(EXE) \
		$(EXE).oelf $(OBJS) $(VERT_SPVS) $(FRAG_SPVS) $(VERT_PSBS) $(FRAG_PSBS) \
		$(RUNTIME_MODULES)
