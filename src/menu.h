#pragma once
#include <Arduino.h>

// Settings screen model: a list of items, one selected, each with a value
// that cycles forward. Changes are saved right away; main.cpp applies the
// ones that need hardware (theme brightness, WiFi).
namespace menu {

enum Item : uint8_t { THEME, WIFI, WIFI_SETUP, WORK, SHORT_BREAK, LONG_BREAK, LONG_EVERY, COUNT };

int selected();
void next();                 // select the next item (wraps)
void change();               // advance the selected item's value (WiFi setup is started by main)
bool repeatable();           // can the selected item auto-repeat while held?
const char* label(int item);
// Writes the item's value into buf (at least 20 bytes) and returns it.
const char* value(int item, char* buf, size_t len);

}  // namespace menu
