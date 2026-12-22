# SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: LicenseRef-TI-TFL

# Keep the SDK target name so applications can link "realtimelib" unchanged.
zephyr_library_named(realtimelib)

# PUBLIC on purpose: the headers are not added to Zephyr's global include
# path (generic names such as types.h would shadow other code), so only
# targets that link realtimelib see them.
target_include_directories(realtimelib
  PUBLIC transforms/svgen/include
         transforms/clarke/include
         transforms/park/include
         transforms/ipark/include
         transforms/volts/include
         math/include
         filter/offset/include
         filter/notch/include
         filter/filter_fo/include
         filter/filter_so/include
         control/dead_time_comp/include
         control/vib_comp/include
         control/vsf/include
         control/pi/include
         control/fwc/include
         control/vs_freq/include
         control/ti_tune/include
         control/pid/include
         control/dclink_ss/include
         control/ipd/include
         control/mtpa/include
         control/pr/include
         observers/esmo/include
         observers/est_lib/include
         observers/flux_obs/include
         observers/speedfr/include
         utilities/types/include
         utilities/angle_gen/include
         utilities/datalog/include
         utilities/rampgen/include
         utilities/traj/include
         utilities/cpu_time/include
         utilities/motorvision/include)

# NOTE-MT: math_types.h pulls in <mathlib/fastrts_tmu.h>, found through the global include/ dir; the cdecp0 CPU feature comes
# from CONFIG_ARMV8_M_CDE_CP0 (selected by the SoC), so no separate fastrts target is needed.

zephyr_library_sources(
  control/dclink_ss/source/dclink_ss.c
  control/fwc/source/fwc.c
  control/pi/source/pi.c
  control/pid/source/pid.c
  control/pr/source/pr.c
  control/vib_comp/source/vib_comp.c
  control/vs_freq/source/vs_freq.c
  filter/filter_fo/source/filter_fo.c
  filter/filter_so/source/filter_so.c
  filter/notch/source/filter_notch.c
  filter/offset/source/offset.c
  observers/esmo/source/esmo.c
  observers/speedfr/source/speedfr.c
  transforms/ipark/source/ipark.c
  transforms/park/source/park.c
  transforms/svgen/source/svgen_current.c
  transforms/volts/source/volt_calc.c
  transforms/volts/source/volt_recons.c
  utilities/angle_gen/source/angle_gen.c
  utilities/cpu_time/source/cpu_time.c
  utilities/datalog/source/datalog.c
  utilities/datalog/source/datalogIF.c
  utilities/motorvision/source/export_package.c
  utilities/motorvision/source/motorvision_sine_generator.c
  utilities/traj/source/traj.c
)

# observers/flux_obs/source/flux_obs.c is left out: FLUX_OBS_Obj is only
# defined in observers/flux_obs/private, which is not part of this tree.
# NOTE-MT: observers/est_lib/source/user.c is intentionally not built: it needs a user.h that does not exist anywhere
# in the SDK, and no SDK CMake target compiles it (legacy C2000 FAST code).
# Likewise the dead_time_comp, ti_tune, ipd and flux_obs prebuilt archives
# are not shipped, so those modules are header-only here.

# These sources include headers the application must supply (hal.h-style
# ports): hal_foc_interface.h and Platform_Types.h (ipd), mtr_config.h
# (mtpa, vsf), device.h (dlog_*), motor_common.h and
# motorvision_uart_hal.h (motorvision).
zephyr_library_sources_ifdef(CONFIG_REALTIMELIB_APP_PORT
  control/ipd/source/ipd.c
  control/mtpa/source/mtpa.c
  control/vsf/source/vsf.c
  utilities/datalog/source/dlog_2ch_f.c
  utilities/datalog/source/dlog_4ch_f.c
  utilities/datalog/source/dlog_6ch_f.c
  utilities/motorvision/source/export.c
  utilities/motorvision/source/motorvision.c
)

# The only prebuilt archive in this tree. It references FILTER_FO_*,
# PARK_init, IPARK_init and TRAJ_init, which are built from the sources
# above. dead_time_comp, ti_tune, ipd and flux_obs archives are not present.
add_library(fast_full_lib STATIC IMPORTED)
set_target_properties(fast_full_lib PROPERTIES
  IMPORTED_LOCATION ${CMAKE_CURRENT_LIST_DIR}/observers/est_lib/4mtr/libfast_full_lib_4mtr.a)
zephyr_library_link_libraries(fast_full_lib)
