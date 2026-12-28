// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#pragma once
#include <esp_lcd_touch.h>
#include <esp_lcd_types.h>
#include <stdbool.h>
#include <stdint.h>

// Waveshare ESP32-S3-Touch-LCD-4.3: panel RGB, dotyk GT911, ekspander CH422G, gniazdo microSD.
#define BOARD_W 800
#define BOARD_H 480
#define BOARD_FRAME_BUFFERS 2

// CAN (TJA1051). GPIO19/20, a nie 15/16 z wiki: tam jest RS-485 (schemat, sprawdzone w aucie).
#define BOARD_CAN_TX 20
#define BOARD_CAN_RX 19

void board_init(void);
esp_lcd_panel_handle_t board_panel(void);
esp_lcd_touch_handle_t board_touch(void);  // NULL, gdy kontroler dotyku nie odpowiedział

// Karta FAT32; innej nie formatuje. Nie wołać z zadania LVGL: czeka na kartę.
esp_err_t board_sd_mount(const char *path);
void board_sd_unmount(void);
bool board_sd_present(void);
esp_err_t board_sd_space(uint64_t *total_kb, uint64_t *free_kb);
