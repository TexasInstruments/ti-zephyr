ti-zephyr
#########

TI's downstream Zephyr SDK: a west-managed module for TI silicon.

Repository layout
******************

.. list-table::
   :header-rows: 1

   * - Path
     - Purpose
   * - ``west.yml``
     - West manifest — pins ``zephyr`` and every TI-relevant module
   * - ``drivers/``
     - Out-of-tree drivers
   * - ``samples/``
     - Out-of-box samples for TI boards
   * - ``tests/``
     - ztest/twister test suites for TI boards
   * - ``dts/``, ``include/``, ``lib/``
     - Devicetree bindings, public headers, libraries
   * - ``applications/``
     - Reference application scaffolding
   * - ``cmake/``
     - Shared CMake extensions
   * - ``doc/``
     - Sphinx documentation sources
   * - ``modules/``
     - TI modules pending their own west projects
   * - ``scripts/``
     - Development tooling

Getting started
****************

Setup, build and flash steps are in the Getting Started guide for each SoC
family. To work from this repository, follow its *Getting Started from GitHub*
page.

.. list-table::
   :header-rows: 1

   * - SoC family
     - Getting Started
     - Getting Started from GitHub
   * - MSPM0
     - `MSPM0 <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/mspm0/getting_started/index.html>`__
     - `MSPM0 setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/mspm0/getting_started/mspm0/developer_setup_guide.html>`__
   * - MSPM33
     - `MSPM33 <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/mspm33/getting_started/index.html>`__
     - `MSPM33 setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/mspm33/getting_started/mspm33/developer_setup_guide.html>`__
   * - AM13
     - `AM13 <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/am13/getting_started/index.html>`__
     - `AM13 setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/am13/getting_started/am13/developer_setup_guide.html>`__
   * - AM62L
     - `AM62L <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/am62l/getting_started/index.html>`__
     - `AM62L setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/am62l/getting_started/am62l/developer_setup_guide.html>`__
   * - CC23xx
     - `CC23xx <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc23xx/getting_started/index.html>`__
     - `CC23xx setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc23xx/getting_started/cc23xx/developer_setup_guide.html>`__
   * - CC27xx
     - `CC27xx <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc27xx/getting_started/index.html>`__
     - `CC27xx setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc27xx/getting_started/cc27xx/developer_setup_guide.html>`__
   * - CC35xx
     - `CC35xx <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc35xx/getting_started/index.html>`__
     - `CC35xx setup <https://texasinstruments.github.io/ti-zephyr/docs/ti-zephyr/cc35xx/getting_started/cc35xx/developer_setup_guide.html>`__

The guide sources are in ``doc/getting_started/``.

License
*******

LicenseRef-TI-TFL License — see the `LICENSE file <LICENSE>`_.

Documentation
*************

TI Zephyr SDK documentation can be build by running following commands.

.. code-block:: shell

 # Ubuntu
 cd zephyrproject/ti-zephyr/doc
 make html SOC=am13

Valid options for SOC are the keys of ``doc/socs.json``: mspm0, mspm33, am13,
am62l, cc23xx, cc27xx and cc35xx.
The following page contains the live documents for all the SOCs

https://texasinstruments.github.io/ti-zephyr/
