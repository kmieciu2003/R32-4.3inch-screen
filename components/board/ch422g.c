// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#include "ch422g.h"

#include <esp_check.h>

#define ADDR_SET 0x24  // bit 0: wyjścia włączone
#define ADDR_IO  0x38
#define TIMEOUT_MS 100

static i2c_master_dev_handle_t s_set, s_io;
static uint8_t s_shadow;

static esp_err_t add(i2c_master_bus_handle_t bus, uint16_t addr, i2c_master_dev_handle_t *out)
{
  const i2c_device_config_t cfg = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 400000};
  return i2c_master_bus_add_device(bus, &cfg, out);
}

esp_err_t ch422g_init(i2c_master_bus_handle_t bus)
{
  ESP_RETURN_ON_ERROR(add(bus, ADDR_SET, &s_set), "ch422g", "set");
  ESP_RETURN_ON_ERROR(add(bus, ADDR_IO, &s_io), "ch422g", "io");
  const uint8_t enable = 0x01;
  return i2c_master_transmit(s_set, &enable, 1, TIMEOUT_MS);
}

esp_err_t ch422g_set(uint8_t mask, bool level)
{
  s_shadow = level ? s_shadow | mask : s_shadow & (uint8_t)~mask;
  return i2c_master_transmit(s_io, &s_shadow, 1, TIMEOUT_MS);
}
