/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-License-Identifier: LicenseRef-TI-TFL
 */

/*
 * MSPM0 TIMA PWM test: duty and polarity, dead band generation, period updates
 * and PWM events.
 *
 * The main output (CCP0) and the complementary output (CCP0N) are wired to two
 * plain GPIO inputs, which the test samples while the PWM runs. A pin owned by
 * the timer cannot be read through GPIO DIN, since the IOMUX input mux only
 * feeds the selected peripheral function, hence the wires.
 *
 * With dead band mode 0 and a reference pulse of P ticks in a period of T:
 * the main output is high for P - rise ticks, the complementary output for
 * T - P - fall ticks, and the gap between one output going low and the other
 * going high is rise (cmpl off -> main on) or fall (main off -> cmpl on).
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/ztest.h>

#define USER_NODE DT_PATH(zephyr_user)
#define PWM_NODE  DT_PWMS_CTLR(USER_NODE)

#define MAIN_PIN      DT_GPIO_PIN_BY_IDX(USER_NODE, sense_gpios, 0)
#define CMPL_PIN      DT_GPIO_PIN_BY_IDX(USER_NODE, sense_gpios, 1)
#define DB_RISE_TICKS DT_PROP(PWM_NODE, ti_deadband_rise)
#define DB_FALL_TICKS DT_PROP(PWM_NODE, ti_deadband_fall)

BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(USER_NODE, sense_gpios, 0),
			  DT_GPIO_CTLR_BY_IDX(USER_NODE, sense_gpios, 1)),
	     "both sense pins must be on one port so they are read together");
BUILD_ASSERT(DB_RISE_TICKS != DB_FALL_TICKS,
	     "use different rise and fall delays so a swapped field is caught");

/* PWM period in timer ticks, long enough for each half to hold several dead bands */
#define PERIOD_TICKS  1000U
#define SAMPLE_MS     200
/* Measured times must be within this percentage of the programmed ones */
#define TOLERANCE_PCT 20

/* Sampled output levels */
#define LVL_MAIN BIT(1)
#define LVL_CMPL BIT(0)

static const struct pwm_dt_spec pwm = PWM_DT_SPEC_GET(USER_NODE);
static const struct device *const port =
	DEVICE_DT_GET(DT_GPIO_CTLR_BY_IDX(USER_NODE, sense_gpios, 0));
static uint64_t ticks_per_sec;

/* Statistics of a set of spans, in CPU cycles */
struct span_stats {
	uint64_t sum;
	uint32_t n;
	uint32_t min;
	uint32_t max;
};

struct measurement {
	struct span_stats rise;      /* cmpl off -> main on */
	struct span_stats fall;      /* main off -> cmpl on */
	struct span_stats main_high; /* main on -> main off */
	struct span_stats cmpl_high; /* cmpl on -> cmpl off */
	uint32_t samples;
	uint32_t n_main;
	uint32_t n_cmpl;
	uint32_t n_off;
	uint32_t overlaps; /* samples with both outputs high */
	uint32_t glitches; /* a gap that ended on the output it started from */
};

static uint32_t read_levels(void)
{
	gpio_port_value_t v;

	(void)gpio_port_get_raw(port, &v);

	return (((v >> MAIN_PIN) & 1U) ? LVL_MAIN : 0U) | (((v >> CMPL_PIN) & 1U) ? LVL_CMPL : 0U);
}

static uint64_t ticks_to_us(uint32_t ticks)
{
	return (uint64_t)ticks * USEC_PER_SEC / ticks_per_sec;
}

static bool within(uint64_t got, uint64_t want)
{
	uint64_t tol = want * TOLERANCE_PCT / 100U;

	return got + tol >= want && got <= want + tol;
}

static bool within_any(uint64_t got_us, const uint32_t *ticks, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		if (within(got_us, ticks_to_us(ticks[i]))) {
			return true;
		}
	}

	return false;
}

