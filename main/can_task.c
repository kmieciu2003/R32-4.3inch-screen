// Based on nDash, Copyright (c) 2026 Light-r4y, MIT License
// CAN gniazda OBD: ramki w obie strony i czas dla r32 oraz scan. Do auta idzie tylko to, co one oddadzą.
#include "app_main.h"
#include "board.h"
#include "txq.h"

#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_twai.h>
#include <esp_twai_onchip.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define STACK 6144
#define PRIORITY 10  // wyżej niż ekran (4)
#define CORE 0
#define RX_QUEUE 64
#define BUS_OFF_WAIT_MS 1000
#define STATUS_MS 50
#define STATS_MS 5000
#define TRACE 48
#define DUMP_LINE_MS 20    // jedna linia mieści się w buforze UART i nie wstrzymuje odbioru
#define DUMP_AGAIN_MS 60000
#define WAKE_ID 0xFFFFFFFFu  // znacznik w kolejce: pora na ramkę wstrzymaną przez T3

static const char *TAG = "can";
static twai_node_handle_t s_node;
static QueueHandle_t s_rx;
static esp_timer_handle_t s_wake;
static r32_t s_r32;
static scan_t s_scan;
static atomic_uint s_lost;
static uint32_t s_breaks;  // ile razy łącze przestało nadawać
static atomic_bool s_bus_off;

// Sterownik trzyma wskaźnik do ramki, więc pamięć jest statyczna; ramka jest jedna (txq.h).
static txq_t s_q;
static twai_frame_t s_frame;
static uint8_t s_data[8];
enum { TX_NOTHING, TX_SENT, TX_FAILED };
static atomic_int s_tx_result;

// ---------------------------------------------------------------- przerwania
static bool on_rx(twai_node_handle_t node, const twai_rx_done_event_data_t *e, void *ctx)
{
  (void)e;
  (void)ctx;
  uint8_t buf[TWAI_FRAME_MAX_LEN];
  twai_frame_t f = {.buffer = buf, .buffer_len = sizeof(buf)};
  if (twai_node_receive_from_isr(node, &f) != ESP_OK || f.header.rtr || f.header.ide)
  {
    return false;
  }
  tp20_frame_t item = {.id = f.header.id, .len = f.header.dlc > 8 ? 8 : (uint8_t)f.header.dlc};
  memcpy(item.d, buf, item.len);
  BaseType_t woken = pdFALSE;
  if (xQueueSendFromISR(s_rx, &item, &woken) != pdTRUE)
  {
    s_lost++;
  }
  return woken == pdTRUE;
}

static bool on_tx(twai_node_handle_t node, const twai_tx_done_event_data_t *e, void *ctx)
{
  (void)node;
  (void)ctx;
  s_tx_result = e->is_tx_success ? TX_SENT : TX_FAILED;
  const tp20_frame_t mark = {.id = WAKE_ID};
  BaseType_t woken = pdFALSE;
  xQueueSendFromISR(s_rx, &mark, &woken);
  return woken == pdTRUE;
}

static bool on_state(twai_node_handle_t node, const twai_state_change_event_data_t *e, void *ctx)
{
  (void)node;
  (void)ctx;
  if (e->new_sta == TWAI_ERROR_BUS_OFF)
  {
    s_bus_off = true;
  }
  return false;
}

// ---------------------------------------------------------------- ślad ostatnich ramek
static struct { uint32_t t; bool tx; tp20_frame_t f; } s_trace[TRACE];
static int s_trace_pos;

static void trace(bool tx, const tp20_frame_t *f, uint32_t now)
{
  s_trace[s_trace_pos].t = now;
  s_trace[s_trace_pos].tx = tx;
  s_trace[s_trace_pos].f = *f;
  s_trace_pos = (s_trace_pos + 1) % TRACE;
}

// Zrzut po zerwaniu kanału: kopia śladu, potem po jednej linii.
static struct { uint32_t t; bool tx; tp20_frame_t f; } s_dump[TRACE];
static int s_dump_left;

static void dump_start(void)
{
  for (int k = 0; k < TRACE; k++)
  {
    const int i = (s_trace_pos + k) % TRACE;
    s_dump[k].t = s_trace[i].t;
    s_dump[k].tx = s_trace[i].tx;
    s_dump[k].f = s_trace[i].f;
  }
  memset(s_trace, 0, sizeof(s_trace));
  s_dump_left = TRACE;
}

