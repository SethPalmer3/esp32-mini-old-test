/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "driver/i2c_master.h"
#include "driver/i2c_types.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/i2c_types.h"
#include "soc/clk_tree_defs.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

// SSD1306 Command Codes from Datasheet
#define SSD1306_SET_CONTRAST 0x81
#define SSD1306_DISPLAY_ALL_ON_RESUME 0xA4
#define SSD1306_DISPLAY_ALL_ON 0xA5
#define SSD1306_NORMAL_DISPLAY 0xA6
#define SSD1306_INVERT_DISPLAY 0xA7
#define SSD1306_DISPLAY_OFF 0xAE
#define SSD1306_DISPLAY_ON 0xAF
#define SSD1306_SET_DISPLAY_OFFSET 0xD3
#define SSD1306_SET_COMPINS 0xDA
#define SSD1306_SET_VCOM_DETECT 0xDB
#define SSD1306_SET_DISPLAY_CLOCK_DIV 0xD5
#define SSD1306_SET_PRECHARGE 0xD9
#define SSD1306_SET_MULTIPLEX 0xA8
#define SSD1306_SET_LOW_COLUMN 0x00
#define SSD1306_SET_HIGH_COLUMN 0x10
#define SSD1306_SET_START_LINE 0x40
#define SSD1306_MEMORY_MODE 0x20
#define SSD1306_COLUMN_ADDR 0x21
#define SSD1306_PAGE_ADDR 0x22
#define SSD1306_COM_SCAN_INC 0xC0
#define SSD1306_COM_SCAN_DEC 0xC8
#define SSD1306_SEG_REMAP 0xA0
#define SSD1306_CHARGE_PUMP 0x8D
#define SSD1306_EXTERNAL_VCC 0x01
#define SSD1306_SWITCH_CAP_VCC 0x02

esp_err_t ssd1306_send_cmd(i2c_master_dev_handle_t oled_handle, uint8_t cmd) {
  uint8_t write_buf[2] = {0x00, cmd};
  return i2c_master_transmit(oled_handle, write_buf, sizeof(write_buf), -1);
}

esp_err_t ssd1306_send_data(i2c_master_dev_handle_t oled_handle,
                            const uint8_t *data, size_t data_len) {
  uint8_t *write_data = malloc(data_len + 1);
  if (write_data == NULL) {
    return ESP_ERR_NO_MEM;
  }

  write_data[0] = 0x40;
  memcpy(write_data + 1, data, data_len);

  esp_err_t err =
      i2c_master_transmit(oled_handle, write_data, data_len + 1, -1);
  free(write_data);
  return err;
}

/**
 * @brief Initialize the SSD1306 display controller based on the datasheet
 */
void ssd1306_init(i2c_master_dev_handle_t dev_handle) {
  ssd1306_send_cmd(dev_handle, SSD1306_DISPLAY_OFF);           // 0xAE
  ssd1306_send_cmd(dev_handle, SSD1306_SET_DISPLAY_CLOCK_DIV); // 0xD5
  ssd1306_send_cmd(dev_handle, 0x80); // the suggested ratio 0x80
  ssd1306_send_cmd(dev_handle, SSD1306_SET_MULTIPLEX);        // 0xA8
  ssd1306_send_cmd(dev_handle, 0x3F);                         // 128x64 display
  ssd1306_send_cmd(dev_handle, SSD1306_SET_DISPLAY_OFFSET);   // 0xD3
  ssd1306_send_cmd(dev_handle, 0x00);                         // no offset
  ssd1306_send_cmd(dev_handle, SSD1306_SET_START_LINE | 0x0); // line #0
  ssd1306_send_cmd(dev_handle, SSD1306_CHARGE_PUMP);          // 0x8D
  ssd1306_send_cmd(dev_handle, 0x14);                // enable charge pump
  ssd1306_send_cmd(dev_handle, SSD1306_MEMORY_MODE); // 0x20
  ssd1306_send_cmd(dev_handle, 0x00); // 0x00 = Horizontal Addressing Mode
  ssd1306_send_cmd(dev_handle, SSD1306_SEG_REMAP | 0x1); // remap columns
  ssd1306_send_cmd(dev_handle, SSD1306_COM_SCAN_DEC);    // remap rows
  ssd1306_send_cmd(dev_handle, SSD1306_SET_COMPINS);     // 0xDA
  ssd1306_send_cmd(dev_handle, 0x12);
  ssd1306_send_cmd(dev_handle, SSD1306_SET_CONTRAST); // 0x81
  ssd1306_send_cmd(dev_handle, 0xCF);
  ssd1306_send_cmd(dev_handle, SSD1306_SET_PRECHARGE); // 0xD9
  ssd1306_send_cmd(dev_handle, 0xF1);
  ssd1306_send_cmd(dev_handle, SSD1306_SET_VCOM_DETECT); // 0xDB
  ssd1306_send_cmd(dev_handle, 0x40);
  ssd1306_send_cmd(dev_handle, SSD1306_DISPLAY_ALL_ON_RESUME); // 0xA4
  ssd1306_send_cmd(dev_handle, SSD1306_NORMAL_DISPLAY);        // 0xA6
  ssd1306_send_cmd(dev_handle, SSD1306_DISPLAY_ON);            // 0xAF
  printf("ssd1306 initalized\n");
}

