# config.host.mak — host build of opengnm-psbc for the probe.
# The probe needs a host SPIR-V -> PS4 shader binary compiler; this is not
# cross-compiled and does not link against OpenOrbis.

CC=clang
CXX=clang++
LD=clang++
AR=llvm-ar
# Local venv with Mako + PyYAML for Mesa's code generators.  See
# gpu-proof/opengnm-probe/HOST-BUILD.md.
PYTHON=../.venv/bin/python

OPENGNM_INCLUDE=../opengnm/include

SHARED_FLAGS=\
	-Iinclude/ \
	-Ilibpsbc/ \
	-I$(OPENGNM_INCLUDE) \
	-I../Vulkan-Headers/include \
	-I../SPIRV-Headers/include \
	-Isrc/ \
	-Isrc/amd \
	-Isrc/amd/common \
	-Isrc/amd/common/nir \
	-Isrc/amd/compiler \
	-Isrc/amd/vulkan \
	-Isrc/amd/vulkan/nir \
	-Isrc/vulkan/runtime \
	-Isrc/vulkan/runtime/bvh \
	-Isrc/vulkan/util \
	-Isrc/compiler \
	-Isrc/compiler/nir \
	-Isrc/compiler/spirv \
	-Isrc/gallium/include \
	-Isrc/mesa \
	-Isrc/mesa/main \
	-Isrc/util \
	-Icmd/psbc \
	-Iinclude/mesa \
	-D_GNU_SOURCE \
	-D_XOPEN_SOURCE=500 \
	-DUTIL_ARCH_LITTLE_ENDIAN=1 \
	-DUTIL_ARCH_BIG_ENDIAN=0 \
	-DHAVE_STRUCT_TIMESPEC=1 \
	-DHAVE_PTHREAD=1 \
	-DHAVE_SYSCONF=1

CFLAGS=-std=gnu11 -Wall -O2 -g $(SHARED_FLAGS) \
       -Wno-macro-redefined -Wno-typedef-redefinition \
       -Wno-unused-function -Wno-unused-variable \
       -Dalloca=__builtin_alloca \
       -include strings.h
CXXFLAGS=-std=c++17 -Wall -O2 -g $(SHARED_FLAGS) \
         -Wno-macro-redefined -Wno-typedef-redefinition \
         -Wno-unused-function -Wno-unused-variable \
         -Dalloca=__builtin_alloca \
         -include strings.h
LDFLAGS=-lm -lpthread -ldl
