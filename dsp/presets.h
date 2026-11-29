/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The factory programs (made by tools/make_presets.py). */
#pragma once
#include "sn.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { const char *name, *category; } sn_preset_t;
extern const sn_preset_t SN_PRESETS[];
extern const int SN_NPRESETS;
void sn_preset_values(int i, float *v);   /* all SN_NPARAM values of program i (INIT's for what it does not set) */

#ifdef __cplusplus
}
#endif
