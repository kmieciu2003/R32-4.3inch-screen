// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#pragma once
#include <driver/i2c_master.h>
#include <stdbool.h>
#include <stdint.h>

// CH422G: ekspander wyjść na magistrali I2C dotyku. Każdy rejestr ma własny adres I2C.
#define EXIO_TP_RST  (1 << 1)
#define EXIO_LCD_BL  (1 << 2)  // podświetlenie: tylko włącz/wyłącz
#define EXIO_LCD_RST (1 << 3)
#define EXIO_SD_CS   (1 << 4)  // niski = karta wybrana
#define EXIO_CAN_SEL (1 << 5)  // wysoki = GPIO19/20 do CAN, niski = do USB

esp_err_t ch422g_init(i2c_master_bus_handle_t bus);
esp_err_t ch422g_set(uint8_t mask, bool level);  // reszta wyjść bez zmian
