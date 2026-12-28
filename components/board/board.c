// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
#include "board.h"
#include "ch422g.h"

#include <driver/gpio.h>
#include <driver/sdspi_host.h>
#include <driver/spi_common.h>
#include <esp_check.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_touch_gt911.h>
#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdmmc_cmd.h>
#include <string.h>

#define PIN_SDA GPIO_NUM_8
#define PIN_SCL GPIO_NUM_9
#define PIN_TP_INT GPIO_NUM_4
#define PIN_SD_MOSI GPIO_NUM_11
#define PIN_SD_SCK GPIO_NUM_12
#define PIN_SD_MISO GPIO_NUM_13
#define SD_HOST SPI2_HOST
#define BOUNCE_LINES 16  // bufor w pamięci wewnętrznej: obraz stoi, gdy PSRAM jest zajęta

static const char *TAG = "board";
static esp_lcd_panel_handle_t s_panel;
static esp_lcd_touch_handle_t s_touch;
static i2c_master_bus_handle_t s_i2c;

esp_lcd_panel_handle_t board_panel(void) { return s_panel; }
esp_lcd_touch_handle_t board_touch(void) { return s_touch; }

// Prawdziwy impuls resetu: ekspander trzyma wyjścia po restarcie ESP32, a bez resetu panel pokazuje
// autotest i GT911 milczy. GT911 czyta adres I2C z linii INT, gdy reset się kończy: niski -> 0x5D.
static void reset_panel_and_touch(void)
{
  const gpio_config_t cfg = {.pin_bit_mask = 1ULL << PIN_TP_INT, .mode = GPIO_MODE_OUTPUT};
  ESP_ERROR_CHECK(gpio_config(&cfg));
  gpio_set_level(PIN_TP_INT, 0);
  ESP_ERROR_CHECK(ch422g_init(s_i2c));
  ESP_ERROR_CHECK(ch422g_set(EXIO_SD_CS | EXIO_CAN_SEL, true));
  ESP_ERROR_CHECK(ch422g_set(EXIO_TP_RST | EXIO_LCD_RST | EXIO_LCD_BL, false));
  vTaskDelay(pdMS_TO_TICKS(100));
  ESP_ERROR_CHECK(ch422g_set(EXIO_TP_RST | EXIO_LCD_RST | EXIO_LCD_BL, true));
  vTaskDelay(pdMS_TO_TICKS(200));
  gpio_reset_pin(PIN_TP_INT);
}

static void panel_init(void)
{
  // Przy 12 MHz ten panel jest biały.
  const esp_lcd_rgb_panel_config_t cfg = {
      .clk_src = LCD_CLK_SRC_DEFAULT,
      .timings = {
          .pclk_hz = 16000000,
          .h_res = BOARD_W,
          .v_res = BOARD_H,
          .hsync_pulse_width = 4,
          .hsync_back_porch = 8,
          .hsync_front_porch = 8,
          .vsync_pulse_width = 4,
          .vsync_back_porch = 8,
          .vsync_front_porch = 8,
          .flags = {.de_idle_high = 1, .pclk_active_neg = 1, .pclk_idle_high = 1},
      },
      .data_width = 16,
      .in_color_format = LCD_COLOR_FMT_RGB565,
      .out_color_format = LCD_COLOR_FMT_RGB565,
      .num_fbs = BOARD_FRAME_BUFFERS,
      .bounce_buffer_size_px = BOARD_W * BOUNCE_LINES,
      .dma_burst_size = 64,
      .hsync_gpio_num = 46,
      .vsync_gpio_num = 3,
      .de_gpio_num = 5,
      .pclk_gpio_num = 7,
      .disp_gpio_num = GPIO_NUM_NC,
      .data_gpio_nums = {14, 38, 18, 17, 10, /* G */ 39, 0, 45, 48, 47, 21, /* R */ 1, 2, 42, 41, 40},
      .flags = {.fb_in_psram = 1},
  };
  ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&cfg, &s_panel));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
  ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
}

static esp_err_t touch_init(void)
{
  esp_lcd_panel_io_i2c_config_t io = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
  io.scl_speed_hz = 400000;
  esp_lcd_panel_io_handle_t handle = NULL;
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io, &handle), TAG, "touch io");
  const esp_lcd_touch_config_t cfg = {.x_max = BOARD_W - 1, .y_max = BOARD_H - 1, .rst_gpio_num = GPIO_NUM_NC, .int_gpio_num = GPIO_NUM_NC};
  return esp_lcd_touch_new_i2c_gt911(handle, &cfg, &s_touch);
}

void board_init(void)
{
  const i2c_master_bus_config_t bus = {
      .i2c_port = -1,
      .sda_io_num = PIN_SDA,
      .scl_io_num = PIN_SCL,
      .clk_source = I2C_CLK_SRC_DEFAULT,
      .glitch_ignore_cnt = 7,
      .flags = {.enable_internal_pullup = true},
  };
  ESP_ERROR_CHECK(i2c_new_master_bus(&bus, &s_i2c));
  reset_panel_and_touch();
  panel_init();
  if (touch_init() != ESP_OK)
  {
    ESP_LOGE(TAG, "GT911 nie odpowiada, ekran bez dotyku");
    s_touch = NULL;
  }
}

// ---------------------------------------------------------------- microSD
static sdmmc_card_t *s_card;
static char s_path[16];

esp_err_t board_sd_mount(const char *path)
{
  if (s_card != NULL)
  {
    return ESP_OK;
  }
  if (strlen(path) >= sizeof(s_path))
  {
    return ESP_ERR_INVALID_ARG;
  }
  const spi_bus_config_t bus = {
      .mosi_io_num = PIN_SD_MOSI, .miso_io_num = PIN_SD_MISO, .sclk_io_num = PIN_SD_SCK,
      .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096,
  };
  ESP_RETURN_ON_ERROR(spi_bus_initialize(SD_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "spi");
  ch422g_set(EXIO_SD_CS, false);  // CS jest na ekspanderze: niski, dopóki karta jest zamontowana
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = SD_HOST;
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = GPIO_NUM_NC;
  slot.host_id = SD_HOST;
  const esp_vfs_fat_mount_config_t mount = {.format_if_mount_failed = false, .max_files = 3, .allocation_unit_size = 16 * 1024};
  const esp_err_t err = esp_vfs_fat_sdspi_mount(path, &host, &slot, &mount, &s_card);
  if (err != ESP_OK)
  {
    s_card = NULL;
    spi_bus_free(SD_HOST);
    ch422g_set(EXIO_SD_CS, true);
    return err;
  }
  strlcpy(s_path, path, sizeof(s_path));
  return ESP_OK;
}

void board_sd_unmount(void)
{
  if (s_card == NULL)
  {
    return;
  }
  esp_vfs_fat_sdcard_unmount(s_path, s_card);
  s_card = NULL;
  spi_bus_free(SD_HOST);
  ch422g_set(EXIO_SD_CS, true);
}

bool board_sd_present(void) { return s_card != NULL && sdmmc_get_status(s_card) == ESP_OK; }

esp_err_t board_sd_space(uint64_t *total_kb, uint64_t *free_kb)
{
  if (s_card == NULL)
  {
    return ESP_ERR_INVALID_STATE;
  }
  uint64_t total = 0, left = 0;
  ESP_RETURN_ON_ERROR(esp_vfs_fat_info(s_path, &total, &left), TAG, "fat info");
  *total_kb = total / 1024;
  *free_kb = left / 1024;
  return ESP_OK;
}