static void set_pwm(uint32_t period, uint32_t pulse, pwm_flags_t flags)
{
	zassert_ok(pwm_set_cycles(pwm.dev, pwm.channel, period, pulse, flags));
	/* The new setting applies at the next zero event */
	k_msleep(50);
}

static void set_duty(uint32_t pulse_ticks)
{
	set_pwm(PERIOD_TICKS, pulse_ticks, pwm.flags);
}

/* Set a fixed duty and return the steady output levels */
static uint32_t levels_at_duty(uint32_t pulse_ticks)
{
	uint32_t lv;

	set_duty(pulse_ticks);
	lv = read_levels();
	TC_PRINT("duty %u/%u ticks: main %u cmpl %u\n", pulse_ticks, PERIOD_TICKS,
		 !!(lv & LVL_MAIN), !!(lv & LVL_CMPL));

	return lv;
}

static void span_add(struct span_stats *s, uint32_t cyc)
{
	s->sum += cyc;
	s->min = (s->n == 0U || cyc < s->min) ? cyc : s->min;
	s->max = MAX(s->max, cyc);
	s->n++;
}

static uint64_t span_avg_us(const struct span_stats *s)
{
	return s->n ? k_cyc_to_us_floor64(s->sum / s->n) : 0U;
}

static void span_print(const char *name, const struct span_stats *s)
{
	TC_PRINT("  %s: %u spans, avg %llu us, min %llu us, max %llu us\n", name, s->n,
		 span_avg_us(s), k_cyc_to_us_floor64(s->min), k_cyc_to_us_floor64(s->max));
}

/* Sample both outputs for SAMPLE_MS and collect the spans between their edges */
static void measure(struct measurement *m)
{
	uint32_t main_on = 0, cmpl_on = 0, gap_start = 0, gap_from = 0;
	uint32_t start = k_uptime_get_32();
	uint32_t prev = read_levels();

	memset(m, 0, sizeof(*m));

	while (k_uptime_get_32() - start < SAMPLE_MS) {
		uint32_t now = read_levels();
		uint32_t t = k_cycle_get_32();

		m->samples++;
		m->n_main += (now == LVL_MAIN);
		m->n_cmpl += (now == LVL_CMPL);
		m->n_off += (now == 0U);
		m->overlaps += (now == (LVL_MAIN | LVL_CMPL));

		if (now == 0U && prev != 0U) {
			gap_start = t;
			gap_from = prev;
		} else if (now != 0U && prev == 0U && gap_start != 0U) {
			/* Ending on the output it started from is a glitch, not a dead band */
			if (now == gap_from) {
				m->glitches++;
			} else {
				span_add(now == LVL_MAIN ? &m->rise : &m->fall, t - gap_start);
			}
		}

		if ((now & LVL_MAIN) && !(prev & LVL_MAIN)) {
			main_on = t;
		} else if (!(now & LVL_MAIN) && (prev & LVL_MAIN) && main_on != 0U) {
			span_add(&m->main_high, t - main_on);
		}
		if ((now & LVL_CMPL) && !(prev & LVL_CMPL)) {
			cmpl_on = t;
		} else if (!(now & LVL_CMPL) && (prev & LVL_CMPL) && cmpl_on != 0U) {
			span_add(&m->cmpl_high, t - cmpl_on);
		}
		prev = now;
	}
}

/* Check the high times of both outputs against a reference pulse of the given length */
static void check_high_times(const struct measurement *m, uint32_t period, uint32_t pulse)
{
	uint64_t main_us = ticks_to_us(pulse - DB_RISE_TICKS);
	uint64_t cmpl_us = ticks_to_us(period - pulse - DB_FALL_TICKS);

	TC_PRINT("pulse %u/%u ticks: expected main high %llu us, cmpl high %llu us\n", pulse,
		 period, main_us, cmpl_us);
	span_print("main high", &m->main_high);
	span_print("cmpl high", &m->cmpl_high);

	zassert_equal(m->overlaps, 0U, "both outputs high together");
	zassert_true(m->main_high.n > 0U && m->cmpl_high.n > 0U, "outputs did not toggle");
	zassert_true(within(span_avg_us(&m->main_high), main_us), "main high time out of range");
	zassert_true(within(span_avg_us(&m->cmpl_high), cmpl_us), "cmpl high time out of range");
}

