# Standalone GPU Synthwave visualizer package.
#
# CATEGORY: `gde`, a Video Service Native App, not a game. The console judges
# the sce_sys/param.sfo that is inside the package, so the steps are ordered:
#
#   1. sfo_new + sfo_setentry          -> sce_sys/param.sfo  (identity keys)
#   2. create-gp4                      -> pkg.gp4            (file set)
#   3. sfo_setentry CATEGORY=gde       -> the sfo the packager reads
#   4. PkgTool.Core pkg_build          -> the package
#
# Step 3 is last because a GP4 generator may re-read and rewrite param.sfo and
# put `gd` back. On this toolchain's create-gp4 it does not (measured: the sfo
# md5 is unchanged across create-gp4), so the order costs nothing and shuts the
# trap for any generator that does rewrite it.
TITLE=GPU Visualizer
VERSION=1.00
TITLE_ID=GVIS00001
CONTENT_ID=IV0000-GVIS00001_00-GPUVISUALIZER000
PKGNAME=GPUVIS00001.pkg

TOOLCHAIN=$(OO_PS4_TOOLCHAIN)
SHARED_PATH=../opengnm-probe/freegnm-examples/shared
OPENGNM_PATH?=../opengnm-probe/opengnm
FREEGNM_PATH?=$(OPENGNM_PATH)
USE_OPENGNM?=1

CC=clang
LD=ld.lld
GLSLC=glslc
PSBC=psbc
MKFSELF?=$(TOOLCHAIN)/bin/linux/create-fself
MKGP4?=$(TOOLCHAIN)/bin/linux/create-gp4
PKGTOOL?=$(TOOLCHAIN)/bin/linux/PkgTool.Core

# Fixed bytes, not a key: the 0x100-byte authinfo blob carried by every package
# that has launched on this console. A `gde` package signed like a `gd` game
# installs and is then refused at launch as corrupted data.
AUTHINFO := "000000000000000000000000001C004000FF000000000080000000000000000000000000000000000000008000400040000000000000008000000000000000080040FFFF000000F000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
PAID := 0x3800000000000035

SRCS=\
	$(SHARED_PATH)/src/u/fs.c \
	$(SHARED_PATH)/src/u/utility.c \
	$(SHARED_PATH)/src/displayctx.c \
	$(SHARED_PATH)/src/memalloc.c \
	$(SHARED_PATH)/src/misc.c \
	src/main.c
OBJS=$(SRCS:%.c=%.o)
EXE=gpuvis

VERT_SRCS=\
	assets/shaders/synth.vert.glsl
FRAG_SRCS=\
	assets/misc/clear.frag.glsl \
	assets/shaders/synth.frag.glsl
VERT_SPVS=$(VERT_SRCS:%.glsl=%.spv)
VERT_PSBS=$(VERT_SPVS:%.spv=%.sb)
FRAG_SPVS=$(FRAG_SRCS:%.glsl=%.spv)
FRAG_PSBS=$(FRAG_SPVS:%.spv=%.sb)

BASE_CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -D_BSD_SOURCE \
	-DCGLM_ALL_UNALIGNED \
	-DCGLM_FORCE_LEFT_HANDED -DCGLM_FORCE_DEPTH_ZERO_TO_ONE \
	-I$(SHARED_PATH)/src
BASE_LDFLAGS=-lc -lkernel -lSceGnmDriver -lSceVideoOut -lm

ifeq ($(USE_OPENGNM),1)
OPENGNM_LIB=$(OPENGNM_PATH)/libopengnm.a
CFLAGS=$(BASE_CFLAGS) -DUSE_OPENGNM -I$(OPENGNM_PATH)/include -I$(FREEGNM_PATH)
LDFLAGS=$(BASE_LDFLAGS) $(OPENGNM_LIB)
else
CFLAGS=$(BASE_CFLAGS)
LDFLAGS=$(BASE_LDFLAGS) -lgnm
endif

ASSETS=$(VERT_PSBS) $(FRAG_PSBS)

# The toolchain's own module copies; the examples' copies are byte-identical
# and are used when this toolchain archive ships without them.
RUNTIME_MODULE_DIR?=$(TOOLCHAIN)/bin/data/modules
ifeq ($(wildcard $(RUNTIME_MODULE_DIR)/libc.prx),)
RUNTIME_MODULE_DIR=../opengnm-probe/freegnm-examples/triangle/sce_module
endif
RUNTIME_MODULES=sce_module/libc.prx sce_module/libSceFios2.prx
PKG_FILES=eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(RUNTIME_MODULES) $(ASSETS)

all: $(PKGNAME)

%.o: %.c
	$(CC) --target=x86_64-ps4-elf -fPIC -c -isysroot $(TOOLCHAIN) \
		-isystem $(TOOLCHAIN)/include $(CFLAGS) -o $@ $<

