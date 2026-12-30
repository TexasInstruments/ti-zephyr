/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-License-Identifier: LicenseRef-TI-TFL
 */

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>
#include <zephyr/drivers/i2s.h>
#include <string.h>

#define TX_NODE DT_ALIAS(i2s_tx)
#define RX_NODE DT_ALIAS(i2s_rx)

#define BLOCK_BYTES 256
#define NUM_BLOCKS  4
#define TIMEOUT_MS  2000

static const struct device *const tx_dev = DEVICE_DT_GET(TX_NODE);
static const struct device *const rx_dev = DEVICE_DT_GET(RX_NODE);

K_MEM_SLAB_DEFINE_STATIC(tx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);
K_MEM_SLAB_DEFINE_STATIC(rx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);

#define CTRL_OPTS (I2S_OPT_FRAME_CLK_CONTROLLER | I2S_OPT_BIT_CLK_CONTROLLER)
#define TGT_OPTS  (I2S_OPT_FRAME_CLK_TARGET | I2S_OPT_BIT_CLK_TARGET)

static struct i2s_config make_cfg(struct k_mem_slab *slab, uint32_t options, uint32_t rate,
				  uint8_t bits, uint32_t format)
{
	return (struct i2s_config){
		.word_size = bits,
		.channels = 2,
		.format = format,
		.options = options,
		.frame_clk_freq = rate,
		.mem_slab = slab,
		.block_size = BLOCK_BYTES,
		.timeout = TIMEOUT_MS,
	};
}

static void reset_both(void)
{
	struct i2s_config off = {0};

	(void)i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP);
	(void)i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP);
	(void)i2s_configure(tx_dev, I2S_DIR_TX, &off);
	(void)i2s_configure(rx_dev, I2S_DIR_RX, &off);
}

static void before(void *unused)
{
	ARG_UNUSED(unused);
	reset_both();
}

ZTEST_SUITE(i2s_driver_nowire, NULL, NULL, before, NULL, NULL);

ZTEST(i2s_driver_nowire, test_devices_ready)
{
	zassert_true(device_is_ready(tx_dev));
	zassert_true(device_is_ready(rx_dev));
}

/* Options and formats the hardware cannot provide must be refused, not ignored */
ZTEST(i2s_driver_nowire, test_unsupported_options_rejected)
{
	static const uint32_t bad_opts[] = {
		I2S_OPT_LOOPBACK,
		I2S_OPT_BIT_CLK_GATED,
		I2S_OPT_PINGPONG,
	};
	struct i2s_config cfg;

	for (int i = 0; i < ARRAY_SIZE(bad_opts); i++) {
		cfg = make_cfg(&tx_slab, CTRL_OPTS | bad_opts[i], 8000, 16,
			       I2S_FMT_DATA_FORMAT_I2S);
		zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0,
			     "option 0x%x was accepted", bad_opts[i]);
	}

	cfg = make_cfg(&tx_slab, I2S_OPT_BIT_CLK_TARGET | I2S_OPT_FRAME_CLK_CONTROLLER, 8000, 16,
		       I2S_FMT_DATA_FORMAT_I2S);
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0, "mixed controller/target");

	cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16,
		       I2S_FMT_DATA_FORMAT_I2S | I2S_FMT_DATA_ORDER_LSB);
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0, "LSB-first accepted");

	cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	zassert_true(i2s_configure(tx_dev, I2S_DIR_BOTH, &cfg) < 0, "DIR_BOTH accepted");
}

ZTEST(i2s_driver_nowire, test_word_size_rejected)
{
	static const uint8_t bad[] = {0, 7, 12, 20, 33, 48};
	struct i2s_config cfg;

	for (int i = 0; i < ARRAY_SIZE(bad); i++) {
		cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, bad[i], I2S_FMT_DATA_FORMAT_I2S);
		zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0, "word size %u accepted",
			     bad[i]);
	}
}

