# The rebuild - the media player itself (title id BREM00001), or a host
# rehearsal of the same drawing and the same walk.
#
#   make            console package (needs OO_PS4_TOOLCHAIN)
#   make shots      every screen to out/*.bmp, 1920x1080 and 960x540
#   make host-run   the app on a desk: dummy video, synthetic audio, a frame
#                   and the library saved into app-out/
#
# Drawing is draw.c/look.c/screens.c; the host shot harness and the app share
# them, so a frame here is the frame the console shows.

TITLE       := Ultimate PS4 Media Player
VERSION     := 2.26
PKGVER      := 226
TITLE_ID    := BREM00001
CONTENT_ID  := IV0000-BREM00001_00-ULTIMATEMEDIA000
# See the root Makefile: one field, `make CATEGORY=gde`, is the whole category
# experiment. It is not run on the player because the content id is shared, so
# a `gde` player would replace the installed `gd` player rather than coexist.
CATEGORY    ?= gd

# Where tools/bootstrap-toolchain.sh puts everything, so a fresh machine needs
# no exported variables: an explicit setting still wins, and a missing sysroot
# fails at the first compile with a path in the message.
OO_PS4_TOOLCHAIN ?= $(HOME)/openorbis/PS4Toolchain
export OO_PS4_TOOLCHAIN
export PATH := $(HOME)/.cache/ps4-toolchain/cc/bin:$(PATH)
TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
APPNAME     := player
INTDIR      := build

