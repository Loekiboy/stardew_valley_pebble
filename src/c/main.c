#include <pebble.h>
#include "holidays.h"

static Window *s_main_window;
static TextLayer *s_time_layer;
static TextLayer *s_date_layer;

static GBitmap *s_bg_bitmap;
static BitmapLayer *s_bg_layer;

static GBitmap *s_fg_bitmap;
static BitmapLayer *s_fg_layer;

static GBitmap *s_dial_bitmap;
static RotBitmapLayer *s_dial_layer;

// Seizoenen lagen
static GBitmap *s_season_bitmap;
static BitmapLayer *s_season_layer;
static int s_current_season = -1;

// Weer: 0 = zon, 1 = regen, 2 = sneeuw, 3 = onweer, 4 = wind (zie src/pkjs/weather.js)
#define WEATHER_UNKNOWN -1
#define WEATHER_REFRESH_S (30 * 60)
#define WEATHER_EXPIRES_S (3 * 60 * 60)
#define WEATHER_RETRY_MIN 5
#define PERSIST_WEATHER 1
#define PERSIST_WEATHER_TIME 2
#define PERSIST_COUNTRY 3

static GBitmap *s_weather_bitmap;
static BitmapLayer *s_weather_layer;
static int s_current_weather = WEATHER_UNKNOWN;
static time_t s_weather_time = 0;  // wanneer het weer voor het laatst binnenkwam

// Festival lagen
static GBitmap *s_festival_bitmap;
static BitmapLayer *s_festival_layer;
static bool s_is_festival_day = false;
static char s_country[3] = DEFAULT_COUNTRY;  // land van de feestdagen

static GFont s_time_font;
static GFont s_date_font;
static GFont s_steps_font;

// --- STAPPEN ---
static const GRect DIGIT_RECTS[6] = {
  {{84,  150}, {20, 30}},  // slot 0 (meest links)
  {{98,  150}, {20, 30}},  // slot 1
  {{113,  150}, {20, 30}},  // slot 2
  {{128,  150}, {20, 30}},  // slot 3
  {{143,  150}, {20, 30}},  // slot 4
  {{157, 150}, {20, 30}}   // slot 5 (meest rechts)
};

static TextLayer *s_digit_layers[6];
static char s_digit_buffers[6][2];
static char s_steps_buffer[16];

static void update_digit_layers(const char *text) {
  int len = strlen(text);

  for (int i = 0; i < 6; i++) {
    int text_index = len - 1 - i;

    if (text_index >= 0) {
      // Vul het slot met het bijbehorende karakter uit de tekst
      s_digit_buffers[5 - i][0] = text[text_index];
      s_digit_buffers[5 - i][1] = '\0';
    } else {
      // Als de tekst korter is dan 6 karakters, maken we de linkse slots leeg
      s_digit_buffers[5 - i][0] = '\0';
    }
    
    // Update de specifieke TextLayer van dit slot
    text_layer_set_text(s_digit_layers[5 - i], s_digit_buffers[5 - i]);
  }
}

static void update_steps() {
  HealthMetric metric = HealthMetricStepCount;
  time_t start = time_start_of_today();
  time_t end = time(NULL);

  // Controleer of de stappenteller beschikbaar is op het horloge
  HealthServiceAccessibilityMask mask = health_service_metric_accessible(metric, start, end);

  if (mask & HealthServiceAccessibilityMaskAvailable) {
    // Haal het échte aantal stappen van vandaag op
    HealthValue steps = health_service_sum_today(metric);
    
    snprintf(s_steps_buffer, sizeof(s_steps_buffer), "%d", (int)steps);
  } else {
    snprintf(s_steps_buffer, sizeof(s_steps_buffer), "---p");
  }

  update_digit_layers(s_steps_buffer);
}

static void health_handler(HealthEventType event, void *context) {
  if (event == HealthEventMovementUpdate || event == HealthEventSignificantUpdate) {
    update_steps();
  }
}

