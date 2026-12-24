.. ti-socs: am13

.. _test-realtimelib-ti:

Realtimelib library self-test
###############################

Overview
********

Exercises the TI ``realtimelib`` and ``mathlib`` building blocks on the target
and checks each result against a value worked out by hand or by an independent
calculation. Covered:

* ``MATH`` helpers: ``MATH_sat``, ``MATH_incrAngle`` and friends.
* ``CLARKE``: three-input and two-input forms on balanced current sets.
* ``PARK`` / ``IPARK``: known rotations, vector length, and the round trip.
* ``ANGLE_GEN`` and ``RAMPGEN``: step size, wrap-around, reset.
* ``PI``: ``PI_run``, ``PI_run_parallel`` and ``PI_run_series``, output and
  integrator clamping, and closed loops around a first-order plant.
* ``FILTER_FO``: step response sample by sample and the DC gain.
* ``EST``: ``EST_initEst`` from the prebuilt FAST archive, as a link check.
* TMU intrinsics (``CONFIG_APP_TEST_TMU``): ``sinf``, ``cosf``, ``atanf``,
  ``atan2f`` in all quadrants, ``asinf``, ``acosf``, ``sqrtf``, ``expf``,
  ``logf``, ``divf_tmu``, and an ``ANGLE_GEN`` -> ``CLARKE`` -> ``PARK`` ->
  ``IPARK`` chain over two electrical turns.

Reading the result
******************

The totals are kept in three global variables so that they can be checked without a console as well:

* ``selftest_done``: 1 once every test has run.
* ``selftest_checks``: number of checks executed.
* ``selftest_failed``: number of checks that failed; 0 means pass.

Building and Running
********************

.. code-block:: console

   west build -p always -b lp_am13e230 ti-zephyr/applications/test_realtimelib
   west flash

Add ``-DCONFIG_APP_TEST_TMU=n`` to skip the checks that execute CDE
instructions.
