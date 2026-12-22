/*
 * Copyright (c) 2021 Texas Instruments Incorporated - http://www.ti.com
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
 * \file hal.h
 * \brief Hardware Abstraction Layer (HAL) public interface
 *
 * \defgroup HAL_MODULE HAL Module
 * \brief Hardware Abstraction Layer for motor control
 * @{
 */

#ifndef HAL_H
#define HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <zephyr/drivers/pwm.h>
#include <zephyr/dt-bindings/pwm/pwm.h>
#include <zephyr/drivers/pwm/pwm_ti_am13e2_mcpwm.h>
#include <zephyr/drivers/mux.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/sys_io.h>
#include <zephyr/sys/util.h>
// platforms
#include "hal_obj.h"

#include "dclink_ss.h"

// the globals
extern HAL_Handle halHandle;
extern HAL_Obj    hal;

//! \brief Enumeration for the CPU Timer
//!
typedef enum
{
    HAL_CPU_TIMER0 = 0,  //!< Select CPU Timer0
    HAL_CPU_TIMER1 = 1,  //!< Select CPU Timer1
    HAL_CPU_TIMER2 = 2   //!< Select CPU Timer2
} HAL_CPUTimerNum_e;

/*! @brief VOLTAGE_VECTOR */
typedef enum
{
    /*! IPD vector AC */
    VOLTAGE_VECTOR_AC = 0,
    /*! IPD vector CA */
    VOLTAGE_VECTOR_CA,
    /*! IPD vector BC */
    VOLTAGE_VECTOR_BC,
    /*! IPD vector CB */
    VOLTAGE_VECTOR_CB,
    /*! IPD vector BA */
    VOLTAGE_VECTOR_BA,
    /*! IPD vector AB */
    VOLTAGE_VECTOR_AB,
    /*! Max number of IPD vectors */
    VOLTAGE_VECTOR_MAX
} VOLTAGE_VECTOR;

// **************************************************************************
// the function prototypes

//! \brief      Enables the ADC interrupts
//! \details    Enables the ADC interrupt in the PIE, and CPU.  Enables the
//!             interrupt to be sent from the ADC peripheral.
//! \param[in]  handle  The hardware abstraction layer (HAL) handle
extern void HAL_enableCtrlInts(const HAL_INT_Config_t *handle);

//! \brief     Disables global interrupts
extern void HAL_disableGlobalInts();

//! \brief     Enables global interrupts
extern void HAL_enableGlobalInts();

/* Gets the PWM enable status flag */
static inline bool HAL_getPwmEnableStatus(HAL_PWMData_t *handle)
{
    HAL_PWMData_t *obj = (HAL_PWMData_t *)handle;
    return (obj->flagEnablePwm);
} /* end of HAL_getPwmStatus() function */

/* Initializes the interrupt vector table, points ISR to mainISR */
static inline void HAL_initIntVectorTable(const HAL_INT_Config_t *handle)
{
    /* TODO: Replace with M33-compatible peripheral code */
    (void)handle;
    return;
} /* end of HAL_initIntVectorTable() function */

/* Initializes the interrupt vector table with custom ISR for multi-motor support */
static inline void HAL_initIntVectorTableWithISR(const HAL_INT_Config_t *handle, void (*isrFunc)(void))
{
    /* TODO: Replace with M33-compatible peripheral code */
    (void)handle;
    (void)isrFunc;
    return;
} /* end of HAL_initIntVectorTableWithISR() function */

/* Registers an interrupt handler for the specified interrupt number */
static inline void HAL_registerInterrupt(uint32_t intNumber, void (*fnPtr)(void))
{
    /* TODO: Replace with M33-compatible peripheral code */
    (void)intNumber;
    (void)fnPtr;
    return;
}

/* NOTE-MT: ADC register access. The Zephyr hsadc driver only offers the blocking adc_read() sequence API and
 * installs its own ISR on enable, neither fits a control loop that is triggered per PWM period. Until the driver
 * grows a "read SOC n / clear INT1" fast path, the two accesses the loop needs are done directly against the
 * register block described by the adc0 devicetree node (reg-names "ctrl" and "result"). The node itself stays
 * disabled in the overlay so the driver's ISR is not installed. Offsets from the hsadc driver:
 * ADCINTFLGCLR = 0x1024, ADCINTOVFCLR = 0x102C, result n = result base + 2 * n (12-bit value). */
