.. _cmsis_dsp_fft_test:

CMSIS-DSP FFT Bin Test
#######################

Overview
********

A ztest suite exercising the CMSIS-DSP complex FFT path on a fixed 1024-point
input signal (``testInput_f32_10khz``). 

The test:
* initializes a 1024-point ``f32`` complex FFT instance with
  ``arm_cfft_init_1024_f32()``,
* runs the forward CFFT in place with ``arm_cfft_f32()``,
* computes the magnitude of each bin with ``arm_cmplx_mag_f32()``,
* finds the bin with maximum energy with ``arm_max_f32()``,

and checks that the resulting bin index matches the known reference index
(213) for this input signal.

Running
*******

.. code-block:: console

   west twister -p lp_am13e230 -T ../ti-zephyr/tests/lib/cmsis_dsp --device-testing \
       --device-serial /dev/serial/by-id/<xds110-if00> --device-serial-baud 115200 \
       --west-flash="--openocd=<openocd>,--openocd-search=<openocd-scripts>"
