#include <pebble.h>

#define MAX_SHIPMENTS 5
#define MAX_NAME_LENGTH 32
#define MAX_TRACKING_LENGTH 32
#define MAX_STATUS_LENGTH 64

// Shipment structure
typedef struct {
  char name[MAX_NAME_LENGTH];
  char tracking_code[MAX_TRACKING_LENGTH];
  char status[MAX_STATUS_LENGTH];
  bool active;
} Shipment;

// Global variables
static Window *s_main_window;
static MenuLayer *s_menu_layer;
static Window *s_detail_window;
static TextLayer *s_detail_name_layer;
static TextLayer *s_detail_tracking_layer;
static TextLayer *s_detail_status_layer;
static ScrollLayer *s_detail_scroll_layer;
static TextLayer *s_empty_layer;

static Shipment shipments[MAX_SHIPMENTS];
static int num_shipments = 0;
static int selected_shipment = -1;

// Persistent storage keys
#define STORAGE_KEY_SHIPMENTS 1
#define STORAGE_KEY_COUNT 2

// AppMessage keys
enum {
  KEY_SHIPMENT_NAME = 0,
  KEY_TRACKING_CODE = 1,
  KEY_STATUS = 2,
  KEY_INDEX = 3,
  KEY_CLEAR_ALL = 4
};

// Function prototypes
static void load_shipments(void);
static void save_shipments(void);
static void clear_all_shipments(void);

// Menu callbacks
static uint16_t menu_get_num_sections_callback(MenuLayer *menu_layer, void *data) {
  return 1;
}

static uint16_t menu_get_num_rows_callback(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return num_shipments > 0 ? num_shipments : 1;
}

static int16_t menu_get_header_height_callback(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static void menu_draw_header_callback(GContext *ctx, const Layer *cell_layer, uint16_t section_index, void *data) {
  menu_cell_basic_header_draw(ctx, cell_layer, "My Shipments");
}

static void menu_draw_row_callback(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  if (num_shipments == 0) {
    menu_cell_basic_draw(ctx, cell_layer, "No Shipments", "Configure via phone", NULL);
  } else {
    Shipment *shipment = &shipments[cell_index->row];
    menu_cell_basic_draw(ctx, cell_layer, shipment->name, shipment->tracking_code, NULL);
  }
}

// Detail window functions
static void detail_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Create scroll layer
  s_detail_scroll_layer = scroll_layer_create(bounds);
  scroll_layer_set_click_config_onto_window(s_detail_scroll_layer, window);
  
  // Create text layers
  s_detail_name_layer = text_layer_create(GRect(5, 0, bounds.size.w - 10, 40));
  text_layer_set_text_alignment(s_detail_name_layer, GTextAlignmentLeft);
  text_layer_set_font(s_detail_name_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_overflow_mode(s_detail_name_layer, GTextOverflowModeWordWrap);
  
  s_detail_tracking_layer = text_layer_create(GRect(5, 45, bounds.size.w - 10, 60));
  text_layer_set_text_alignment(s_detail_tracking_layer, GTextAlignmentLeft);
  text_layer_set_font(s_detail_tracking_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_overflow_mode(s_detail_tracking_layer, GTextOverflowModeWordWrap);
  
  s_detail_status_layer = text_layer_create(GRect(5, 110, bounds.size.w - 10, 100));
  text_layer_set_text_alignment(s_detail_status_layer, GTextAlignmentLeft);
  text_layer_set_font(s_detail_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_overflow_mode(s_detail_status_layer, GTextOverflowModeWordWrap);
  
  // Set colours
  text_layer_set_text_color(s_detail_name_layer, GColorBlack);
  text_layer_set_background_color(s_detail_name_layer, GColorClear);
  text_layer_set_text_color(s_detail_tracking_layer, GColorDarkGray);
  text_layer_set_background_color(s_detail_tracking_layer, GColorClear);
  text_layer_set_text_color(s_detail_status_layer, GColorBlack);
  text_layer_set_background_color(s_detail_status_layer, GColorClear);
  
  // Add to scroll layer
  scroll_layer_add_child(s_detail_scroll_layer, text_layer_get_layer(s_detail_name_layer));
  scroll_layer_add_child(s_detail_scroll_layer, text_layer_get_layer(s_detail_tracking_layer));
  scroll_layer_add_child(s_detail_scroll_layer, text_layer_get_layer(s_detail_status_layer));
  
  // Set content size
  scroll_layer_set_content_size(s_detail_scroll_layer, GSize(bounds.size.w, 220));
  
  layer_add_child(window_layer, scroll_layer_get_layer(s_detail_scroll_layer));
}

static void detail_window_unload(Window *window) {
  text_layer_destroy(s_detail_name_layer);
  text_layer_destroy(s_detail_tracking_layer);
  text_layer_destroy(s_detail_status_layer);
  scroll_layer_destroy(s_detail_scroll_layer);
}

static void show_detail_window(int index) {
  if (index < 0 || index >= num_shipments) return;
  
  selected_shipment = index;
  s_detail_window = window_create();
  window_set_window_handlers(s_detail_window, (WindowHandlers) {
    .load = detail_window_load,
    .unload = detail_window_unload,
  });
  
  Shipment *shipment = &shipments[index];
  
  window_stack_push(s_detail_window, true);
  
  // Update text after window is loaded
  text_layer_set_text(s_detail_name_layer, shipment->name);
  text_layer_set_text(s_detail_tracking_layer, shipment->tracking_code);
  
  // Format status text
  static char status_text[80];
  snprintf(status_text, sizeof(status_text), "Status:\n%s", shipment->status);
  text_layer_set_text(s_detail_status_layer, status_text);
}

static void menu_select_callback(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (num_shipments > 0) {
    show_detail_window(cell_index->row);
  } else {
    // Open settings if no shipments
    vibes_short_pulse();
  }
}

// Main window functions
static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  s_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks) {
    .get_num_sections = menu_get_num_sections_callback,
    .get_num_rows = menu_get_num_rows_callback,
    .get_header_height = menu_get_header_height_callback,
    .draw_header = menu_draw_header_callback,
    .draw_row = menu_draw_row_callback,
    .select_click = menu_select_callback,
  });
  
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_menu_layer));
}

