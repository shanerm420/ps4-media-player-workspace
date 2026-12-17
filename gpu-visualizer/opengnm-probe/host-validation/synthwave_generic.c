/* synthwave_generic.c — host command-stream probe for the GPU Synthwave app.
 *
 * This is not the PS4 binary. It reproduces the app's clear pass and its
 * full-screen Synthwave draw against OPENGNM_GENERIC, using the actual
 * opengnm-psbc shader binaries, and dumps the exact PM4 stream for independent
 * validation.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compat/freegnm.h"
#include "gnm.h"
#include "gnm_commandbuffer.h"
#include "gnm_drawcommandbuffer.h"
#include "gnm_helpers.h"
#include "gnm_rendertarget.h"
#include "gnm_types.h"
#include "platform.h"
#include "pm4/sid.h"

#define CMD_DWORDS (1024u * 1024u)
#define FB_WIDTH 1920u
#define FB_HEIGHT 1080u
#define SYN_BARS 24

typedef struct {
	float bars[SYN_BARS];
	float time;
	float bass_avg;
	float mid_avg;
	float high_avg;
	float aspect;
	float padding[3];
} SynthUniforms;
_Static_assert(sizeof(SynthUniforms) == 128, "");

typedef struct {
	GnmBuffer buf;
} DescSet;
_Static_assert(sizeof(DescSet) == 0x10, "");

static uint32_t s_cmdbuf[CMD_DWORDS] __attribute__((aligned(4096)));
static uint64_t s_eop_label __attribute__((aligned(8)));
static SynthUniforms s_uniforms __attribute__((aligned(16)));
static DescSet s_synthdesc;
static DescSet s_cleardesc;
static float s_clearcolor[4] = {0.0f, 0.0f, 0.0f, 1.0f};

static uint32_t pkt_type(uint32_t h) { return (h >> 30) & 3u; }
static uint32_t pkt_count(uint32_t h) { return (h >> 16) & 0x3fffu; }
static uint32_t pkt3_opcode(uint32_t h) { return (h >> 8) & 0xffu; }

static int read_file(const char* path, void** out, size_t* outsize) {
	FILE* f = fopen(path, "rb");
	long len;
	if (!f) {
		fprintf(stderr, "open %s: %s\n", path, strerror(errno));
		return 1;
	}
	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return 1;
	}
	len = ftell(f);
	if (len <= 0 || fseek(f, 0, SEEK_SET) != 0) {
		fclose(f);
		return 1;
	}
	void* data = malloc((size_t)len);
	if (!data) {
		fclose(f);
		return 1;
	}
	if (fread(data, 1, (size_t)len, f) != (size_t)len) {
		free(data);
		fclose(f);
		return 1;
	}
	fclose(f);
	*out = data;
	*outsize = (size_t)len;
	return 0;
}

static int load_shader(
	const char* path, void** data, size_t* datasize, GnmShaderMetadata* md
) {
	if (read_file(path, data, datasize) != 0) {
		return 1;
	}
	if (sceGnmShaderBinaryGetMetadata(*data, *datasize, md) != GNM_ERROR_OK) {
		fprintf(stderr, "shader metadata failed for %s\n", path);
		free(*data);
		return 1;
	}
	return 0;
}

static int dump_and_check(const GnmCommandBuffer* cmd) {
	const uint32_t* p = cmd->beginptr;
	const uint32_t* end = cmd->cmdptr;
	uint32_t draw_count = 0;
	uint32_t packet_count = 0;
	FILE* raw = fopen("scratch/synthwave-generic.pm4", "wb");
	FILE* txt = fopen("scratch/synthwave-generic-pm4.txt", "w");
	if (!raw || !txt) {
		perror("open output");
		if (raw) fclose(raw);
		if (txt) fclose(txt);
		return 1;
	}
	fprintf(txt, "# OPENGNM_GENERIC Synthwave PM4 stream\n");
	fprintf(txt, "# command dwords: %" PRIu32 "\n",
		(uint32_t)(end - p));
	fwrite(p, sizeof(uint32_t), (size_t)(end - p), raw);

	while (p < end) {
		const uint32_t h = p[0];
		if (pkt_type(h) != 3u) {
			fprintf(txt, "%04" PRIu32 ": non-type-3 header 0x%08" PRIx32 "\n",
				(uint32_t)(p - cmd->beginptr), h);
			break;
		}
		const uint32_t op = pkt3_opcode(h);
		const uint32_t cnt = pkt_count(h);
		const uint32_t size = cnt + 2u;
		if (p + size > end) {
			fprintf(txt, "truncated opcode 0x%02" PRIx32 "\n", op);
			break;
		}
		fprintf(txt, "%04" PRIu32 ": opcode 0x%02" PRIx32
			" count %" PRIu32 " size %" PRIu32, 
			(uint32_t)(p - cmd->beginptr), op, cnt, size);
		for (uint32_t i = 0; i < cnt; ++i) {
			fprintf(txt, " %08" PRIx32, p[1 + i]);
		}
		fprintf(txt, "\n");
		if (op == PKT3_DRAW_INDEX_AUTO) {
			++draw_count;
			if (p[2] != 2u || p[1] != 3u) {
				fprintf(txt, "  bad DRAW_INDEX_AUTO count=%" PRIu32
					" initiator=%" PRIu32 "\n", p[1], p[2]);
				fclose(raw); fclose(txt);
				return 1;
			}
		}
		++packet_count;
		p += size;
	}

	fprintf(txt, "# packets: %" PRIu32 " draws: %" PRIu32 "\n",
		packet_count, draw_count);
	fclose(raw);
	fclose(txt);

	printf("PM4 bytes: %zu\n", (size_t)(end - cmd->beginptr) * 4);
	printf("PM4 dwords: %" PRIu32 "\n", (uint32_t)(end - cmd->beginptr));
	printf("PM4 packets: %" PRIu32 "\n", packet_count);
	printf("DRAW_INDEX_AUTO count: %" PRIu32 "\n", draw_count);
	if (draw_count != 2) {
		fprintf(stderr, "expected clear + synth draws, got %" PRIu32 "\n",
			draw_count);
		return 1;
	}
	return 0;
}

int main(void) {
	GnmPlatParams params = {.gpumode = GNM_GPU_BASE};
	sceGnmPlatInit(&params);

	void* vdata = NULL;
	void* pdata = NULL;
	void* cdata = NULL;
	size_t vsize = 0;
	size_t psize = 0;
	size_t csize = 0;
	GnmShaderMetadata vmd;
	GnmShaderMetadata pmd;
	GnmShaderMetadata cmd;
	if (load_shader(
			"gpu-proof/gpuvis/assets/shaders/synth.vert.sb",
			&vdata, &vsize, &vmd
		) ||
	    load_shader(
			"gpu-proof/gpuvis/assets/shaders/synth.frag.sb",
			&pdata, &psize, &pmd
		) ||
	    load_shader(
			"gpu-proof/gpuvis/assets/misc/clear.frag.sb",
			&cdata, &csize, &cmd
		)) {
		return 1;
	}
	if (vmd.type != GNM_SHADER_VERTEX || pmd.type != GNM_SHADER_PIXEL ||
	    cmd.type != GNM_SHADER_PIXEL) {
		fprintf(stderr, "unexpected shader types\n");
		return 1;
	}

	const GnmVsShader* vs = (const GnmVsShader*)vmd.stage;
	const GnmPsShader* ps = (const GnmPsShader*)pmd.stage;
	const GnmPsShader* clearps = (const GnmPsShader*)cmd.stage;

	GnmVsStageRegisters vsregs = vs->registers;
	GnmPsStageRegisters psregs = ps->registers;
	GnmPsStageRegisters clearregs = clearps->registers;
	sceGnmVsRegsSetAddress(&vsregs, (void*)vmd.shadercode);
	sceGnmPsRegsSetAddress(&psregs, (void*)pmd.shadercode);
	sceGnmPsRegsSetAddress(&clearregs, (void*)cmd.shadercode);

	GnmRenderTarget rt = {0};
	GnmRenderTargetCreateInfo ci = {0};
	ci.colorfmt = GNM_FMT_R8G8B8A8_SRGB;
	ci.width = FB_WIDTH;
	ci.height = FB_HEIGHT;
	ci.numslices = 1;
	ci.numsamples = 1;
	ci.numfragments = 1;
	ci.colortilemodehint = GNM_TM_DISPLAY_2D_THIN;
	ci.mingpumode = GNM_GPU_BASE;
	if (sceGnmCreateRenderTarget(&rt, &ci) != GNM_ERROR_OK) {
		fprintf(stderr, "sceGnmCreateRenderTarget failed\n");
		return 1;
	}
	void* fbmem = aligned_alloc(256, (size_t)FB_WIDTH * FB_HEIGHT * 4);
	if (!fbmem) {
		perror("aligned_alloc");
		return 1;
	}
	sceGnmRtSetBaseAddr(&rt, fbmem);

	GnmCommandBuffer cmdbuf =
		gnmCmdInit(s_cmdbuf, sizeof(s_cmdbuf), NULL, NULL);
	gnmDrawCmdSetPrimitiveSetup(
		&cmdbuf,
		&(GnmPrimitiveSetup){
			.cullmode = GNM_CULL_NONE,
			.frontface = GNM_FACE_CCW,
			.frontmode = GNM_FILL_SOLID,
			.backmode = GNM_FILL_SOLID,
			.frontoffsetmode = false,
			.backoffsetmode = false,
			.vertexwindowoffsetenable = false,
			.provokemode = GNM_PROVOKINGVTX_FIRST,
			.perspectivecorrectiondisable = false,
		});
	gnmDrawCmdSetViewport(
		&cmdbuf, 0,
		&(GnmSetViewportInfo){
			.dmin = 0.0f, .dmax = 1.0f,
			.scale = {(float)FB_WIDTH * 0.5f, -(float)FB_HEIGHT * 0.5f, 0.5f},
			.offset = {(float)FB_WIDTH * 0.5f, (float)FB_HEIGHT * 0.5f, 0.5f},
		});
	gnmDrawCmdSetRenderTarget(&cmdbuf, 0, &rt);
	gnmDrawCmdSetRenderTargetMask(&cmdbuf, 0xf);

	/* The app's clear utility emits an embedded full-screen VS and the clear
	 * PS. The shader and descriptor path is part of the stream under test. */
	s_cleardesc.buf = gnmCreateConstBuffer(s_clearcolor, sizeof(s_clearcolor));
	gnmDrawCmdSetEmbeddedVsShader(
		&cmdbuf, GNM_EMBEDDED_VSH_FULLSCREEN, 0
	);
	gnmDrawCmdSetPsShader(&cmdbuf, &clearregs);
	gnmDrawCmdSetPointerUserData(&cmdbuf, GNM_STAGE_PS, 0, &s_cleardesc);
	gnmDrawCmdSetPrimitiveType(&cmdbuf, GNM_PT_RECTLIST);
	gnmDrawCmdDrawIndexAuto(&cmdbuf, 3);
	gnmDrawCmdWaitGraphicsWrite(
		&cmdbuf, GNM_ACQUIRE_TARGET_CB0 | GNM_ACQUIRE_TARGET_DB
	);

	/* The Synthwave full-screen pass. */
	memset(&s_uniforms, 0, sizeof(s_uniforms));
	s_uniforms.time = 0.0f;
	s_uniforms.bass_avg = 0.5f;
	s_uniforms.mid_avg = 0.5f;
	s_uniforms.high_avg = 0.5f;
	s_uniforms.aspect = (float)FB_WIDTH / (float)FB_HEIGHT;
	s_synthdesc.buf =
		gnmCreateConstBuffer(&s_uniforms, sizeof(s_uniforms));
	gnmDrawCmdSetVsShader(&cmdbuf, &vsregs, 0);
	gnmDrawCmdSetPsShader(&cmdbuf, &psregs);
	gnmDrawCmdSetPsInputUsage(
		&cmdbuf, gnmVsShaderExportSemanticTable(vs),
		vs->numexportsemantics, gnmPsShaderInputSemanticTable(ps),
		ps->numinputsemantics
	);
	gnmDrawCmdSetPointerUserData(&cmdbuf, GNM_STAGE_PS, 0, &s_synthdesc);
	gnmDrawCmdSetPrimitiveType(&cmdbuf, GNM_PT_TRILIST);
	gnmDrawCmdDrawIndexAuto(&cmdbuf, 3);

	gnmDrawCmdEventWriteEop(
		&cmdbuf, GNM_CACHE_FLUSH_TS, (uint64_t)(uintptr_t)&s_eop_label,
		GNM_DATA_SEL_SEND_DATA64, 1
	);

	void* dcbaddrs[1] = {cmdbuf.beginptr};
	uint32_t dcbsizes[1] = {
		(uint32_t)(cmdbuf.cmdptr - cmdbuf.beginptr) * 4
	};
	void* ccbaddrs[1] = {NULL};
	uint32_t ccbsizes[1] = {0};
	int32_t submit = sceGnmSubmitCommandBuffers(
		1, dcbaddrs, dcbsizes, ccbaddrs, ccbsizes
	);
	printf("submit: 0x%08" PRIx32 "\n", (uint32_t)submit);
	if (submit != GNM_ERROR_OK) {
		return 1;
	}
	sceGnmSubmitDone();

	int res = dump_and_check(&cmdbuf);
	free(fbmem);
	free(vdata);
	free(pdata);
	free(cdata);
	return res;
}
