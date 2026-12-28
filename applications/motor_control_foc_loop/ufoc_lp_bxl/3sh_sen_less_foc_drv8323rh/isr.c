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

#include "application.h"
#include "mtr_config.h"
#include "main.h"
#include "motorvision.h"
#include "motorvision_uart_hal.h"
#include <zephyr/irq.h>

/* NOTE-MT: scope pin (PA23) that is high for the duration of the control ISR, so ISR execution time can be measured
 * externally. The pad is configured by a gpio-hog node in the overlay; this spec is only the runtime handle. Each
 * HAL_setGPIO*() is a driver API call (device -> api -> port_set_bits_raw) and therefore adds ISR time that the
 * original single-register write did not have, so timing measured with this pin is slightly pessimistic. */
static const struct gpio_dt_spec isrTimingGpio = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), isr_timing_gpios);

MOTOR_CTRL_RAMFUNC void motor1CtrlISR_Handler(const void *arg)
{
    ARG_UNUSED(arg);

    /* Acknowledge ADC interrupt */
    HAL_ackMtrADCInt(&motorVars_M1.halInterface->halFOCConfigHandle->intCfg);

    HAL_setGPIOHigh(&isrTimingGpio);

    /* Runs the FOC Control for the Motor 1 */
    application_run((MOTOR_Handle)&motorVars_M1);

    // runMotorDataLogging(&systemVars);

    MOTORVISION_capturePlotData();  // Capture to ping-pong buffer

    HAL_setGPIOLow(&isrTimingGpio);

    systemVars.timerCntFOCCtrlISR++;
}

/**
 * \brief Connect the control ISR to the ADC0 INT1 interrupt, priority 0.
 *
 * NOTE-MT: replaces HAL_registerInterrupt()/the SDK vector table. IRQ_CONNECT is static, so it must use compile-time
 * values. The MotorVision UART RX ISR no longer lives here: it is a callback registered by MV_Uart_Init() through
 * uart_irq_callback_user_data_set().
 */
void motor1CtrlISR_Connect(void)
{
    IRQ_CONNECT(DT_IRQN(DT_NODELABEL(adc0)), 0, motor1CtrlISR_Handler, NULL, 0);
}