static void update_time() {
  time_t temp = time(NULL);
  struct tm *tick_time = localtime(&temp);

  int year = tick_time->tm_year + 1900;
  int month = tick_time->tm_mon;
  int day = tick_time->tm_mday;

  // --- TIJD EN DATUM ---
  static char s_time_buffer[8];
  strftime(s_time_buffer, sizeof(s_time_buffer), clock_is_24h_style() ? "%H:%M" : "%I:%M", tick_time);
  text_layer_set_text(s_time_layer, s_time_buffer);

  static char s_date_buffer[16];
  strftime(s_date_buffer, sizeof(s_date_buffer), "%a. %d", tick_time);
  text_layer_set_text(s_date_layer, s_date_buffer);

  // --- SEIZOENEN LOGICA ---
  int detected_season = 0;
  if ((month == 11 && day >= 21) || month == 0 || month == 1 || (month == 2 && day < 21)) {
    detected_season = 0; // Winter
  } else if ((month == 2 && day >= 21) || month == 3 || month == 4 || (month == 5 && day < 21)) {
    detected_season = 1; // Lente
  } else if ((month == 5 && day >= 21) || month == 6 || month == 7 || (month == 8 && day < 23)) {
    detected_season = 2; // Zomer
  } else {
    detected_season = 3; // Herfst
  }

  if (detected_season != s_current_season) {
    s_current_season = detected_season;
    if (s_season_bitmap != NULL) gbitmap_destroy(s_season_bitmap);

    switch (s_current_season) {
      case 0: s_season_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SEASON_WINTER); break;
      case 1: s_season_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SEASON_SPRING); break;
      case 2: s_season_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SEASON_SUMMER); break;
      case 3: s_season_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SEASON_FALL);   break;
    }
    if (s_season_layer != NULL) {
      bitmap_layer_set_bitmap(s_season_layer, s_season_bitmap);
      layer_mark_dirty(bitmap_layer_get_layer(s_season_layer));
    }
  }

  // --- FESTIVAL EN SEIZOEN WISSEL LOGICA ---
  bool today_festival = is_holiday(s_country, year, month, day);
  if (today_festival != s_is_festival_day) {
    s_is_festival_day = today_festival;

    if (s_festival_bitmap != NULL) {
      gbitmap_destroy(s_festival_bitmap);
      s_festival_bitmap = NULL;
    }

    if (s_is_festival_day) {
      s_festival_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BADGE_FESTIVAL);
      bitmap_layer_set_bitmap(s_festival_layer, s_festival_bitmap);

      // Wissel om: Verberg seizoen, laat festival zien
      layer_set_hidden(bitmap_layer_get_layer(s_season_layer), true);
      layer_set_hidden(bitmap_layer_get_layer(s_festival_layer), false);
    } else {
      // Wissel terug: Laat seizoen zien, verberg festival
      layer_set_hidden(bitmap_layer_get_layer(s_festival_layer), true);
      layer_set_hidden(bitmap_layer_get_layer(s_season_layer), false);
    }
  }

  // --- ROTATIE LOGICA ---
  int hours = tick_time->tm_hour;
  int minutes = tick_time->tm_min;
  int32_t angle = 0;
  if (hours >= 6) {
    int minutes_since_six = ((hours - 6) * 60) + minutes;
    int total_minutes_interval = 1080;
    int32_t start_angle = TRIG_MAX_ANGLE / 2;
    int32_t total_rotation = TRIG_MAX_ANGLE / 2;
    angle = start_angle + ((minutes_since_six * total_rotation) / total_minutes_interval);
  } else {
    angle = 0;
  }
  rot_bitmap_layer_set_angle(s_dial_layer, angle);
}

static uint32_t weather_resource(int weather) {
  switch (weather) {
    case 1: return RESOURCE_ID_IMAGE_WEATHER_RAIN;
    case 2: return RESOURCE_ID_IMAGE_WEATHER_SNOW;
    case 3: return RESOURCE_ID_IMAGE_WEATHER_THUNDER;
    case 4: return RESOURCE_ID_IMAGE_WEATHER_WIND;
    default: return RESOURCE_ID_IMAGE_WEATHER_SUN;  // ook als er geen weerdata is
  }
}

static void show_weather(int weather) {
  if (s_weather_bitmap != NULL && weather == s_current_weather) return;
  s_current_weather = weather;

  GBitmap *old_bitmap = s_weather_bitmap;
  s_weather_bitmap = gbitmap_create_with_resource(weather_resource(weather));
  bitmap_layer_set_bitmap(s_weather_layer, s_weather_bitmap);
  if (old_bitmap != NULL) gbitmap_destroy(old_bitmap);
}

