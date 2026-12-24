/*
 * Copyright (c) 2026 Texas Instruments Incorporated
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * Self-checking test of the TI realtimelib / mathlib building blocks.
 *
 * Every check compares a library result with a value worked out by hand or
 * with an independent calculation, then prints PASS/FAIL. The totals are also
 * kept in selftest_* so a debugger can read them on boards without a console.
 */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "angle_gen.h"
#include "clarke.h"
#include "est.h"
#include "filter_fo.h"
#include "ipark.h"
#include "math_types.h"
#include "park.h"
#include "pi.h"
#include "rampgen.h"

#define TOL_ARITH 1e-5f

/* Starting point for the TMU results; the error actually seen is printed. */
#define TOL_TMU 1e-3f

volatile uint32_t selftest_done;
volatile uint32_t selftest_checks;
volatile uint32_t selftest_failed;

static void check(bool ok, const char *what)
{
	selftest_checks++;
	if (!ok) {
		selftest_failed++;
		printk("  FAIL %s\n", what);
	}
}

/* Tolerance is absolute below 1.0 and relative above it. */
static float check_near(float got, float want, float tol, const char *what)
{
	float err = fabsf(got - want);
	float limit = tol * fmaxf(1.0f, fabsf(want));

	selftest_checks++;
	if (!(err <= limit)) {
		selftest_failed++;
		printk("  FAIL %s: got %f, want %f, |err| %f > %f\n", what, (double)got,
		       (double)want, (double)err, (double)limit);
	}
	return err;
}

static void begin(const char *name, uint32_t *failed_before)
{
	printk("%s\n", name);
	*failed_before = selftest_failed;
}

static void end(uint32_t failed_before)
{
	printk("  %s\n", selftest_failed == failed_before ? "ok" : "FAILED");
}

static void test_math_helpers(void)
{
	uint32_t f0;

	begin("MATH helpers", &f0);

	check_near(MATH_sat(5.0f, 1.0f, -1.0f), 1.0f, TOL_ARITH, "sat above max");
	check_near(MATH_sat(-5.0f, 1.0f, -1.0f), -1.0f, TOL_ARITH, "sat below min");
	check_near(MATH_sat(0.25f, 1.0f, -1.0f), 0.25f, TOL_ARITH, "sat inside range");
	check_near(MATH_abs(-2.5f), 2.5f, TOL_ARITH, "abs");
	check_near(MATH_min(1.0f, -2.0f), -2.0f, TOL_ARITH, "min");
	check_near(MATH_max(1.0f, -2.0f), 1.0f, TOL_ARITH, "max");

	check_near(MATH_incrAngle(0.1f, 0.2f), 0.3f, TOL_ARITH, "incrAngle no wrap");
	check_near(MATH_incrAngle(3.0f, 0.5f), 3.5f - MATH_TWO_PI, TOL_ARITH,
		   "incrAngle wraps past +pi");
	check_near(MATH_incrAngle(-3.0f, -0.5f), -3.5f + MATH_TWO_PI, TOL_ARITH,
		   "incrAngle wraps past -pi");

	end(f0);
}

static void test_clarke(void)
{
	/* ia, ib, ic of a balanced set at 0, 30, 90, 135 and -60 degrees, and
	 * the alpha/beta (cos, sin) expected for each.
	 */
	static const float rows[][5] = {
		{1.0f, -0.5f, -0.5f, 1.0f, 0.0f},
		{0.8660254f, 0.0f, -0.8660254f, 0.8660254f, 0.5f},
		{0.0f, 0.8660254f, -0.8660254f, 0.0f, 1.0f},
		{-0.70710678f, 0.96592583f, -0.25881905f, -0.70710678f, 0.70710678f},
		{0.5f, -1.0f, 0.5f, 0.5f, -0.8660254f},
	};
	uint32_t f0;

	begin("CLARKE", &f0);

	for (size_t i = 0; i < ARRAY_SIZE(rows); i++) {
		float alpha, beta;

		CLARKE_run_threeInput(rows[i][0], rows[i][1], rows[i][2], &alpha, &beta);
		check_near(alpha, rows[i][3], TOL_ARITH, "three-input alpha");
		check_near(beta, rows[i][4], TOL_ARITH, "three-input beta");

		CLARKE_run_twoInput(rows[i][0], rows[i][1], &alpha, &beta);
		check_near(alpha, rows[i][3], TOL_ARITH, "two-input alpha");
		check_near(beta, rows[i][4], TOL_ARITH, "two-input beta");
	}

	end(f0);
}

