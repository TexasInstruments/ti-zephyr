/**
 *  \file appl_main.h
 *
 *  This Header File contains common application wrappers for ESL.
 */

/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-FileCopyrightText: 2026 LTM Limited.
 *  All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _H_APPL_MAIN_
#define _H_APPL_MAIN_

/* ----------------------------------------------- Header File Inclusion */
#include "BT_esl_pl.h"
#include "BT_esl_api.h"

/* ----------------------------------------------- Macros */
#define APPL_ESL_ERR(...) CONSOLE_ERR(__VA_ARGS__)
#define APPL_ESL_TRC(...) CONSOLE_TRC(__VA_ARGS__)
#define APPL_ESL_INF(...) CONSOLE_INF(__VA_ARGS__)

/* ----------------------------------------------- Global Definitions */

/* ----------------------------------------------- Structures/Data Types */

/* -------------------------------------------- Function Declarations */
/** Initialize pl */
API_RESULT appl_init_pl(void);

/** Init ESL */
API_RESULT appl_init_esl(void);

#endif /* _H_APPL_MAIN_ */
