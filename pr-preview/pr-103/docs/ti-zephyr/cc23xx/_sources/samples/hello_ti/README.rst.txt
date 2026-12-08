.. ti-socs: mspm0 mspm33 am13 am62l cc23xx cc27xx

.. _sample-hello-ti:

Hello TI
########

Overview
********

A minimal application that prints "Hello TI!" and the board target to the UART console. Use this
sample to verify that the build toolchain, west workspace, and board flashing
are all working correctly before moving on to more complex samples.

The output includes the board name so you can confirm the correct board target
was used.

Building and Running
********************

Replace ``<board>`` with the ID of your board. The supported boards are listed
in the |soc_board_support|.

.. code-block:: console

   west build -p always -b <board> ti-zephyr/samples/hello_ti
   west flash

Sample Output
*************

.. code-block:: console

   *** Booting Zephyr OS build v4.4.0-ti ***
   Hello TI! <board target>

.. Board CI test, do not merge.