ZTEST(mspm0_pwm_tima, test_full_duty)
{
	zassert_equal(levels_at_duty(PERIOD_TICKS), LVL_MAIN,
		      "100%% duty: expected main high, complement low");
}

ZTEST(mspm0_pwm_tima, test_zero_duty)
{
	zassert_equal(levels_at_duty(0), LVL_CMPL, "0%% duty: expected main low, complement high");
}

/* The main output is high for pulse - rise, the complement for period - pulse - fall */
ZTEST(mspm0_pwm_tima, test_duty_sweep)
{
	static const uint32_t pulses[] = {PERIOD_TICKS / 4U, PERIOD_TICKS * 3U / 4U};
	struct measurement m;

	for (size_t i = 0; i < ARRAY_SIZE(pulses); i++) {
		set_duty(pulses[i]);
		measure(&m);
		check_high_times(&m, PERIOD_TICKS, pulses[i]);
	}
}

/* An inverted pulse of P ticks is the same signal as a normal pulse of T - P ticks */
ZTEST(mspm0_pwm_tima, test_inverted_polarity)
{
	const uint32_t inverted_pulse = PERIOD_TICKS / 4U;
	struct measurement m;

	set_pwm(PERIOD_TICKS, inverted_pulse, pwm.flags | PWM_POLARITY_INVERTED);
	measure(&m);
	check_high_times(&m, PERIOD_TICKS, PERIOD_TICKS - inverted_pulse);
}

/*
 * At 50 % duty the two outputs are never high together, and each switch of one
 * output is followed by the other after the programmed delay.
 */
ZTEST(mspm0_pwm_tima, test_dead_band)
{
	struct measurement m;

	set_duty(PERIOD_TICKS / 2U);
	measure(&m);

	TC_PRINT("%u samples in %d ms: main only %u%%, cmpl only %u%%, both off %u%%\n", m.samples,
		 SAMPLE_MS, m.n_main * 100U / m.samples, m.n_cmpl * 100U / m.samples,
		 m.n_off * 100U / m.samples);
	TC_PRINT("expected rise %llu us, fall %llu us (+/- %u%%)\n", ticks_to_us(DB_RISE_TICKS),
		 ticks_to_us(DB_FALL_TICKS), TOLERANCE_PCT);
	span_print("rise (cmpl off -> main on)", &m.rise);
	span_print("fall (main off -> cmpl on)", &m.fall);

	zassert_equal(m.overlaps, 0U, "both outputs high together");
	zassert_equal(m.glitches, 0U, "an output went off and back on");
	zassert_true(m.n_main > 0U && m.n_cmpl > 0U, "outputs did not toggle");
	zassert_true(m.rise.n > 0U && m.fall.n > 0U, "missing gaps (rise %u fall %u)", m.rise.n,
		     m.fall.n);
	zassert_true(within(span_avg_us(&m.rise), ticks_to_us(DB_RISE_TICKS)), "rise out of range");
	zassert_true(within(span_avg_us(&m.fall), ticks_to_us(DB_FALL_TICKS)), "fall out of range");
}

/*
 * A period change made while the PWM runs takes effect at a zero event, so no
 * period during the switch is longer than the old one.
 */