static void test_park_ipark(void)
{
	/* (cos, sin) of the angles 0, 30, 45, 90, 135, -60 and 180 degrees. */
	static const float phasors[][2] = {
		{1.0f, 0.0f},
		{0.8660254f, 0.5f},
		{0.70710678f, 0.70710678f},
		{0.0f, 1.0f},
		{-0.70710678f, 0.70710678f},
		{0.5f, -0.8660254f},
		{-1.0f, 0.0f},
	};
	static PARK_Obj park_obj;
	static IPARK_Obj ipark_obj;
	const MATH_Vec2 in = {.value = {0.7f, -0.3f}};
	PARK_Handle park;
	IPARK_Handle ipark;
	uint32_t f0;

	begin("PARK / IPARK", &f0);

	check(PARK_init(&park_obj, 1) == NULL, "PARK_init rejects a too-small buffer");
	check(IPARK_init(&ipark_obj, 1) == NULL, "IPARK_init rejects a too-small buffer");
	park = PARK_init(&park_obj, sizeof(park_obj));
	ipark = IPARK_init(&ipark_obj, sizeof(ipark_obj));
	check(park == &park_obj, "PARK_init returns the supplied buffer");
	check(ipark == &ipark_obj, "IPARK_init returns the supplied buffer");

	for (size_t i = 0; i < ARRAY_SIZE(phasors); i++) {
		const MATH_Vec2 ph = {.value = {phasors[i][0], phasors[i][1]}};
		MATH_Vec2 got_ph, dq, back;

		PARK_setPhasor(park, &ph);
		PARK_getPhasor(park, &got_ph);
		check_near(got_ph.value[0], ph.value[0], TOL_ARITH, "PARK phasor cos");
		check_near(got_ph.value[1], ph.value[1], TOL_ARITH, "PARK phasor sin");

		PARK_run(park, &in, &dq);
		check_near(dq.value[0] * dq.value[0] + dq.value[1] * dq.value[1],
			   in.value[0] * in.value[0] + in.value[1] * in.value[1], TOL_ARITH,
			   "PARK preserves the vector length");

		IPARK_setPhasor(ipark, &ph);
		IPARK_run(ipark, &dq, &back);
		check_near(back.value[0], in.value[0], TOL_ARITH, "IPARK(PARK(x)) alpha");
		check_near(back.value[1], in.value[1], TOL_ARITH, "IPARK(PARK(x)) beta");
	}

	{
		/* A unit alpha vector seen from a frame rotated by 30 degrees. */
		const MATH_Vec2 ph30 = {.value = {0.8660254f, 0.5f}};
		const MATH_Vec2 alpha_axis = {.value = {1.0f, 0.0f}};
		MATH_Vec2 dq;

		PARK_setPhasor(park, &ph30);
		PARK_run(park, &alpha_axis, &dq);
		check_near(dq.value[0], 0.8660254f, TOL_ARITH, "PARK 30 deg: d");
		check_near(dq.value[1], -0.5f, TOL_ARITH, "PARK 30 deg: q");
	}
	{
		/* A unit d vector in a frame rotated by 90 degrees points along beta. */
		const MATH_Vec2 ph90 = {.value = {0.0f, 1.0f}};
		const MATH_Vec2 d_axis = {.value = {1.0f, 0.0f}};
		MATH_Vec2 ab;

		IPARK_setPhasor(ipark, &ph90);
		IPARK_run(ipark, &d_axis, &ab);
		check_near(ab.value[0], 0.0f, TOL_ARITH, "IPARK 90 deg: alpha");
		check_near(ab.value[1], 1.0f, TOL_ARITH, "IPARK 90 deg: beta");
	}

	end(f0);
}

