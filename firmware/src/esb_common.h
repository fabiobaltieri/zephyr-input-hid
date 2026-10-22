#include <stdint.h>

struct esb_frame {
	uint8_t seq;
	uint8_t btn;
	int16_t x;
	int16_t y;
	int16_t z;
} __packed;