/* Bit clock limits from the data sheet: 12.5 MHz controller, 25 MHz target */
ZTEST(i2s_driver_nowire, test_clock_limits)
{
	struct i2s_config cfg;

	/* 2 x 32 bits x 200 kHz = 12.8 MHz, above the controller limit */
	cfg = make_cfg(&tx_slab, CTRL_OPTS, 200000, 32, I2S_FMT_DATA_FORMAT_I2S);
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0, "12.8 MHz BCLK accepted");

	/* 2 x 16 bits x 192 kHz = 6.1 MHz is within the limit */
	cfg = make_cfg(&tx_slab, CTRL_OPTS, 192000, 16, I2S_FMT_DATA_FORMAT_I2S);
	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &cfg), "6.1 MHz BCLK refused");

	/* Frame rate so low that the bit clock divider would exceed 1024 */
	cfg = make_cfg(&tx_slab, CTRL_OPTS, 100, 16, I2S_FMT_DATA_FORMAT_I2S);
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &cfg) < 0, "divider overflow accepted");
}

/* A refused configuration must leave the previous good one working */
ZTEST(i2s_driver_nowire, test_failed_configure_keeps_old)
{
	struct i2s_config good = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config bad =
		make_cfg(&tx_slab, CTRL_OPTS | I2S_OPT_LOOPBACK, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	const struct i2s_config *now;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &good));
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &bad) < 0);

	now = i2s_config_get(tx_dev, I2S_DIR_TX);
	zassert_not_null(now);
	zassert_equal(now->frame_clk_freq, 8000);
	zassert_equal(now->word_size, 16);
	zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_READY);
}

/* Blocks written to a stream that is deconfigured must be returned to the slab */
ZTEST(i2s_driver_nowire, test_deconfigure_frees_blocks)
{
	struct i2s_config cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config off = {0};
	uint32_t free_before = k_mem_slab_num_free_get(&tx_slab);
	void *buf;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &cfg));
	zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT));
	memset(buf, 0, BLOCK_BYTES);
	zassert_ok(i2s_write(tx_dev, buf, BLOCK_BYTES));
	zassert_equal(k_mem_slab_num_free_get(&tx_slab), free_before - 1);

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &off));
	zassert_equal(k_mem_slab_num_free_get(&tx_slab), free_before, "queued block leaked");
}

/* Calls on a stream that was never configured must fail cleanly */
ZTEST(i2s_driver_nowire, test_calls_before_configure)
{
	size_t size;
	void *buf;

	zassert_equal(i2s_read(rx_dev, &buf, &size), -EIO);
	zassert_equal(i2s_buf_read(rx_dev, NULL, &size), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START), -EIO);
	zassert_equal(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_STOP), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DRAIN), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_PREPARE), -EIO);
	zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_NOT_READY);
}

/* Commands that do not fit the current state must be refused and leave the state alone */
ZTEST(i2s_driver_nowire, test_trigger_state_checks)
{
	struct i2s_config cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	void *buf;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &cfg));
	zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_READY);

	/* START needs queued data, STOP and DRAIN need a running stream */
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START), -EIO, "START, no data");
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_STOP), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DRAIN), -EIO);
	zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_READY);

	/* The other direction was not configured on this device */
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_RX, I2S_TRIGGER_START), -EIO);
	zassert_equal(i2s_trigger(tx_dev, I2S_DIR_BOTH, I2S_TRIGGER_START), -ENOSYS);
	zassert_equal(i2s_read(tx_dev, &buf, &(size_t){0}), -EIO, "read on a TX stream");
}

