Step 3: Build Hello TI Example
#################################

Build the Hello TI sample (``ti-zephyr/samples/hello_ti``) from the
``ti-zephyr`` folder of the SDK, with the Python environment activated as
described in the previous step.

Replace ``<board>`` with one of ``lp_em_cc2340r53``, ``lp_em_cc2340r53_wcsp``,
``lp_em_cc2340r5moda`` or ``lp_em_cc2341r10``:

.. code-block:: shell

   cd <sdk-install-dir>/ti-zephyr
   west build -p always -b <board> samples/hello_ti
