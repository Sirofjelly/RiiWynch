#include <WiFi.h>
#include <WebServer.h>
#include "WebUI.h"
#include "WebPage.h"
#include "Buttons.h"
#include "Relays.h"
#include "Settings.h"
#include "StateManager.h"
#include "LoRaManager.h"
#include "ProfileManager.h"
#include "RideLog.h"

const char* ssid = "RiiWynch";

// Set after a password change; the access point restarts once the reply has been sent
static bool wifiRestartPending = false;
static unsigned long wifiRestartRequestedMs = 0;

WebServer server(80);

extern LoRaManager& getGlobalLoRaManager();
extern ProfileManager& getGlobalProfileManager();

static const char* jsonBool(bool value) {
  return value ? "true" : "false";
}

// error must not contain characters that need escaping in JSON
static void sendResult(const char* error, int errorCode = 400) {
  if (error == nullptr) {
    server.send(200, "application/json", "{\"success\":true}");
  } else {
    server.send(errorCode, "application/json", String("{\"success\":false,\"error\":\"") + error + "\"}");
  }
}

// ─────────────────────────────────────────
//               READ VALUES
// ─────────────────────────────────────────
static const char* stateName() {
  if (state.getState() == StateManager::State::STOPPED || isStopPressed()) return "STOP";
  if (isStopRelayInCooldown()) return "WAIT";
  return state.getState() == StateManager::State::RUNNING ? "RUN" : "READY";
}

static void handleLive() {
  LoRaManager& lora = getGlobalLoRaManager();
  ProfileManager& profiles = getGlobalProfileManager();
  const float rssi = lora.getCurrentRSSI();
  String json = "{\"state\":\"" + String(stateName()) + "\"";
  json += ",\"profile\":" + String(profiles.getCurrentProfile());
  json += ",\"profileName\":\"" + String(profiles.getCurrentModeName()) + "\"";
  json += ",\"setSpeed\":" + String(state.getTargetPercentage());
  json += ",\"connected\":" + String(jsonBool(lora.isRemoteConnected()));
  json += ",\"rssi\":" + (rssi <= -900.0f ? String("null") : String(rssi, 0));
  json += ",\"batteryMv\":" + String(lora.getRemoteBatteryMv());
  json += ",\"paired\":" + String(jsonBool(lora.isPaired()));
  json += ",\"pairingOpen\":" + String(jsonBool(lora.isPairingOpen()));
  json += ",\"rx\":" + String(lora.getRxCount()) + ",\"tx\":" + String(lora.getTxCount());
  json += ",\"rxErrors\":" + String(lora.getRxErrorCount()) + ",\"txFailures\":" + String(lora.getTxFailureCount());
  json += ",\"defaultPassword\":" + String(jsonBool(usesDefaultWifiPassword())) + "}";
  server.send(200, "application/json", json);
}

