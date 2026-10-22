#define DT_DRV_COMPAT esb_rx

#include <esb.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "esb_common.h"

LOG_MODULE_REGISTER(esb_rx, LOG_LEVEL_INF);

static struct esb_payload rx_payload;
static struct esb_frame prev_data;
static bool prev_valid;

static bool bit_changed(struct esb_frame *data, uint8_t bit)
{
	return (data->btn & BIT(bit)) != (prev_data.btn & BIT(bit));
}

static void process_payload(struct esb_frame *data)
{
	const struct device *dev = DEVICE_DT_INST_GET(0);

	LOG_DBG("rx ok seq=%02x btn=%02x x=%5d y=%5d z=%5d",
		data->seq,
		data->btn,
		data->x,
		data->y,
		data->z);

	if (!prev_valid) {
		prev_valid = true;
		goto out;
	}

	if (data->seq != prev_data.seq + 1) {
		LOG_INF("lost frame");
	}

	if (bit_changed(data, 0)) {
		input_report_key(dev, INPUT_BTN_LEFT, data->btn & BIT(0), true, K_FOREVER);
	}
	if (bit_changed(data, 1)) {
		input_report_key(dev, INPUT_BTN_RIGHT, data->btn & BIT(1), true, K_FOREVER);
	}
	if (bit_changed(data, 2)) {
		input_report_key(dev, INPUT_BTN_MIDDLE, data->btn & BIT(2), true, K_FOREVER);
	}
	if (bit_changed(data, 3)) {
		input_report_key(dev, INPUT_BTN_SIDE, data->btn & BIT(3), true, K_FOREVER);
	}
	if (bit_changed(data, 4)) {
		input_report_key(dev, INPUT_BTN_EXTRA, data->btn & BIT(4), true, K_FOREVER);
	}
	if (bit_changed(data, 5)) {
		input_report_key(dev, INPUT_BTN_FORWARD, data->btn & BIT(5), true, K_FOREVER);
	}
	if (bit_changed(data, 6)) {
		input_report_key(dev, INPUT_BTN_BACK, data->btn & BIT(6), true, K_FOREVER);
	}
	if (bit_changed(data, 7)) {
		input_report_key(dev, INPUT_BTN_TASK, data->btn & BIT(7), true, K_FOREVER);
	}

	int16_t x_delta = data->x - prev_data.x;
	int16_t y_delta = data->y - prev_data.y;
	int16_t z_delta = data->z - prev_data.z;

	if (x_delta != 0) {
		input_report_rel(dev, INPUT_REL_X, x_delta, true, K_FOREVER);
	}
	if (y_delta != 0) {
		input_report_rel(dev, INPUT_REL_Y, y_delta, true, K_FOREVER);
	}
	if (z_delta != 0) {
		input_report_rel(dev, INPUT_REL_WHEEL, z_delta, true, K_FOREVER);
	}

out:
	memcpy(&prev_data, data, sizeof(prev_data));
}

static void event_handler(struct esb_evt const *event)
{
	switch (event->evt_id) {
	case ESB_EVENT_RX_RECEIVED:
		int ret;

		ret = esb_read_rx_payload(&rx_payload);
		if (ret) {
			LOG_INF("esb_read_rx_payload error: %d", ret);
			return;
		}

		if (rx_payload.length != sizeof(struct esb_frame)) {
			LOG_INF("wrong length: %d", rx_payload.length);
			return;
		}

		process_payload((struct esb_frame *)&rx_payload.data[0]);

		return;
	default:
		LOG_INF("%s %d", __func__, event->evt_id);
		return;
	}
}

static const struct esb_config config = {
	.protocol = ESB_PROTOCOL_ESB_DPL,
	.mode = ESB_MODE_PRX,
	.event_handler = event_handler,
	.bitrate = ESB_BITRATE_2MBPS,
	.crc = ESB_CRC_16BIT,
	.tx_output_power = 0,
	.retransmit_delay = 500,
	.retransmit_count = 2,
	.tx_mode = ESB_TXMODE_AUTO,
	.payload_length = 32,
	.selective_auto_ack = true,
	.use_fast_ramp_up = false,
};

static uint8_t base_addr_0[4] = {0xE7, 0xE7, 0xE7, 0xE7};
static uint8_t base_addr_1[4] = {0xC2, 0xC2, 0xC2, 0xC2};
static uint8_t addr_prefix[8] = {0xE7, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8};

static int esb_rx_init(const struct device *dev)
{
	int ret;

	ret = esb_init(&config);
	if (ret) {
		LOG_ERR("esb_init: %d", ret);
		return ret;
	}

	ret = esb_set_base_address_0(base_addr_0);
	if (ret) {
		return ret;
	}

	ret = esb_set_base_address_1(base_addr_1);
	if (ret) {
		return ret;
	}

	ret = esb_set_prefixes(addr_prefix, ARRAY_SIZE(addr_prefix));
	if (ret) {
		return ret;
	}

	ret = esb_start_rx();
	if (ret) {
		return ret;
	}

	LOG_INF("esb rx init");

	return 0;
}

DEVICE_DT_INST_DEFINE(0, esb_rx_init, NULL, NULL, NULL,
		      POST_KERNEL, CONFIG_INPUT_INIT_PRIORITY, NULL);
