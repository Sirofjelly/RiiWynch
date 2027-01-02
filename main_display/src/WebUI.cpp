#include <atomic>
#include <WiFi.h>
#include <WebServer.h>
#include <lwip/sockets.h>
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

// The web server runs in its own task on the other core, so that a slow or lost phone can never
// delay a stop. The task only talks to the phone. Everything that reads or changes data is a
// handler that loop() runs in between, while the task waits for the result.
using Handler = void (*)();
static std::atomic<Handler> pendingHandler{nullptr};
static bool pendingIsChange = false;
static SemaphoreHandle_t handlerDone = nullptr;
static int replyCode = 200;
static String replyBody;

// Set after a password change; the access point restarts once the reply has been sent
static String newWifiPassword;
static bool wifiRestartPending = false;

WebServer server(80);

extern LoRaManager& getGlobalLoRaManager();
extern ProfileManager& getGlobalProfileManager();

static const char* jsonBool(bool value) {
  return value ? "true" : "false";
}

static void reply(int code, const String& json) {
  replyCode = code;
  replyBody = json;
}

// error must not contain characters that need escaping in JSON
static void sendResult(const char* error, int errorCode = 400) {
  if (error == nullptr) {
    reply(200, "{\"success\":true}");
  } else {
    reply(errorCode, String("{\"success\":false,\"error\":\"") + error + "\"}");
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
  reply(200, json);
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
  reply(200, json);
}

static void handleStats() {
  String json = "{\"starts\":" + String(totalStarts) + ",\"runtime\":" + String(totalRuntimeSeconds) + ",\"rides\":[";
  for (int i = 0; i < RIDE_LOG_SIZE; ++i) {
    const RideRecord* ride = getRide(i);
    if (ride == nullptr) {
      break;
    }
    const RideEnd end = static_cast<RideEnd>(ride->end);
    const bool active = isRideActive(*ride);
    json += String(i ? "," : "") + "{\"number\":" + String(ride->number) + ",\"mode\":\"" + ride->mode + "\"";
    // The length is unknown during the ride and if the Main Unit restarted
    json += ",\"seconds\":" + (end == RideEnd::MAIN_RESTARTED ? String("null") : String(ride->durationSeconds));
    json += ",\"remote\":" + String(jsonBool(ride->remote)) + ",\"end\":\"" + (active ? "Riding now" : getRideEndText(*ride)) + "\"";
    json += ",\"normal\":" + String(jsonBool(active || end == RideEnd::RELEASED || end == RideEnd::STOP_BUTTON));
    json += ",\"rssi\":" + String(ride->weakestRssi) + ",\"batteryMv\":" + String(ride->remoteBatteryMv) + "}";
  }
  json += "]}";
  reply(200, json);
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
  newWifiPassword = newPassword;
  wifiRestartPending = true;
}

// ─────────────────────────────────────────
//                  SERVER
// ─────────────────────────────────────────
// Phones look for the internet right after connecting. Every name leads to the Main Unit and every
// other address is redirected to the page, so that the phone offers it like a Wi-Fi sign-in page.
static bool redirectToPage() {
  const String address = WiFi.softAPIP().toString();
  if (server.hostHeader() == address) {
    return false;
  }
  server.sendHeader("Location", "http://" + address + "/");
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain", "");
  return true;
}

static void handleNotFound() {
  if (!redirectToPage()) {
    server.send(404, "text/plain", "Not found");
  }
}

static int dnsSocket = -1;

static void startDns() {
  dnsSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(53);
  local.sin_addr.s_addr = htonl(INADDR_ANY);
  if (dnsSocket < 0 || bind(dnsSocket, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0) {
    Serial.println("[WebUI] DNS not available, the page does not open by itself");
  }
}

// Not the DNSServer library, because it does not check the lengths inside a request
static void answerDns() {
  static constexpr int MAX_REQUEST = 512, HEADER = 12, ANSWER = 16;
  static uint8_t packet[MAX_REQUEST + ANSWER];
  sockaddr_in client{};
  socklen_t clientSize = sizeof(client);
  const int length = recvfrom(dnsSocket, packet, MAX_REQUEST, MSG_DONTWAIT,
                              reinterpret_cast<sockaddr*>(&client), &clientSize);
  // Only plain questions, one at a time
  if (length < HEADER || (packet[2] & 0xF8) != 0 || packet[4] != 0 || packet[5] != 1) {
    return;
  }
  int end = HEADER; // The name is a list of parts, each with its length in front, and ends with 0
  while (end < length && packet[end] != 0) {
    if (packet[end] > 63) {
      return;
    }
    end += packet[end] + 1;
  }
  end += 5; // 0, type, class
  if (end > length) {
    return;
  }
  const bool isIpv4 = packet[end - 4] == 0 && packet[end - 3] == 1;
  packet[2] |= 0x84; // Reply, authoritative
  packet[3] = 0;
  memset(packet + 6, 0, 6);
  if (isIpv4) { // Other types get an empty answer
    packet[7] = 1;
    const IPAddress ip = WiFi.softAPIP();
    // Name from the question, IPv4, valid for 0 s so that the phone forgets it on other networks
    const uint8_t answer[ANSWER] = {0xC0, HEADER, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4, ip[0], ip[1], ip[2], ip[3]};
    memcpy(packet + end, answer, ANSWER);
    end += ANSWER;
  }
  sendto(dnsSocket, packet, end, 0, reinterpret_cast<sockaddr*>(&client), clientSize);
}

static void handlePage() {
  if (redirectToPage()) {
    return;
  }
  server.send_P(200, "text/html", WEB_PAGE);
}

static void startAccessPoint(const String& password) {
  if (!WiFi.softAP(ssid, password.c_str())) {
    Serial.println("[WebUI] Failed to start the Wi-Fi access point");
  }
}

// Called in the web task: lets loop() run the handler and sends its reply
static void runInLoop(Handler handler, bool isChange) {
  pendingIsChange = isChange;
  pendingHandler = handler;
  xSemaphoreTake(handlerDone, portMAX_DELAY);
  server.send(replyCode, "application/json", replyBody);
}

template <Handler handler>
static void onRead() {
  runInLoop(handler, false);
}

template <Handler handler>
static void onChange() {
  runInLoop(handler, true);
}

static void webTask(void*) {
  for (;;) {
    answerDns();
    server.handleClient();

    if (wifiRestartPending) {
      wifiRestartPending = false;
      delay(1000); // Time for the reply to arrive
      WiFi.softAPdisconnect(false); // Also disconnects devices that used the old password
      startAccessPoint(newWifiPassword);
      Serial.println("[WebUI] Access point restarted");
    }
    delay(2);
  }
}

void setupWebUI() {
  startAccessPoint(loadWifiPassword());
  server.on("/", HTTP_GET, handlePage);
  server.on("/lora", HTTP_GET, handlePage);  // Old addresses, in case they are bookmarked
  server.on("/stats", HTTP_GET, handlePage);
  server.on("/api/live", HTTP_GET, onRead<handleLive>);
  server.on("/api/settings", HTTP_GET, onRead<sendSettings>);
  server.on("/api/stats", HTTP_GET, onRead<handleStats>);
  server.on("/api/save", HTTP_POST, onChange<handleSave>);
  server.on("/profile/select", HTTP_POST, onChange<handleSelectProfile>);
  server.on("/profile/add", HTTP_POST, onChange<handleAddProfile>);
  server.on("/profile/delete", HTTP_POST, onChange<handleDeleteProfile>);
  server.on("/pair", HTTP_POST, onChange<handlePair>);
  server.on("/resetStats", HTTP_POST, onChange<handleResetStats>);
  server.on("/wifiPassword", HTTP_POST, onChange<handleWifiPassword>);
  server.onNotFound(handleNotFound);
  server.begin();
  startDns();

  // Core 0, because loop() runs on core 1. Lowest priority, because the web server waits for a
  // stalled phone without a pause: with a higher one the watchdog would restart the Main Unit.
  handlerDone = xSemaphoreCreateBinary();
  if (handlerDone == nullptr ||
      xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, tskIDLE_PRIORITY, nullptr, 0) != pdPASS) {
    Serial.println("[WebUI] Failed to start the web task");
  }
}

void handleWebUI(bool engineRunning) {
  const Handler handler = pendingHandler;
  if (handler == nullptr) {
    return;
  }
  // Changes would write to flash, which takes too long during a ride
  if (pendingIsChange && engineRunning) {
    sendResult("Not possible while the engine is running", 409);
  } else {
    handler();
  }
  pendingHandler = nullptr;
  xSemaphoreGive(handlerDone);
}