/* TODO-MT: recheck this claim, and if a non blocking approach exists change the ADC APIs with that 
if it does not exist, raise request for the same*/
#define HAL_ADC0_CTRL_BASE   DT_REG_ADDR_BY_NAME(DT_NODELABEL(adc0), ctrl)
#define HAL_ADC_INTFLGCLR    0x1024U
#define HAL_ADC_INTOVFCLR    0x102CU
#define HAL_ADC_INT1         BIT(0)
#define HAL_ADC_RESULT_MASK  0x0FFFU

/* Acknowledges an interrupt from the ADC so that another ADC interrupt can happen again */
static inline void HAL_ackMtrADCInt(const HAL_INT_Config_t *handle)
{
    ARG_UNUSED(handle);
    /* clear the ADC INT1 overflow and interrupt flags */
    sys_write32(HAL_ADC_INT1, HAL_ADC0_CTRL_BASE + HAL_ADC_INTOVFCLR);
    sys_write32(HAL_ADC_INT1, HAL_ADC0_CTRL_BASE + HAL_ADC_INTFLGCLR);

} /* end of HAL_ackADCInt() function */

/* Reads motor current ADC data and returns the raw ADC result as float */
static inline float32_t HAL_ControllerReadMtrCurrentAdcData(HAL_ADC_Result_Config_Handle cfg)
{
    return ((float32_t)(sys_read16(cfg->adcResultBase + 2U * cfg->socNum) & HAL_ADC_RESULT_MASK));
}

/* Reads motor voltage ADC data and returns the raw ADC result as float */
static inline float32_t HAL_ControllerReadMtrVoltageAdcData(HAL_ADC_Result_Config_Handle cfg)
{
    return ((float32_t)(sys_read16(cfg->adcResultBase + 2U * cfg->socNum) & HAL_ADC_RESULT_MASK));
}

/* TODO-MT: set the CMPSS DAC that holds the over-current trip level. The comparator driver (ti,am13-cmpss-comparator)
 * only programs the DAC from devicetree (ti,reference-level) at init and exposes no run-time setter; the DACH write
 * is a static function inside the driver. Needed: a driver API like cmpss_set_reference(dev, 12-bit value) writing
 * DACHVALS (shadow, loaded on MCPWM SYNCPER when ti,dac-load-sync is set). Used by the current-limit set-up and
 * by the comparator offset calibration sweep. */
static inline void HAL_Set_PhHighCompVal(const struct device *cmpDev, uint16_t compValue)
{
    ARG_UNUSED(cmpDev);
    ARG_UNUSED(compValue);
}

/* TODO-MT: same as HAL_Set_PhHighCompVal() for the low comparator DAC (DACL). Not used by this three-shunt project
 * (only COMP_HIGH is configured) but the API is part of the common HAL. */
static inline void HAL_Set_PhLowCompVal(const struct device *cmpDev, uint16_t compValue)
{
    ARG_UNUSED(cmpDev);
    ARG_UNUSED(compValue);
}

/* Toggles the specified GPIO pin */
static inline void HAL_toggleGPIO(const struct gpio_dt_spec *gpio)
{
    (void)gpio_pin_toggle_dt(gpio);
} /* end of HAL_toggleGPIO() function */

/* Drives the specified GPIO pin to its logical active level (devicetree flags decide the electrical level) */
static inline void HAL_setGPIOHigh(const struct gpio_dt_spec *gpio)
{
    (void)gpio_pin_set_dt(gpio, 1);
} /* end of HAL_setGPIOHigh() function */

/* Drives the specified GPIO pin to its logical inactive level */
static inline void HAL_setGPIOLow(const struct gpio_dt_spec *gpio)
{
    (void)gpio_pin_set_dt(gpio, 0);
} /* end of HAL_setGPIOLow() function */

/* TODO-MT: clear the CMPSS digital-filter latch of the high comparator. comparator_trigger_is_pending() clears the
 * latch as a side effect but is edge based and cannot be used to clear unconditionally; the driver's
 * cmpss_clear_latch() is static. Needed: public driver API cmpss_clear_latch(dev). The latch is also cleared in
 * hardware on every MCPWM SYNCPER when ti,latch-clear-on-sync is set in the overlay. */
