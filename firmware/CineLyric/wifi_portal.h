#ifndef WIFI_PORTAL_H
#define WIFI_PORTAL_H

#include <Arduino.h>

struct DeviceConfig {
    String ssid;
    String pass;
    String wsHost;
    int wsPort;
};

bool loadDeviceConfig(DeviceConfig& cfg);
bool saveDeviceConfig(const DeviceConfig& cfg);
void startCaptivePortal(const DeviceConfig& currentCfg);
void loopCaptivePortal();
bool isCaptivePortalActive();

#endif // WIFI_PORTAL_H
