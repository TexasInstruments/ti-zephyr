/*
 * SPDX-FileCopyrightText: 2026 Texas Instruments Incorporated
 * SPDX-License-Identifier: LicenseRef-TI-TFL
 */

#include <math.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(i2s_tone, LOG_LEVEL_INF);

#define TX_NODE DT_ALIAS(i2s_tx)

#define SAMPLE_RATE    44100
#define CHANNELS       2
#define BLOCK_MS       20
#define BLOCK_FRAMES   ((SAMPLE_RATE * BLOCK_MS) / 1000)
#define BLOCK_BYTES    (BLOCK_FRAMES * CHANNELS * sizeof(int16_t))
#define NUM_BLOCKS     6
#define PREFILL_BLOCKS (NUM_BLOCKS - 2)
#define AMPLITUDE      12000
#define TIMEOUT_MS     1000

K_MEM_SLAB_DEFINE_STATIC(tx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);

/* The phase is always a multiple of TONE_STEP, so the tone repeats every TABLE_LEN samples */
#define TONE_STEP 5
#define TABLE_LEN (SAMPLE_RATE / TONE_STEP)

BUILD_ASSERT(SAMPLE_RATE % TONE_STEP == 0);

static int16_t tone_table[TABLE_LEN];

/* sinf per sample is too slow to keep up with the stream, so build the table once */
static void init_table(void)
{
	for (int i = 0; i < TABLE_LEN; i++) {
		tone_table[i] = (int16_t)(AMPLITUDE * sinf(2.0f * 3.14159265f *
							   (float)(i * TONE_STEP) / SAMPLE_RATE));
	}
}

struct step {
	uint16_t hz; /* multiple of TONE_STEP, 0 = silence */
	uint16_t ms;
};

#define NOTE(hz, len) {hz, (len) - 40}, {0, 40}
#define C4            260
#define D4            295
#define E4            330
#define F4            350
#define G4            390
#define A4            440
#define Q             500
#define H             1000

/* Twinkle Twinkle Little Star */
static const struct step steps[] = {
	NOTE(C4, Q), NOTE(C4, Q), NOTE(G4, Q), NOTE(G4, Q), NOTE(A4, Q), NOTE(A4, Q), NOTE(G4, H),
	NOTE(F4, Q), NOTE(F4, Q), NOTE(E4, Q), NOTE(E4, Q), NOTE(D4, Q), NOTE(D4, Q), NOTE(C4, H),
	NOTE(G4, Q), NOTE(G4, Q), NOTE(F4, Q), NOTE(F4, Q), NOTE(E4, Q), NOTE(E4, Q), NOTE(D4, H),
	NOTE(G4, Q), NOTE(G4, Q), NOTE(F4, Q), NOTE(F4, Q), NOTE(E4, Q), NOTE(E4, Q), NOTE(D4, H),
	NOTE(C4, Q), NOTE(C4, Q), NOTE(G4, Q), NOTE(G4, Q), NOTE(A4, Q), NOTE(A4, Q), NOTE(G4, H),
	NOTE(F4, Q), NOTE(F4, Q), NOTE(E4, Q), NOTE(E4, Q), NOTE(D4, Q), NOTE(D4, Q), NOTE(C4, H),
};

static void fill_block(int16_t *buf, uint32_t *phase, const struct step *st)
{
	for (int i = 0; i < BLOCK_FRAMES; i++) {
		int16_t s = st->hz ? tone_table[*phase / TONE_STEP] : 0;

		buf[2 * i] = s;
		buf[2 * i + 1] = s;
		*phase = (*phase + st->hz) % SAMPLE_RATE;
	}
}

#define CODEC_NODE DT_NODELABEL(codec)
static const struct i2c_dt_spec codec = I2C_DT_SPEC_GET(CODEC_NODE);

struct reg_write {
	uint8_t page;
	uint8_t reg;
	uint8_t val;
};

/*
 * TLV320AIC3254 setup from the SDK CC3200 Audio BoosterPack demo, 44.1 kHz, 16-bit I2S, the codec
 * is the I2S target. The BoosterPack wires BCLK to the codec CCLK/MCLK input, so register 0x04 =
 * 0x13 selects the MCLK pin (D3-D2 = 00) as the PLL input and the PLL as CODEC_CLKIN (D1-D0 = 11),
 * and the PLL multiplies BCLK. Headphone output, DAC powered up, volume 0 dB, unmuted.
 */
