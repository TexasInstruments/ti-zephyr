# SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: LicenseRef-TI-TFL

zephyr_library()
zephyr_library_sources(src/tmu_init.c)
add_subdirectory(fastrts)