static inline void HAL_clear_CMPHigh_FaultStatus(const struct device *cmpDev)
{
    ARG_UNUSED(cmpDev);
} /* end of HAL_clear_CMPHigh_FaultStatus() function */

/* TODO-MT: same as HAL_clear_CMPHigh_FaultStatus() for the low comparator latch. */
static inline void HAL_clear_CMPLow_FaultStatus(const struct device *cmpDev)
{
    ARG_UNUSED(cmpDev);
} /* end of HAL_clear_CMPLow_FaultStatus() function */

/* TODO-MT: ECAP1 is used for the initial-position-detection pulse timing and has no devicetree node or driver.
 * Required operations: stop counter, start counter with time-stamp capture enabled, reset counters (also clears the
 * event flags), and read the time stamp of capture event 1 (rising edge of OUTPUTXBAR5, which carries the CMPSS
 * CTRIPOUTH of the three phases). Clock is the system clock. */
static inline void HAL_StopIPDPulseCount(const HAL_ECAP_Config_t *ecapIPDHandle)
{
    ARG_UNUSED(ecapIPDHandle);
}

static inline void HAL_StartIPDPulseCount(const HAL_ECAP_Config_t *ecapIPDHandle)
{
    ARG_UNUSED(ecapIPDHandle);
}

static inline void HAL_ResetIPDPulseCount(const HAL_ECAP_Config_t *ecapIPDHandle)
{
    ARG_UNUSED(ecapIPDHandle);
}

static inline uint32_t HAL_getIPDPulseTime(const HAL_ECAP_Config_t *ecapIPDHandle)
{
    ARG_UNUSED(ecapIPDHandle);
    return 0U;
}
/******************************************************************************/

/* Gets motor trip faults from PWM trip zone status */
static inline uint32_t HAL_getMtrTripFaults(const HAL_PWM_Config_t *handle)
{
    uint32_t tripFault = 0;

    tripFault = (ti_mcpwm_tz_flag_get(handle->pwmDev) & handle->overCurrentTZSouce);

    return (tripFault);
}

/* Gets gate driver trip faults from PWM trip zone status */
static inline uint32_t HAL_getGDTripFaults(const HAL_PWM_Config_t *handle)
{
    uint32_t tripFault = 0;

    tripFault = (ti_mcpwm_tz_flag_get(handle->pwmDev) & handle->GateDriverFaultTZSource);

    return (tripFault);
}

/* Clears PWM fault status for motor control (gate driver and overcurrent faults) */
static inline void HAL_clearPWMFaultStatus(const HAL_PWM_Config_t *handle)
{
    /* Only the over-current and gate-driver-fault latches, as in the original. ti_mcpwm_tz_ost_clear() is not used
     * because it also clears the motor-stop latch (OST1), which must stay set until HAL_enablePWM(). */
    ti_mcpwm_tz_flag_clear(handle->pwmDev, handle->overCurrentTZSouce | handle->GateDriverFaultTZSource);

    /* TODO-MT: the original also cleared the MCPWM TZ one-shot interrupt flag (DL_MCPWM_INT_TZ_OST). Same gap as in
     * HAL_enablePWM(): the driver has no interrupt-flag-only OST clear. Not needed while no TZ ISR is used. */
} /* end of HAL_clearMtrFaultStatus() function */