static void main_window_unload(Window *window) {
  menu_layer_destroy(s_menu_layer);
}

// Storage functions
static void load_shipments(void) {
  if (persist_exists(STORAGE_KEY_COUNT)) {
    num_shipments = persist_read_int(STORAGE_KEY_COUNT);
    if (num_shipments > MAX_SHIPMENTS) num_shipments = MAX_SHIPMENTS;
    
    if (persist_exists(STORAGE_KEY_SHIPMENTS)) {
      persist_read_data(STORAGE_KEY_SHIPMENTS, shipments, sizeof(shipments));
    }
  }
}

static void save_shipments(void) {
  persist_write_int(STORAGE_KEY_COUNT, num_shipments);
  persist_write_data(STORAGE_KEY_SHIPMENTS, shipments, sizeof(shipments));
}

static void clear_all_shipments(void) {
  num_shipments = 0;
  memset(shipments, 0, sizeof(shipments));
  save_shipments();
}

// App message handlers
static void inbox_received_callback(DictionaryIterator *iterator, void *context) {
  APP_LOG(APP_LOG_LEVEL_INFO, "Message received from phone");
  
  // Check if we should clear all shipments first
  Tuple *clear_tuple = dict_find(iterator, KEY_CLEAR_ALL);
  if (clear_tuple && clear_tuple->value->int32 == 1) {
    clear_all_shipments();
    APP_LOG(APP_LOG_LEVEL_INFO, "Cleared all shipments");
  }
  
  // Get shipment data
  Tuple *index_tuple = dict_find(iterator, KEY_INDEX);
  Tuple *name_tuple = dict_find(iterator, KEY_SHIPMENT_NAME);
  Tuple *tracking_tuple = dict_find(iterator, KEY_TRACKING_CODE);
  Tuple *status_tuple = dict_find(iterator, KEY_STATUS);
  
  if (index_tuple && name_tuple && tracking_tuple && status_tuple) {
    int index = index_tuple->value->int32;
    
    if (index >= 0 && index < MAX_SHIPMENTS) {
      // Copy data to shipment
      strncpy(shipments[index].name, name_tuple->value->cstring, MAX_NAME_LENGTH - 1);
      shipments[index].name[MAX_NAME_LENGTH - 1] = '\0';
      
      strncpy(shipments[index].tracking_code, tracking_tuple->value->cstring, MAX_TRACKING_LENGTH - 1);
      shipments[index].tracking_code[MAX_TRACKING_LENGTH - 1] = '\0';
      
      strncpy(shipments[index].status, status_tuple->value->cstring, MAX_STATUS_LENGTH - 1);
      shipments[index].status[MAX_STATUS_LENGTH - 1] = '\0';
      
      shipments[index].active = true;
      
      // Update shipment count
      if (index >= num_shipments) {
        num_shipments = index + 1;
      }
      
      APP_LOG(APP_LOG_LEVEL_INFO, "Updated shipment %d: %s", index, shipments[index].name);
      
      save_shipments();
      menu_layer_reload_data(s_menu_layer);
      
      // Vibrate to confirm update
      vibes_short_pulse();
    }
  }
}

static void inbox_dropped_callback(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped! Reason: %d", (int)reason);
}

static void outbox_failed_callback(DictionaryIterator *iterator, AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Outbox send failed! Reason: %d", (int)reason);
}

static void outbox_sent_callback(DictionaryIterator *iterator, void *context) {
  APP_LOG(APP_LOG_LEVEL_INFO, "Outbox send success!");
}

// Init and deinit
static void init(void) {
  // Load shipment data
  load_shipments();
  
  // Create main window
  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload
  });
  window_stack_push(s_main_window, true);
  
  // Register AppMessage callbacks
  app_message_register_inbox_received(inbox_received_callback);
  app_message_register_inbox_dropped(inbox_dropped_callback);
  app_message_register_outbox_failed(outbox_failed_callback);
  app_message_register_outbox_sent(outbox_sent_callback);
  
  // Open AppMessage with larger buffer
  const uint32_t inbox_size = 512;
  const uint32_t outbox_size = 512;
  app_message_open(inbox_size, outbox_size);
  
  APP_LOG(APP_LOG_LEVEL_INFO, "PackTrack initialized with %d shipments", num_shipments);
}

static void deinit(void) {
  save_shipments();
  window_destroy(s_main_window);
  if (s_detail_window) {
    window_destroy(s_detail_window);
  }
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}