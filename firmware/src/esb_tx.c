#define DT_DRV_COMPAT esb_tx 

#include <esb.h>
#include <stdint.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#include "event.h"
#include "esb_common.h"

LOG_MODULE_REGISTER(esb_tx, LOG_LEVEL_INF);

static struct esb_frame state;

static void send_state(void)
{
	static struct esb_payload tx;
	int ret;

	state.seq++;

	LOG_HEXDUMP_INF(&state, sizeof(state), "state");

	tx.pipe = 0;
	tx.length = sizeof(state);
	memcpy(tx.data, &state, sizeof(state));

	esb_flush_tx();

	ret = esb_write_payload(&tx);
	if (ret) {
		LOG_ERR("esb_write_payload failed: %d", ret);
	}
}

static void esb_tx_key(struct input_event *evt)
{
	uint16_t code;
	uint32_t value;

	if (evt->type != INPUT_EV_KEY) {
		return;
	}

	code = evt->code;
	value = evt->value;

	switch (code) {
	case INPUT_BTN_LEFT:
		WRITE_BIT(state.btn, 0, value);
		break;
	case INPUT_BTN_RIGHT:
		WRITE_BIT(state.btn, 1, value);
		break;
	case INPUT_BTN_MIDDLE:
		WRITE_BIT(state.btn, 2, value);
		break;
	case INPUT_BTN_SIDE:
		WRITE_BIT(state.btn, 3, value);
		break;
	case INPUT_BTN_EXTRA:
		WRITE_BIT(state.btn, 4, value);
		break;
	case INPUT_BTN_FORWARD:
		WRITE_BIT(state.btn, 5, value);
		break;
	case INPUT_BTN_BACK:
		WRITE_BIT(state.btn, 6, value);
		break;
	case INPUT_BTN_TASK:
		WRITE_BIT(state.btn, 7, value);
		break;
	}

	send_state();
}

static void esb_tx_rel(struct input_event *evt)
{
	uint16_t code;
	uint32_t value;

	if (evt->type != INPUT_EV_REL) {
		return;
	}

	code = evt->code;
	value = evt->value;

	switch (evt->type) {
	case INPUT_EV_REL:
		switch (code) {
		case INPUT_REL_X:
			state.x += value;
			break;
		case INPUT_REL_Y:
			state.y += value;
			break;
		case INPUT_REL_WHEEL:
			state.z += value;
			break;
		}
		return;
	case INPUT_EV_SYN:
		if (evt->code != INPUT_SYN_REPORT) {
			return;
		}
		break;
	default:
		return;
	}

	send_state();
}

static void esb_tx_cb(struct input_event *evt, void *user_data)
{
	if (evt->type == INPUT_EV_KEY) {
		esb_tx_key(evt);
	} else if (evt->type == INPUT_EV_REL) {
		esb_tx_rel(evt);
	}
}

#define ESB_TX_INPUT_CB(node_id, prop, idx, inst)			\
	INPUT_CALLBACK_DEFINE_NAMED(					\
		DEVICE_DT_GET(DT_PHANDLE_BY_IDX(node_id, prop, idx)),	\
		esb_tx_cb, NULL, esb_tx_cb_##idx##_##inst);

DT_INST_FOREACH_PROP_ELEM_VARGS(0, input, ESB_TX_INPUT_CB, inst);

void event_handler(struct esb_evt const *event)
{
	switch (event->evt_id) {
	case ESB_EVENT_TX_SUCCESS:
		LOG_INF("tx ok");
		return;
	case ESB_EVENT_TX_FAILED:
		LOG_INF("tx failed");
		return;
	case ESB_EVENT_RX_RECEIVED:
		struct esb_payload rx_payload;
		int ret;

		ret = esb_read_rx_payload(&rx_payload);
		if (ret) {
			LOG_INF("esb_read_rx_payload error: %d", ret);
			return;
		}

		LOG_INF("rx");
	default:
		LOG_INF("%s %d", __func__, event->evt_id);
		return;
	}
}

static const struct esb_config config = {
	.protocol = ESB_PROTOCOL_ESB_DPL,
	.mode = ESB_MODE_PTX,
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

static int esb_setup(void)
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

	event(EVENT_ESB_START);

	return 0;
}
SYS_INIT(esb_setup, APPLICATION, 99);