/* Writes PWM data to the PWM comparators for motor control */
static inline void HAL_writePWMData(const HAL_PWM_Config_t *handle, HAL_PWMData_t *pPWMData)
{
    uint16_t pwmCnt;
    for (pwmCnt = 0U; pwmCnt < 3U; pwmCnt++)
    {
        /* compute the value */
        float32_t V_pu             = -pPWMData->Vabc_pu.value[pwmCnt];
        float32_t V_sat_pu         = __fsat(V_pu, 0.5, -0.5);
        float32_t V_sat_dc_pu      = V_sat_pu + 0.5;
        pPWMData->cmpValue[pwmCnt] = (int16_t)(V_sat_dc_pu * handle->pwmPeriod);

        if (pPWMData->cmpValue[pwmCnt] < pPWMData->minCMPValue)
        {
            pPWMData->cmpValue[pwmCnt] = pPWMData->minCMPValue;
        }
        if (pPWMData->cmpValue[pwmCnt] > (handle->pwmPeriod - pPWMData->minCMPValue))
        {
            pPWMData->cmpValue[pwmCnt] = handle->pwmPeriod - pPWMData->minCMPValue;
        }
    }
    /* pwmPeriod and cmpValue are TBPRD/CMPx counts of the up-down counter. pwm_set_cycles() takes full-period PWM
     * clock cycles and divides them by 2 for a `symmetric` instance, so scale by 2 here. The mtr1_pwm DT node must
     * set `symmetric`, as HAL_setupPWMs() used to put the counter in up-down mode.
     *
     * TODO-MT: two differences from the original DL_MCPWM_setCounterCompareShadowValue() path, both needing a driver
     * fast path for the control ISR (HAL_writePWMData() runs once per control tick, 6 calls each):
     *   1. Cost: every pwm_set_cycles() revalidates timing and rewrites AQCTL, TBCTL, TBPRD and CMPx, then runs the
     *      TBCLK/force bookkeeping. The ISR only needs the compare value to change.
     *   2. Load semantics: the driver writes CMPA/CMPB and CMPAS/CMPBS (active and shadow) immediately. The original
     *      wrote the shadow register only and let the hardware load it at the configured load event (counter == 0 /
     *      period), so a mid-period compare change cannot glitch the output. Need a driver call that writes only the
     *      shadow compare for a channel (e.g. ti_mcpwm_compare_shadow_set(dev, channel, cycles)) once the period has
     *      been configured. */
    const uint32_t period = (uint32_t)handle->pwmPeriod * 2U;

    pwm_set_cycles(handle->pwmDev, 0, period, (uint32_t)pPWMData->cmpValue[0] * 2U, PWM_POLARITY_NORMAL);
    pwm_set_cycles(handle->pwmDev, 1, period, (uint32_t)pPWMData->cmpValue[0] * 2U, PWM_POLARITY_INVERTED);
    pwm_set_cycles(handle->pwmDev, 2, period, (uint32_t)pPWMData->cmpValue[1] * 2U, PWM_POLARITY_NORMAL);
    pwm_set_cycles(handle->pwmDev, 3, period, (uint32_t)pPWMData->cmpValue[1] * 2U, PWM_POLARITY_INVERTED);
    pwm_set_cycles(handle->pwmDev, 4, period, (uint32_t)pPWMData->cmpValue[2] * 2U, PWM_POLARITY_NORMAL);
    pwm_set_cycles(handle->pwmDev, 5, period, (uint32_t)pPWMData->cmpValue[2] * 2U, PWM_POLARITY_INVERTED);

} /* end of HAL_writePWMData() function */

/* Forces all six MCPWM outputs (1A/1B/2A/2B/3A/3B) low so every power switch is off.
 *
 * TODO-MT: needs new MCPWM driver APIs - there is no Zephyr equivalent today.
 *
 * What the original did (all on the MCPWM instance):
 *   1. AQ software force (AQSFRC) CONTINUOUS_LOW on each of the six outputs, independently.
 *   2. Dead-band RED/FED bypassed (DBCTL OUT_MODE = bypass). With dead-band active the driver programs
 *      IN_MODE=PWMA / OUT_MODE=full, so output B is derived from A and a force on the B output at the AQ
 *      stage never reaches the pin. Bypass is what makes the per-output force effective.
 *
 * Why the existing Zephyr API cannot be used instead:
 *   - pwm_set_cycles(dev, ch, 0, 0, 0) forces the channel low, but once no channel is active it also releases
 *     TBCLK. That stops the time base and the PWM-triggered ADC SOC, i.e. the control ISR that must keep
 *     running to restart the motor. It also leaves dead-band active (see 2).
 *   - Any pwm_set_cycles() with a non-zero period (every HAL_writePWMData() call) runs ti_mcpwm_enable_channel(),
 *     which clears the AQ force on that channel. A forced state would be undone on the next ISR tick.
 *
 * Requirement for the driver (names are suggestions):
 *   - ti_mcpwm_output_force_set(dev, channel, NONE | LOW | HIGH): write AQSFRC for one channel, never touch
 *     TBCLK, and stay in effect across pwm_set_cycles() until explicitly set back to NONE.
 *   - ti_mcpwm_deadband_bypass_set(dev, bool): switch DBCTL OUT_MODE between bypass (0) and full (3) at runtime.
 *     Dead-band delays themselves stay DT-configured.
 *
 * Channel numbering follows pwm_set_cycles(): 0=1A 1=1B 2=2A 3=2B 4=3A 5=3B.
 *
 * SAFETY: until this is implemented the function does NOT force anything. Only the hardware TZ trip stops the
 * power stage, so do not run the application on a real motor.
 */