static void test_angle_gen(void)
{
	static ANGLE_GEN_Obj obj;
	ANGLE_GEN_Handle h;
	float angle;
	bool in_range = true;
	uint32_t f0;

	begin("ANGLE_GEN", &f0);

	check(ANGLE_GEN_init(&obj, 1) == NULL, "init rejects a too-small buffer");
	h = ANGLE_GEN_init(&obj, sizeof(obj));
	check(h == &obj, "init returns the supplied buffer");

	/* 50 Hz at 10 kHz: 200 steps per turn, 0.0314159 rad per step. */
	ANGLE_GEN_setParams(h, 1.0e-4f);
	check_near(ANGLE_GEN_getAngle(h), 0.0f, TOL_ARITH, "angle starts at zero");

	for (int k = 1; k <= 400; k++) {
		ANGLE_GEN_run(h, 50.0f);
		angle = ANGLE_GEN_getAngle(h);
		if (angle > MATH_PI + 1e-3f || angle < -MATH_PI - 1e-3f) {
			in_range = false;
		}
		if (k == 50) {
			check_near(angle, MATH_PI_OVER_TWO, 1e-3f, "quarter turn");
		} else if (k == 150) {
			check_near(angle, -MATH_PI_OVER_TWO, 1e-3f, "three-quarter turn wraps");
		} else if (k == 400) {
			check_near(angle, 0.0f, 1e-3f, "two full turns");
		}
	}
	check(in_range, "angle stays within +/-pi");

	ANGLE_GEN_setAngle(h, 0.0f);
	for (int k = 0; k < 50; k++) {
		ANGLE_GEN_run(h, -50.0f);
	}
	check_near(ANGLE_GEN_getAngle(h), -MATH_PI_OVER_TWO, 1e-3f, "negative frequency");

	ANGLE_GEN_setAngle(h, 1.25f);
	check_near(ANGLE_GEN_getAngle(h), 1.25f, TOL_ARITH, "setAngle / getAngle");

	end(f0);
}

static void test_rampgen(void)
{
	static RAMPGEN ramp;
	bool in_range = true;
	uint32_t f0;

	begin("RAMPGEN", &f0);

	/* 10 Hz ramp at 1 kHz: 100 steps per turn. */
	RAMPGEN_reset(&ramp);
	RAMPGEN_config(&ramp, 1000.0f, 10.0f);

	for (int k = 1; k <= 300; k++) {
		RAMPGEN_run(&ramp);
		if (ramp.out < 0.0f || ramp.out > 1.0f + 1e-4f) {
			in_range = false;
		}
		if (k == 50) {
			check_near(ramp.out, 0.5f, 1e-4f, "half turn");
		} else if (k == 150) {
			check_near(ramp.out, 0.5f, 1e-3f, "half turn after one wrap");
		}
	}
	check(in_range, "output stays within 0..1 pu");

	RAMPGEN_reset(&ramp);
	check_near(ramp.out, 0.0f, TOL_ARITH, "reset");

	end(f0);
}

