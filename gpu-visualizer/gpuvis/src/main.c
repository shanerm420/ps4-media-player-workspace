#include <math.h>
#include <stdalign.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef USE_OPENGNM
#include <orbis/GnmDriver.h>
#endif

#include <gnm/drawcommandbuffer.h>
#include <gnm/gpuaddr/gpuaddr.h>
#include <gnm/platform.h>

#include "u/utility.h"

#include "displayctx.h"
#include "misc.h"

#define SYN_BARS 24
#define FRAMES 3600

typedef struct {
	float bars[SYN_BARS];
	float time;
	float bass_avg;
	float mid_avg;
	float high_avg;
	float aspect;
	float padding[3];
} SynthUniforms;
_Static_assert(sizeof(SynthUniforms) == 128, "SynthUniforms must be 8 vec4s");

typedef struct {
	GnmBuffer buf;
} SynthDescSet;
_Static_assert(sizeof(SynthDescSet) == 0x10, "");

/* The psbc-built fragment shader reads its descriptor-table address as a
 * 32-bit value from PS user SGPR 2 (its PTR_INDIRECTRESOURCETABLE usage slot
 * says startregister=2, and address32_hi is 0, so the table must be below
 * 4 GB). Garlic memory is mapped above 4 GB. The 16-byte table therefore
 * lives in .bss, which the loader maps below 4 GB, and the command buffer
 * writes its pointer to user data slot 2. */
static SynthDescSet psdescset;