static void dump_line(uint32_t now)
{
  static uint32_t at;
  while (s_dump_left > 0 && s_dump[TRACE - s_dump_left].f.len == 0)
  {
    s_dump_left--;
  }
  if (s_dump_left == 0 || now - at < DUMP_LINE_MS)
  {
    return;
  }
  at = now;
  const int i = TRACE - s_dump_left--;
  const tp20_frame_t *f = &s_dump[i].f;
  char hex[3 * 8 + 1] = "";
  for (int b = 0; b < f->len; b++)
  {
    snprintf(hex + 3 * b, 4, "%02x ", f->d[b]);
  }
  ESP_LOGI(TAG, "%lu %s %03lx %s", (unsigned long)s_dump[i].t, s_dump[i].tx ? "->" : "<-", (unsigned long)f->id, hex);
}

// ---------------------------------------------------------------- łącze
static bool node_start(void)
{
  const twai_onchip_node_config_t cfg = {
      .io_cfg = {.tx = BOARD_CAN_TX, .rx = BOARD_CAN_RX, .quanta_clk_out = GPIO_NUM_NC, .bus_off_indicator = GPIO_NUM_NC},
      .bit_timing = {.bitrate = 500000},
      .fail_retry_cnt = 0,  // ponawia txq
      .tx_queue_depth = 1,
  };
  const twai_event_callbacks_t cbs = {.on_rx_done = on_rx, .on_tx_done = on_tx, .on_state_change = on_state};
  s_bus_off = false;
  s_tx_result = TX_NOTHING;
  if (twai_new_node_onchip(&cfg, &s_node) != ESP_OK)
  {
    s_node = NULL;
    return false;
  }
  if (twai_node_register_event_callbacks(s_node, &cbs, NULL) != ESP_OK || twai_node_enable(s_node) != ESP_OK)
  {
    twai_node_delete(s_node);
    s_node = NULL;
    return false;
  }
  return true;
}

// Usunięcie sterownika to jedyny sposób, by niewysłana ramka na pewno nie poszła później.
static void link_down(uint32_t now)
{
  if (!s_bus_off)
  {
    twai_node_disable(s_node);
  }
  if (twai_node_delete(s_node) != ESP_OK)
  {
    ESP_LOGE(TAG, "nie da się zamknąć CAN, restart");
    esp_restart();
  }
  s_node = NULL;
  s_breaks++;
  txq_clear(&s_q);
  scan_link_down(&s_scan);
  r32_link_down(&s_r32, now);
}

static void send(uint32_t now)
{
  const int result = atomic_exchange(&s_tx_result, TX_NOTHING);
  if (result != TX_NOTHING)
  {
    txq_done(&s_q, result == TX_SENT, now);
  }
  tp20_frame_t f;
  if (txq_next(&s_q, now, &f))
  {
    memcpy(s_data, f.d, f.len);
    s_frame = (twai_frame_t){.header = {.id = f.id, .dlc = f.len}, .buffer = s_data, .buffer_len = f.len};
    if (twai_node_transmit(s_node, &s_frame, 0) != ESP_OK)
    {
      txq_done(&s_q, false, now);
    }
  }
}

// ---------------------------------------------------------------- zadanie
static void on_wake(void *arg)
{
  (void)arg;
  const tp20_frame_t mark = {.id = WAKE_ID};
  xQueueSend(s_rx, &mark, 0);
}

static void on_value(void *ctx, r32_field_t f, float v)
{
  (void)ctx;
  app_put_value(f, v);
}

static void on_raw(void *ctx, const r32_raw_t *raw)
{
  (void)ctx;
  app_put_raw(raw);
  if (raw->ch == RAW_HALDEX)  // także przez USB, bo karty może nie być
  {
    char t[RAW_LINE_MAX];
    t[log_raw_line(t, raw, 0) - 1] = '\0';
    ESP_LOGI(TAG, "%s", t);
  }
}

// Ramka wstrzymana przez T3 (kilka ms) ma wyjść o czasie, a nie po całym takcie systemu.
static void wake_for(const tp20_t *tp, uint32_t now, int32_t *wait)
{
  if (tp->txq_n > 0)
  {
    const int32_t left = (int32_t)(tp->last_tx + tp->t3 - now);
    *wait = left < *wait ? left : *wait;
  }
}