static void sendSettings() {
  using namespace RiiWynch::Protocol;
  ProfileManager& profiles = getGlobalProfileManager();

  String json = "{\"profile\":" + String(profiles.getCurrentProfile());
  json += ",\"manual\":" + String(jsonBool(profiles.isManualMode()));
  json += ",\"setSpeed\":" + String(state.getTargetPercentage());
  json += ",\"profiles\":[";
  bool first = true;
  for (int i = 0; i < MAX_PROFILES; ++i) {
    if (!profiles.exists(i)) continue;
    json += String(first ? "" : ",") + "{\"id\":" + String(i) + ",\"name\":\"" + profiles.getName(i) +
            "\",\"builtIn\":" + jsonBool(profiles.isBuiltIn(i)) + "}";
    first = false;
  }
  json += "],\"values\":{";
  json += "\"stage1Speed\":" + String(stage1SpeedPercentage);
  json += ",\"stage1Duration\":" + String(stage1Duration);
  json += ",\"stage2Speed\":" + String(stage2SpeedPercentage);
  json += ",\"stage2Duration\":" + String(stage2Duration);
  json += ",\"stage3Duration\":" + String(stage3Duration);
  json += ",\"gasIdleAngle\":" + String(gasIdleAngle);
  json += ",\"gasMaxAngle\":" + String(gasMaxAngle);
  json += ",\"chokeAngle\":" + String(chokeAngle);
  json += ",\"brakeAngle\":" + String(brakeAngle);
  json += ",\"starterRelayTime\":" + String(starterRelayTime);
  json += ",\"stopCooldownDuration\":" + String(stopCooldownDuration);
  json += ",\"remoteStopDelayMs\":" + String(remoteStopDelayMs);
  json += "},\"radio\":[";
  json += "[\"Frequency\",\"" + String(RadioConfig::FREQUENCY_MHZ, 3) + " MHz\"]";
  json += ",[\"LoRa\",\"SF" + String(RadioConfig::SPREADING_FACTOR) + ", " + String(RadioConfig::BANDWIDTH_KHZ, 0) +
          " kHz, 4/" + String(RadioConfig::CODING_RATE) + "\"]";
  json += ",[\"Power\",\"" + String(RadioConfig::TX_POWER_DBM) + " dBm\"]";
  json += ",[\"Stop after signal loss\",\"" + String(TimingConfig::REMOTE_RUN_FAILSAFE_MS / 1000.0f, 1) + " s\"]";
  json += ",[\"Protocol version\",\"" + String(PROTOCOL_VERSION) + "\"]]}";
  server.send(200, "application/json", json);
}

