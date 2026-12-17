/* audio_out_orbis.c - PS4 audio output.
 *
 * Signatures and enumerators here are taken from the OpenOrbis headers:
 *   int32_t sceAudioOutOpen(OrbisUserServiceUserId, enum OrbisAudioOutPort,
 *                           int32_t index, uint32_t length,
 *                           uint32_t sample_rate, uint32_t param_type);
 *   int32_t sceAudioOutOutput(int32_t handle, const void *ptr);
 *   ORBIS_AUDIO_OUT_PORT_TYPE_MAIN = 0
 *   ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO = 1
 */
#include "audio_out_orbis.h"

#include <string.h>

#include <orbis/AudioOut.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <orbis/_types/user.h>

extern void plog(const char *fmt, ...);

static int s_handle = -1;
static int s_frames = 0;
static int s_ready  = 0;

/* sceAudioOutInit goes through the user-service layer, so both modules have to
 * be in memory first. (The 0x809B0001 this file used to blame on a missing init
 * is in fact sceAudioOutOpen's USER check - measured 2026-12-01, probe v1.16:
 * init returns 0 and the open still answers it for the signed-in id.) */
static void ensure_modules(void)
{
    OrbisUserServiceInitializeParams param;

    if (s_ready)
        return;
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_AUDIOOUT);
    memset(&param, 0, sizeof(param));
    param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param);
    s_ready = 1;
}

int aout_open(int sample_rate, int frames_per_block)
{
    int32_t uid = ORBIS_USER_SERVICE_USER_ID_INVALID;
    int32_t ids[2];
    int     i;
    int     rc;

    ensure_modules();

    rc = sceUserServiceGetInitialUser(&uid);
    /* The signed-in user is a CANDIDATE, never the first answer. Measured on the
     * console 2026-12-01 (probe v1.16): sceAudioOutOpen with the signed-in id
     * answers 0x809B0001, SCE_DEVICE_SERVICE_ERROR_INVALID_USER, on MAIN and on
     * BGM; 0xFF - the system user - opens both at grain 2048 and returns a
     * handle. So 0xFF is asked first and the signed-in id second, and every
     * attempt is logged so a boot says which one this firmware accepted. */
    ids[0] = ORBIS_USER_SERVICE_USER_ID_SYSTEM;
    ids[1] = (rc == 0) ? uid : ORBIS_USER_SERVICE_USER_ID_INVALID;

    rc = sceAudioOutInit();
    plog("audio: init rc=0x%08X", (unsigned)rc);
    /* 0x8026000E is "already initialised", which is fine. */
    if (rc != 0 && (uint32_t)rc != 0x8026000E)
        return rc;

    for (i = 0; i < 2; i++) {
        if (ids[i] == ORBIS_USER_SERVICE_USER_ID_INVALID || ids[i] == 0)
            continue;

        s_handle = sceAudioOutOpen(ids[i], ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                                   (uint32_t)frames_per_block,
                                   (uint32_t)sample_rate,
                                   ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
        /* A handle is a small POSITIVE number (0x20000000 | type | index); only
         * a negative return is a refusal, and it is logged as one. */
        plog("audio: open uid=0x%X grain=%d -> 0x%08X", (unsigned)ids[i],
             frames_per_block, (unsigned)s_handle);
        if (s_handle >= 0)
            break;

        if (frames_per_block != 256) {
            s_handle = sceAudioOutOpen(ids[i], ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                                       256, (uint32_t)sample_rate,
                                       ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
            plog("audio: open uid=0x%X grain=256 -> 0x%08X", (unsigned)ids[i],
                 (unsigned)s_handle);
            if (s_handle >= 0) {
                frames_per_block = 256;
                break;
            }
        }
    }
    if (s_handle < 0)
        return s_handle;

    s_frames = frames_per_block;
    return 0;
}

int aout_push_s16(const int16_t *pcm)
{
    if (s_handle < 0)
        return -1;
    /* Blocks until the port has consumed the previous block, which is what paces
     * playback at exactly the sample rate. It returns the number of SAMPLES
     * accepted (the block size), not 0 - only a negative value is an error. */
    return sceAudioOutOutput(s_handle, pcm);
}

int aout_block_frames(void)
{
    return s_frames;
}

int aout_is_open(void)
{
    return s_handle >= 0;
}

void aout_close(void)
{
    if (s_handle >= 0)
        sceAudioOutClose(s_handle);
    s_handle = -1;
}
