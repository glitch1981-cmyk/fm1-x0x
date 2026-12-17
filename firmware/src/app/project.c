/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X project: the settings, the sound, the 32 patterns, the song and the motion lanes.
 *
 * The settings and the sound are one storage object each, as they are. The patterns, the song and
 * the lanes (~30 KB, mostly empty steps) are one stream packed with lz.c across the four objects
 * OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION (PROJ_STREAM). The first carries the raw length and a
 * CRC of the raw bytes, so a stream torn by a power cut between two objects, or one that does not
 * unpack, is never loaded as garbage: the objects' previous copies (storage.c keeps two) are tried
 * instead, which give the save before; only when no mix of copies checks out, the defaults. A save packs once to measure (nothing is
 * written if it would not fit: "MEMORY FULL") and once to write; an object whose bytes did not
 * change is not written again.
 *
 * Every object carries its format number. The clean project schema deliberately rejects the
 * former two-kit / two-303 / BREAK layout rather than interpreting its bytes with new offsets. */
#include "x0x.h"
#include "../dsp/drum909.h"            /* DR_SD (the sound's revisions) */
#include "../dsp/master.h"             /* MST_* (the sound's revisions) */
#include "lz.c"

project_t proj;

#define PROJ_STREAM 4u                  /* the format word of the packed objects */
static const uint8_t STREAM_OBJ[] = {OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION};
#define NSTREAM ((int)sizeof STREAM_OBJ)
#define STREAM_HDR 16u                  /* in the first object: format, raw length, raw CRC, packed length */
#define STREAM_CAP (NSTREAM * (PLAT_STORE_MAX - 4u) - (STREAM_HDR - 4u))
#define RAW_OFF __builtin_offsetof(project_t, pat)
#define RAW_LEN (sizeof(project_t) - RAW_OFF)   /* the patterns and the arrangement, contiguous */
typedef char raw_fits[(RAW_LEN < 0xFFFFu) ? 1 : -1];
typedef char sound_obj_fits[(sizeof(sound_t) + 4u <= PLAT_STORE_MAX) ? 1 : -1];
typedef char raw_contiguous[(__builtin_offsetof(project_t, arr) == RAW_OFF + sizeof proj.pat) ? 1 : -1];

static void arrange_defaults(void);
static uint32_t packed_len;             /* the last save's (or load's) packed stream, bytes */

void project_defaults(void)
{
    int i;
    proj.set.magic = PROJ_MAGIC;
    proj.set.format = PROJ_FORMAT;
    proj.set.palette = 1;                /* amber */
    proj.set.keyled = 1;
    proj.set.keysound = 0;
    proj.set.autosave_off = 0;
    proj.set.clk_out = 1;
    proj.set.notes_out = 0;
    proj.set.bpm_x10 = 1250;
    proj.set.accent_q7 = 88;
    proj.set.stereo = PROJ_STEREO;
    proj.set.snd_rev = PROJ_SND_REV;
    engine_sound_defaults(&proj.sound);
    arrange_defaults();
    /* the 303 lines start empty, like the drums: OCT+ on TB-3PO (or keyboard mode) writes one */
    for (i = 0; i < NPAT; i++)
        pattern_init(&proj.pat[i], 0x3B0u + (uint32_t)i * 977u);
}

/* how full the stream's room is, in % (GLO > ABOUT) */
int project_mem_pct(void) { return (int)((packed_len * 100u + STREAM_CAP - 1u) / STREAM_CAP); }

/* object payload: format word + body */
static uint8_t io_buf[PLAT_STORE_MAX] __attribute__((aligned(4)));

/* what each object last held on the flash (a hash of its payload), so a save writes only the
 * objects that changed: an autosave usually erases one or two sectors, not six */
static uint32_t stored_hash[OBJ_NOBJ];
static uint8_t stored_known[OBJ_NOBJ];
static uint32_t hash_of(const uint8_t *p, uint32_t n)        /* FNV-1a */
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t crc32_of(const uint8_t *p, uint32_t n)       /* zlib CRC-32, 4 bits per step */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

