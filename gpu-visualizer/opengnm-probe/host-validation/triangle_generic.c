/* triangle_generic.c — run the FGNM triangle command sequence on the
 * OPENGNM_GENERIC host backend and dump the PM4 stream.
 *
 * This is a host validation harness, not the PS4 triangle binary. It uses the
 * same command-buffer calls and state as freegnm-examples/triangle/src/main.c
 * and captures the exact dwords the generic backend emits.
 */
#define _POSIX_C_SOURCE 200112L
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compat/freegnm.h"
#include "gnm.h"
#include "gnm_commandbuffer.h"
#include "gnm_drawcommandbuffer.h"
#include "gnm_rendertarget.h"
#include "gnm_controls.h"
#include "gnm_types.h"
#include "platform.h"
#include "pm4/sid.h"

#define CMD_DWORDS (1024u * 1024u)
#define FB_WIDTH 1920u
#define FB_HEIGHT 1080u

static uint32_t s_cmdbuf[CMD_DWORDS] __attribute__((aligned(4096)));
static uint64_t s_eop_label __attribute__((aligned(8)));

static uint32_t pkt_type(uint32_t h) { return (h >> 30) & 3u; }
static uint32_t pkt_count(uint32_t h) { return (h >> 16) & 0x3fffu; }
static uint32_t pkt3_opcode(uint32_t h) { return (h >> 8) & 0xffu; }

static int dump_and_verify(const GnmCommandBuffer* cmd) {
    const uint32_t *p = cmd->beginptr;
    const uint32_t *end = cmd->cmdptr;
    uint32_t draw_off = UINT32_MAX;
    uint32_t draw_count = 0;
    uint32_t packets = 0;

    FILE* raw = fopen("scratch/triangle-generic.pm4", "wb");
    FILE* txt = fopen("scratch/triangle-generic-pm4.txt", "w");
    if (!raw || !txt) {
        perror("open output");
        return 1;
    }
    fprintf(txt, "# OPENGNM_GENERIC triangle PM4 stream\n");
    fprintf(txt, "# command dwords: %" PRIu32 "\n", (uint32_t)(end - p));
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
            fprintf(txt, "%04" PRIu32 ": truncated opcode 0x%02" PRIx32
                    " count %" PRIu32 " size %" PRIu32 "\n",
                    (uint32_t)(p - cmd->beginptr), op, cnt, size);
            break;
        }
        fprintf(txt, "%04" PRIu32 ": opcode 0x%02" PRIx32
                " count %" PRIu32 " size %" PRIu32 " data",
                (uint32_t)(p - cmd->beginptr), op, cnt, size);
        for (uint32_t i = 0; i < cnt; ++i) {
            fprintf(txt, " %08" PRIx32, p[1 + i]);
        }
        fprintf(txt, "\n");
        ++packets;
        if (op == PKT3_DRAW_INDEX_AUTO) {
            draw_off = (uint32_t)(p - cmd->beginptr);
            draw_count = p[1];
            if (p[2] != 2u) {
                fprintf(txt, "  DRAW_INDEX_AUTO initiator is 0x%" PRIx32
                        ", expected AUTO_INDEX (2)\n", p[2]);
                fclose(raw); fclose(txt);
                return 1;
            }
            if (p[1] != 3u) {
                fprintf(txt, "  DRAW_INDEX_AUTO index count is %" PRIu32
                        ", expected 3\n", p[1]);
                fclose(raw); fclose(txt);
                return 1;
            }
        }
        p += size;
    }

    fprintf(txt, "# packets: %" PRIu32 "\n", packets);
    fprintf(txt, "# draw offset: %" PRIu32 " index count: %" PRIu32 "\n",
            draw_off, draw_count);
    fclose(raw);
    fclose(txt);

    if (draw_off == UINT32_MAX) {
        fprintf(stderr, "no DRAW_INDEX_AUTO packet found\n");
        return 1;
    }
    printf("PM4 bytes: %zu\n", (size_t)(end - cmd->beginptr) * sizeof(uint32_t));
    printf("PM4 dwords: %" PRIu32 "\n", (uint32_t)(end - cmd->beginptr));
    printf("PM4 packets: %" PRIu32 "\n", packets);
    printf("DRAW_INDEX_AUTO offset: %" PRIu32 " dwords\n", draw_off);
    printf("DRAW_INDEX_AUTO count: %" PRIu32 "\n", draw_count);
    printf("DRAW_INDEX_AUTO raw: %08" PRIx32 " %08" PRIx32 " %08" PRIx32 "\n",
           cmd->beginptr[draw_off], cmd->beginptr[draw_off + 1],
           cmd->beginptr[draw_off + 2]);
    printf("PM4 dump: scratch/triangle-generic.pm4\n");
    printf("PM4 text: scratch/triangle-generic-pm4.txt\n");
    return 0;
}

int main(void) {
    GnmPlatParams params = {.gpumode = GNM_GPU_BASE};
    sceGnmPlatInit(&params);

    GnmRenderTarget rt = {0};
    GnmRenderTargetCreateInfo ci = {0};
    ci.colorfmt = GNM_FMT_R8G8B8A8_SRGB;
    ci.width = FB_WIDTH;
    ci.height = FB_HEIGHT;
    ci.pitch = 0;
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

    GnmCommandBuffer cmdbuf = gnmCmdInit(s_cmdbuf, sizeof(s_cmdbuf), NULL, NULL);
    gnmDrawCmdInitDefaultHardwareState(&cmdbuf);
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
    gnmDrawCmdSetRenderTarget(&cmdbuf, 0, &rt);
    gnmDrawCmdSetRenderTargetMask(&cmdbuf, 0xf);
    gnmDrawCmdSetViewport(
        &cmdbuf, 0,
        &(GnmSetViewportInfo){
            .dmin = 0.0f, .dmax = 1.0f,
            .scale = {960.0f, -540.0f, 0.5f},
            .offset = {960.0f, 540.0f, 0.5f},
        });
    gnmDrawCmdSetPrimitiveType(&cmdbuf, GNM_PT_TRILIST);
    gnmDrawCmdDrawIndexAuto(&cmdbuf, 3);
    gnmDrawCmdEventWriteEop(
        &cmdbuf, GNM_CACHE_FLUSH_TS, (uint64_t)(uintptr_t)&s_eop_label,
        GNM_DATA_SEL_SEND_DATA64, 1);

    void* dcbaddrs[1] = { cmdbuf.beginptr };
    uint32_t dcbsizes[1] = {
        (uint32_t)(cmdbuf.cmdptr - cmdbuf.beginptr) * sizeof(uint32_t)
    };
    void* ccbaddrs[1] = { NULL };
    uint32_t ccbsizes[1] = { 0 };
    int32_t submit =
        sceGnmSubmitCommandBuffers(1, dcbaddrs, dcbsizes, ccbaddrs, ccbsizes);
    printf("submit: 0x%08" PRIx32 "\n", (uint32_t)submit);
    if (submit != GNM_ERROR_OK) {
        return 1;
    }
    sceGnmSubmitDone();

    int res = dump_and_verify(&cmdbuf);
    free(fbmem);
    return res;
}
