/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-License-Identifier: LicenseRef-TI-TFL
 */

/* NOTE-MT: link-only stubs for modules the SDK ships only as private source/archives (not in this tree).
 * TODO-MT: replace with the real libraries (dead_time_comp, flux_obs, ti_tune, ipd archives from TI) and delete this file.
 * Until then DTC, flux observer, TiTune and IPD do nothing, so the motor will not run sensorless. */

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef float float32_t; /* NOTE-MT: normally from device.h */
#include "dead_time_comp.h"
#include "flux_obs.h"
#include "ti_tune_j_coast.h"
#include "ti_tune_ldq.h"
#include "ti_tune_ol.h"
#include "ti_tune_rs.h"
#include "ipd.h"

void DTC_disable(DTC_Handle h) { (void)h; }
void DTC_enable(DTC_Handle h) { (void)h; }
DTC_Handle DTC_getInstance(DTC_MotorInstance_e m) { (void)m; return NULL; }
float DTC_getVd(DTC_Handle h) { (void)h; return 0.0f; }
float DTC_getVq(DTC_Handle h) { (void)h; return 0.0f; }
void DTC_initParams(DTC_Handle h, const DTC_InitParams_t *p) { (void)h; (void)p; }
bool DTC_isEnabled(DTC_Handle h) { (void)h; return false; }
void DTC_run(DTC_Handle h, const float a, const float b) { (void)h; (void)a; (void)b; }
void DTC_setDefaultParams(DTC_InitParams_t *p) { (void)p; }
void DTC_updateCoeffs(DTC_Handle h, const float a, const float b, const float c) { (void)h; (void)a; (void)b; (void)c; }
void DTC_updateGains(DTC_Handle h, const float a, const float b, const float c, const float d)
{ (void)h; (void)a; (void)b; (void)c; (void)d; }

FLUX_OBS_Handle FLUX_OBS_init(void *m, const size_t n) { (void)m; (void)n; return NULL; }
int32_t FLUX_OBS_run(FLUX_OBS_Handle h, const FLUX_OBS_VoltageInput_t *v, const FLUX_OBS_CurrentInput_t *i, FLUX_OBS_Output_t *o)
{ (void)h; (void)v; (void)i; (void)o; return 0; }
int32_t FLUX_OBS_setFilteredRefSpeed(FLUX_OBS_Handle h, float32_t s) { (void)h; (void)s; return 0; }
int32_t FLUX_OBS_setParams(FLUX_OBS_Handle h, const FLUX_OBS_InitParams_t *p) { (void)h; (void)p; return 0; }
int32_t FLUX_OBS_setTuning(FLUX_OBS_Handle h, const FLUX_OBS_TuningParams_t *p) { (void)h; (void)p; return 0; }

float IPD_calcRotorPosition(const int32_t t[]) { (void)t; return 0.0f; }

TiTune_J_Coast_Handle TiTune_J_Coast_init(void *m, const size_t n) { (void)m; (void)n; return NULL; }
void TiTune_J_Coast_run(TiTune_J_Coast_Handle h, const float32_t a, const float32_t b, const float32_t c)
{ (void)h; (void)a; (void)b; (void)c; }
TiTune_LDQ_Handle TiTune_LDQ_init(void *m, const size_t n) { (void)m; (void)n; return NULL; }
void TiTune_LDQ_run(TiTune_LDQ_Handle h, const float32_t a, const float32_t b, const float32_t c)
{ (void)h; (void)a; (void)b; (void)c; }
TiTune_OL_Handle TiTune_OL_init(void *m, size_t n) { (void)m; (void)n; return NULL; }
void TiTune_OL_run(TiTune_OL_Handle h, float32_t a) { (void)h; (void)a; }
void TiTune_OL_setParams(TiTune_OL_Handle h, float32_t a, float32_t b, float32_t c, float32_t d)
{ (void)h; (void)a; (void)b; (void)c; (void)d; }
TiTune_Rs_Handle TiTune_Rs_init(void *m, const size_t n) { (void)m; (void)n; return NULL; }
void TiTune_Rs_run(TiTune_Rs_Handle h, const float32_t a, const float32_t b, const float32_t c)
{ (void)h; (void)a; (void)b; (void)c; }
