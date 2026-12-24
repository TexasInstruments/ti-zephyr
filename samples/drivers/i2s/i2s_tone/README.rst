.. SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
.. SPDX-License-Identifier: LicenseRef-TI-TFL

.. _i2s_tone:

I2S tone
########

Overview
********

Plays Twinkle Twinkle Little Star, stereo 16-bit at 44.1 kHz, from the I2S
controller to the CC3200 Audio BoosterPack. The notes are sine tones from a
lookup table. This is the Zephyr counterpart of the SDK
``cc3200boosterpack_audio_playback`` demo. The SDK demo uses DMA. This sample
uses the Zephyr I2S API and the interrupt driven FIFO path of the driver, so it
also shows how a 44.1 kHz stereo stream behaves without DMA.

Hardware
********

The CC3200 Audio BoosterPack carries the TLV320AIC3254 codec. I2S carries the
audio only. The codec needs its settings over I2C before it makes any sound:
PLL and clock dividers, word length, DAC power-up, headphone routing and
volume. The sample does this with the standard Zephyr I2C API, so no codec
driver is needed.

* Remove jumper J6 (PA0 drives the red LED).
* Wire PB21 data, PB22 WCLK, PB23 BCLK, PA0 SDA and PA1 SCL. The BoosterPack
  has no MCLK pin: it ties the codec clock input to BCLK, and the codec PLL
  multiplies it to the audio clock.
* ``boards/lp_mspm33c321a.overlay`` selects I2S1, clocks it from the HFXT
  crystal and adds the codec node on ``unicomm1_0_i2c`` (address 0x18).
  ``boards/lp_mspm33c321a.conf`` enables ``CONFIG_I2C``.

Building
********

.. code-block:: console

   west build -b lp_mspm33c321a samples/drivers/i2s/i2s_tone

Expected console output at the end: ``I2S tone: DONE``.

Limits
******

The tone is only checked by ear. The sample does not verify the codec output.
Other sample rates need other PLL values from the codec data sheet. The I2S
clock is the 48 MHz HFXT crystal, which gives a 44118 Hz frame rate (0.04%
sharp). The default SYSOSC clock can only reach 43478 Hz, which would make the
tune about 1.4% flat. Tested on LP-MSPM33C321A with the CC3200 Audio
BoosterPack.
