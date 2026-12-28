/*
 * Copyright (c) 2025 Texas Instruments Incorporated - http://www.ti.com
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

/**
 * \file motor_config.c
 * \brief Motor hardware configuration for 3sh_sen_less_foc_drv8323rh
 *
 * Defines all HAL objects for Motor 1: FOC peripheral config and DRV8323RH
 * gate driver. All SysConfig-generated symbols are resolved from the
 * devicetree (boards/lp_am13e230.overlay) instead of the SysConfig ti_sdk_dl_config.h. hallInterface is explicitly set to NULL —
 * this project uses sensorless (FAST/ESMO) angle estimation.
 */

#include "system_config.h"
#include "mtr_config.h"
#include "application.h"
#include <zephyr/devicetree.h>
#include <zephyr/drivers/pwm/pwm_ti_am13e2_mcpwm.h>

/* NOTE-MT: replaces the SysConfig-generated MTRx_*_ADC_RESULT_BASE symbols. */
#define MTR_ADC_RESULT(node) DT_REG_ADDR_BY_NAME(DT_NODELABEL(node), result)

/**
 * \anchor SENLESS_3SH_INT_DEFINES
 * \name Interrupt Configuration Defines
 * @{
 */
/** @} */

/* ============================================================================
 * FOC Peripheral Configuration
 * ============================================================================ */

/**
 * \brief FOC configuration structure for Motor 1 (three-shunt mode)
 *
 * Maps SysConfig-generated ADC, PWM, comparator, ECAP, and interrupt symbols
 * to the HAL_FOC_Config_t structure for three-shunt current sensing.
 */
const HAL_FOC_Config_t halFOCConfig_M1 = {
    /* NOTE-MT: ADC result base + SOC number come from the SysConfig ADC mapping (see the overlay). Each ADC instance has
     * a "result" reg region in DT. The ADC nodes are disabled in the overlay (ISR ownership conflict), but the
     * addresses are still readable from DT. HAL reads them with sys_read16(base + 2 * soc). */
    .adcCurrentCfg[0].adcResultBase = MTR_ADC_RESULT(adc2), /**< Phase U current (IU) */
    .adcCurrentCfg[1].adcResultBase = MTR_ADC_RESULT(adc1), /**< Phase V current (IV) */
    .adcCurrentCfg[2].adcResultBase = MTR_ADC_RESULT(adc0), /**< Phase W current (IW) */
    .adcCurrentCfg[0].socNum        = 0U,
    .adcCurrentCfg[1].socNum        = 0U,
    .adcCurrentCfg[2].socNum        = 0U,

    .adcVoltageCfg[0].adcResultBase = MTR_ADC_RESULT(adc0), /**< Phase U voltage (VU) */
    .adcVoltageCfg[1].adcResultBase = MTR_ADC_RESULT(adc1), /**< Phase V voltage (VV) */
    .adcVoltageCfg[2].adcResultBase = MTR_ADC_RESULT(adc2), /**< Phase W voltage (VW) */
    .adcVoltageCfg[3].adcResultBase = MTR_ADC_RESULT(adc2), /**< DC bus voltage (VDC) */
    .adcVoltageCfg[0].socNum        = 1U,
    .adcVoltageCfg[1].socNum        = 1U,
    .adcVoltageCfg[2].socNum        = 1U,
    .adcVoltageCfg[3].socNum        = 2U,

    /* PWM Configuration */
    /* NOTE-MT: `mtr1_pwm` is an alias of the SoC mcpwm4 node, defined in boards/lp_am13e230.overlay. */
    .pwmCfg.pwmDev = DEVICE_DT_GET(DT_ALIAS(mtr1_pwm)),
    /* NOTE-MT: SDK OST1/2/3 (TZ1/2/3) are TI_MCPWM_TZ_FLAG_OST(0/1/2): the driver numbers TZ inputs from 0, bit 16 = TZ1. */
    .pwmCfg.overCurrentTZSouce      = TI_MCPWM_TZ_FLAG_OST(2U), /**< Overcurrent trip zone (TZ3) */
    .pwmCfg.GateDriverFaultTZSource = TI_MCPWM_TZ_FLAG_OST(1U), /**< Gate driver fault TZ (TZ2) */
    .pwmCfg.MotorStopTZSource       = TI_MCPWM_TZ_FLAG_OST(0U), /**< Motor stop TZ (TZ1) */

    /* Gate Driver propagation delay*/
    .pwmCfg.gateDriverDelay = (uint16_t)(DRV8323_GD_PROP_DELAY * USER_SYSTEM_FREQ_MHz),

    /* Comparator Configuration for Overcurrent Protection (high comparators only) */
    .cmpCfg.cmpDev[0] = DEVICE_DT_GET(DT_NODELABEL(cmpss2_h)), /**< Phase U comparator */
    .cmpCfg.cmpDev[1] = DEVICE_DT_GET(DT_NODELABEL(cmpss1_h)), /**< Phase V comparator */
    .cmpCfg.cmpDev[2] = DEVICE_DT_GET(DT_NODELABEL(cmpss0_h)), /**< Phase W comparator */
    .cmpCfg.compType[0] = COMP_HIGH,
    .cmpCfg.compType[1] = COMP_HIGH,
    .cmpCfg.compType[2] = COMP_HIGH,

    /* ECAP Configuration for IPD */
    /* TODO-MT: no ECAP DT node/driver; highEvent is kept only as a placeholder (see HAL_ECAP_Config_t). */
    .ecapIPDConfig.highEvent = 0,

    /* Interrupt Configuration: control loop runs from ADC0 INT1 (IRQ 8) */
    .intCfg.irqNum = DT_IRQN(DT_NODELABEL(adc0)),

    /* DC Link Configuration (not used in 3-shunt) */
    .dclinkHandle = NULL,

    /* PWM Timing Configuration */
    .pwmCfg.pwmPeriod             = USER_M1_PWM_TBPRD_NUM,              /**< PWM period value */
    .pwmCfg.numPWMTicksPerISRTick = USER_M1_NUM_PWM_TICKS_PER_ISR_TICK, /**< PWM ticks per ISR */

    /* NOTE-MT: debug DAC from the board's zephyr,user "dac" property (dac0, channel 0). */
    .dacDev = DEVICE_DT_GET(DT_PROP(DT_PATH(zephyr_user), dac)),
};