static void test_pi(void)
{
	static PI_Obj obj;
	PI_Handle h;
	float out = 0.0f;
	float kp, ki, lo, hi;
	uint32_t f0;

	begin("PI", &f0);

	check(PI_init(&obj, 1) == NULL, "init rejects a too-small buffer");
	h = PI_init(&obj, sizeof(obj));
	check(h == &obj, "init returns the supplied buffer");

	PI_setGains(h, 0.5f, 0.1f);
	PI_setMinMax(h, -10.0f, 10.0f);
	PI_setUi(h, 0.0f);
	PI_getGains(h, &kp, &ki);
	PI_getMinMax(h, &lo, &hi);
	check_near(kp, 0.5f, TOL_ARITH, "Kp round trip");
	check_near(ki, 0.1f, TOL_ARITH, "Ki round trip");
	check_near(lo, -10.0f, TOL_ARITH, "outMin round trip");
	check_near(hi, 10.0f, TOL_ARITH, "outMax round trip");

	/* Constant error 1.0: Up = 0.5, Ui grows by Ki * Up = 0.05 per step. */
	PI_run(h, 1.0f, 0.0f, &out);
	check_near(out, 0.55f, TOL_ARITH, "PI_run step 1");
	PI_run(h, 1.0f, 0.0f, &out);
	check_near(out, 0.60f, TOL_ARITH, "PI_run step 2");
	PI_run(h, 1.0f, 0.0f, &out);
	check_near(out, 0.65f, TOL_ARITH, "PI_run step 3");
	check_near(PI_getUi(h), 0.15f, TOL_ARITH, "integrator after 3 steps");

	/* Parallel form: Ui grows by Ki * error, feed-forward is added to the output. */
	PI_setGains(h, 0.0f, 0.1f);
	PI_setUi(h, 0.0f);
	for (int k = 0; k < 5; k++) {
		PI_run_parallel(h, 1.0f, 0.0f, 0.25f, &out);
	}
	check_near(PI_getUi(h), 0.5f, TOL_ARITH, "parallel integrator after 5 steps");
	check_near(out, 0.75f, TOL_ARITH, "parallel output with feed-forward");

	/* Series form: Ui grows by Ki * Up (as PI_run), feed-forward is added to the output. */
	PI_setGains(h, 0.5f, 0.1f);
	PI_setUi(h, 0.0f);
	for (int k = 0; k < 3; k++) {
		PI_run_series(h, 1.0f, 0.0f, 0.25f, &out);
	}
	check_near(PI_getUi(h), 0.15f, TOL_ARITH, "series integrator after 3 steps");
	check_near(out, 0.90f, TOL_ARITH, "series output with feed-forward");

	/* Output and integrator clamp, so the integrator cannot wind up. */
	PI_setGains(h, 0.5f, 0.1f);
	PI_setMinMax(h, -0.5f, 0.5f);
	PI_setUi(h, 0.0f);
	for (int k = 0; k < 100; k++) {
		PI_run(h, 1.0f, 0.0f, &out);
	}
	check_near(out, 0.5f, TOL_ARITH, "output clamps at outMax");
	check_near(PI_getUi(h), 0.5f, TOL_ARITH, "integrator clamps at outMax");
	for (int k = 0; k < 100; k++) {
		PI_run(h, -1.0f, 0.0f, &out);
	}
	check_near(out, -0.5f, TOL_ARITH, "output clamps at outMin");

	/* Closed loop around a first-order plant y += 0.1 * (u - y). */
	PI_setMinMax(h, -10.0f, 10.0f);
	PI_setUi(h, 0.0f);
	{
		float y = 0.0f;

		for (int k = 0; k < 200; k++) {
			PI_run(h, 1.0f, y, &out);
			y += 0.1f * (out - y);
		}
		check_near(y, 1.0f, 1e-3f, "closed loop reaches the reference");
	}

	/* Same loop with the output limited to 0.5 cannot get past 0.5. */
	PI_setMinMax(h, -0.5f, 0.5f);
	PI_setUi(h, 0.0f);
	{
		float y = 0.0f;

		for (int k = 0; k < 200; k++) {
			PI_run(h, 1.0f, y, &out);
			y += 0.1f * (out - y);
		}
		check_near(y, 0.5f, 1e-3f, "limited closed loop settles at the limit");
	}

	end(f0);
}

static void test_filter_fo(void)
{
	static FILTER_FO_Obj obj;
	FILTER_FO_Handle h;
	float y = 0.0f;
	float x1, y1;
	uint32_t f0;

	begin("FILTER_FO", &f0);

	check(FILTER_FO_init(&obj, 1) == NULL, "init rejects a too-small buffer");
	h = FILTER_FO_init(&obj, sizeof(obj));
	check(h == &obj, "init returns the supplied buffer");

	/* y[n] = 0.1 x[n] + 0.1 x[n-1] + 0.8 y[n-1], DC gain 0.2 / 0.2 = 1. */
	FILTER_FO_setNumCoeffs(h, 0.1f, 0.1f);
	FILTER_FO_setDenCoeffs(h, -0.8f);
	FILTER_FO_setInitialConditions(h, 0.0f, 0.0f);

	y = FILTER_FO_run(h, 1.0f);
	check_near(y, 0.1f, TOL_ARITH, "step response sample 1");
	y = FILTER_FO_run(h, 1.0f);
	check_near(y, 0.28f, TOL_ARITH, "step response sample 2");
	y = FILTER_FO_run(h, 1.0f);
	check_near(y, 0.424f, TOL_ARITH, "step response sample 3");
	y = FILTER_FO_run(h, 1.0f);
	check_near(y, 0.5392f, TOL_ARITH, "step response sample 4");
	for (int k = 0; k < 196; k++) {
		y = FILTER_FO_run(h, 1.0f);
	}
	check_near(y, 1.0f, 1e-4f, "step response settles at the DC gain");

	FILTER_FO_getInitialConditions(h, &x1, &y1);
	check_near(x1, 1.0f, TOL_ARITH, "stored x[n-1]");
	check_near(y1, y, TOL_ARITH, "stored y[n-1]");

	/* Starting from the steady state of a constant input it must not move. */
	FILTER_FO_setInitialConditions(h, 1.0f, 1.0f);
	check_near(FILTER_FO_run(h, 1.0f), 1.0f, TOL_ARITH, "steady state holds");

	end(f0);
}

