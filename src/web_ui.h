#pragma once
#include <WebServer.h>
#include "ble_sensor.h"
#include "thermostat.h"
#include "history_logger.h"

class HeaterWebServer {
public:
    void begin(BleSensorManager* sensorMgr, ThermostatController* thermostat, HistoryLogger* history);
    void loop();

private:
    WebServer _server{80};
    BleSensorManager* _sensorMgr = nullptr;
    ThermostatController* _thermostat = nullptr;
    HistoryLogger* _history = nullptr;

    void handleRoot();
    void handleStatus();
    void handleHistory();
    void handleControl();
    void handleAutoSettings();
    void handleTimer();
    void handleSelectSensor();
    void handleResetWifi();
    void handleOtaPage();
    void handleOtaUploadDone();
    void handleOtaUploadChunk();
};