export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT := 1
# PkgTool.Core is .NET 6 and will not start without OpenSSL 1.1, which Ubuntu
# 24.04 does not ship; bootstrap-toolchain.sh unpacks it here.
PKG_LD ?= $(wildcard $(HOME)/openorbis/ssl11/usr/lib/x86_64-linux-gnu)
ifdef PKG_LD
PKG = env LD_LIBRARY_PATH=$(PKG_LD) $(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core
else
PKG = $(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core
endif

LIBS        := -lc -lkernel -lc++ \
               -lScePigletv2VSH -lScePrecompiledShaders \
               -lSDL2 -lSceVideoOut -lSceCommonDialog \
               -lSceUserService -lSceAudioOut -lScePad -lSceSysmodule \
               -lSceSystemService -lSceGnmDriver -lSceAvPlayer \
               -lSceNetCtl -lSceNet -lSceSsl -lSceHttp \
               -lSceAppInstUtil -lSceLncUtil -lm

UNAME_S     := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
  CC   := clang
  LD   := ld.lld
  CDIR := linux
endif
ifeq ($(UNAME_S),Darwin)
  CC   := /usr/local/opt/llvm/bin/clang
  LD   := /usr/local/opt/llvm/bin/ld.lld
  CDIR := macos
endif

STAMP_ENV   := STAMP_ROOTS=.,../src,../third_party STAMP_EXTRA=Makefile
BUILDSTAMP  := $(shell $(STAMP_ENV) python3 ../tools/buildstamp.py $(VERSION))

SRCS        := app.c draw.c look.c screens.c theme.c decor.c layers.c housekeep.c remote.c net.c json.c feed.c vlog.c bg.c \
               ../src/spectrum.c ../src/appcfg.c ../src/eq.c \
               ../src/mp3_source.c ../src/resampler.c ../src/audio_core.c \
               ../src/picture.c ../src/stb_image_impl.c ../src/subtitles.c \
               ../src/audio_out_orbis.c ../src/video_orbis.c ../src/compat.c
OBJS        := $(patsubst %.c,$(INTDIR)/%.o,$(notdir $(SRCS)))
vpath %.c . ../src ../third_party

CFLAGS      := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 \
               -Wall -Wextra -c -I. -I../src -I../third_party \
               $(BUILDSTAMP) -DULTIMATE_DIAG -DREMOTE_VERSION=$(PKGVER) \
               -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include
LDFLAGS     := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
               -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

LIBMODULES  := $(wildcard sce_module/*)
PKGFILES    := $(wildcard sce_sys/icon0.png) $(wildcard sce_sys/about/right.sprx)
STAMPFILE   := $(INTDIR)/build-id.txt

HOSTCC      ?= cc
SDL_ROOT    ?= $(HOME)/hostdeps/root
HINCS       := -I$(SDL_ROOT)/usr/include/x86_64-linux-gnu -I$(SDL_ROOT)/usr/include \
               -I. -I../src -I../third_party
HLIBS       := -L$(SDL_ROOT)/usr/lib/x86_64-linux-gnu -lSDL2 -lm -lpthread \
               -Wl,--allow-shlib-undefined
HRUNPATH    := $(SDL_ROOT)/usr/lib/x86_64-linux-gnu:$(SDL_ROOT)/usr/lib/x86_64-linux-gnu/pulseaudio
HOSTSRCS    := $(filter-out ../src/audio_out_orbis.c ../src/video_orbis.c \
                            ../src/compat.c,$(SRCS)) video_host.c

.PHONY: all clean host host-run verify shots fonts check FORCE

all: check $(CONTENT_ID).pkg

FORCE:

$(STAMPFILE): FORCE
	@mkdir -p $(INTDIR)
	@echo '$(BUILDSTAMP)' | cmp -s - $@ || echo '$(BUILDSTAMP)' > $@

check:
	@test -f app.c || { echo "app.c missing"; exit 1; }
	@test -n "$(LIBMODULES)" || { echo "sce_module/ is empty - the loader kills the app before main()"; exit 1; }

$(CONTENT_ID).pkg: pkg.gp4
	$(PKG) pkg_build $< .
	@echo "build stamp: $(BUILDSTAMP)"
	$(STAMP_ENV) python3 ../tools/check-pkg.py .

pkg.gp4: eboot.bin sce_sys/param.sfo $(LIBMODULES) $(PKGFILES)
	$(TOOLCHAIN)/bin/$(CDIR)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$^"

sce_sys/param.sfo: Makefile
	mkdir -p sce_sys/about
	$(PKG) sfo_new $@.tmp
	$(PKG) sfo_setentry $@.tmp APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKG) sfo_setentry $@.tmp APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKG) sfo_setentry $@.tmp ATTRIBUTE --type Integer --maxsize 4 --value 2
	$(PKG) sfo_setentry $@.tmp ATTRIBUTE2 --type Integer --maxsize 4 --value 0
	$(PKG) sfo_setentry $@.tmp DEV_FLAG --type Integer --maxsize 4 --value 0
	$(PKG) sfo_setentry $@.tmp PARENTAL_LEVEL --type Integer --maxsize 4 --value 1
	$(PKG) sfo_setentry $@.tmp CATEGORY --type Utf8 --maxsize 4 --value '$(CATEGORY)'
	$(PKG) sfo_setentry $@.tmp CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKG) sfo_setentry $@.tmp DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKG) sfo_setentry $@.tmp SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKG) sfo_setentry $@.tmp TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKG) sfo_setentry $@.tmp TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKG) sfo_setentry $@.tmp VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'
	mv -f $@.tmp $@

eboot.bin: $(OBJS)
	$(LD) $(OBJS) -o $(INTDIR)/$(APPNAME).elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(INTDIR)/$(APPNAME).elf \
	    -out=$(INTDIR)/$(APPNAME).oelf --eboot "eboot.bin" \
	    --paid 0x3800000000000011

$(INTDIR)/%.o: %.c $(STAMPFILE)
	@mkdir -p $(INTDIR)
	$(CC) $(CFLAGS) $< -o $@

# ---- host ----------------------------------------------------------------
host: $(HOSTSRCS) draw.h look.h model.h screens.h decor.h layers.h
	@mkdir -p $(INTDIR)
	$(HOSTCC) -O2 -std=c11 -Wall -Wextra -DAPP_HOST -DULTIMATE_DIAG \
	    $(BUILDSTAMP) $(HINCS) $(HOSTSRCS) $(HLIBS) -o $(INTDIR)/player-host

host-run: host
	rm -rf app-out
	mkdir -p app-out
	SDL_VIDEODRIVER=dummy LD_LIBRARY_PATH=$(HRUNPATH) ./$(INTDIR)/player-host
	@echo "---- files"
	@ls -l app-out

# The scripted walk: every button the pad has, every screen, one run, plus the
# play-order arithmetic the desk cannot reach because it has no audio thread.
# WALKLIB is a library to scan (default /tmp/r168lib, made by tools/host-walk.sh).
walk: host
	rm -rf app-out
	mkdir -p app-out
	APP_ROOT=$${WALKLIB:-/tmp/r168lib} R168_KEYS=1 R168_SELFTEST=1 \
	  SDL_VIDEODRIVER=dummy LD_LIBRARY_PATH=$(HRUNPATH) ./$(INTDIR)/player-host
	@grep -q "selftest: play order passed" app-out/player.log || \
	  { echo "walk: play-order self-test FAILED"; exit 1; }
	@grep -q "host: key walk complete" app-out/player.log || \
	  { echo "walk: the run stopped before the end"; exit 1; }
	@echo "walk: play order passed, every screen reached"

# Every function, asserted: each press is made through the pad's own event
# queue and the state it must leave behind is checked after it. Fails on the
# first assertion that does not hold.
verify: host
	@sh ../tools/host-walk.sh $${WALKLIB:-/tmp/r168lib} >/dev/null
	rm -rf app-out
	mkdir -p app-out
	APP_ROOT=$${WALKLIB:-/tmp/r168lib} R168_VERIFY=1 \
	  SDL_VIDEODRIVER=dummy LD_LIBRARY_PATH=$(HRUNPATH) ./$(INTDIR)/player-host; \
	  st=$$?; \
	  grep "verify:" app-out/player.log | sed 's/^.*verify: /verify: /'; \
	  test $$st -eq 0
	@grep -q "verify: the run reached the end" app-out/player.log || \
	  { echo "verify: the run stopped before the last check"; exit 1; }
	@echo "verify: every function checked"

# The rail and the pointer, on their own: click two places, walk the rail with
# the d-pad, open a place both ways. Fails unless each one really happened.
rail-test: host
	rm -rf app-out
	mkdir -p app-out
	APP_ROOT=$${WALKLIB:-/tmp/r168lib} R168_RAIL=1 \
	  SDL_VIDEODRIVER=dummy LD_LIBRARY_PATH=$(HRUNPATH) ./$(INTDIR)/player-host
	@grep -q "host: rail walk complete" app-out/player.log || \
	  { echo "rail: the run stopped before the end"; exit 1; }
	@grep -q "host: click kind=1 a=2" app-out/player.log || \
	  { echo "rail: the pointer never found the Videos row"; exit 1; }
	@grep -q "ui: rail open 2 videos" app-out/player.log || \
	  { echo "rail: a click on Videos did not open it"; exit 1; }
	@grep -q "ui: rail open 1 library" app-out/player.log || \
	  { echo "rail: a click on Music did not open it"; exit 1; }
	@grep -q "ui: rail 2" app-out/player.log || \
	  { echo "rail: the d-pad never reached Videos"; exit 1; }
	@test $$(grep -c "ui: rail open 2 videos" app-out/player.log) -ge 2 || \
	  { echo "rail: the pointer and Cross did not both open Videos"; exit 1; }
	@echo "rail: pointer and d-pad both open places"

# ---- the renderer on its own ---------------------------------------------
shots: shots-host
	@mkdir -p out
	./build/host_shot 1920 1080 out
	./build/host_shot 960 540 out

house-test: housekeep.c housekeep.h tools/test_housekeep.c
	@mkdir -p build
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -I. -I../src \
	    housekeep.c tools/test_housekeep.c -o build/test_housekeep
	./build/test_housekeep

usage-test: remote.c remote.h tools/test_usage.c
	mkdir -p build
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -I. -I../src \
	    remote.c tools/test_usage.c -o build/test_usage
	./build/test_usage build/usage-test

layers-test: draw.c theme.c decor.c layers.c tools/test_layers.c layers.h decor.h
	@mkdir -p build
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -I. -I../src \
	    draw.c theme.c decor.c layers.c tools/test_layers.c -o build/test_layers -lm
	./build/test_layers build/layers-test

shots-host: draw.c look.c screens.c decor.c layers.c theme.c host_shot.c draw.h look.h model.h screens.h decor.h layers.h theme.h
	@mkdir -p build
	$(HOSTCC) -O2 -std=c11 -Wall -Wextra -I. -I../src draw.c look.c screens.c theme.c decor.c layers.c remote.c host_shot.c \
	    -o build/host_shot -lm

fonts:
	python3 tools/bake-fonts.py /tmp/Inter.ttf --outdir .

clean:
	rm -rf $(INTDIR) app-out out/*.bmp eboot.bin pkg.gp4 $(CONTENT_ID).pkg sce_sys/param.sfo