static inline void HAL_forcePWMLow(const HAL_PWM_Config_t *handle)
{
    ARG_UNUSED(handle);
} /* end of HAL_forcePWMLow() function */

/* Enables the PWM for braking. Turns on the Low Side outputs of the MCPWM peripheral.
 *
 * TODO-MT: same driver requirement as HAL_forcePWMLow(). Original forced 1A/2A/3A (ch 0/2/4) CONTINUOUS_LOW and
 * 1B/2B/3B (ch 1/3/5) CONTINUOUS_HIGH (low-side switches on), with dead-band bypassed.
 * Currently no application code calls this function.
 */
static inline void HAL_enableBrakePWM(const HAL_PWM_Config_t *handle, HAL_PWMData_t *dataHandle)
{
    ARG_UNUSED(handle);
    ARG_UNUSED(dataHandle);
} /* end of HAL_enableBrakePWM() function */

/* Exits the PWM braking routine.
 * Turns on the outputs of the MCPWM peripheral which will allow
 * the power switches to be controlled.
 *
 * TODO-MT: inverse of HAL_forcePWMLow(): set every output's AQ software force back to disabled and re-enable
 * dead-band (DBCTL OUT_MODE full). Same driver requirement as HAL_forcePWMLow(). For the AQ part, a non-zero
 * pwm_set_cycles() already releases the force on its channel, so the next HAL_writePWMData() does it implicitly;
 * the dead-band re-enable has no equivalent.
 */
static inline void HAL_ResetPWM(const HAL_PWM_Config_t *handle, HAL_PWMData_t *dataHandle)
{
    ARG_UNUSED(handle);

    dataHandle->flagEnablePwm = false;

    return;
} /* end of HAL_ResetPWM() function */

/* Sets the appropriate MCPWM state for a given Voltage Vector.
 * Turns on the outputs of the MCPWM peripheral which will allow
 * the power switches to be controlled.
 *
 * TODO-MT: same driver requirement as HAL_forcePWMLow(), but forcing CONTINUOUS_HIGH on exactly two outputs
 * (one high-side, one low-side switch) with dead-band bypassed. Output pairs, as MCPWM channel numbers:
 *
 *     vector | high-side switch on | low-side switch on
 *     -------+---------------------+-------------------
 *     AC     | 1A (ch 0)           | 3B (ch 5)
 *     CA     | 3A (ch 4)           | 1B (ch 1)
 *     BC     | 2A (ch 2)           | 3B (ch 5)
 *     CB     | 3A (ch 4)           | 2B (ch 3)
 *     BA     | 2A (ch 2)           | 1B (ch 1)
 *     AB     | 1A (ch 0)           | 2B (ch 3)
 *
 * Any other vector is a no-op. Only used by the IPD (initial position detection) pulse.
 */
static inline void HAL_forceVoltageSector(VOLTAGE_VECTOR vector, const HAL_PWM_Config_t *handle)
{
    ARG_UNUSED(handle);
    ARG_UNUSED(vector);
}

/* Enables the PWM devices for motor control.
 * Turns on the outputs of the EPWM peripheral which will allow
 * the power switches to be controlled.
 */