/**
 * @brief Send a full screen buffer to the display
 */
void ssd1306_display_buffer(i2c_master_dev_handle_t dev_handle,
                            uint8_t *buffer) {
  // Set column and page address pointers
  ssd1306_send_cmd(dev_handle, SSD1306_COLUMN_ADDR);
  ssd1306_send_cmd(dev_handle, 0);   // column start = 0
  ssd1306_send_cmd(dev_handle, 127); // column end = 127
  ssd1306_send_cmd(dev_handle, SSD1306_PAGE_ADDR);
  ssd1306_send_cmd(dev_handle, 0); // page start = 0
  ssd1306_send_cmd(dev_handle, 7); // page end = 7 (for 64-pixel height)

  // Send the entire GDDRAM buffer
  ssd1306_send_data(dev_handle, buffer, 1024);
}

void find_devices(i2c_master_bus_handle_t *mst_handler) {
  int num_devices = 0;
  // Searching for OLED address
  for (uint16_t i = 1; i < 127; i++) {
    esp_err_t err = i2c_master_probe(*mst_handler, i, 100);
    switch (err) {
    case ESP_OK:
      printf("Found a device! Address: 0x%x\n", i);
      num_devices++;
      break;
    case ESP_ERR_NOT_FOUND:
      break;
    case ESP_ERR_TIMEOUT:
      printf("Found device but not responding, Address: %x\n", i);
      num_devices++;
      break;
    };
  }
  printf("Total number of devices found: %d\n", num_devices);
}

/*
 * Flips the desired pixel in a bitmap of a defined size
 * @param buffer is the buffer data
 * @param buffer_len num of uint8_t in buffer
 * @param xPos the horizontal position desired(pixel number)
 * @param yPos the vertical position desired(pixel number)
 * @param width the horizonal size(pixels)
 * @param height the vertical size(pixels)
 */
void flip_bitmap(uint8_t *buffer, size_t buffer_len, int xPos, int yPos,
                 unsigned int width, unsigned int height) {

  int byte_width = width / sizeof(uint8_t);
  int byte_height = height / sizeof(uint8_t);
  // Determine byte
  int index = ((yPos / 8) * width) + xPos;
  // Determine bit in selected byte
  int bit_number = yPos - ((yPos / 8) * 8);
  // Set bit
  printf("x: %d, y: %d, index: %d, bit: %d\n", xPos, yPos, index, bit_number);
  buffer[index] |= (1 << bit_number);
}

void app_main(void) {
  // --- I2C Master Initialization ---
  i2c_master_bus_config_t i2c_bus_config = {
      .i2c_port = I2C_NUM_0,
      .sda_io_num = 21,
      .scl_io_num = 22,
      .clk_source = I2C_CLK_SRC_DEFAULT,
      .glitch_ignore_cnt = 7,
      .flags.enable_internal_pullup = true,
  };
  i2c_master_bus_handle_t bus_handle;
  ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_config, &bus_handle));

  i2c_device_config_t dev_config = {
      .device_address = 0x3c,
      .scl_speed_hz = 100000,
  };
  i2c_master_dev_handle_t dev_handle;
  ESP_ERROR_CHECK(
      i2c_master_bus_add_device(bus_handle, &dev_config, &dev_handle));
  printf("I2C master and SSD1306 device created successfully.\n");

  // --- SSD1306 Initialization ---
  ssd1306_init(dev_handle);

  // --- Create and Display an Image ---
  // Allocate buffer for the entire screen (128x64 pixels)
  uint8_t *screen_buffer = malloc(1024);

  uint8_t xpos = 64, ypos = 32;

  int xV = 1, yV = 1;
  while (1) {
    // if (screen_buffer[index] >> 1 == 0) {
    //   screen_buffer[index++] = 0;
    //   screen_buffer[index] = 0b10000000;
    // } else {
    //   screen_buffer[index] >>= 1;
    // }
    // ssd1306_display_buffer(dev_handle, screen_buffer);

    memset(screen_buffer, 0, 1024); // Clear screen
    flip_bitmap(screen_buffer, 1024, xpos, ypos, 128, 64);
    ssd1306_display_buffer(dev_handle, screen_buffer);
    if (xpos + xV >= 128 || xpos + xV < 0) {
      xV *= -1;
    }
    if (ypos + yV >= 64 || ypos + yV < 0) {
      yV *= -1;
    }
    xpos += xV;
    ypos += yV;
  }

  // Cleanup
  free(screen_buffer);
  ESP_ERROR_CHECK(i2c_master_bus_rm_device(dev_handle));
  ESP_ERROR_CHECK(i2c_del_master_bus(bus_handle));
}