/* A bad block size or length must be refused */
ZTEST(i2s_driver_nowire, test_write_argument_checks)
{
	struct i2s_config cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config bad = cfg;
	void *buf;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &cfg));
	zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT));

	zassert_equal(i2s_write(tx_dev, buf, 0), -EINVAL, "zero length");
	zassert_equal(i2s_write(tx_dev, buf, BLOCK_BYTES + 4), -EINVAL, "longer than a block");
	zassert_equal(i2s_write(tx_dev, buf, 3), -EINVAL, "not a whole word");
	k_mem_slab_free(&tx_slab, buf);

	bad.block_size = BLOCK_BYTES + 4;
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &bad) < 0,
		     "block larger than the slab block");
	bad = cfg;
	bad.block_size = BLOCK_BYTES - 2;
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &bad) < 0,
		     "block not a whole frame of words");
	bad = cfg;
	bad.channels = 0;
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &bad) < 0, "zero channels");
	bad = cfg;
	bad.mem_slab = NULL;
	zassert_true(i2s_configure(tx_dev, I2S_DIR_TX, &bad) < 0, "no slab");
}

/* A target with no controller on the bus must time out, not hang or return data */
ZTEST(i2s_driver_nowire, test_target_without_clock_times_out)
{
	struct i2s_config cfg = make_cfg(&rx_slab, TGT_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	size_t size;
	void *buf;

	cfg.timeout = 100;
	zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &cfg));
	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START));
	zassert_equal(i2s_read(rx_dev, &buf, &size), -EAGAIN);
	zassert_equal(i2s_get_state(rx_dev, I2S_DIR_RX), I2S_STATE_RUNNING);
	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP));
	zassert_equal(i2s_get_state(rx_dev, I2S_DIR_RX), I2S_STATE_READY);
}

#ifdef CONFIG_I2S_TEST_WIRED

#define MAX_LAG_BYTES 16

static void fill_pattern(uint8_t *buf, size_t len, uint8_t seed)
{
	for (size_t i = 0; i < len; i++) {
		buf[i] = (uint8_t)(seed + i * 7);
	}
}

/*
 * The receiver starts before the transmitter, so the first words it stores can be idle zeros and
 * the pattern shows up a little later. The offset must be a whole number of frames: any other
 * offset means a channel swap or a shifted word, which is a real fault, not a start-up effect.
 * A 24-bit word travels in a 32-bit container and its top byte is not sent, so skip it.
 */
static bool pattern_found(const uint8_t *rx, size_t len, uint8_t seed, uint8_t bits,
			  size_t frame_bytes)
{
	uint8_t exp[BLOCK_BYTES];

	fill_pattern(exp, len, seed);
	for (size_t lag = 0; lag <= MAX_LAG_BYTES; lag += frame_bytes) {
		bool match = true;

		for (size_t i = 0; i + lag < len && match; i++) {
			if (bits == 24U && ((i + lag) % 4U) == 3U) {
				continue;
			}
			match = (rx[i + lag] == exp[i]);
		}
		if (match) {
			return true;
		}
	}

	return false;
}

static int run_transfer_ch(uint32_t rate, uint8_t bits, uint32_t format, uint8_t channels,
			   uint32_t tx_extra, uint32_t rx_extra)
{
	struct i2s_config tx_cfg = make_cfg(&tx_slab, CTRL_OPTS | tx_extra, rate, bits, format);
	struct i2s_config rx_cfg = make_cfg(&rx_slab, TGT_OPTS | rx_extra, rate, bits, format);
	size_t frame_bytes = channels * ((bits == 8U) ? 1U : (bits == 16U) ? 2U : 4U);
	/* A block must hold a whole number of frames, which 3 slots do not divide 256 into */
	size_t blk = BLOCK_BYTES - (BLOCK_BYTES % frame_bytes);
	size_t size;
	void *buf;
	int ret;

	tx_cfg.block_size = blk;
	rx_cfg.block_size = blk;
	tx_cfg.channels = channels;
	rx_cfg.channels = channels;

	ret = i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg);
	if (ret < 0) {
		return ret;
	}
	ret = i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg);
	if (ret < 0) {
		return ret;
	}

	for (int i = 0; i < 3; i++) {
		ret = k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT);
		if (ret < 0) {
			return ret;
		}
		fill_pattern(buf, blk, 0x21);
		ret = i2s_write(tx_dev, buf, blk);
		if (ret < 0) {
			return ret;
		}
	}

	ret = i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START);
	if (ret < 0) {
		return ret;
	}
	ret = i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START);
	if (ret < 0) {
		return ret;
	}

	ret = i2s_read(rx_dev, &buf, &size);
	if (ret == 0) {
		ret = (size == blk && pattern_found(buf, size, 0x21, bits, frame_bytes)) ? 0
											 : -EBADMSG;
		k_mem_slab_free(&rx_slab, buf);
	}

	(void)i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP);
	(void)i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP);

	return ret;
}

