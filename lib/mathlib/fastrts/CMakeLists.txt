# SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: LicenseRef-TI-TFL

# GCC rejects -mcpu=cortex-m33+cdecp0, so CDE has to be enabled through
# -march. That replaces the feature set implied by Zephyr's -mcpu, so restate
# it here (MATHLIB selects FPU). Expect a harmless "-mcpu conflicts with
# -march" warning from cc1 for every file that gets this option.
set(fastrts_march armv8-m.main+fp)
if(CONFIG_ARMV8_M_DSP)
  string(APPEND fastrts_march "+dsp")
endif()
string(APPEND fastrts_march "+cdecp0")

add_library(fastrts INTERFACE)

# Zephyr does not build CMSIS-DSP as a CMSISDSP target; fastrts_tmu.h only
# needs the arm_math_types.h header.
target_include_directories(fastrts
  INTERFACE ${CMAKE_CURRENT_LIST_DIR}
            ${ZEPHYR_CMSIS_DSP_MODULE_DIR}/Include)

target_compile_options(fastrts INTERFACE -march=${fastrts_march})