ZTEST(mspm0_pwm_tima, test_period_change)
{
	const uint32_t new_period = PERIOD_TICKS * 2U / 5U;
	uint32_t last_rise = 0, max_cyc = 0, n = 0;
	uint64_t sum_cyc = 0;
	uint32_t start, prev;

	set_duty(PERIOD_TICKS / 2U);
	zassert_ok(pwm_set_cycles(pwm.dev, pwm.channel, new_period, new_period / 2U, pwm.flags));
	start = k_uptime_get_32();
	prev = read_levels();

	while (k_uptime_get_32() - start < SAMPLE_MS) {
		uint32_t now = read_levels();

		if ((now & LVL_MAIN) && !(prev & LVL_MAIN)) {
			uint32_t t = k_cycle_get_32();

			if (last_rise != 0U) {
				max_cyc = MAX(max_cyc, t - last_rise);
				/* Average only the second half, well after the switch */
				if (k_uptime_get_32() - start > SAMPLE_MS / 2) {
					sum_cyc += t - last_rise;
					n++;
				}
			}
			last_rise = t;
		}
		prev = now;
	}

	uint64_t got_us = n ? k_cyc_to_us_floor64(sum_cyc / n) : 0U;
	uint64_t max_us = k_cyc_to_us_floor64(max_cyc);

	TC_PRINT("period %u -> %u ticks: expected %llu us, measured %llu us over %u periods, "
		 "longest %llu us (old period %llu us)\n",
		 PERIOD_TICKS, new_period, ticks_to_us(new_period), got_us, n, max_us,
		 ticks_to_us(PERIOD_TICKS));

	zassert_true(n > 0U, "no periods seen after the change");
	zassert_true(within(got_us, ticks_to_us(new_period)), "new period out of range");
	zassert_true(max_us <= ticks_to_us(PERIOD_TICKS) * (100U + TOLERANCE_PCT) / 100U,
		     "a period during the switch is longer than the old one");
}

/* A span of one or two (a missed edge) of any of the given lengths */
static bool within_one_or_two(uint64_t got_us, const uint32_t *ticks, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		if (within(got_us, ticks_to_us(ticks[i])) ||
		    within(got_us, 2U * ticks_to_us(ticks[i]))) {
			return true;
		}
	}

	return false;
}

/*
 * Change period and duty every few tens of ms while the PWM runs. Every period
 * seen must be one of the settings, and every main output pulse one of the
 * pulses, so a cut period, a stretched period or a runt pulse fails the test.
 * The sampling loop can miss a short pulse right after an update, which makes
 * a period look twice as long, so double lengths are accepted but counted and
 * limited to a few per update.
 */