static void test_est_link(void)
{
	EST_Handle e0, e1;
	uint32_t f0;

	begin("EST (prebuilt FAST archive)", &f0);

	e0 = EST_initEst(0);
	e1 = EST_initEst(1);
	check(e0 != NULL, "estimator 0 handle");
	check(e1 != NULL, "estimator 1 handle");
	check(e0 != e1, "estimators have separate storage");
	check(EST_initEst(0) == e0, "initEst is repeatable");
	check(EST_initEst(4) == NULL, "libfast_full_lib_4mtr holds only estimators 0..3");

	end(f0);
}

#ifdef CONFIG_APP_TEST_TMU
static float tmu_max_err;

static void tmu_near(float got, float want, const char *what)
{
	float err = check_near(got, want, TOL_TMU, what);

	if (err > tmu_max_err) {
		tmu_max_err = err;
	}
}

static void test_tmu_functions(void)
{
	/* x, sin(x), cos(x) */
	static const float trig[][3] = {
		{0.0f, 0.0f, 1.0f},
		{0.52359878f, 0.5f, 0.8660254f},
		{0.78539816f, 0.70710678f, 0.70710678f},
		{1.57079633f, 1.0f, 0.0f},
		{3.14159265f, 0.0f, -1.0f},
		{-1.04719755f, -0.8660254f, 0.5f},
		{2.5f, 0.59847214f, -0.80114362f},
	};
	/* y, x, atan2(y, x) covering every quadrant and both axes */
	static const float at2[][3] = {
		{1.0f, 1.0f, 0.78539816f},
		{1.0f, -1.0f, 2.35619449f},
		{-1.0f, -1.0f, -2.35619449f},
		{-1.0f, 1.0f, -0.78539816f},
		{0.0f, -1.0f, 3.14159265f},
		{1.0f, 0.0f, 1.57079633f},
		{0.5f, 2.0f, 0.24497866f},
	};
	uint32_t f0;

	begin("TMU intrinsics (sinf/cosf/atan2f/sqrtf/expf/logf/divf)", &f0);

	for (size_t i = 0; i < ARRAY_SIZE(trig); i++) {
		tmu_near(sinf(trig[i][0]), trig[i][1], "sinf");
		tmu_near(cosf(trig[i][0]), trig[i][2], "cosf");
	}
	for (size_t i = 0; i < ARRAY_SIZE(at2); i++) {
		tmu_near(atan2f(at2[i][0], at2[i][1]), at2[i][2], "atan2f");
	}

	tmu_near(atanf(1.0f), 0.78539816f, "atanf(1)");
	tmu_near(asinf(0.5f), 0.52359878f, "asinf(0.5)");
	tmu_near(acosf(0.5f), 1.04719755f, "acosf(0.5)");

	tmu_near(sqrtf(0.25f), 0.5f, "sqrtf(0.25)");
	tmu_near(sqrtf(2.0f), 1.41421356f, "sqrtf(2)");
	tmu_near(sqrtf(100.0f), 10.0f, "sqrtf(100)");

	tmu_near(expf(-1.0f), 0.36787944f, "expf(-1)");
	tmu_near(expf(0.0f), 1.0f, "expf(0)");
	tmu_near(expf(1.0f), 2.71828183f, "expf(1)");

	tmu_near(logf(1.0f), 0.0f, "logf(1)");
	tmu_near(logf(2.0f), 0.69314718f, "logf(2)");
	tmu_near(logf(10.0f), 2.30258509f, "logf(10)");

	tmu_near(divf_tmu(1.0f, 4.0f), 0.25f, "divf(1, 4)");
	tmu_near(divf_tmu(10.0f, 3.0f), 3.3333333f, "divf(10, 3)");
	tmu_near(divf_tmu(-6.0f, 2.0f), -3.0f, "divf(-6, 2)");

	end(f0);
}