// Hoe oud het laatst ontvangen weer is; ook "te oud" als de klok is teruggezet
static bool weather_older_than(int seconds) {
  time_t age = time(NULL) - s_weather_time;
  return age < 0 || age >= seconds;
}

// Laatst bekende weer, zodat het er na het wisselen van watchface meteen weer staat
static void load_weather() {
  int weather = WEATHER_UNKNOWN;
  if (persist_exists(PERSIST_WEATHER) && persist_exists(PERSIST_WEATHER_TIME)) {
    s_weather_time = persist_read_int(PERSIST_WEATHER_TIME);
    if (!weather_older_than(WEATHER_EXPIRES_S)) weather = persist_read_int(PERSIST_WEATHER);
  }
  show_weather(weather);
}

static void set_country(const char *country) {
  if (!is_known_country(country) || strcmp(country, s_country) == 0) return;
  strncpy(s_country, country, sizeof(s_country) - 1);
  persist_write_string(PERSIST_COUNTRY, s_country);
  update_time();
}

static void load_country() {
  char country[sizeof(s_country)];
  if (persist_read_string(PERSIST_COUNTRY, country, sizeof(country)) > 0 &&
      is_known_country(country)) {
    strcpy(s_country, country);
  }
}

static void receive_weather(int weather) {
  if (weather < 0 || weather > 4) return;

  s_weather_time = time(NULL);
  persist_write_int(PERSIST_WEATHER, weather);
  persist_write_int(PERSIST_WEATHER_TIME, s_weather_time);
  show_weather(weather);
}

// Callback wanneer er iets van de telefoon binnenkomt
static void inbox_received_callback(DictionaryIterator *iterator, void *context) {
  Tuple *weather_tuple = dict_find(iterator, MESSAGE_KEY_WEATHER_KEY);
  if (weather_tuple != NULL) receive_weather(weather_tuple->value->int32);

  Tuple *country_tuple = dict_find(iterator, MESSAGE_KEY_HOLIDAY_COUNTRY);
  if (country_tuple != NULL && country_tuple->type == TUPLE_CSTRING) {
    set_country(country_tuple->value->cstring);
  }
}

