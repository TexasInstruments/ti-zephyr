.. SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
.. SPDX-License-Identifier: LicenseRef-TI-TFL

I2S driver test
###############

Tests the ``ti,mspm-i2s`` driver on ``lp_mspm33c321a`` for cases the upstream
``tests/drivers/i2s/i2s_api`` cannot cover. The loopback data and the real
sample rate are both checked.

Suites
******

``i2s_driver_nowire`` (bare board)
  Unsupported options (loopback, gated bit clock, ping-pong, LSB first, mixed
  controller and target clocks, ``I2S_DIR_BOTH``) and bad word sizes are
  refused. Bit clock limits and the divider range are enforced. A refused
  configuration keeps the previous one. Deconfiguring returns queued blocks to
  the slab. Calls on a stream that was never configured, commands that do not
  fit the state, bad block sizes and lengths are refused. A target with no
  controller times out.

``i2s_driver_wired`` (3 jumper wires)
  Data is sent from I2S0 (controller) to I2S1 (target) and compared.

  * I2S, left- and right-justified, PCM short and PCM long formats, 8, 16, 24 and
    32-bit words, 8 to 96 kHz. The data must arrive a whole number of frames
    late at most, so a channel swap or a shifted word fails.
  * One channel on I2S and left-justified, 1 to 4 slots on the PCM formats.
  * Matching clock polarity options on both sides.
  * TX underrun ends in an error, ``I2S_TRIGGER_PREPARE`` recovers it, and no
    slab block is lost.
  * RX overrun (nobody reads) ends in an error, the blocks received before it
    stay readable, and ``I2S_TRIGGER_PREPARE`` recovers it.
  * 100 start and drop cycles followed by one clean transfer.
  * The data pattern of the SDK ``i2s_controller_write_multibyte_fifo_poll``
    example (I2S, 16-bit words, 8 kHz).

``i2s_clock_rate`` (3 jumper wires, same as ``i2s_driver_wired``)
  A loopback data test cannot see a wrong bit clock divider: transmitter and
  receiver share the clock, so the data still matches. This suite receives 16
  blocks, times them with the system clock and compares the measured frame rate
  with the rate the divider should give from the clock reported by the clock
  controller.

  * 8, 16, 32, 44.1, 48 and 96 kHz with 16-bit words.
  * 24 and 32-bit words at 16 and 48 kHz.
  * Left-justified format at 16 and 48 kHz.

  The tolerance is 0.2 percent (2000 ppm). The measured rate and the error in
  ppm are printed for each case. The timing covers whole blocks, so it is
  accurate to roughly one block time divided by the window. With the default
  clock tree both the system clock and the I2S clock derive from SYSOSC, so an
  error of the SYSOSC frequency itself is common to both and is not detected.

Wiring
******

Connect, with a common ground: PB10 to PB8 (WCLK), PB11 to PB9 (BCLK) and
PB12 to PB6 (data).

Building and Running
********************

.. code-block:: console

   west build -b lp_mspm33c321a tests/drivers/i2s/i2s_driver

The default build runs only the suite that needs no wires. To include the wired
suite, build with ``-DCONFIG_I2S_TEST_WIRED=y``. Under twister,
``drivers.i2s.i2s_driver`` runs without wires and
``drivers.i2s.i2s_driver.wired`` needs the ``i2s_loopback_3wire`` fixture.

Not covered
***********

More than four slots, MCLK and the second data pin are not tested yet. The
shape of the signals (duty cycle, data delay, polarity) and the BCLK frequency
are not checked.
