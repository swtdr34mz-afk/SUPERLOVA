/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* Programs from a Novation Supernova II's SysEx dumps: a raw .syx, a Standard MIDI File holding one (.mid), or the
 * SysEx written out as hex text. What each byte is: tools/syx/MAP.md. */
#pragma once
#include "sn.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SN_SYX_MAIN 270                  /* a program's bytes after its name, */
#define SN_SYX_EXTRA 88                  /* and those of the second message */

typedef struct {
    char name[17];                       /* printable ASCII, trimmed */
    int bank, slot;                      /* 0..7 (A..H), 0..127; -1: a single program (the edit buffer) */
    uint8_t m[SN_SYX_MAIN], x[SN_SYX_EXTRA];
} sn_syx_prog_t;

/* the programs in a file's bytes, in order (0: none). *out: free() it */
int sn_syx_read(const uint8_t *data, size_t len, sn_syx_prog_t **out);
/* a program as Superlova's values, all SN_NPARAM (the instrument's own keep INIT's) */
void sn_syx_values(const sn_syx_prog_t *p, float *v);
/* the category it is filed under on the synth ("Bass", "Pad" ...); never NULL */
const char *sn_syx_category(const sn_syx_prog_t *p);

#ifdef __cplusplus
}
#endif
