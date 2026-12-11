#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr int ESP_OK = 0;
struct mdns_txt_item_t { const char *key, *value; };
struct mdns_subtype_item_t { const char *subtype; };
int mdns_service_add(const char *, const char *, const char *, uint16_t, mdns_txt_item_t *, size_t);
int mdns_service_remove(const char *, const char *);
int mdns_service_subtype_add_multiple_items_for_host(const char *, const char *, const char *,
                                                      const char *, mdns_subtype_item_t *, uint8_t);
