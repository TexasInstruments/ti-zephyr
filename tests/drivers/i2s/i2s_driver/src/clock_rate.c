/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-License-Identifier: LicenseRef-TI-TFL
 */

#ifdef CONFIG_I2S_TEST_WIRED

#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/clock_control/mspm0_clock_control.h>

#define TX_NODE DT_ALIAS(i2s_tx)
#define RX_NODE DT_ALIAS(i2s_rx)

#define BLOCK_BYTES    1024
#define NUM_BLOCKS     6
#define MEASURE_BLOCKS 16
#define TIMEOUT_MS     2000

/*
 * The bit clock is an integer divide of the I2S functional clock, so a programmed rate is only
 * reached to within the divider rounding. The measured rate is compared with the reachable one.
 * The tolerance covers the accuracy of the functional clock and of the system clock.
 */
#define TOLERANCE_PPM 2000

static const struct device *const tx_dev = DEVICE_DT_GET(TX_NODE);
static const struct device *const rx_dev = DEVICE_DT_GET(RX_NODE);
static const struct device *const clk_dev = DEVICE_DT_GET(DT_CLOCKS_CTLR(TX_NODE));

K_MEM_SLAB_DEFINE_STATIC(tx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);
K_MEM_SLAB_DEFINE_STATIC(rx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);

static void before(void *unused)
{
	struct i2s_config off = {0};

	ARG_UNUSED(unused);
	(void)i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP);
	(void)i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP);
	(void)i2s_configure(tx_dev, I2S_DIR_TX, &off);
	(void)i2s_configure(rx_dev, I2S_DIR_RX, &off);
}

static int send_block(void)
{
	void *buf;
	int ret = k_mem_slab_alloc(&tx_slab, &buf, K_MSEC(TIMEOUT_MS));

	if (ret < 0) {
		return ret;
	}
	memset(buf, 0x5A, BLOCK_BYTES);

	return i2s_write(tx_dev, buf, BLOCK_BYTES);
}

/*
 * Receive MEASURE_BLOCKS blocks and time them with the system clock. The loopback tests cannot
 * see a wrong bit clock divider or clock selection: the transmitter and the receiver share the
 * clock, so the data still matches. The frame rate measured here must match the rate the divider
 * should give from the clock reported by the clock controller.
 * The system clock and the I2S clock both derive from SYSOSC in the default configuration, so an
 * error of the SYSOSC frequency itself moves both and is not seen.
 */
static void check_rate(uint32_t rate, uint8_t bits, uint32_t format)
{
	const uint32_t word_bytes = (bits == 8U) ? 1U : (bits == 16U) ? 2U : 4U;
	const uint32_t frames = BLOCK_BYTES / (2U * word_bytes);
	const uint32_t frame_bits = 2U * bits;
	struct mspm0_sys_clock subsys = {.clk = DT_CLOCKS_CELL(TX_NODE, clk)};
	uint32_t src_hz;
	uint32_t div;
	uint32_t reachable;
	struct i2s_config tx_cfg = {
		.word_size = bits,
		.channels = 2,
		.format = format,
		.options = I2S_OPT_FRAME_CLK_CONTROLLER | I2S_OPT_BIT_CLK_CONTROLLER,
		.frame_clk_freq = rate,
		.mem_slab = &tx_slab,
		.block_size = BLOCK_BYTES,
		.timeout = TIMEOUT_MS,
	};
	struct i2s_config rx_cfg = tx_cfg;
	uint64_t t_first = 0;
	uint64_t t_last = 0;
	int64_t err_ppm;
	uint64_t meas_mhz;
	size_t size;
	void *buf;

	zassert_ok(clock_control_get_rate(clk_dev, &subsys, &src_hz));
	div = DIV_ROUND_CLOSEST(src_hz, rate * frame_bits);
	reachable = src_hz / (div * frame_bits);

	rx_cfg.options = I2S_OPT_FRAME_CLK_TARGET | I2S_OPT_BIT_CLK_TARGET;
	rx_cfg.mem_slab = &rx_slab;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg), "TX configure at %u Hz", rate);
	zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg), "RX configure at %u Hz", rate);

	for (int i = 0; i < NUM_BLOCKS - 2; i++) {
		zassert_ok(send_block());
	}
	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START));
	zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START));

	for (int i = 0; i < MEASURE_BLOCKS; i++) {
		zassert_ok(send_block(), "TX starved at block %d", i);
		zassert_ok(i2s_read(rx_dev, &buf, &size), "read %d at %u Hz", i, rate);
		k_mem_slab_free(&rx_slab, buf);
		if (i == 0) {
			t_first = k_cycle_get_64();
		}
		t_last = k_cycle_get_64();
	}

	(void)i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP);
	(void)i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP);

	/* The first block starts the window, so MEASURE_BLOCKS - 1 blocks are timed */
	meas_mhz = (uint64_t)(MEASURE_BLOCKS - 1) * frames * 1000ULL *
		   sys_clock_hw_cycles_per_sec() / (t_last - t_first);
	err_ppm = ((int64_t)meas_mhz - (int64_t)reachable * 1000) * 1000000LL /
		  ((int64_t)reachable * 1000);
	TC_PRINT("%u bit, programmed %u Hz, reachable %u Hz, measured %u.%03u Hz (%d ppm)\n", bits,
		 rate, reachable, (uint32_t)(meas_mhz / 1000), (uint32_t)(meas_mhz % 1000),
		 (int)err_ppm);

	zassert_true(llabs(err_ppm) < TOLERANCE_PPM, "frame rate off by %d ppm", (int)err_ppm);
}

ZTEST_SUITE(i2s_clock_rate, NULL, NULL, before, NULL, NULL);

ZTEST(i2s_clock_rate, test_rates_16bit)
{
	static const uint32_t rates[] = {8000, 16000, 32000, 44100, 48000, 96000};

	for (int i = 0; i < ARRAY_SIZE(rates); i++) {
		check_rate(rates[i], 16, I2S_FMT_DATA_FORMAT_I2S);
	}
}

ZTEST(i2s_clock_rate, test_rates_24bit_32bit)
{
	check_rate(16000, 24, I2S_FMT_DATA_FORMAT_I2S);
	check_rate(48000, 24, I2S_FMT_DATA_FORMAT_I2S);
	check_rate(16000, 32, I2S_FMT_DATA_FORMAT_I2S);
	check_rate(48000, 32, I2S_FMT_DATA_FORMAT_I2S);
}

ZTEST(i2s_clock_rate, test_rate_left_justified)
{
	check_rate(16000, 16, I2S_FMT_DATA_FORMAT_LEFT_JUSTIFIED);
	check_rate(48000, 16, I2S_FMT_DATA_FORMAT_LEFT_JUSTIFIED);
}

#endif /* CONFIG_I2S_TEST_WIRED */