static void handleStats() {
  String json = "{\"starts\":" + String(totalStarts) + ",\"runtime\":" + String(totalRuntimeSeconds) + ",\"rides\":[";
  for (int i = 0; i < RIDE_LOG_SIZE; ++i) {
    const RideRecord* ride = getRide(i);
    if (ride == nullptr) {
      break;
    }
    const RideEnd end = static_cast<RideEnd>(ride->end);
    json += String(i ? "," : "") + "{\"number\":" + String(ride->number) + ",\"mode\":\"" + ride->mode + "\"";
    // The length is unknown if the Main Unit restarted during the ride
    json += ",\"seconds\":" + (end == RideEnd::MAIN_RESTARTED ? String("null") : String(ride->durationSeconds));
    json += ",\"remote\":" + String(jsonBool(ride->remote)) + ",\"end\":\"" + getRideEndText(*ride) + "\"";
    json += ",\"normal\":" + String(jsonBool(end == RideEnd::RELEASED || end == RideEnd::STOP_BUTTON));
    json += ",\"rssi\":" + String(ride->weakestRssi) + ",\"batteryMv\":" + String(ride->remoteBatteryMv) + "}";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

// ─────────────────────────────────────────
//              CHANGE VALUES
// ─────────────────────────────────────────
// Reads a number and limits it, so that no input can cause a division by zero or a
// negative time. Returns whether the value was sent.
template <typename T>
static bool readValue(const char* name, T& value, long minimum, long maximum) {
  if (!server.hasArg(name)) {
    return false;
  }
  value = static_cast<T>(constrain(server.arg(name).toInt(), minimum, maximum));
  return true;
}

static void handleSave() {
  const int profile = getGlobalProfileManager().getCurrentProfile();

  // The profile can be changed at the Main Unit while the page is open. Without this check
  // the values would overwrite another profile.
  if (server.hasArg("profile") && server.arg("profile").toInt() != profile) {
    sendResult("Not saved: the profile was changed at the main unit. Press Undo.", 409);
    return;
  }

  bool ok = true;
  if (server.hasArg("profile")) {
    readValue("stage1Speed", stage1SpeedPercentage, 5, 100);
    readValue("stage1Duration", stage1Duration, 100, 30000);
    readValue("stage2Speed", stage2SpeedPercentage, 5, 100);
    readValue("stage2Duration", stage2Duration, 100, 30000);
    readValue("stage3Duration", stage3Duration, 100, 30000);
    ok = saveSettingsForProfile(profile);
  }

  bool globalChanged = readValue("starterRelayTime", starterRelayTime, 100, 10000);
  globalChanged |= readValue("stopCooldownDuration", stopCooldownDuration, 500, 30000);
  globalChanged |= readValue("remoteStopDelayMs", remoteStopDelayMs, 0, 30000);
  globalChanged |= readValue("gasIdleAngle", gasIdleAngle, 0, 180);
  globalChanged |= readValue("gasMaxAngle", gasMaxAngle, 0, 180);
  globalChanged |= readValue("chokeAngle", chokeAngle, 0, 180);
  globalChanged |= readValue("brakeAngle", brakeAngle, 0, 180);
  if (globalChanged) {
    gasMaxAngle = max(gasMaxAngle, gasIdleAngle);
    ok = saveGlobalSettings() && ok;
  }

  if (ok) {
    sendSettings();
  } else {
    sendResult("The settings could not be saved", 500);
  }
}

static int profileArg() {
  return server.hasArg("id") && server.arg("id").length() > 0 ? server.arg("id").toInt() : -1;
}

static void handleSelectProfile() {
  ProfileManager& profiles = getGlobalProfileManager();
  const int profile = profileArg();
  if (!profiles.exists(profile)) {
    sendResult("This profile does not exist");
    return;
  }
  profiles.setProfile(profile);
  sendResult(nullptr);
}

static void handleAddProfile() {
  sendResult(getGlobalProfileManager().addProfile(server.arg("name")));
}

static void handleDeleteProfile() {
  sendResult(getGlobalProfileManager().deleteProfile(profileArg()) ? nullptr : "This profile cannot be deleted");
}

static void handlePair() {
  getGlobalLoRaManager().startPairing();
  sendResult(nullptr);
}

static void handleResetStats() {
  resetStats();
  sendResult(nullptr);
}

// The password is never logged or sent back to the browser
static void handleWifiPassword() {
  const String newPassword = server.arg("password");
  if (!isValidWifiPassword(newPassword)) {
    sendResult("Use 8 to 63 characters, no umlauts");
    return;
  }
  if (!saveWifiPassword(newPassword)) {
    sendResult("The password could not be saved", 500);
    return;
  }
  Serial.println("[WebUI] Wi-Fi password changed");
  sendResult(nullptr);
  wifiRestartPending = true;
  wifiRestartRequestedMs = millis();
}

// ─────────────────────────────────────────
//                  SERVER
// ─────────────────────────────────────────
static void handlePage() {
  server.send_P(200, "text/html", WEB_PAGE);
}

static void startAccessPoint() {
  if (!WiFi.softAP(ssid, loadWifiPassword().c_str())) {
    Serial.println("[WebUI] Failed to start the Wi-Fi access point");
  }
}

void setupWebUI() {
  startAccessPoint();
  server.on("/", HTTP_GET, handlePage);
  server.on("/lora", HTTP_GET, handlePage);  // Old addresses, in case they are bookmarked
  server.on("/stats", HTTP_GET, handlePage);
  server.on("/api/live", HTTP_GET, handleLive);
  server.on("/api/settings", HTTP_GET, sendSettings);
  server.on("/api/stats", HTTP_GET, handleStats);
  server.on("/api/save", HTTP_POST, handleSave);
  server.on("/profile/select", HTTP_POST, handleSelectProfile);
  server.on("/profile/add", HTTP_POST, handleAddProfile);
  server.on("/profile/delete", HTTP_POST, handleDeleteProfile);
  server.on("/pair", HTTP_POST, handlePair);
  server.on("/resetStats", HTTP_POST, handleResetStats);
  server.on("/wifiPassword", HTTP_POST, handleWifiPassword);
  server.begin();
}

void handleWebUI() {
  server.handleClient();

  if (wifiRestartPending && millis() - wifiRestartRequestedMs >= 1000) {
    wifiRestartPending = false;
    WiFi.softAPdisconnect(false); // Also disconnects devices that used the old password
    startAccessPoint();
    Serial.println("[WebUI] Access point restarted");
  }
}
