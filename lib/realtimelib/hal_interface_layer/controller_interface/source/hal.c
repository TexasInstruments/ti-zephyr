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

//
// the includes
//

// platforms
#include "hal.h"

// **************************************************************************
// the defines

// **************************************************************************
// the globals
HAL_Handle halHandle;  //!< the handle for the hardware abstraction layer
HAL_Obj    hal;

// **************************************************************************
// the functions

HAL_Handle HAL_init(void *pMemory, const size_t numBytes)
{
    HAL_Handle handle;

    if (numBytes < sizeof(HAL_Obj))
    {
        return ((HAL_Handle)NULL);
    }

    // assign the handle
    handle = (HAL_Handle)pMemory;

    return (handle);
}
/* NOTE-MT: the ISR is connected statically by the application (IRQ_CONNECT in isr.c, line + priority must be
 * compile-time constants). Here the line is only enabled, once the rest of the system is initialised. */
void HAL_enableCtrlInts(const HAL_INT_Config_t *handle)
{
    irq_enable(handle->irqNum);
}  // end of HAL_enableCtrlInts() function

/* NOTE-MT: the lock key is kept in a file-scope variable because the SDK API is an unpaired disable/enable. Not
 * nestable; only used by main() around start-up. */
static unsigned int halIrqKey;

void HAL_disableGlobalInts()
{
    halIrqKey = irq_lock();
}  // end of HAL_disableGlobalInts() function

void HAL_enableGlobalInts()
{
    irq_unlock(halIrqKey);
}  // end of HAL_enableGlobalInts() function

void HAL_setParams(HAL_Handle handle)
{
    /* TODO-MT: removed, handled by the Zephyr driver init and devicetree: ADC0/1/2 power-up (DL_ADC_powerUp) and the
     * 1 ms reference settle delay (the hsadc driver does PWREN/ADCPWDNZ in its init) -- the adc nodes are still
     * disabled in the overlay, see the NOTE-MT there. The RAM-function copy of the _FLASH build is not needed
     * either: Zephyr's linker script copies __ramfunc to RAM at boot. */
    ARG_UNUSED(handle);
}  // end of HAL_setParams() function

void HAL_SetupThreeShuntPWMConfig(const HAL_PWM_Config_t *handle)
{
    /* TODO-MT: ADC start-of-conversion trigger generation is missing from the MCPWM driver and from the
     * ti,am13e2-mcpwm binding (neither has any ETSEL/ETPS/CMPCS handling). The ADC current/voltage sampling and the
     * control ISR are both started by this trigger, so it is required for the application to run at all.
     *
     * This is init-time configuration, so it belongs in devicetree + driver init rather than a runtime API. The
     * original applied, once, to the MCPWM instance:
     *   1. SOC-A trigger event prescale = handle->numPWMTicksPerISRTick (USER_M1_NUM_PWM_TICKS_PER_ISR_TICK): one SOC
     *      pulse every N PWM periods, i.e. the control ISR rate. DL_MCPWM_setADCTriggerEventPrescale() on SOC type
     *      handle->adcTrigPWMSource (DL_MCPWM_SOC_A).
     *   2. SOC compare value CMPCS = handle->gateDriverDelay (DRV8323_GD_PROP_DELAY * USER_SYSTEM_FREQ_MHz), written
     *      to the MCPWM CMPCS register. In the symmetric (up-down) counter this places the SOC on the
     *      down-count so the current is sampled after the gate-driver propagation delay.
     *
     * Suggested binding properties on the MCPWM node: ti,soc-a-prescale, ti,soc-a-compare (in TB counts) and the
     * trigger event source (compare on down-count). With that, handle->numPWMTicksPerISRTick and handle->gateDriverDelay
     * become unused and can be removed from HAL_PWM_Config_t and system_config.c. */
    ARG_UNUSED(handle);
}

void HAL_setupPWMs(const HAL_PWM_Config_t *handle)
{
    /* Removed as config handled by the MCPWM driver and devicetree: TBCTL counter mode (up-down, the `symmetric` DT
     * property), TBPRD/TBPRDS (written by pwm_set_cycles() from handle->pwmPeriod in HAL_writePWMData()), and the
     * STOP_FREEZE / UP_DOWN sequence around them, since the time base is only started when the first channel is
     * enabled. */

    /* TODO-MT: the original wrapped the reconfiguration in a motor-stop pulse: input XBAR channel
     * INPUTXBAR1 (feeds TZ one-shot OST1) was driven constant LOW first
     * (DL_XBAR_DRIVE_LOW) and constant HIGH last (DL_XBAR_DRIVE_HIGH). The first call guarantees that the outputs are
     * tripped (latched in OST1) while the time base is reprogrammed; the second releases the XBAR input but the OST1
     * latch stays set until HAL_enablePWM() clears it, so the power stage stays off after this function.
     *
     * Blocked by the same driver gap as HAL_enablePWM()/HAL_disablePWM() in hal.h: the xbar-in mux driver cannot
     * produce a constant level (INPUTSELECT 0xFE/0xFF is rejected). Once it can, this is mux_control_set() LOW then
     * HIGH, or just LOW if the DT initial state already is the released state. Until then no trip is generated here. */
    ARG_UNUSED(handle);
    return;
}

void HAL_setupCPUUsageTimer(HAL_Handle handle)
{
    /* TODO-MT: CPU-usage timer (free-running 32-bit down counter, period 0xFFFFFFFF) not ported. On Zephyr use the
     * cycle counter (k_cycle_get_32()) in cpu_time.c instead; nothing to set up here. */
    ARG_UNUSED(handle);
}  // end of HAL_setupCPUUsageTimer() function

void HAL_clearDataRAM(void *pMemory, uint32_t lengthMemory)
{
    uint32_t *pMemoryStart;
    uint32_t  loopCount, loopLength;

    pMemoryStart = pMemory;
    loopLength   = lengthMemory;

    for (loopCount = 0U; loopCount < loopLength; loopCount++)
    {
        *(pMemoryStart + loopCount) = 0x0000;
    }
}  // end of HAL_clearDataRAM() function

void HAL_setTriggerParams(HAL_PWMData_t *pPWMData, const float32_t systemFreq_MHz, const float32_t deadband_us,
                          const float32_t noiseWindow_us, const float32_t adcSample_us)
{
    uint16_t deadband    = (uint16_t)(deadband_us * systemFreq_MHz);
    uint16_t noiseWindow = (uint16_t)(noiseWindow_us * systemFreq_MHz);
    uint16_t adcSample   = (uint16_t)(adcSample_us * systemFreq_MHz);

    // TODO: Only applicable for the 3 Shunt , in Single shunt, the min sample is taken care by AV duration and sample
    // delay.
    pPWMData->deadband    = deadband;
    pPWMData->noiseWindow = noiseWindow;
    pPWMData->adcSample   = adcSample;

    /* Sampled at Center of PWM*/
    pPWMData->minCMPValue = (deadband + noiseWindow + adcSample);

    return;
}  // end of HAL_setTriggerParams() function
