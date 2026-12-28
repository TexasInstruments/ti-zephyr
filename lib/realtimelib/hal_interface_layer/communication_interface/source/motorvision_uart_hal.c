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
 */

/*
 * motorvision_uart_hal.c -- MotorVision UART HAL implementation
 *
 * Provides UART TX primitives and the RX interrupt handler for the
 * MotorVision protocol. The UART instance is injected via MV_Uart_Init()
 * so this file contains no hardcoded SysConfig-generated symbols.
 *
 * The solution's isr.c owns the vector table entry (ISR function name) and
 * delegates all communication stack logic to MV_Uart_HandleRxInterrupt().
 */

#include <zephyr/drivers/uart.h>
#include "motorvision_uart_hal.h"
#include "export.h"

/* ========================================================================== */
/*                           Module-Level State                               */
/* ========================================================================== */

/* Context struct -- all module-level state in one place (compliance rule 10). */
typedef struct
{
    /* Zephyr UART device set by MV_Uart_Init(). */
    const struct device *UartDev;

    /* Accumulation buffer for incoming MotorVision RX packets.
     * Bytes are collected across multiple ISR invocations (one byte per
     * interrupt when RX FIFO threshold = NOT_EMPTY) until a complete
     * EXPORT_RX_BUFFER_SIZE-byte packet has been received. */
    uint16_t RxBuffer[EXPORT_RX_BUFFER_SIZE];

    /* Number of bytes accumulated so far in RxBuffer. */
    uint16_t RxIndex;
} MV_Uart_ContextType;

static MV_Uart_ContextType MV_Uart_Ctx = {NULL, {0U}, 0U};

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/* NOTE-MT: Zephyr has no per-instance ISR symbol like SERIAL_DATA_PLOT_INT_Handler. Interrupt-driven UART needs
 * CONFIG_UART_INTERRUPT_DRIVEN=y and the callback registered here. The RX interrupt is on FIFO-not-empty.
 * TODO-MT: MotorVision needs 7,812,500 baud on a UART with its own pins; the board console already uses unicomm4
 * (PA0/PA1, 115200). Needs a second UART node in the overlay (or the console moved) and a driver able to hit
 * that baud rate. */
static void MV_Uart_IsrCallback(const struct device *dev, void *userData)
{
    ARG_UNUSED(userData);
    MV_Uart_HandleRxInterrupt(dev);
}

void MV_Uart_Init(const struct device *uartDev)
{
    MV_Uart_Ctx.UartDev = uartDev;

    if (uartDev != NULL)
    {
        uart_irq_callback_user_data_set(uartDev, MV_Uart_IsrCallback, NULL);
        uart_irq_rx_enable(uartDev);
    }
}

int32_t MV_Uart_Transmit(const char *data, uint16_t length)
{
    int32_t retVal = 0;

    if (MV_Uart_Ctx.UartDev == NULL)
    {
        retVal = -1;
    }
    else
    {
        /* Non-blocking: uart_fifo_fill() copies only what fits in the TX FIFO */
        int sent = uart_fifo_fill(MV_Uart_Ctx.UartDev, (const uint8_t *)data, (int)length);

        if (sent < (int)length)
        {
            retVal = -2; /* TX FIFO full */
        }
    }

    return retVal;
}

void MV_Uart_HandleRxInterrupt(const struct device *uartDev)
{
    uint8_t byte;

    uart_irq_update(uartDev);

    if (uart_irq_rx_ready(uartDev) != 0)
    {
        /* Drain the RX FIFO; bytes accumulate across ISR invocations until a full packet is assembled. */
        while (uart_fifo_read(uartDev, &byte, 1) == 1)
        {
            MV_Uart_Ctx.RxBuffer[MV_Uart_Ctx.RxIndex] = (uint16_t)byte;
            MV_Uart_Ctx.RxIndex++;

            if (MV_Uart_Ctx.RxIndex >= EXPORT_RX_BUFFER_SIZE)
            {
                EXPORT_rxCallback(MV_Uart_Ctx.RxBuffer, EXPORT_RX_BUFFER_SIZE);
                MV_Uart_Ctx.RxIndex = 0U;
            }
        }
    }
}
