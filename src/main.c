/*
 * Copyright (c) 2019 Tavish Naruka <tavishnaruka@gmail.com>
 * Copyright (c) 2023 Nordic Semiconductor ASA
 * Copyright (c) 2023 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Sample which uses the filesystem API and SDHC driver */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/uart.h>

#include "write.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

K_THREAD_STACK_DEFINE(my_stack_area, 8192);
struct k_thread my_thread_data;
// K_THREAD_DEFINE("write thread", 4096, write_thread, NULL, NULL, NULL, 10, NULL, 2000);

int main(void)
{


	const struct device *const dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	uint32_t dtr = 0;
	LOG_INF("Initialization console");
	/* Poll if the DTR flag was set */
	while (!dtr) {
		uart_line_ctrl_get(dev, UART_LINE_CTRL_DTR, &dtr);
		LOG_INF("Initialization console in progress");
		/* Give CPU resources to low priority threads. */
		k_sleep(K_MSEC(100));
	}



	k_tid_t my_tid = k_thread_create(&my_thread_data, my_stack_area,
									 K_THREAD_STACK_SIZEOF(my_stack_area),
									 write_thread,
									NULL, NULL, NULL,
									20, 0, K_NO_WAIT);

	while (1) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}