/* ============================================================================
 * Gate Driver Objects
 * ============================================================================ */

/**
 * \brief DRV8323RH gate driver instance for Motor 1
 */
/* NOTE-MT: the specs come from the `zephyr,user` node in boards/lp_am13e230.overlay. That node only provides the
 * runtime handle (port + pin + polarity). The pad is configured at boot by the matching gpio-hog node, which replaces
 * the SysConfig GPIO init that used to run in SYSCFG_DL_init(). */
const HAL_DRV8323_Obj drv8323Inst_M1 = {
    .gateEnable = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), gate_enable_gpios), /**< Gate enable GPIO (PA3) */
    .gateCal    = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), gate_cal_gpios),    /**< Gate calibration GPIO (PB11) */
};

/**
 * \brief Gate driver interface instance for Motor 1
 */
const HAL_GD_Interface_t halGDInst = {
    .vGDTable     = &halDRV8323FnTable, /**< Gate driver function table */
    .halGDHandle  = &drv8323Inst_M1,    /**< Gate driver instance handle */
    .gdDataHandle = &drv8323Data_M1,    /**< Gate driver data handle */
};

/**
 * \brief FOC data object for Motor 1
 */
HAL_FOC_Data_Obj halFOCDataObj_M1;

/**
 * \brief FOC interface instance for Motor 1
 */
const HAL_FOC_Interface_t halFOCInterface = {
    .vFOCTable          = &hal3SFOCFnTable,  /**< FOC function table */
    .halFOCDataHandle   = &halFOCDataObj_M1, /**< FOC data handle */
    .halFOCConfigHandle = &halFOCConfig_M1,  /**< FOC configuration handle */
};