ZTEST(mspm0_pwm_tima, test_update_sequence)
{
	static const struct {
		uint32_t period;
		uint32_t pulse;
	} steps[] = {{400, 300}, {700, 350}, {1000, 750}, {400, 200}};
	/* Settings in effect, including the 1000 tick / 50 % one the test starts from */
	uint32_t periods[ARRAY_SIZE(steps) + 1U] = {PERIOD_TICKS};
	uint32_t highs[ARRAY_SIZE(steps) + 1U] = {PERIOD_TICKS / 2U - DB_RISE_TICKS};
	uint32_t seen[ARRAY_SIZE(steps)] = {0};
	uint32_t last_rise = 0, rise_t = 0, doubled = 0, bad_periods = 0, bad_highs = 0;
	uint64_t bad_p[8];
	size_t bad_p_step[8];
	uint32_t prev;

	for (size_t i = 0; i < ARRAY_SIZE(steps); i++) {
		periods[i + 1U] = steps[i].period;
		highs[i + 1U] = steps[i].pulse - DB_RISE_TICKS;
	}

	set_duty(PERIOD_TICKS / 2U);
	prev = read_levels();

	for (size_t i = 0; i < ARRAY_SIZE(steps); i++) {
		uint32_t start = k_uptime_get_32();

		zassert_ok(pwm_set_cycles(pwm.dev, pwm.channel, steps[i].period, steps[i].pulse,
					  pwm.flags));
		/* The first edge after the update is not measured against one before it */
		last_rise = 0;
		rise_t = 0;
		prev = read_levels();

		while (k_uptime_get_32() - start < SAMPLE_MS / 2) {
			uint32_t now = read_levels();
			uint32_t t = k_cycle_get_32();

			if ((now & LVL_MAIN) && !(prev & LVL_MAIN)) {
				if (last_rise != 0U) {
					uint64_t us = k_cyc_to_us_floor64(t - last_rise);

					if (within_any(us, periods, ARRAY_SIZE(periods))) {
						seen[i] += within(us, ticks_to_us(steps[i].period));
					} else if (within_one_or_two(us, periods,
								     ARRAY_SIZE(periods))) {
						doubled++;
					} else {
						if (bad_periods < ARRAY_SIZE(bad_p)) {
							bad_p[bad_periods] = us;
							bad_p_step[bad_periods] = i;
						}
						bad_periods++;
					}
				}
				last_rise = t;
				rise_t = t;
			} else if (!(now & LVL_MAIN) && (prev & LVL_MAIN) && rise_t != 0U) {
				uint64_t us = k_cyc_to_us_floor64(t - rise_t);

				bad_highs += !within_any(us, highs, ARRAY_SIZE(highs));
			}
			prev = now;
		}
		TC_PRINT("step %zu: %u/%u ticks, %u periods of the new length seen\n", i,
			 steps[i].period, steps[i].pulse, seen[i]);
	}

	/* Printing inside the loop would delay sampling and distort the measurement */
	TC_PRINT("%u periods merged by a missed edge, %u bad periods, %u bad pulses\n", doubled,
		 bad_periods, bad_highs);
	for (size_t i = 0; i < MIN(bad_periods, ARRAY_SIZE(bad_p)); i++) {
		TC_PRINT("  bad period %llu us in step %zu\n", bad_p[i], bad_p_step[i]);
	}

	zassert_equal(bad_periods, 0U, "%u periods cut or stretched", bad_periods);
	zassert_equal(bad_highs, 0U, "%u runt or stretched pulses", bad_highs);
	zassert_true(doubled <= ARRAY_SIZE(steps) * 2U, "too many missed edges (%u)", doubled);
	for (size_t i = 0; i < ARRAY_SIZE(steps); i++) {
		zassert_true(seen[i] > 0U, "step %zu never reached its new period", i);
	}
}

static atomic_t n_period;
static atomic_t n_compare;

static void event_handler(const struct device *dev, struct pwm_event_callback *cb, uint32_t channel,
			  pwm_events_t events)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	ARG_UNUSED(channel);

	if ((events & PWM_EVENT_TYPE_PERIOD) != 0U) {
		atomic_inc(&n_period);
	}
	if ((events & PWM_EVENT_TYPE_COMPARE_CAPTURE) != 0U) {
		atomic_inc(&n_compare);
	}
}

/* Period and compare events each fire once per PWM period */
ZTEST(mspm0_pwm_tima, test_events)
{
	struct pwm_event_callback cb;
	uint32_t want = SAMPLE_MS * 1000U / ticks_to_us(PERIOD_TICKS);

	set_duty(PERIOD_TICKS / 2U);
	atomic_clear(&n_period);
	atomic_clear(&n_compare);
	pwm_init_event_callback(&cb, event_handler, pwm.channel,
				PWM_EVENT_TYPE_PERIOD | PWM_EVENT_TYPE_COMPARE_CAPTURE);
	zassert_ok(pwm_add_event_callback(pwm.dev, &cb));
	k_msleep(SAMPLE_MS);
	zassert_ok(pwm_remove_event_callback(pwm.dev, &cb));

	TC_PRINT("in %d ms: %ld period, %ld compare events (expected %u each)\n", SAMPLE_MS,
		 atomic_get(&n_period), atomic_get(&n_compare), want);

	zassert_true(within(atomic_get(&n_period), want), "period events out of range");
	zassert_true(within(atomic_get(&n_compare), want), "compare events out of range");
}