static void test_tmu_foc_chain(void)
{
	/* Three-phase currents at an angle that sweeps through two electrical
	 * turns: Clarke must give (cos, sin), and a Park transform at the same
	 * angle must then give a constant d = 1, q = 0.
	 */
	static ANGLE_GEN_Obj gen_obj;
	static PARK_Obj park_obj;
	static IPARK_Obj ipark_obj;
	ANGLE_GEN_Handle gen;
	PARK_Handle park;
	IPARK_Handle ipark;
	float max_d_err = 0.0f, max_q_err = 0.0f, max_rt_err = 0.0f;
	uint32_t f0;

	begin("TMU chain: ANGLE_GEN -> CLARKE -> PARK -> IPARK", &f0);

	gen = ANGLE_GEN_init(&gen_obj, sizeof(gen_obj));
	park = PARK_init(&park_obj, sizeof(park_obj));
	ipark = IPARK_init(&ipark_obj, sizeof(ipark_obj));
	ANGLE_GEN_setParams(gen, 1.0e-4f);

	for (int k = 0; k < 400; k++) {
		float th, ia, ib, ic, alpha, beta, e;
		MATH_Vec2 ab, dq, back;

		ANGLE_GEN_run(gen, 50.0f);
		th = ANGLE_GEN_getAngle(gen);

		ia = cosf(th);
		ib = cosf(th - MATH_TWO_PI / 3.0f);
		ic = cosf(th + MATH_TWO_PI / 3.0f);
		CLARKE_run_threeInput(ia, ib, ic, &alpha, &beta);
		ab.value[0] = alpha;
		ab.value[1] = beta;

		PARK_setup(park, th);
		PARK_run(park, &ab, &dq);
		e = fabsf(dq.value[0] - 1.0f);
		max_d_err = e > max_d_err ? e : max_d_err;
		e = fabsf(dq.value[1]);
		max_q_err = e > max_q_err ? e : max_q_err;

		IPARK_setup(ipark, th);
		IPARK_run(ipark, &dq, &back);
		e = fmaxf(fabsf(back.value[0] - alpha), fabsf(back.value[1] - beta));
		max_rt_err = e > max_rt_err ? e : max_rt_err;
	}

	tmu_near(max_d_err, 0.0f, "max |d - 1| over the sweep");
	tmu_near(max_q_err, 0.0f, "max |q| over the sweep");
	tmu_near(max_rt_err, 0.0f, "max IPARK(PARK(x)) error over the sweep");

	end(f0);
}
#endif /* CONFIG_APP_TEST_TMU */

int main(void)
{
	printk("REALTIMELIB SELFTEST on %s\n", CONFIG_BOARD_TARGET);

	test_math_helpers();
	test_clarke();
	test_park_ipark();
	test_angle_gen();
	test_rampgen();
	test_pi();
	test_filter_fo();
	test_est_link();

#ifdef CONFIG_APP_TEST_TMU
	test_tmu_functions();
	test_tmu_foc_chain();
	printk("TMU max abs error: %f\n", (double)tmu_max_err);
#else
	printk("TMU tests skipped (CONFIG_APP_TEST_TMU=n)\n");
#endif
	printk("TMU tests skipped (CONFIG_APP_TEST_TMU=n)\n");

	if (selftest_failed == 0) {
		printk("REALTIMELIB SELFTEST: PASS (%u checks)\n", selftest_checks);
	} else {
		printk("REALTIMELIB SELFTEST: FAIL (%u of %u checks)\n", selftest_failed,
		       selftest_checks);
	}
	selftest_done = 1;

	return 0;
}