$(EXE): $(OBJS) $(if $(filter 1,$(USE_OPENGNM)),$(OPENGNM_LIB))
	$(LD) -o $@ $(OBJS) -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x \
		--eh-frame-hdr -L$(TOOLCHAIN)/lib $(LDFLAGS) $(TOOLCHAIN)/lib/crt1.o \
		$(TOOLCHAIN)/lib/crti.o $(TOOLCHAIN)/lib/crtn.o

$(OPENGNM_LIB):
	cp $(OPENGNM_PATH)/config.orbis.mak $(OPENGNM_PATH)/config.mak
	$(MAKE) -C $(OPENGNM_PATH) lib CC=clang AR=llvm-ar

%.vert.spv: %.vert.glsl
	$(GLSLC) -fshader-stage=vertex $< -o $@
%.frag.spv: %.frag.glsl
	$(GLSLC) -fshader-stage=fragment $< -o $@
%.vert.sb: %.vert.spv
	$(PSBC) -s vertex -f $< -o $@
%.frag.sb: %.frag.spv
	$(PSBC) -s fragment -f $< -o $@

eboot.bin: $(EXE)
	$(MKFSELF) -in=$(EXE) -out=$(EXE).oelf -eboot=eboot.bin \
		--paid $(PAID) --authinfo $(AUTHINFO)

sce_module:
	mkdir -p $@

sce_sys:
	mkdir -p sce_sys/about

sce_sys/icon0.png: ../opengnm-probe/freegnm-examples/triangle/sce_sys/icon0.png | sce_sys
	cp $< $@

sce_sys/about/right.sprx: ../opengnm-probe/freegnm-examples/triangle/sce_sys/about/right.sprx | sce_sys
	cp $< $@

sce_module/libc.prx: $(RUNTIME_MODULE_DIR)/libc.prx | sce_module
	cp $< $@

sce_module/libSceFios2.prx: $(RUNTIME_MODULE_DIR)/libSceFios2.prx | sce_module
	cp $< $@

# --- 1. base sfo -------------------------------------------------------------
# Written to .tmp and renamed: an interrupted build must not leave a half
# written param.sfo behind, which the console then reads as Corrupted Data.
sce_sys/param.sfo: Makefile | sce_sys
	$(PKGTOOL) sfo_new $@.tmp
	$(PKGTOOL) sfo_setentry $@.tmp APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKGTOOL) sfo_setentry $@.tmp APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKGTOOL) sfo_setentry $@.tmp ATTRIBUTE --type Integer --maxsize 18 --value 0
	$(PKGTOOL) sfo_setentry $@.tmp FORMAT --type Utf8 --maxsize 4 --value 'obs'
	$(PKGTOOL) sfo_setentry $@.tmp CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(PKGTOOL) sfo_setentry $@.tmp CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKGTOOL) sfo_setentry $@.tmp DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@.tmp SYSTEM_VER --type Integer --maxsize 4 --value 1020
	$(PKGTOOL) sfo_setentry $@.tmp TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKGTOOL) sfo_setentry $@.tmp TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKGTOOL) sfo_setentry $@.tmp VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'
	mv -f $@.tmp $@

# --- 2. the GP4 --------------------------------------------------------------
# Order-only on the sfo: the GP4 records the path, and step 3 rewrites the file
# afterwards without making this rule look stale on the next run.
pkg.gp4: $(filter-out sce_sys/param.sfo,$(PKG_FILES)) | sce_sys/param.sfo
	$(MKGP4) -out=$@ -content-id=$(CONTENT_ID) -files "$(PKG_FILES)"
	# create-gp4 only emits its default asset subdirectories; add the shader
	# directory the GPU app actually loads from.
	sed -i '/<dir targ_name="misc" \/>/a\\t\\t\\t<dir targ_name="shaders" />' $@

# --- 3. the category the package ships, after the GP4 ------------------------
sce_sys/.category-gde: pkg.gp4 sce_sys/param.sfo
	$(PKGTOOL) sfo_setentry sce_sys/param.sfo CATEGORY --type Utf8 --maxsize 4 --value 'gde'
	touch $@

# --- 4. the package ----------------------------------------------------------
$(CONTENT_ID).pkg: sce_sys/.category-gde
	$(PKGTOOL) pkg_build pkg.gp4 .

$(PKGNAME): $(CONTENT_ID).pkg
	cp $(CONTENT_ID).pkg $(PKGNAME)

clean:
	rm -f $(PKGNAME) $(CONTENT_ID).pkg pkg.gp4 sce_sys/param.sfo sce_sys/.category-gde \
		sce_sys/param.sfo.tmp eboot.bin $(EXE) $(EXE).oelf $(OBJS) \
		$(VERT_SPVS) $(FRAG_SPVS) $(VERT_PSBS) $(FRAG_PSBS) $(RUNTIME_MODULES)