static inline void HAL_enablePWM(const HAL_PWM_Config_t *handle, HAL_PWMData_t *dataHandle)
{
    /* Release the Forced PWM Low State */
    HAL_ResetPWM(handle, dataHandle);

    /* TODO-MT: drive the motor-stop input-XBAR channel (INPUTXBAR1, which
     * feeds TZ one-shot OST1) to a constant HIGH (DL_XBAR_DRIVE_HIGH, INPUTSELECT = 0xFE) to release the software
     * motor-stop trip. HAL_disablePWM() drives the same channel LOW.
     *
     * Intended Zephyr path: mux_control_set() on the ti,am13e2-xbar-in controller with state
     * AM13E2_XBAR_IN_STATE(0xFE, 0). Blocked by the driver: am13e2_xbar_set() (mux_ti_am13e2_xbar_in.c) rejects
     * pin >= 128 through its `port >= AM13E2_XBAR_IN_NUM_PORTS` check before writing INPUTSELECT, so the special
     * 0xFE (high) / 0xFF (low) values cannot be programmed. Needed:
     *   - driver: accept 0xFE/0xFF as constant-level states and skip the RAW_INPUTSELECT update for them;
     *   - devicetree: a mux consumer node for the XBAR_INPUT1 channel, plus its initial state (DRIVE_LOW in the
     *     original SysConfig, MTR1_STOP_ACTION);
     *   - HAL_PWM_Config_t: the mux device and `const struct mux_control *` resolved from that node, which also
     *     replaces the old XBAR source number.
     * Until then the XBAR input keeps its DT/reset value; if that is LOW, OST1 stays tripped and the outputs never
     * release. */

    /* Clear the Trip Zone Event Caused by Motor Stop */
    ti_mcpwm_tz_flag_clear(handle->pwmDev, handle->MotorStopTZSource);

    /* TODO-MT: the original also cleared the MCPWM TZ one-shot interrupt flag (DL_MCPWM_INT_TZ_OST) here. The only
     * Zephyr call that clears it is ti_mcpwm_tz_ost_clear(), which also clears every OST latch (OST1..8, including
     * over-current OST3 and gate-driver-fault OST2), so it is not substituted. Nothing consumes that interrupt
     * flag today (no TZ ISR in this application); add an interrupt-flag-only clear to the driver if a TZ ISR is
     * introduced. */

    /* TODO: Look to eliminate the dependency of HAL */
    dataHandle->flagEnablePwm = true;

    return;
} /* end of HAL_enablePWM() function */

/* Disables the PWM device for motor control.
 * Turns off the outputs of the EPWM peripherals which will put
 * the power switches into a high impedance state.
 */
static inline void HAL_disablePWM(const HAL_PWM_Config_t *handle, HAL_PWMData_t *dataHandle)
{
    /* TODO-MT: drive the motor-stop input-XBAR channel (INPUTXBAR1) to a constant LOW
     * (DL_XBAR_DRIVE_LOW, INPUTSELECT = 0xFF). That trips TZ one-shot OST1 in hardware, which forces the outputs
     * low through the TZ action. Same driver/devicetree blocker as in HAL_enablePWM(). */

    /* Set all the PWM's Action to Forced Low State */
    HAL_forcePWMLow(handle);

    dataHandle->flagEnablePwm = false;

} /* end of HAL_disablePWM() function */

/* TODO-MT: single-shunt / DC-link offset trigger. The original rewrote the SOC compare registers (CMPCS) of the
 * MCPWM for up-count (3/4 of the period) and down-count (1/4 of the period), A and B, directly in the shadow
 * registers because it runs every control cycle. Needs the same MCPWM SOC DT properties as
 * HAL_SetupThreeShuntPWMConfig() plus a run-time "set SOC compare" driver API. Not used by the three-shunt build. */
static inline void HAL_setOffsetTrigger(const HAL_PWM_Config_t *handle)
{
    ARG_UNUSED(handle);

} /* end of HAL_setOffsetTrigger() function */

//! \brief     Set trigger point in the middle of the low side pulse
//! \param[in] handle    The hardware abstraction layer (HAL) handle
//! \param[in] deadband     The setting deadband for mosfet gate driver
//! \param[in] noisewindow  The noise window
//! \param[in] noisewindow  The adc Sampling window
void HAL_setTriggerParams(HAL_PWMData_t *pPWMData, const float32_t systemFreq_MHz, const float32_t deadband_us,
                          const float32_t noiseWindow_us, const float32_t adcSample_us);

/* Reads the timer count */
static inline uint32_t HAL_readTimerCnt(HAL_Handle handle, const uint16_t timerNumber)
{
    /* TODO: Replace with M33-compatible peripheral code */
    /* HAL_Obj *obj = (HAL_Obj *)handle; */
    /* uint32_t timerCnt = CPUTimer_getTimerCount(obj->timerHandle[timerNumber]); */
    /* return(timerCnt); */
    (void)handle;
    (void)timerNumber;
    return 0;
} /* end of HAL_readTimerCnt() function */