/* Removing the callback stops the events */
ZTEST(mspm0_pwm_tima, test_event_remove)
{
	struct pwm_event_callback cb;
	long after_remove;

	set_duty(PERIOD_TICKS / 2U);
	atomic_clear(&n_period);
	pwm_init_event_callback(&cb, event_handler, pwm.channel, PWM_EVENT_TYPE_PERIOD);
	zassert_ok(pwm_add_event_callback(pwm.dev, &cb));
	k_msleep(SAMPLE_MS / 2);
	zassert_true(atomic_get(&n_period) > 0, "no event while the callback is added");

	zassert_ok(pwm_remove_event_callback(pwm.dev, &cb));
	k_msleep(10);
	after_remove = atomic_get(&n_period);
	k_msleep(SAMPLE_MS / 2);
	zassert_equal(atomic_get(&n_period), after_remove, "events after the callback was removed");
}

/* Events the driver cannot raise, and channels it does not have, are rejected */
ZTEST(mspm0_pwm_tima, test_event_errors)
{
	struct pwm_event_callback cb;

	pwm_init_event_callback(&cb, event_handler, pwm.channel, PWM_EVENT_TYPE_FAULT);
	zassert_equal(pwm_add_event_callback(pwm.dev, &cb), -ENOTSUP, "fault event accepted");

	pwm_init_event_callback(&cb, event_handler, pwm.channel + 1U, PWM_EVENT_TYPE_PERIOD);
	zassert_equal(pwm_add_event_callback(pwm.dev, &cb), -EINVAL, "bad channel accepted");
}

/* Out of range arguments are rejected and leave the running PWM alone */
ZTEST(mspm0_pwm_tima, test_set_cycles_errors)
{
	struct measurement m;

	set_duty(PERIOD_TICKS / 2U);

	zassert_equal(pwm_set_cycles(pwm.dev, pwm.channel, 0, 0, pwm.flags), -ENOTSUP,
		      "zero period accepted");
	zassert_equal(pwm_set_cycles(pwm.dev, pwm.channel, UINT16_MAX + 1U, 1, pwm.flags), -ENOTSUP,
		      "period above 16 bit accepted");
	zassert_equal(pwm_set_cycles(pwm.dev, pwm.channel + 1U, PERIOD_TICKS, 1, pwm.flags),
		      -EINVAL, "bad channel accepted");
	zassert_equal(
		pwm_set_cycles(pwm.dev, pwm.channel, PERIOD_TICKS, PERIOD_TICKS + 1U, pwm.flags),
		-EINVAL, "pulse above period accepted");

	k_msleep(50);
	measure(&m);
	check_high_times(&m, PERIOD_TICKS, PERIOD_TICKS / 2U);
}

static void *setup(void)
{
	zassert_true(pwm_is_ready_dt(&pwm), "PWM not ready");
	zassert_true(device_is_ready(port), "GPIO port not ready");
	zassert_ok(gpio_pin_configure(port, MAIN_PIN, GPIO_INPUT));
	zassert_ok(gpio_pin_configure(port, CMPL_PIN, GPIO_INPUT));
	zassert_ok(pwm_get_cycles_per_sec(pwm.dev, pwm.channel, &ticks_per_sec));
	TC_PRINT("%s ch %u: %llu ticks/s, period %u ticks, dead band rise %u fall %u ticks\n",
		 pwm.dev->name, pwm.channel, ticks_per_sec, PERIOD_TICKS, DB_RISE_TICKS,
		 DB_FALL_TICKS);

	return NULL;
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);
	(void)pwm_set_cycles(pwm.dev, pwm.channel, PERIOD_TICKS, 0, pwm.flags);
}

ZTEST_SUITE(mspm0_pwm_tima, NULL, setup, NULL, after, NULL);
