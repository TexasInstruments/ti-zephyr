.. _cmsis_dsp_svm_test:

CMSIS-DSP SVM Polynomial Classifier Test
#########################################

Overview
********

A ztest suite exercising the CMSIS-DSP polynomial support vector machine
classifier. The suite initializes an ``arm_svm_polynomial_instance_f32`` with a
fixed set of 11 support vectors, dual coefficients, and hyperparameters
(intercept, degree, coef0, gamma) pre-trained with scikit-learn, then calls
``arm_svm_polynomial_predict_f32()`` on two 2-D input vectors and checks that
each is classified into its expected class (0 and 1 respectively).

Running
*******

.. code-block:: console

   west twister -p lp_am13e230 -T ../ti-zephyr/tests/lib/cmsis_dsp --device-testing \
       --device-serial /dev/serial/by-id/<xds110-if00> --device-serial-baud 115200 \
       --west-flash="--openocd=<openocd>,--openocd-search=<openocd-scripts>"