static void request_weather() {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) return;
  dict_write_uint8(iter, MESSAGE_KEY_WEATHER_KEY, 0);
  app_message_outbox_send();
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time();

  // Weer van uren geleden niet laten staan: terug naar de zon
  if (weather_older_than(WEATHER_EXPIRES_S)) show_weather(WEATHER_UNKNOWN);

  // Blijft een antwoord uit, dan elke paar minuten opnieuw proberen
  if (tick_time->tm_min % WEATHER_RETRY_MIN == 0 && weather_older_than(WEATHER_REFRESH_S)) {
    request_weather();
  }
}

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // 1. Achtergrond
  s_bg_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BACKGROUND);
  s_bg_layer = bitmap_layer_create(bounds);
  bitmap_layer_set_bitmap(s_bg_layer, s_bg_bitmap);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_bg_layer));

  int item_w = 30;
  int item_h = 20;

  int season_x = 142;
  int season_y = 80;
  int badge_spacing_x = 60;

  // 2. Seizoenen laag
  s_season_layer = bitmap_layer_create(GRect(season_x, season_y, item_w, item_h));
  bitmap_layer_set_compositing_mode(s_season_layer, GCompOpSet);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_season_layer));

  // 3. Weer laag
  int weather_x = season_x - badge_spacing_x;
  s_weather_layer = bitmap_layer_create(GRect(weather_x, season_y, item_w, item_h));
  bitmap_layer_set_compositing_mode(s_weather_layer, GCompOpSet);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_weather_layer));

  // Zon zolang er geen (recente) weerdata is
  load_weather();

  // 4. Festival laag
  s_festival_layer = bitmap_layer_create(GRect(season_x, season_y, item_w, item_h));
  bitmap_layer_set_compositing_mode(s_festival_layer, GCompOpSet);
  layer_set_hidden(bitmap_layer_get_layer(s_festival_layer), true);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_festival_layer));

  // 5. Voorgrond
  s_fg_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_FOREGROUND);
  int fg_w = 180;
  int fg_h = 148;
  int fg_x = (bounds.size.w / 2) - (fg_w / 2);
  int fg_y = 40;

  s_fg_layer = bitmap_layer_create(GRect(fg_x, fg_y, fg_w, fg_h));
  bitmap_layer_set_bitmap(s_fg_layer, s_fg_bitmap);
  bitmap_layer_set_compositing_mode(s_fg_layer, GCompOpSet);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_fg_layer));

  // 6. Roterende Dial
  s_dial_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_DIAL);
  s_dial_layer = rot_bitmap_layer_create(s_dial_bitmap);
  rot_bitmap_set_compositing_mode(s_dial_layer, GCompOpSet);
  GRect bitmap_bounds = gbitmap_get_bounds(s_dial_bitmap);
  GPoint pivot_point = GPoint(bitmap_bounds.size.w / 2, bitmap_bounds.size.h - 3);
  rot_bitmap_set_src_ic(s_dial_layer, pivot_point);
  GRect dial_frame = layer_get_frame((Layer *)s_dial_layer);
  dial_frame.origin.x = 28;
  dial_frame.origin.y = 55;
  layer_set_frame((Layer *)s_dial_layer, dial_frame);
  layer_add_child(window_layer, (Layer *)s_dial_layer);

  // 7. Tekstlagen: Datum en Tijd
  s_time_font = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_SV_28));
  s_date_font = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_SV_28));

  s_time_layer = text_layer_create(GRect(28, 100, bounds.size.w, 60));
  text_layer_set_background_color(s_time_layer, GColorClear);
  text_layer_set_text_color(s_time_layer, GColorBlack);
  text_layer_set_font(s_time_layer, s_time_font);
  text_layer_set_text_alignment(s_time_layer, GTextAlignmentCenter);

  s_date_layer = text_layer_create(GRect(28, 45, bounds.size.w, 30));
  text_layer_set_background_color(s_date_layer, GColorClear);
  text_layer_set_text_color(s_date_layer, GColorBlack);
  text_layer_set_font(s_date_layer, s_date_font);
  text_layer_set_text_alignment(s_date_layer, GTextAlignmentCenter);

  layer_add_child(window_layer, text_layer_get_layer(s_time_layer));
  layer_add_child(window_layer, text_layer_get_layer(s_date_layer));

  // 8. Stappen
  s_steps_font = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_STEPS_28));

  for (int i = 0; i < 6; i++) {
    s_digit_layers[i] = text_layer_create(DIGIT_RECTS[i]);
    text_layer_set_background_color(s_digit_layers[i], GColorClear);
    text_layer_set_text_color(s_digit_layers[i], GColorFromHEX(0x7e050a));
    text_layer_set_font(s_digit_layers[i], s_steps_font);
    text_layer_set_text_alignment(s_digit_layers[i], GTextAlignmentLeft);
    text_layer_set_text(s_digit_layers[i], "");
    layer_add_child(window_layer, text_layer_get_layer(s_digit_layers[i]));
  }

  // Direct de huidige stappentelling laden
  update_steps();
}

static void main_window_unload(Window *window) {
  text_layer_destroy(s_time_layer);
  text_layer_destroy(s_date_layer);

  for (int i = 0; i < 6; i++) {
    text_layer_destroy(s_digit_layers[i]);
  }

  bitmap_layer_destroy(s_fg_layer);
  gbitmap_destroy(s_fg_bitmap);

  bitmap_layer_destroy(s_season_layer);
  if (s_season_bitmap != NULL) gbitmap_destroy(s_season_bitmap);

  bitmap_layer_destroy(s_weather_layer);
  if (s_weather_bitmap != NULL) gbitmap_destroy(s_weather_bitmap);

  bitmap_layer_destroy(s_festival_layer);
  if (s_festival_bitmap != NULL) gbitmap_destroy(s_festival_bitmap);

  rot_bitmap_layer_destroy(s_dial_layer);
  gbitmap_destroy(s_dial_bitmap);
  bitmap_layer_destroy(s_bg_layer);
  gbitmap_destroy(s_bg_bitmap);

  fonts_unload_custom_font(s_time_font);
  fonts_unload_custom_font(s_date_font);
  fonts_unload_custom_font(s_steps_font);
}

static void init() {
  load_country();
  s_main_window = window_create();
  window_set_background_color(s_main_window, GColorBlack);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload
  });
  window_stack_push(s_main_window, true);

  update_time();

  app_message_register_inbox_received(inbox_received_callback);
  app_message_open(64, 64);

  health_service_events_subscribe(health_handler, NULL);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
}

static void deinit() {
  health_service_events_unsubscribe();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}