/* Sets the CPU timer period count */
static inline void HAL_setCPUTimerCount(HAL_Handle halHandle, uint32_t timerCount)
{
    /* TODO: Replace with M33-compatible peripheral code */
    /* HAL_Obj   *obj = (HAL_Obj *)halHandle; */
    /* Load the MSB timer Count */
    /* HWREG(obj->timerHandle[1] + CPUTIMER_O_TIM) = timerCount; */
    (void)halHandle;
    (void)timerCount;
    return;
}

/* Clears the CPU timer overflow flag */
static inline void HAL_clearCPUTimerFlag(HAL_Handle halHandle, const uint16_t cpuTimerNumber)
{
    /* TODO: Replace with M33-compatible peripheral code */
    /* HAL_Obj   *obj = (HAL_Obj *)halHandle; */
    /* CPUTimer_clearOverflowFlag(obj->timerHandle[cpuTimerNumber]); */
    (void)halHandle;
    (void)cpuTimerNumber;
    return;
} /* end of HAL_clearTimerFlag() function */

/* Gets CPU Timer overflow status */
static inline bool HAL_getCPUTimerStatus(HAL_Handle halHandle, const uint16_t cpuTimerNumber)
{
    /* TODO: Replace with M33-compatible peripheral code */
    /* HAL_Obj   *obj = (HAL_Obj *)halHandle; */
    /* return (CPUTimer_getTimerOverflowStatus(obj->timerHandle[cpuTimerNumber])); */
    (void)halHandle;
    (void)cpuTimerNumber;
    return false;
}

//! \brief     Sets up the DMA for datalog
//! \param[in] handle          The hardware abstraction layer (HAL) handle
//! \param[in] dmaChNumber     The DMC Channel Number
//! \param[in] destAddr    The Datalog buffer dest address
//! \param[in] srcAddr     The Datalog buffer src address
void HAL_setupDMAforDLOG(HAL_Handle handle, const uint16_t dmaChNum, const void *destAddr, const void *srcAddr);

//! \brief     Sets up the DMA
//! \param[in] N/A
void HAL_setupDMA(void);

/* Force trig the DMA channel for datalog */
static inline void HAL_trigDMAforDLOG(HAL_Handle handle, const uint16_t DMAChNum)
{
    /* TODO: Replace with M33-compatible peripheral code */
    /* HAL_Obj *obj = (HAL_Obj *)handle; */
    /* DMA_startChannel(obj->dmaChHandle[DMAChNum]); */
    /* DMA_forceTrigger(obj->dmaChHandle[DMAChNum]); */
    (void)handle;
    (void)DMAChNum;
    return;
} /* end of HAL_trigDlogWithDMA() function */

//! \brief     Sets up the PIE (Peripheral Interrupt Expansion)
//! \param[in] handle  The hardware abstraction layer (HAL) handle
extern void HAL_setupPIE(HAL_Handle handle);

//! Configure the Three Shunt PWM Based Trigger Configurations
extern void HAL_SetupThreeShuntPWMConfig(const HAL_PWM_Config_t *handle);

//! Setup the EPWM Run-Time Parameters
extern void HAL_setupPWMs(const HAL_PWM_Config_t *handle);

//! \brief
//! \param[in]
//! \param[in]
void HAL_clearDataRAM(void *pMemory, uint32_t lengthMemory);

//! \brief      Sets the hardware abstraction layer parameters
//! \details    Sets up the microcontroller peripherals.  Creates all of the scale
//!             factors for the ADC voltage and current conversions.  Sets the initial
//!             offset values for voltage and current measurements.
//! \param[in]  handle       The hardware abstraction layer (HAL) handle
extern void HAL_setParams(HAL_Handle handle);

//! \brief     Sets up the timers for CPU usage diagnostics
//! \param[in] handle          The hardware abstraction layer (HAL) handle
extern void HAL_setupCPUUsageTimer(HAL_Handle handle);

extern HAL_Handle HAL_init(void *pMemory, const size_t numBytes);

#ifdef __cplusplus
}
#endif

#endif /* HAL_H */

/** @} */
