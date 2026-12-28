.. SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
.. SPDX-License-Identifier: LicenseRef-TI-TFL

TI MSPM0 TIMA PWM Test
######################

Exercises duty and polarity, the dead band generator, period updates while
running and the PWM events of the MSPM0 timer PWM driver on a TIMA instance.
CCP0 and its complementary output CCP0N run through the dead band generator,
and each is wired to a plain GPIO input that the test samples while the PWM
runs. The tests check that:

- 0 %, 25 %, 75 % and 100 % duty and inverted polarity give the expected high
  times on both outputs, which are never high together
- the rising and falling edge delays match ``ti,deadband-rise`` and
  ``ti,deadband-fall`` within 20 %. The two must differ, so a swapped field
  fails the test.
- a period change made while the PWM runs takes effect at a zero event without
  cutting or stretching the running period, also over a sequence of period and
  duty updates
- period and compare events each fire once per PWM period, stop after the
  callback is removed, and unsupported events are rejected
- out of range ``pwm_set_cycles()`` arguments are rejected and leave the
  running PWM alone

Only dead band mode 0 (edge-aligned PWM) is covered.

Wiring
******

A pin assigned to the timer cannot be read through GPIO DIN on MSPM0, because
the IOMUX input mux only feeds the selected peripheral function. The outputs
are therefore jumpered to two GPIO inputs, the same pins on every board:

======  =========  =====
Output  Timer pin  Sense
======  =========  =====
CCP0    PA8        PA24
CCP0N   PA9        PA25
======  =========  =====

Twister runs the test only on boards with the ``pwm_tima_loopback`` fixture.

Supported Boards
****************

- ``lp_mspm0g3519``
- ``lp_mspm0l2228``
- ``lp_mspm33c321a``