/* the object is the n bytes of io_buf, format word included; written only if they changed */
static int save_buf(uint32_t obj, uint32_t n)
{
    uint32_t h = hash_of(io_buf, n);
    int rc;
    if (stored_known[obj] && stored_hash[obj] == h)
        return 0;                                    /* the flash already holds exactly this */
    rc = plat_store_save(obj, io_buf, n);
    stored_known[obj] = rc == 0;
    stored_hash[obj] = h;
    return rc;
}

static int load_obj(uint32_t obj, void *dst, uint32_t len)
{
    int n = plat_store_load(obj, io_buf, sizeof io_buf);
    uint32_t i;
    if (n < 0 || (uint32_t)n != len + 4u || get32(io_buf) != PROJ_FORMAT)
        return -1;
    for (i = 0; i < len; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    stored_known[obj] = 1;
    stored_hash[obj] = hash_of(io_buf, len + 4u);
    return 0;
}

/* FM6 EDIT, SLOT/OWN and the per-part shared LFO settings extend the sound object.
 * Accept every historical payload length; absent LFOs migrate disabled (Depth=0). */
static int load_sound(sound_t *dst)
{
    int n = plat_store_load(OBJ_SOUND, io_buf, sizeof io_buf);
    const uint32_t old_len = __builtin_offsetof(sound_t, fm6_edit);
    const uint32_t edit_len = old_len + sizeof dst->fm6_edit;
    const uint32_t legacy_full_len = __builtin_offsetof(sound_t, fm6_lfo_rate);
    const uint32_t fm6_lfo_len = __builtin_offsetof(sound_t, b303_lfo_rate);
    const uint32_t b303_lfo_len = __builtin_offsetof(sound_t, d909_lfo_rate);
    uint32_t payload, i;
    if (n < 4 || get32(io_buf) != PROJ_FORMAT)
        return -1;
    payload = (uint32_t)n - 4u;
    if (payload != old_len && payload != edit_len &&
        payload != legacy_full_len && payload != fm6_lfo_len &&
        payload != b303_lfo_len && payload != sizeof *dst)
        return -1;
    for (i = 0; i < payload; ++i)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    {
        static const int8_t lo[7] = {0, -7, -64, -16, -64, -7, 0};
        static const int8_t hi[7] = {32, 7, 63, 16, 63, 7, 127};
        for (i = 0; i < 7u; ++i) {
            if (dst->fm6_edit[i] < lo[i]) dst->fm6_edit[i] = lo[i];
            if (dst->fm6_edit[i] > hi[i]) dst->fm6_edit[i] = hi[i];
        }
    }
    if (payload < legacy_full_len) {
        /* Before SLOT/OWN existed, fm6_patch was the only resolved source. Preserve
         * exactly what the project played as OWN rather than guessing its origin. */
        for (i = 0; i < sizeof dst->fm6_own_patch; ++i)
            dst->fm6_own_patch[i] = dst->fm6_patch[i];
        dst->fm6_slot = 8u;
    }
    if (payload < fm6_lfo_len) {
        dst->fm6_lfo_rate = 64u;
        dst->fm6_lfo_depth = 0u;
        dst->fm6_lfo_wave = 0u;
        dst->fm6_lfo_dest = 0u;
    } else {
        if (dst->fm6_slot > 8u) dst->fm6_slot = 8u;
        if (dst->fm6_lfo_rate > 127u) dst->fm6_lfo_rate = 127u;
        if (dst->fm6_lfo_depth > 127u) dst->fm6_lfo_depth = 127u;
        if (dst->fm6_lfo_wave > 2u) dst->fm6_lfo_wave = 0u;
        if (dst->fm6_lfo_dest > 2u) dst->fm6_lfo_dest = 0u;
    }
    if (payload < b303_lfo_len) {
        dst->b303_lfo_rate = 64u;
        dst->b303_lfo_depth = 0u;
        dst->b303_lfo_wave = 0u;
        dst->b303_lfo_dest = 0u;
    } else {
        if (dst->b303_lfo_rate > 127u) dst->b303_lfo_rate = 127u;
        if (dst->b303_lfo_depth > 127u) dst->b303_lfo_depth = 127u;
        if (dst->b303_lfo_wave > 2u) dst->b303_lfo_wave = 0u;
        if (dst->b303_lfo_dest > 2u) dst->b303_lfo_dest = 0u;
    }
    if (payload < sizeof *dst) {
        dst->d909_lfo_rate = 64u;
        dst->d909_lfo_depth = 0u;
        dst->d909_lfo_wave = 0u;
        dst->d909_lfo_dest = 0u;
        stored_known[OBJ_SOUND] = 0; /* migrate shorter sound objects on next save */
    } else {
        if (dst->d909_lfo_rate > 127u) dst->d909_lfo_rate = 127u;
        if (dst->d909_lfo_depth > 127u) dst->d909_lfo_depth = 127u;
        if (dst->d909_lfo_wave > 2u) dst->d909_lfo_wave = 0u;
        if (dst->d909_lfo_dest > 2u) dst->d909_lfo_dest = 0u;
        stored_known[OBJ_SOUND] = 1;
        stored_hash[OBJ_SOUND] = hash_of(io_buf, (uint32_t)n);
    }
    return 0;
}

/* the settings may have grown since they were saved: a shorter payload of this format loads into
 * the front of dst, and the rest keeps what dst held (zeros: the new settings' defaults) */
static int load_settings(settings_t *dst)
{
    int n = plat_store_load(OBJ_SET, io_buf, sizeof io_buf);
    uint32_t i;
    if (n < 20 || (uint32_t)n > sizeof *dst + 4u || io_buf[0] != (uint8_t)PROJ_FORMAT || io_buf[1] || io_buf[2] || io_buf[3])
        return -1;
    for (i = 0; i + 4u < (uint32_t)n; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    if ((uint32_t)n == sizeof *dst + 4u) {           /* exactly what a save of these settings writes */
        stored_known[OBJ_SET] = 1;
        stored_hash[OBJ_SET] = hash_of(io_buf, (uint32_t)n);
    }
    return 0;
}

static int save_obj(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t i;
    if (len + 4u > sizeof io_buf)
        return -1;
    put32(io_buf, PROJ_FORMAT);
    for (i = 0; i < len; i++)
        io_buf[4u + i] = ((const uint8_t *)src)[i];
    return save_buf(obj, len + 4u);
}

typedef char sound_fits[(sizeof(sound_t) + 4u <= PLAT_STORE_MAX) ? 1 : -1];

static void arrange_defaults(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&proj.arr;
    for (i = 0; i < sizeof proj.arr; i++)
        z[i] = 0;
}

/* ---- the packed stream ---------------------------------------------------------------------- */

/* the writer: fills io_buf after the object's header and writes it when full (measure: counts only) */
typedef struct {
    int measure, k, err;
    uint32_t fill, total;
} st_out_t;

static int st_flush(st_out_t *o)
{
    int rc = save_buf(STREAM_OBJ[o->k], o->fill);
    o->k++;
    o->fill = 4u;
    put32(io_buf, PROJ_STREAM);
    return rc;
}

static int st_put(void *ctx, const uint8_t *p, uint32_t n)
{
    st_out_t *o = ctx;
    o->total += n;
    if (o->measure)
        return o->total > STREAM_CAP ? -1 : 0;
    while (n) {
        if (o->fill == PLAT_STORE_MAX) {
            if (o->k + 1 >= NSTREAM || st_flush(o)) {
                o->err = 1;
                return -1;
            }
        }
        io_buf[o->fill++] = *p++;
        n--;
    }
    return 0;
}

static int save_stream(void)
{
    const uint8_t *raw = (const uint8_t *)&proj + RAW_OFF;
    uint32_t crc = crc32_of(raw, RAW_LEN);
    st_out_t o = {1, 0, 0, 0, 0};
    lz_sink_t sink = {st_put, &o};
    if (lz_compress(raw, RAW_LEN, &sink))
        return -7;                                    /* would not fit: nothing written */
    packed_len = o.total;
    o.measure = 0;
    o.total = 0;
    o.fill = STREAM_HDR;
    put32(io_buf, PROJ_STREAM);
    put32(io_buf + 4, RAW_LEN);
    put32(io_buf + 8, crc);
    put32(io_buf + 12, packed_len);
    if (lz_compress(raw, RAW_LEN, &sink) || o.err || st_flush(&o))
        return -3;
    while (o.k < NSTREAM)                             /* the objects past the stream: empty */
        if (st_flush(&o))
            return -3;
    return 0;
}

/* the reader: the objects in turn, from io_buf */
typedef struct {
    int k, n;
    uint32_t pos, left, prev;                         /* prev: bit k, object k from its previous copy */
} st_in_t;

static int stream_obj_load(int k, uint32_t prev)      /* object k of the stream into io_buf, its copy per prev */
{
    return (prev >> k) & 1u ? plat_store_load_prev(STREAM_OBJ[k], io_buf, sizeof io_buf)
                            : plat_store_load(STREAM_OBJ[k], io_buf, sizeof io_buf);
}

static int st_get(void *ctx)
{
    st_in_t *s = ctx;
    if (!s->left)
        return -1;
    while (s->pos >= (uint32_t)s->n) {
        if (++s->k >= NSTREAM)
            return -1;
        s->n = stream_obj_load(s->k, s->prev);
        if (s->n < 4 || get32(io_buf) != PROJ_STREAM)
            return -1;
        stored_known[STREAM_OBJ[s->k]] = !((s->prev >> s->k) & 1u);   /* a previous copy: written again next save */
        stored_hash[STREAM_OBJ[s->k]] = hash_of(io_buf, (uint32_t)s->n);
        s->pos = 4u;
    }
    s->left--;
    return io_buf[s->pos++];
}

/* 0 = loaded; -1 = not there or not good (proj's patterns and arrangement then hold garbage) */
static int load_stream(int n, uint32_t prev)
{
    uint8_t *raw = (uint8_t *)&proj + RAW_OFF;
    uint32_t crc = get32(io_buf + 8), plen = get32(io_buf + 12);
    st_in_t s = {0, n, STREAM_HDR, plen, prev};
    lz_src_t src = {st_get, &s};
    if (n < (int)STREAM_HDR || get32(io_buf + 4) != RAW_LEN || plen > STREAM_CAP)
        return -1;
    stored_known[STREAM_OBJ[0]] = !(prev & 1u);
    stored_hash[STREAM_OBJ[0]] = hash_of(io_buf, (uint32_t)n);
    if (lz_decompress(&src, raw, RAW_LEN) || crc32_of(raw, RAW_LEN) != crc)
        return -1;
    packed_len = plen;
    return 0;
}

/* ---- defaults for the clean 909 + 303 + FM6 pattern model ------------------------------- */

static void patterns_defaults(void)
{
    int i;
    for (i = 0; i < NPAT; i++)
        pattern_init(&proj.pat[i], 0x3B0u + (uint32_t)i * 977u);
}

/* the flash was written behind project.c's back (a restore over USB, backup.c): what it knew the objects held is gone,
 * so the next save writes each one */
void project_flash_changed(void)
{
    int i;
    for (i = 0; i < OBJ_NOBJ; i++)
        stored_known[i] = 0;
}

/* each object is read straight into its place in proj: a load copies only a valid payload */
int project_load(void)
{
    int bad = 0, i, sound_ok, n;
    settings_t set;
    project_defaults();
    packed_len = 0;
    set = proj.set;
    if (load_settings(&set) == 0 && set.magic == PROJ_MAGIC)
        proj.set = set;
    else
        bad = 1;
    sound_ok = load_sound(&proj.sound) == 0;
    if (!sound_ok)
        bad = 1;
    n = plat_store_load(OBJ_PAT0, io_buf, sizeof io_buf);
    if (n >= 4 && get32(io_buf) == PROJ_STREAM) {
        if (load_stream(n, 0)) {                      /* torn (a power cut mid-save) or broken: the previous
                                                       * copies, fewest first (the newest save that checks out) */
            uint32_t prev = 0;
            int ok = 0, b;
            for (b = 1; b <= NSTREAM && !ok; b++)
                for (prev = 1; prev < (1u << NSTREAM) && !ok; prev++) {
                    if ((uint32_t)__builtin_popcount(prev) != (uint32_t)b)
                        continue;
                    n = stream_obj_load(0, prev);
                    ok = n >= 4 && get32(io_buf) == PROJ_STREAM && load_stream(n, prev) == 0;
                }
            if (!ok) {                                /* nothing checks out: the defaults, not garbage */
                patterns_defaults();
                arrange_defaults();
                bad = 1;
            }
        }
    } else {
        /* This format has a different part and pattern layout. Legacy projects
         * are intentionally reset rather than reinterpreted as the new model. */
        patterns_defaults();
        arrange_defaults();
        stored_known[OBJ_PAT0] = stored_known[OBJ_PAT1] = 0;
        bad = 1;
    }
    if (proj.arr.song.len > NSONG)
        proj.arr.song.len = NSONG;
    if (proj.set.stereo < 1)                          /* saved mono: no pans there (zeros = hard left) */
        for (i = 0; i < NPARTS; i++)
            proj.sound.v[T_MIX][i][MX_PAN] = 64;
    if (proj.set.stereo < 2)                          /* saved before the drum voices had pans */
        engine_sound_centre_drum_pans(&proj.sound);
    proj.set.stereo = PROJ_STEREO;
    proj.set.snd_rev = PROJ_SND_REV;
    return bad ? -1 : 0;
}

void project_apply_io(void)
{
    static const uint8_t DEF[NPARTS] = {9, 1, 5}; /* FM6 defaults to MIDI channel 6 */
    int p;
    seq.send_clock = proj.set.clk_out;
    seq.send_notes = proj.set.notes_out;
    for (p = 0; p < NPARTS; p++) {
        int v = proj.set.midi_ch[p];
        seq.ch[p] = (uint8_t)(!v ? DEF[p] : v > 16 ? SEQ_CH_OFF : v - 1);
    }
    engine_fm6_midi_channel(seq.ch[PART_FM6]);
    engine_out_loud(proj.set.out_loud);
    engine_usb_full(proj.set.usb_full);
    project_apply_cc();
}

void project_apply_cc(void)
{
    engine_cc_config(proj.set.cc_out <= CC_OUT_ALL ? proj.set.cc_out : CC_OUT_OFF,
                     !proj.set.mix_ch ? 0 : proj.set.mix_ch > 16 ? SEQ_CH_OFF : proj.set.mix_ch - 1);
}


int project_fm6_factory(int index)
{
    if (index == 8) {
        uint32_t i;
        for (i = 0; i < sizeof proj.sound.fm6_patch; ++i)
            proj.sound.fm6_patch[i] = proj.sound.fm6_own_patch[i];
    } else if (index >= 0 && index < 8) {
        if (!engine_fm6_factory_patch(index, proj.sound.fm6_patch))
            return 0;
    } else {
        return 0; /* B1..B32 are intentionally unavailable without bank storage */
    }
    proj.sound.fm6_slot = (uint8_t)index;
    project_fm6_patch_set(proj.sound.fm6_patch);
    return 1;
}

void project_fm6_patch_set(const uint8_t patch[155])
{
    uint8_t copy[sizeof proj.sound.fm6_patch];
    uint32_t i;
    /* Stage first: callers may pass proj.sound.fm6_patch itself or an
     * overlapping editor buffer, so retain memmove's overlap-safe behavior
     * without relying on a target libc string.h header. */
    for (i = 0; i < sizeof copy; ++i)
        copy[i] = patch[i];
    for (i = 0; i < sizeof copy; ++i)
        proj.sound.fm6_patch[i] = copy[i];
    if (proj.sound.fm6_slot == 8u)
        for (i = 0; i < sizeof copy; ++i)
            proj.sound.fm6_own_patch[i] = copy[i];
    engine_fm6_patch_set(proj.sound.fm6_patch);
    engine_fm6_patch_copy(proj.sound.fm6_patch);  /* retain the sanitized audio snapshot */
}

/* 0 = saved and verified; -7 = the patterns, song and motion do not fit (nothing was written) */
int project_save(void)
{
    int p;
    for (p = 0; p < NPARTS; p++)
        proj.set.midi_ch[p] = (uint8_t)(seq.ch[p] == SEQ_CH_OFF ? 17 : seq.ch[p] + 1);
    proj.set.bpm_x10 = (uint16_t)(seq.bpm * 10.0f + 0.5f);
    proj.set.accent_q7 = seq.accent_q7;
    proj.set.clk_out = seq.send_clock;
    proj.set.notes_out = seq.send_notes;
    if (save_obj(OBJ_SET, &proj.set, sizeof proj.set))
        return -1;
    if (save_obj(OBJ_SOUND, &proj.sound, sizeof proj.sound))
        return -2;
    return save_stream();
}

int project_save_settings(void) { return save_obj(OBJ_SET, &proj.set, sizeof proj.set); }