static int run_transfer(uint32_t rate, uint8_t bits, uint32_t format, uint32_t tx_extra,
			uint32_t rx_extra)
{
	return run_transfer_ch(rate, bits, format, 2, tx_extra, rx_extra);
}

ZTEST_SUITE(i2s_driver_wired, NULL, NULL, before, NULL, NULL);

ZTEST(i2s_driver_wired, test_format_word_rate_matrix)
{
	static const uint32_t formats[] = {
		I2S_FMT_DATA_FORMAT_I2S,
		I2S_FMT_DATA_FORMAT_LEFT_JUSTIFIED,
		I2S_FMT_DATA_FORMAT_RIGHT_JUSTIFIED,
		I2S_FMT_DATA_FORMAT_PCM_SHORT,
		I2S_FMT_DATA_FORMAT_PCM_LONG,
	};
	static const uint8_t bits[] = {8, 16, 24, 32};
	static const uint32_t rates[] = {8000, 16000, 44100, 48000, 96000};
	int ret;

	for (int f = 0; f < ARRAY_SIZE(formats); f++) {
		for (int b = 0; b < ARRAY_SIZE(bits); b++) {
			for (int r = 0; r < ARRAY_SIZE(rates); r++) {
				ret = run_transfer(rates[r], bits[b], formats[f], 0, 0);
				zassert_ok(ret, "format 0x%x, %u bit, %u Hz failed (%d)",
					   formats[f], bits[b], rates[r], ret);
			}
		}
	}
}

/* One channel on the dual-phase formats, and 1 to 4 slots on the PCM formats */
ZTEST(i2s_driver_wired, test_channel_counts)
{
	static const uint8_t bits[] = {16, 32};
	static const uint32_t pcm[] = {I2S_FMT_DATA_FORMAT_PCM_SHORT, I2S_FMT_DATA_FORMAT_PCM_LONG};
	static const char *const pcm_name[] = {"PCM short", "PCM long"};
	int failures = 0;
	int ret;

	/* Run every case and report all failures, so one run shows the whole pattern */
	for (int b = 0; b < ARRAY_SIZE(bits); b++) {
		ret = run_transfer_ch(16000, bits[b], I2S_FMT_DATA_FORMAT_I2S, 1, 0, 0);
		if (ret != 0) {
			TC_PRINT("I2S mono, %u bit failed (%d)\n", bits[b], ret);
			failures++;
		}
		ret = run_transfer_ch(16000, bits[b], I2S_FMT_DATA_FORMAT_LEFT_JUSTIFIED, 1, 0, 0);
		if (ret != 0) {
			TC_PRINT("LJ mono, %u bit failed (%d)\n", bits[b], ret);
			failures++;
		}

		for (int f = 0; f < ARRAY_SIZE(pcm); f++) {
			for (int ch = 1; ch <= 4; ch++) {
				ret = run_transfer_ch(16000, bits[b], pcm[f], ch, 0, 0);
				if (pcm[f] == I2S_FMT_DATA_FORMAT_PCM_LONG && ch == 1) {
					/* The half-frame WCLK pulse cannot frame a single slot */
					if (ret != -EINVAL) {
						TC_PRINT("PCM long, 1 slot, %u bit not refused "
							 "(%d)\n",
							 bits[b], ret);
						failures++;
					}
					continue;
				}
				if (ret != 0) {
					TC_PRINT("%s, %d slots, %u bit failed (%d)\n", pcm_name[f],
						 ch, bits[b], ret);
					failures++;
				}
			}
		}
	}
	zassert_equal(failures, 0, "%d channel-count cases failed", failures);
}