static void report(uint32_t now)
{
  static const char *const NAME[R32_CHANNELS] = {"silnik", "zegary", "DSG"};
  static uint32_t stats_at, reads[R32_CHANNELS], errors[R32_CHANNELS], dumped_at[R32_CHANNELS];
  static const char *dumped[R32_CHANNELS];
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    const r32_chan_t *c = &s_r32.ch[i];
    if (c->errors != errors[i])
    {
      errors[i] = c->errors;
      ESP_LOGW(TAG, "%s: %s", NAME[i], c->error ? c->error : "-");
      if (s_dump_left == 0 && (c->error != dumped[i] || now - dumped_at[i] >= DUMP_AGAIN_MS))
      {
        dumped[i] = c->error;
        dumped_at[i] = now;
        dump_start();
      }
    }
  }
  dump_line(now);
  if (now - stats_at < STATS_MS)
  {
    return;
  }
  char t[160];
  int n = 0;
  for (int i = 0; i < R32_CHANNELS; i++)
  {
    const r32_chan_t *c = &s_r32.ch[i];
    n += snprintf(t + n, sizeof(t) - (size_t)n, "%s %s %.1f/s bł. %lu; ", NAME[i], c->session ? "OK" : "-",
                  (double)(c->reads - reads[i]) * 1000 / (double)(now - stats_at), (unsigned long)c->errors);
    reads[i] = c->reads;
  }
  stats_at = now;
  ESP_LOGI(TAG, "%szgubione %u, przerwy łącza %u", t, (unsigned)s_lost, (unsigned)s_breaks);
}

static void can_task(void *arg)
{
  (void)arg;
  uint32_t status_at = 0, start_at = 0;
  while (1)
  {
    tp20_frame_t f;
    const bool got = xQueueReceive(s_rx, &f, 1) == pdTRUE && f.id != WAKE_ID;
    const uint32_t now = app_now();
    if (got)
    {
      trace(false, &f, now);
      r32_rx(&s_r32, &f, now);
      scan_rx(&s_scan, &f, now);
    }

    if (s_node != NULL && (s_bus_off || txq_dead(&s_q, now)))
    {
      start_at = now + (s_bus_off ? BUS_OFF_WAIT_MS : 0);
      link_down(now);
    }
    if (s_node == NULL && (int32_t)(now - start_at) >= 0 && !node_start())
    {
      start_at = now + BUS_OFF_WAIT_MS;
    }

    uint32_t fields;
    bool log_all;
    app_get_want(&fields, &log_all);
    r32_want(&s_r32, fields, log_all);
    if (app_take_scan())
    {
      scan_start(&s_scan);
    }
    if (app_take_haldex())
    {
      scan_data(&s_scan);
    }
    const int module = app_take_clear();
    if (module >= 0)
    {
      scan_clear(&s_scan, module);
    }

    tp20_frame_t out;
    while (s_node != NULL && txq_room(&s_q) && (r32_poll(&s_r32, now, &out) || scan_poll(&s_scan, now, &out)))
    {
      trace(true, &out, now);
      txq_put(&s_q, &out, now);
    }
    if (s_node != NULL)
    {
      send(now);
    }

    int32_t wait = INT32_MAX;
    for (int i = 0; i < R32_CHANNELS; i++)
    {
      wake_for(&s_r32.ch[i].tp, now, &wait);
    }
    wake_for(&s_scan.tp, now, &wait);
    if (wait != INT32_MAX && !esp_timer_is_active(s_wake))
    {
      esp_timer_start_once(s_wake, (uint64_t)(wait > 0 ? wait : 0) * 1000 + 300);
    }

    if (now - status_at >= STATUS_MS)
    {
      status_at = now;
      const bool up[R32_CHANNELS] = {r32_up(&s_r32, 0), r32_up(&s_r32, 1), r32_up(&s_r32, 2)};
      app_put_status(up, scan_result(&s_scan));
    }
    report(now);
  }
}

void can_task_start(void)
{
  s_rx = xQueueCreate(RX_QUEUE, sizeof(tp20_frame_t));
  configASSERT(s_rx != NULL);
  r32_init(&s_r32, on_value, NULL);
  s_r32.raw = on_raw;
  scan_init(&s_scan, &s_r32);
  const esp_timer_create_args_t wake = {.callback = on_wake, .name = "can_wake"};
  ESP_ERROR_CHECK(esp_timer_create(&wake, &s_wake));
  configASSERT(xTaskCreatePinnedToCore(can_task, "can", STACK, NULL, PRIORITY, NULL, CORE) == pdPASS);
}