static const struct reg_write codec_setup[] = {
	{0, 0x01, 0x01},                                   /* soft reset */
	{0, 0x1B, 0x00},                                   /* I2S, 16 bit, BCLK/WCLK in */
	{0, 0x04, 0x13}, {0, 0x05, 0x93}, {0, 0x06, 0x14}, /* PLL: P=1 R=3 J=20 D=0 */
	{0, 0x07, 0x00}, {0, 0x08, 0x00}, {0, 0x0B, 0x85}, {0, 0x0C, 0x83}, /* NDAC=5, MDAC=3 */
	{0, 0x0D, 0x00}, {0, 0x0E, 0x80},                                   /* DOSR=128 */
	{0, 0x12, 0x85}, {0, 0x13, 0x83}, {0, 0x14, 0x80},                  /* NADC, MADC, AOSR */
	{1, 0x01, 0x08}, {1, 0x02, 0x01}, {1, 0x47, 0x32}, {1, 0x7B, 0x01}, /* supplies */
	{0, 0x3C, 0x02},                  /* DAC processing block PRB_P2 */
	{1, 0x14, 0x25},                  /* headphone de-pop */
	{1, 0x0C, 0x08}, {1, 0x0D, 0x08}, /* DAC to HPL/HPR */
	{1, 0x09, 0x30},                  /* power up HPL/HPR */
	{1, 0x10, 0x00}, {1, 0x11, 0x00}, /* HP driver 0 dB, unmuted */
	{0, 0x41, 0x00}, {0, 0x42, 0x00}, /* DAC volume 0 dB */
	{0, 0x3F, 0xD6},                  /* power up DACs */
	{0, 0x40, 0x00},                  /* unmute */
};

static int codec_init(void)
{
	uint8_t page = 0xFF;

	if (!i2c_is_ready_dt(&codec)) {
		LOG_ERR("codec I2C bus not ready");
		return -ENODEV;
	}

	for (int i = 0; i < ARRAY_SIZE(codec_setup); i++) {
		int ret;

		if (codec_setup[i].page != page) {
			ret = i2c_reg_write_byte_dt(&codec, 0x00, codec_setup[i].page);
			if (ret < 0) {
				return ret;
			}
			page = codec_setup[i].page;
		}
		ret = i2c_reg_write_byte_dt(&codec, codec_setup[i].reg, codec_setup[i].val);
		if (ret < 0) {
			LOG_ERR("codec write page %u reg 0x%02x failed (%d)", codec_setup[i].page,
				codec_setup[i].reg, ret);
			return ret;
		}
		if (i == 0) {
			k_msleep(10);
		}
	}

	return 0;
}

int main(void)
{
	const struct device *tx = DEVICE_DT_GET(TX_NODE);
	struct i2s_config cfg = {
		.word_size = 16,
		.channels = CHANNELS,
		.format = I2S_FMT_DATA_FORMAT_I2S,
		.options = I2S_OPT_FRAME_CLK_CONTROLLER | I2S_OPT_BIT_CLK_CONTROLLER,
		.frame_clk_freq = SAMPLE_RATE,
		.mem_slab = &tx_slab,
		.block_size = BLOCK_BYTES,
		.timeout = TIMEOUT_MS,
	};
	uint32_t phase = 0;
	void *buf;
	int ret;

	init_table();

	if (!device_is_ready(tx)) {
		LOG_ERR("I2S device not ready");
		ret = -ENODEV;
		goto out;
	}

	ret = codec_init();
	if (ret < 0) {
		goto out;
	}
	LOG_INF("codec configured, playing Twinkle Twinkle");

	ret = i2s_configure(tx, I2S_DIR_TX, &cfg);
	if (ret < 0) {
		LOG_ERR("configure failed (%d)", ret);
		goto out;
	}

	/* Queue the first blocks of note 0 so the stream does not start empty */
	for (int i = 0; i < PREFILL_BLOCKS; i++) {
		ret = k_mem_slab_alloc(&tx_slab, &buf, K_NO_WAIT);
		if (ret < 0) {
			LOG_ERR("no free block (%d)", ret);
			goto out;
		}
		fill_block(buf, &phase, &steps[0]);
		ret = i2s_write(tx, buf, BLOCK_BYTES);
		if (ret < 0) {
			k_mem_slab_free(&tx_slab, buf);
			LOG_ERR("write failed (%d)", ret);
			goto out;
		}
	}

	ret = i2s_trigger(tx, I2S_DIR_TX, I2S_TRIGGER_START);
	if (ret < 0) {
		LOG_ERR("start failed (%d)", ret);
		goto out;
	}

	for (int n = 0; n < ARRAY_SIZE(steps); n++) {
		/* The blocks already queued count towards the first note */
		int blocks = steps[n].ms / BLOCK_MS - ((n == 0) ? PREFILL_BLOCKS : 0);

		for (int i = 0; i < blocks; i++) {
			ret = k_mem_slab_alloc(&tx_slab, &buf, K_MSEC(TIMEOUT_MS));
			if (ret < 0) {
				LOG_ERR("no free block (%d)", ret);
				goto stop;
			}
			fill_block(buf, &phase, &steps[n]);
			ret = i2s_write(tx, buf, BLOCK_BYTES);
			if (ret < 0) {
				k_mem_slab_free(&tx_slab, buf);
				LOG_ERR("write failed at block %d (%d)", i, ret);
				goto stop;
			}
		}
	}

	ret = i2s_trigger(tx, I2S_DIR_TX, I2S_TRIGGER_DRAIN);
	if (ret < 0) {
		LOG_ERR("drain failed (%d)", ret);
	}
	goto out;

stop:
	(void)i2s_trigger(tx, I2S_DIR_TX, I2S_TRIGGER_DROP);
out:
	printk("I2S tone: %s\n", (ret < 0) ? "FAIL" : "DONE");

	return 0;
}
