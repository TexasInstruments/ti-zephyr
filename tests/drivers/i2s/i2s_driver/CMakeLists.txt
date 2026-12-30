#
# SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: LicenseRef-TI-TFL
#

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(i2s_driver)

target_sources(app PRIVATE src/main.c)
target_sources_ifdef(CONFIG_I2S_TEST_WIRED app PRIVATE src/clock_rate.c)
