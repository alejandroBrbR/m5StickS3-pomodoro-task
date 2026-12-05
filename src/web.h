#pragma once

namespace web {
void begin();  // starts HTTP server + mDNS (call with WiFi connected)
void loop();
extern volatile bool dirty;  // the web changed something -> redraw
}  // namespace web
