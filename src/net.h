#pragma once
#include <Arduino.h>

// WiFi: connects to the saved network, or runs the setup portal.
//
// Setup mode opens an open access point ("Pomodoro-XXXX"). Any page opened
// on it shows a form to pick a network and its password; the browser's
// clock and time zone are sent along, so the date is set even before the
// device reaches the internet. Credentials are saved in NVS. A network
// compiled in through include/secrets.h is used while none is saved.
namespace net {

void begin();
void loop(bool wifiOn);        // starts/stops the connection to follow the setting
void toggleSetup();            // start or cancel setup mode
bool setupActive();
const char* apName();          // setup network name
bool hasNetwork();             // a network to connect to is known
bool connected();
bool notFound();               // gave up on the network for now; retries later
void saveNetwork(const char* ssid, const char* pass);  // from the setup form

}  // namespace net