static float clamp01(float v) {
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static void synth_fill(SynthUniforms* u, float t) {
	/* The CPU's per-frame contract: build the 24 bar heights and publish the
	 * time. Everything sampled per pixel is derived in the fragment shader. */
	int i;
	float phrase = 0.5f + 0.5f * sinf(t * 0.55f);

	for (i = 0; i < SYN_BARS; i++) {
		float x = (float)i / (float)(SYN_BARS - 1);
		float env = 0.5f + 0.5f * sinf(t * 1.70f + x * 4.0f + 0.4f);
		float high = 0.5f + 0.5f * sinf(t * 3.90f - x * 7.0f);
		float v = clamp01(0.18f + 0.58f * env + 0.16f * phrase +
				  0.08f * high);
		u->bars[i] = 0.050f + 0.250f * (0.18f + 0.82f * v);
	}

	/* The Kaleidoscope look does not draw the bars; it drives its three
	 * bands from their averages. Thirds of the spectrum, not a filter bank:
	 * the CPU contract stays "bars + averages", nothing per-pixel. */
	{
		float bass = 0.0f;
		float mid = 0.0f;
		float high = 0.0f;

		for (i = 0; i < SYN_BARS; i++) {
			if (i < 8) {
				bass += u->bars[i];
			} else if (i < 16) {
				mid += u->bars[i];
			} else {
				high += u->bars[i];
			}
		}

		u->bass_avg = bass / 8.0f;
		u->mid_avg = mid / 8.0f;
		u->high_avg = high / 8.0f;
	}

	u->time = t;
}

int main(void) {
	MemoryAllocator garlicmem = memalloc_init(
		64 * 1024 * 1024,
		ORBIS_KERNEL_PROT_CPU_READ | ORBIS_KERNEL_PROT_CPU_RW |
			ORBIS_KERNEL_PROT_GPU_READ | ORBIS_KERNEL_PROT_GPU_WRITE,
		ORBIS_KERNEL_WC_GARLIC
	);

	printf("gpuvis: start\n");
	fflush(stdout);

	if (!initclearutility(&garlicmem)) {
		fatal("gpuvis: failed to init clear utility");
	}

	DisplayContext display = {0};
	if (!displayctx_init(&display)) {
		fatal("gpuvis: failed to init video");
	}
	printf("gpuvis: video %ux%u\n", display.screenw, display.screenh);
	fflush(stdout);

	if ((uint64_t)display.screenw * 9 != (uint64_t)display.screenh * 16) {
		fatal("gpuvis: requires a 16:9 VideoOut mode");
	}

	GnmRenderTarget fbtarget = {0};
	if (!initcolortarget(
			&fbtarget, &garlicmem, display.screenw, display.screenh,
			GNM_FMT_R8G8B8A8_SRGB, gnmGpuMode()
		)) {
		fatal("gpuvis: failed to init color render target");
	}
	if (!displayctx_setrts(&display, &fbtarget, 1)) {
		fatal("gpuvis: failed to register render target");
	}

	const size_t cmdmemsize = GNM_INDIRECT_BUFFER_MAX_BYTESIZE;
	void* cmdmem =
		memalloc_alloc(&garlicmem, cmdmemsize, GNM_ALIGNMENT_BUFFER_BYTES);
	if (!cmdmem) {
		fatal("gpuvis: failed to allocate command buffer");
	}
	GnmCommandBuffer cmdbuf = gnmCmdInit(cmdmem, cmdmemsize, NULL, NULL);

	const float clearcolor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	clearcolortarget(&cmdbuf, &fbtarget, clearcolor);
	gnmDrawCmdWaitGraphicsWrite(
		&cmdbuf, GNM_ACQUIRE_TARGET_CB0 | GNM_ACQUIRE_TARGET_DB
	);

	const GnmPrimitiveSetup primsetup = {
		.cullmode = GNM_CULL_NONE,
		.frontface = GNM_FACE_CCW,
		.frontmode = GNM_FILL_SOLID,
		.backmode = GNM_FILL_SOLID,
		.frontoffsetmode = false,
		.backoffsetmode = false,
		.vertexwindowoffsetenable = false,
		.provokemode = GNM_PROVOKINGVTX_FIRST,
		.perspectivecorrectiondisable = false,
	};
	gnmDrawCmdSetPrimitiveSetup(&cmdbuf, &primsetup);
	gnmDrawCmdSetRenderTarget(&cmdbuf, 0, &fbtarget);
	gnmDrawCmdSetRenderTargetMask(&cmdbuf, 0xf);
	setupviewport(
		&cmdbuf, 0, 0, display.screenw, display.screenh, 0.5f, 0.5f
	);

	GnmVsShader* vshader = NULL;
	GnmPsShader* pshader = NULL;
	if (!loadvshader(
			&vshader, &garlicmem, "/app0/assets/shaders/synth.vert.sb"
		)) {
		fatal("gpuvis: failed to load vertex shader");
	}
	if (!loadpshader(
			&pshader, &garlicmem, "/app0/assets/shaders/synth.frag.sb"
		)) {
		fatal("gpuvis: failed to load fragment shader");
	}
	printf(
		"gpuvis: shaders vs_inputs=%u vs_exports=%u ps_inputs=%u\n",
		vshader->numinputsemantics, vshader->numexportsemantics,
		pshader->numinputsemantics
	);

	gnmDrawCmdSetVsShader(&cmdbuf, &vshader->registers, 0);
	gnmDrawCmdSetPsShader(&cmdbuf, &pshader->registers);
	gnmDrawCmdSetPsInputUsage(
		&cmdbuf, gnmVsShaderExportSemanticTable(vshader),
		vshader->numexportsemantics, gnmPsShaderInputSemanticTable(pshader),
		pshader->numinputsemantics
	);

	SynthUniforms* uniforms = memalloc_alloc(
		&garlicmem, sizeof(SynthUniforms), GNM_ALIGNMENT_BUFFER_BYTES
	);
	if (!uniforms) {
		fatal("gpuvis: failed to allocate PS uniforms");
	}
	if ((uintptr_t)&psdescset >= (uintptr_t)0x100000000ULL) {
		fatal("gpuvis: PS descriptor table is above 4 GB");
	}
	memset(uniforms, 0, sizeof(SynthUniforms));
	/* Constant for the life of the app: displayctx_init refuses any mode that
	 * is not 16:9, so this only feeds the shader's fold correction. */
	uniforms->aspect = (float)display.screenw / (float)display.screenh;
	psdescset.buf =
		gnmCreateConstBuffer(uniforms, (uint32_t)sizeof(SynthUniforms));
	gnmDrawCmdSetPointerUserData(
		&cmdbuf, GNM_STAGE_PS, 2, &psdescset
	);

	gnmDrawCmdSetPrimitiveType(&cmdbuf, GNM_PT_TRILIST);
	gnmDrawCmdDrawIndexAuto(&cmdbuf, 3);

	uint64_t* label =
		memalloc_alloc(&garlicmem, sizeof(uint64_t), sizeof(uint64_t));
	if (!label) {
		fatal("gpuvis: failed to allocate EOP label");
	}
	gnmDrawCmdEventWriteEop(
		&cmdbuf, GNM_CACHE_FLUSH_TS, (uint64_t)label,
		GNM_DATA_SEL_SEND_DATA64, 1
	);

	void* dcbaddr = cmdbuf.beginptr;
	uint32_t dcbsize =
		(uint32_t)(cmdbuf.cmdptr - cmdbuf.beginptr) * sizeof(uint32_t);
	void* ccbaddr = NULL;
	uint32_t ccbsize = 0;

	printf("gpuvis: first frame\n");
	fflush(stdout);

	const uint64_t start = sceKernelGetProcessTime();
	int frame = 0;
	for (;;) {
		const uint64_t now = sceKernelGetProcessTime();
		const float t = (float)((now - start) / 1000000.0);
		synth_fill(uniforms, t);

		*label = 9;
		int res = sceGnmSubmitCommandBuffers(
			1, &dcbaddr, &dcbsize, &ccbaddr, &ccbsize
		);
		if (res != 0) {
			printf("gpuvis: submit failed 0x%x\n", (uint32_t)res);
			break;
		}
		while (*label != 1) {
			continue;
		}
		if (!displayctx_flip(&display, 0)) {
			printf("gpuvis: flip failed\n");
			break;
		}
		sceGnmSubmitDone();

		if (frame == 0) {
			printf("gpuvis: first frame done\n");
			fflush(stdout);
		}
		if ((frame % 60) == 0) {
			printf("gpuvis: frame %d t=%.3f\n", frame, t);
			fflush(stdout);
		}

		frame++;
		if (frame >= FRAMES) {
			break;
		}
	}

	printf("gpuvis: done frames=%d\n", frame);
	fflush(stdout);
	displayctx_destroy(&display);
	memalloc_destroy(&garlicmem);
	return 0;
}
