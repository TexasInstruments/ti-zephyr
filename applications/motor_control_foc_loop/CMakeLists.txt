# SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
# SPDX-License-Identifier: LicenseRef-TI-TFL

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(motor_control_foc_loop)

set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ufoc_lp_bxl/3sh_sen_less_foc_drv8323rh)
set(HAL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../lib/realtimelib/hal_interface_layer)

target_sources(app PRIVATE
    ${APP_DIR}/main.c
    ${APP_DIR}/isr.c
    ${APP_DIR}/system_config/system_config.c
    ${APP_DIR}/system_config/mtr1_init.c
    ${APP_DIR}/motorvision_config/motorvision_hash.c
    common_files/app_lib/source/motor_common.c
    common_files/app_lib/source/ti_tune.c
    common_files/app_lib/source/sensorless_foc_app.c
    common_files/app_lib/source/motor_params.c
    common_files/app_lib/source/closed_module_stubs.c
    ${HAL_DIR}/controller_interface/source/hal.c
    ${HAL_DIR}/foc_interface/source/hal_3sh_foc_interface.c
    ${HAL_DIR}/gate_driver_interface/drv8323rh/drv8323rh_interface.c
    ${HAL_DIR}/communication_interface/source/motorvision_uart_hal.c
)

target_include_directories(app PRIVATE
    ../../lib/realtimelib/control/dead_time_comp/include
    ../../lib/realtimelib/observers/flux_obs/include
    ../../lib/realtimelib/control/ti_tune/include
    ../../lib/realtimelib/control/ipd/include
    ${APP_DIR}
    ${APP_DIR}/system_config
    ${APP_DIR}/motorvision_config
    common_files/app_lib/include
    ${HAL_DIR}/communication_interface/include
    ${HAL_DIR}/controller_interface/include
    ${HAL_DIR}/foc_interface/include
    ${HAL_DIR}/gate_driver_interface/include
    ${HAL_DIR}/gate_driver_interface/drv8323rh
    include
)

# NOTE-MT: CONFIG_REALTIMELIB_APP_PORT sources (ipd, mtpa, vsf, dlog_*, motorvision) include headers owned by the
# application and HAL (mtr_config.h, hal_foc_interface.h, motor_common.h, ...), so the library target needs the same paths.
target_include_directories(realtimelib PRIVATE
    ${APP_DIR}
    ${APP_DIR}/system_config
    ${APP_DIR}/motorvision_config
    ${CMAKE_CURRENT_SOURCE_DIR}/common_files/app_lib/include
    ${HAL_DIR}/communication_interface/include
    ${HAL_DIR}/controller_interface/include
    ${HAL_DIR}/foc_interface/include
    ${HAL_DIR}/gate_driver_interface/include
    ${HAL_DIR}/gate_driver_interface/drv8323rh
)

# NOTE-MT: these were project defines in the SDK CCS/SysConfig project.
target_compile_definitions(app PRIVATE
    BSXL8323RH_REVB
    MOTOR_THREE_SHUNT
    DATALOGF2_EN
    _FULL_FAST_LIB
)

target_compile_definitions(realtimelib PRIVATE
    BSXL8323RH_REVB
    MOTOR_THREE_SHUNT
    DATALOGF2_EN
    _FULL_FAST_LIB
)

target_link_libraries(app PRIVATE realtimelib)