/* Matching polarity on both sides must work, the options must reach the wire */
ZTEST(i2s_driver_wired, test_polarity_options_matched)
{
	zassert_ok(run_transfer(16000, 16, I2S_FMT_DATA_FORMAT_I2S, 0, 0));
	zassert_ok(run_transfer(16000, 16, I2S_FMT_DATA_FORMAT_I2S | I2S_FMT_BIT_CLK_INV, 0, 0),
		   "BIT_CLK_INV on both sides");
	zassert_ok(run_transfer(16000, 16, I2S_FMT_DATA_FORMAT_I2S | I2S_FMT_FRAME_CLK_INV, 0, 0),
		   "FRAME_CLK_INV on both sides");
}

/* Running out of TX data must end in ERROR, and PREPARE must bring the stream back */
ZTEST(i2s_driver_wired, test_tx_underrun_recovery)
{
	struct i2s_config tx_cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config rx_cfg = make_cfg(&rx_slab, TGT_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	uint32_t tx_free = k_mem_slab_num_free_get(&tx_slab);
	void *buf;

	for (int round = 0; round < 3; round++) {
		zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg));
		zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg));
		zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT));
		fill_pattern(buf, BLOCK_BYTES, 1);
		zassert_ok(i2s_write(tx_dev, buf, BLOCK_BYTES));
		zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START));
		zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START));

		/* One block only: the second block never arrives, so the TX stream underruns */
		k_sleep(K_MSEC(100));
		zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_ERROR,
			      "TX did not report the underrun");
		zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_PREPARE));
		zassert_equal(i2s_get_state(tx_dev, I2S_DIR_TX), I2S_STATE_READY);

		zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP));
	}

	zassert_equal(k_mem_slab_num_free_get(&tx_slab), tx_free, "TX slab block leaked");
}

/* An RX stream nobody reads must end in ERROR, keep the queued blocks readable and recover */
ZTEST(i2s_driver_wired, test_rx_overrun_recovery)
{
	struct i2s_config tx_cfg =
		make_cfg(&tx_slab, CTRL_OPTS, 16000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config rx_cfg = make_cfg(&rx_slab, TGT_OPTS, 16000, 16, I2S_FMT_DATA_FORMAT_I2S);
	size_t size;
	void *buf;
	int queued = 0;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg));
	zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg));
	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START));

	/* Keep the transmitter fed and never read: the RX slab runs dry */
	for (int i = 0; i < 40 && i2s_get_state(rx_dev, I2S_DIR_RX) != I2S_STATE_ERROR; i++) {
		zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_MSEC(TIMEOUT_MS)));
		fill_pattern(buf, BLOCK_BYTES, i);
		zassert_ok(i2s_write(tx_dev, buf, BLOCK_BYTES));
		if (i == 2) {
			zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START));
		}
	}
	zassert_equal(i2s_get_state(rx_dev, I2S_DIR_RX), I2S_STATE_ERROR, "no RX overrun");
	zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP));

	/* Blocks received before the error can still be read, then reads fail */
	while (i2s_read(rx_dev, &buf, &size) == 0) {
		k_mem_slab_free(&rx_slab, buf);
		queued++;
	}
	zassert_equal(queued, NUM_BLOCKS, "queued blocks lost");
	zassert_equal(i2s_read(rx_dev, &buf, &size), -EIO);

	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_PREPARE));
	zassert_equal(i2s_get_state(rx_dev, I2S_DIR_RX), I2S_STATE_READY);
	zassert_equal(k_mem_slab_num_free_get(&rx_slab), NUM_BLOCKS, "RX slab block leaked");
	zassert_ok(run_transfer(16000, 16, I2S_FMT_DATA_FORMAT_I2S, 0, 0),
		   "transfer after the overrun failed");
}

/* The data pattern of the SDK i2s_controller_write_multibyte_fifo_poll example, 64 16-bit words */
static const uint16_t sdk_pattern[64] = {
	0x0000, 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x8888, 0x9999, 0xAAAA,
	0xBBBB, 0xCCCC, 0xDDDD, 0xEEEE, 0xFFFF, 0x0000, 0x1111, 0x2222, 0x3333, 0x4444, 0x5555,
	0x6666, 0x7777, 0x8888, 0x9999, 0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD, 0xEEEE, 0xFFFF, 0x0000,
	0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x8888, 0x9999, 0xAAAA, 0xBBBB,
	0xCCCC, 0xDDDD, 0xEEEE, 0xFFFF, 0x0000, 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666,
	0x7777, 0x8888, 0x9999, 0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD, 0xEEEE, 0xFFFF,
};

/*
 * The same transfer as the SDK examples: I2S, 16-bit words, 8 kHz, the SDK pattern. The receiver
 * can pick the stream up late, so the pattern may start one whole frame (2 words) in.
 */
ZTEST(i2s_driver_wired, test_sdk_pattern)
{
	struct i2s_config tx_cfg = make_cfg(&tx_slab, CTRL_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config rx_cfg = make_cfg(&rx_slab, TGT_OPTS, 8000, 16, I2S_FMT_DATA_FORMAT_I2S);
	size_t size;
	void *buf;
	bool found = false;

	tx_cfg.block_size = sizeof(sdk_pattern);
	rx_cfg.block_size = sizeof(sdk_pattern);
	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg));
	zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg));

	for (int i = 0; i < 2; i++) {
		zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT));
		memcpy(buf, sdk_pattern, sizeof(sdk_pattern));
		zassert_ok(i2s_write(tx_dev, buf, sizeof(sdk_pattern)));
	}
	zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START));
	zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START));

	for (int blk = 0; blk < 2; blk++) {
		zassert_ok(i2s_read(rx_dev, &buf, &size), "read %d", blk);
		zassert_equal(size, sizeof(sdk_pattern));
		found = false;
		for (int lag = 0; lag <= 2 && !found; lag += 2) {
			found = memcmp((uint16_t *)buf + lag, sdk_pattern,
				       sizeof(sdk_pattern) - lag * sizeof(uint16_t)) == 0;
		}
		k_mem_slab_free(&rx_slab, buf);
		zassert_true(found, "block %d does not match the SDK pattern", blk);
	}
}

/* Many start and stop cycles, then one clean transfer */
ZTEST(i2s_driver_wired, test_restart_stress)
{
	struct i2s_config tx_cfg =
		make_cfg(&tx_slab, CTRL_OPTS, 48000, 16, I2S_FMT_DATA_FORMAT_I2S);
	struct i2s_config rx_cfg = make_cfg(&rx_slab, TGT_OPTS, 48000, 16, I2S_FMT_DATA_FORMAT_I2S);
	void *buf;

	zassert_ok(i2s_configure(tx_dev, I2S_DIR_TX, &tx_cfg));
	zassert_ok(i2s_configure(rx_dev, I2S_DIR_RX, &rx_cfg));

	for (int i = 0; i < 100; i++) {
		zassert_ok(k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT));
		fill_pattern(buf, BLOCK_BYTES, i);
		zassert_ok(i2s_write(tx_dev, buf, BLOCK_BYTES));
		zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_START), "RX start %d", i);
		zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_START), "TX start %d", i);
		zassert_ok(i2s_trigger(tx_dev, I2S_DIR_TX, I2S_TRIGGER_DROP));
		zassert_ok(i2s_trigger(rx_dev, I2S_DIR_RX, I2S_TRIGGER_DROP));
	}

	zassert_equal(k_mem_slab_num_free_get(&tx_slab), NUM_BLOCKS, "TX slab block leaked");
	zassert_equal(k_mem_slab_num_free_get(&rx_slab), NUM_BLOCKS, "RX slab block leaked");

	zassert_ok(run_transfer(48000, 16, I2S_FMT_DATA_FORMAT_I2S, 0, 0),
		   "transfer after the restart stress failed");
}

#endif /* CONFIG_I2S_TEST_WIRED */
