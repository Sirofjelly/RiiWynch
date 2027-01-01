#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include "Settings.h"
#include "StateManager.h"
#include "DisplayManager.h"
#include "StartupManager.h"
#include "LoRaManager.h"
#include "LoRaTransceiver.h"
#include "ProfileManager.h"

const char* ssid = "RiiWynch";

// Set after a password change; the access point restarts once the reply has been sent
static bool wifiRestartPending = false;
static unsigned long wifiRestartRequestedMs = 0;

WebServer server(80);

// External variables
extern unsigned long starterRelayTime;
extern int stage1SpeedPercentage;
extern unsigned long stage1Duration;
extern int stage2SpeedPercentage;
extern unsigned long stage2Duration;
extern unsigned long stage3Duration;
extern int gasIdleAngle;
extern int gasMaxAngle;
extern int chokeAngle;
extern int brakeAngle;
extern unsigned long stopCooldownDuration;
extern bool manualMode;
extern StateManager state;

extern DisplayManager display;

extern unsigned long totalStarts;
extern unsigned long totalRuntimeSeconds;

// Forward declarations
extern StateManager& getGlobalStateManager();
extern class LoRaManager& getGlobalLoRaManager();
extern class ProfileManager& getGlobalProfileManager();

void handleLoraStatus() {
  LoRaManager& lora = getGlobalLoRaManager();
  float rssi = lora.getCurrentRSSI();
  unsigned long ageMs = lora.getLastRxAgeMs();
  String json = "{";
  json += "\"connected\":" + String(lora.isRemoteConnected() ? "true" : "false") + ",";
  json += "\"rssi\":" + String(rssi <= -900.0f ? "null" : String(rssi, 1)) + ",";
  json += "\"lastRxAgeMs\":" + String(ageMs == UINT32_MAX ? -1L : static_cast<long>(ageMs)) + ",";
  json += "\"controlSource\":\"" + String(lora.getControlSourceName()) + "\",";
  json += "\"paired\":" + String(lora.isPaired() ? "true" : "false") + ",";
  json += "\"pairingOpen\":" + String(lora.isPairingOpen() ? "true" : "false") + ",";
  json += "\"activeRideId\":" + String(lora.getActiveRideId()) + ",";
  json += "\"txCount\":" + String(lora.getTxCount()) + ",";
  json += "\"rxCount\":" + String(lora.getRxCount()) + ",";
  json += "\"txFailures\":" + String(lora.getTxFailureCount()) + ",";
  json += "\"rxErrors\":" + String(lora.getRxErrorCount());
  json += "}";
  server.send(200, "application/json", json);
}

void handleLoraPage() {
  using namespace RiiWynch::Protocol;

  String html_content = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <title>RiiWynch LoRa Link</title>
  <style>
    body { background-color: #111; color: #00ffff; font-family: sans-serif; text-align: center; padding: 36px; margin-top: 100px; }
    .navbar { background-color: #222; overflow: hidden; position: fixed; top: 0; width: 100%; left: 0; z-index: 1000; }
    .navbar a { float: left; display: block; color: #00ffff; text-align: center; padding: 14px 16px; text-decoration: none; font-size: 1.8em; }
    .navbar a:hover { background-color: #ddd; color: black; }
    .navbar a.active { background-color: #ff00ff; color: white; }
    h3 { font-size: 2.5em; margin: 35px 0 20px 0; color: #ff00ff; border-bottom: 2px solid #ff00ff; padding-bottom: 10px; }
    .kv-row { display: flex; justify-content: space-between; margin: 14px auto; max-width: 720px; font-size: 1.8em; border-bottom: 1px solid #222; padding-bottom: 8px; }
    .kv-label { color: #aaa; }
    .kv-val { color: #00ffff; font-weight: bold; }
    .badge-ok { color: #00ff00; }
    .badge-err { color: #ff4444; }
    .button { font-size: 2em; padding: 11px 24px; border: 2.75px solid #ff00ff; color: #00ffff; background: transparent; font-family: sans-serif; border-radius: 13px; margin: 26px 0 10px 0; cursor: pointer; }
    .hint { font-size: 1.5em; color: #aaa; max-width: 720px; margin: 10px auto; }
    .footer { font-size: 1.2em; color: #888; text-align: center; margin-top: 50px; }
  </style>
</head>
<body>
  <div class="navbar">
    <a href="/">Settings</a>
    <a href="/lora" class="active">LoRa</a>
    <a href="/stats">Stats</a>
  </div>
  <h3>Live Link Diagnostics</h3>
  <div class="kv-row"><span class="kv-label">Remote Link</span><span class="kv-val" id="linkState">--</span></div>
  <div class="kv-row"><span class="kv-label">RSSI</span><span class="kv-val" id="rssi">--</span></div>
  <div class="kv-row"><span class="kv-label">Last Packet Age</span><span class="kv-val" id="lastRxAge">--</span></div>
  <div class="kv-row"><span class="kv-label">Control Source</span><span class="kv-val" id="ctrlSrc">--</span></div>
  <div class="kv-row"><span class="kv-label">Active Ride ID</span><span class="kv-val" id="rideId">--</span></div>
  <div class="kv-row"><span class="kv-label">RX / TX Packets</span><span class="kv-val" id="pktCounts">--</span></div>
  <div class="kv-row"><span class="kv-label">RX Errors / TX Fails</span><span class="kv-val" id="errCounts">--</span></div>

  <h3>Remote Pairing</h3>
  <div class="kv-row"><span class="kv-label">Pairing</span><span class="kv-val" id="pairState">--</span></div>
  <button type="button" class="button" onclick="startPairing()">Pair New Remote</button>
  <div class="hint">Then switch the remote on while holding both of its buttons. You have 60 seconds. The old remote stops working as soon as the new one is paired.</div>

  <h3>Fixed Fast LoRa Profile</h3>
)rawliteral";

  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Protocol</span><span class=\"kv-val\">Poll-Response v" + String(PROTOCOL_VERSION) + "</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Frequency</span><span class=\"kv-val\">" + String(RadioConfig::FREQUENCY_MHZ, 3) + " MHz</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Spreading Factor</span><span class=\"kv-val\">SF" + String(RadioConfig::SPREADING_FACTOR) + "</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Bandwidth</span><span class=\"kv-val\">" + String(RadioConfig::BANDWIDTH_KHZ, 1) + " kHz</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Coding Rate</span><span class=\"kv-val\">4/" + String(RadioConfig::CODING_RATE) + "</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">TX Power</span><span class=\"kv-val\">" + String(RadioConfig::TX_POWER_DBM) + " dBm</span></div>";
  html_content += "<div class=\"kv-row\"><span class=\"kv-label\">Run Fail-Safe Timeout</span><span class=\"kv-val\">" + String(TimingConfig::REMOTE_RUN_FAILSAFE_MS) + " ms</span></div>";

  html_content += R"rawliteral(
  <div class="footer">Mit ❤ vom Silvan</div>
  <script>
    function startPairing() {
      fetch('/pair', { method: 'POST' }).then(refreshStatus).catch(() => {});
    }
    function refreshStatus() {
      fetch('/loraStatus')
        .then(r => r.json())
        .then(d => {
          const link = document.getElementById('linkState');
          link.textContent = d.connected ? 'CONNECTED' : 'DISCONNECTED';
          link.className = 'kv-val ' + (d.connected ? 'badge-ok' : 'badge-err');
          const pair = document.getElementById('pairState');
          pair.textContent = d.pairingOpen ? 'WAITING FOR REMOTE' : (d.paired ? 'PAIRED' : 'NOT PAIRED');
          pair.className = 'kv-val ' + (d.paired && !d.pairingOpen ? 'badge-ok' : 'badge-err');
          document.getElementById('rssi').textContent = d.rssi === null ? 'NO RSSI' : (d.rssi.toFixed(0) + ' dBm');
          document.getElementById('lastRxAge').textContent = d.lastRxAgeMs < 0 ? 'Never' : (d.lastRxAgeMs + ' ms');
          document.getElementById('ctrlSrc').textContent = d.controlSource;
          document.getElementById('rideId').textContent = d.activeRideId;
          document.getElementById('pktCounts').textContent = d.rxCount + ' / ' + d.txCount;
          document.getElementById('errCounts').textContent = d.rxErrors + ' / ' + d.txFailures;
        })
        .catch(() => {});
    }
    refreshStatus();
    setInterval(refreshStatus, 1000);
  </script>
</body>
</html>)rawliteral";

  server.send(200, "text/html", html_content);
}

void handlePair() {
  getGlobalLoRaManager().startPairing();
  server.send(200, "application/json", "{\"success\":true}");
}

// The password is never logged or sent back to the browser
void handleWifiPassword() {
  const String newPassword = server.arg("password");
  if (!isValidWifiPassword(newPassword)) {
    server.send(400, "application/json", "{\"success\":false}");
    return;
  }
  if (!saveWifiPassword(newPassword)) {
    server.send(500, "application/json", "{\"success\":false}");
    return;
  }
  Serial.println("[WebUI] Wi-Fi password changed");
  server.send(200, "application/json", "{\"success\":true}");
  wifiRestartPending = true;
  wifiRestartRequestedMs = millis();
}

void handleRoot() {
  // Get current state from ProfileManager instead of globals
  ProfileManager& profileMgr = getGlobalProfileManager();
  loadSettingsForProfile(profileMgr.getCurrentProfile()); // Load current profile's values
  loadGlobalSettings(); // Load global LoRa settings

  String html_content = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <title>RiiWynch Settings</title>
  <style>
    body { background-color: #111; color: #00ffff; font-family: sans-serif; text-align: center; padding: 36px; margin-top: 100px; }
    .navbar { background-color: #222; overflow: hidden; position: fixed; top: 0; width: 100%; left: 0; z-index: 1000; }
    .navbar a { float: left; display: block; color: #00ffff; text-align: center; padding: 14px 16px; text-decoration: none; font-size: 1.8em; }
    .navbar a:hover { background-color: #ddd; color: black; }
    .navbar a.active { background-color: #ff00ff; color: white; }
    h2 { font-size: 3.3em; margin-bottom: 35px; }
    h3 { font-size: 2.5em; margin: 35px 0 20px 0; color: #ff00ff; border-bottom: 2px solid #ff00ff; padding-bottom: 10px; }
    .status-message { background-color: rgba(0, 255, 0, 0.2); color: #00ff00; padding: 18px; margin: 24px auto; border-radius: 13px; border: 2.75px solid #00ff00; max-width: 90%; font-size: 2em; display: none; }
    .form-row { display: flex; align-items: center; justify-content: flex-start; margin: 18px auto; max-width: 900px; }
    label { display: inline-block; width: 500px; text-align: right; margin-right: 40px; font-size: 2em; vertical-align: middle; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
    input[type="text"] { width: 5ch; min-width: 5ch; max-width: 5ch; padding: 11px; background: transparent; border: 2.75px solid #ff00ff; color: #00ffff; font-family: sans-serif; font-size: 2em; border-radius: 13px; text-align: center; margin-left: 0; }
    input.wifi { width: 16ch; padding: 11px; background: transparent; border: 2.75px solid #ff00ff; color: #00ffff; font-family: sans-serif; font-size: 2em; border-radius: 13px; }
    .hint { font-size: 1.5em; color: #aaa; max-width: 900px; margin: 10px auto 20px auto; }
    .warn { color: #ff4444; }
    .button { font-size: 2em; width: 260px; min-width: 10ch; max-width: 20ch; padding: 11px; border: 2.75px solid #ff00ff; color: #00ffff; background: transparent; font-family: sans-serif; border-radius: 13px; margin: 10px 0 26px 0; cursor: pointer; display: inline-block; white-space: nowrap; }
    .mode-row { font-size: 2em; margin: 26px auto 0 auto; display: flex; justify-content: center; align-items: center; gap: 16px; }
    .mode-btn-row { display: flex; justify-content: center; margin: 10px auto 26px auto; }
    #profileInput { width: 260px; min-width: 10ch; max-width: 20ch; font-size: 2em; }
    .section-separator { margin: 40px 0; }
    .footer { font-size: 1.2em; color: #888; text-align: center; margin-top: 50px; }
  </style>
</head>
<body>
  <div class="navbar">
    <a href="/" class="active">Settings</a>
    <a href="/lora">LoRa</a>
    <a href="/stats">Stats</a>
  </div>
  <h2>RiiWynch Engine Settings</h2>
  <div id="statusMessage" class="status-message"></div>
  <div class="mode-row"><input type="text" id="profileInput" value=")rawliteral";
  
  // Use ProfileManager to get current mode name
  html_content += profileMgr.getCurrentModeName();
  
  html_content += R"rawliteral(" readonly></div>
  <div class="mode-btn-row"><button type="button" class="button" onclick="switchProfile()">Change Mode</button></div>
  <form id="settingsForm" onsubmit="return false;">
)rawliteral";

  html_content += "<div class=\"form-row\"><label>Starter Relay Time (ms):</label><input name=\"starterRelayTime\" type=\"text\" value=\"" + String(starterRelayTime) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Stage 1 Speed (%) :</label><input name=\"stage1Speed\" type=\"text\" value=\"" + String(stage1SpeedPercentage) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Stage 1 Time (ms):</label><input name=\"stage1Duration\" type=\"text\" value=\"" + String(stage1Duration) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Stage 2 Speed (%) :</label><input name=\"stage2Speed\" type=\"text\" value=\"" + String(stage2SpeedPercentage) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Stage 2 Time (ms):</label><input name=\"stage2Duration\" type=\"text\" value=\"" + String(stage2Duration) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Ramp-down Time (ms):</label><input name=\"stage3Duration\" type=\"text\" value=\"" + String(stage3Duration) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Gas Idle Angle (°):</label><input name=\"gasIdleAngle\" type=\"text\" value=\"" + String(gasIdleAngle) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Gas Max Angle (°):</label><input name=\"gasMaxAngle\" type=\"text\" value=\"" + String(gasMaxAngle) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Choke Angle (°):</label><input name=\"chokeAngle\" type=\"text\" value=\"" + String(chokeAngle) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Brake Angle (°):</label><input name=\"brakeAngle\" type=\"text\" value=\"" + String(brakeAngle) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Stop Cooldown (ms):</label><input name=\"stopCooldownDuration\" type=\"text\" value=\"" + String(stopCooldownDuration) + "\"></div>";
  html_content += "<div class=\"form-row\"><label>Remote Stop Delay (ms):</label><input name=\"remoteStopDelayMs\" type=\"text\" value=\"" + String(remoteStopDelayMs) + "\"></div>";
  
  html_content += R"rawliteral(
    <button type="button" class="button" onclick="saveSettings()">Save</button>
  </form>

  <h3>Wi-Fi Password</h3>
)rawliteral";

  if (loadWifiPassword() == DEFAULT_WIFI_PASSWORD) {
    html_content += "<div class=\"hint warn\">The default password is still in use. Anyone nearby can change your settings.</div>";
  }

  html_content += R"rawliteral(
  <form id="wifiForm" onsubmit="return false;">
    <div class="form-row"><label>New Password:</label><input class="wifi" id="wifiPass1" type="password" maxlength="63" autocomplete="new-password"></div>
    <div class="form-row"><label>Repeat Password:</label><input class="wifi" id="wifiPass2" type="password" maxlength="63" autocomplete="new-password"></div>
    <div class="hint">8 to 63 characters, no umlauts. You then have to reconnect to the Wi-Fi.</div>
    <button type="button" class="button" onclick="saveWifiPassword()">Change</button>
  </form>

  <div class="footer">Mit ❤ vom Silvan</div>

  <script>
    const modeNames = ["SURF", "SKIM", "SMOOTH", "MANUAL"];
    function updateModeBox() {
      fetch('/getMode')
        .then(response => response.json())
        .then(data => {
          document.getElementById('profileInput').value = modeNames[data.manualMode ? 3 : data.profile];
        });
    }
    function showStatusMessage(message, isSuccess = true) {
      const statusElem = document.getElementById('statusMessage');
      statusElem.style.display = 'block';
      statusElem.style.backgroundColor = isSuccess ? 'rgba(0, 255, 0, 0.2)' : 'rgba(255, 0, 0, 0.2)';
      statusElem.style.borderColor = isSuccess ? '#00ff00' : '#ff0000';
      statusElem.style.color = isSuccess ? '#00ff00' : '#ff0000';
      statusElem.innerHTML = message;
      setTimeout(() => { statusElem.style.display = 'none'; }, 5000);
    }

    function saveSettings() {
      const form = document.getElementById('settingsForm');
      const formData = new FormData(form);
      fetch('/save', { method: 'POST', body: formData })
      .then(response => response.json())
      .then(data => { if(data.success) { showStatusMessage('Settings saved successfully'); } else { showStatusMessage('Error saving settings', false); } })
      .catch(error => { showStatusMessage('Error saving settings: ' + error, false); });
      updateModeBox();
      return false;
    }
    function saveWifiPassword() {
      const p1 = document.getElementById('wifiPass1').value;
      const p2 = document.getElementById('wifiPass2').value;
      window.scrollTo(0, 0);
      if (p1 !== p2) { showStatusMessage('The two passwords are different', false); return; }
      if (!/^[ -~]{8,63}$/.test(p1)) { showStatusMessage('Use 8 to 63 characters, no umlauts', false); return; }
      fetch('/wifiPassword', { method: 'POST', body: new URLSearchParams({ password: p1 }) })
        .then(response => response.json())
        .then(data => {
          if (data.success) { showStatusMessage('Password changed. Reconnect to the Wi-Fi with the new password.'); }
          else { showStatusMessage('Password was not changed', false); }
        })
        .catch(error => { showStatusMessage('Error changing password: ' + error, false); });
    }
    function switchProfile() {
      fetch('/switchProfile')
        .then(response => response.json())
        .then(data => {
          updateModeBox();
          document.querySelector('input[name="starterRelayTime"]').value = data.starterTime;
          document.querySelector('input[name="stage1Duration"]').value = data.stage1Duration;
          document.querySelector('input[name="stage1Speed"]').value = data.stage1Speed;
          document.querySelector('input[name="stage2Duration"]').value = data.stage2Duration;
          document.querySelector('input[name="stage2Speed"]').value = data.stage2Speed;
          document.querySelector('input[name="stage3Duration"]').value = data.stage3Duration;
          document.querySelector('input[name="gasIdleAngle"]').value = data.gasIdleAngle;
          document.querySelector('input[name="gasMaxAngle"]').value = data.gasMaxAngle;
          document.querySelector('input[name="chokeAngle"]').value = data.chokeAngle;
          document.querySelector('input[name="brakeAngle"]').value = data.brakeAngle;
          document.querySelector('input[name="stopCooldownDuration"]').value = data.stopCooldownDuration;
          document.querySelector('input[name="remoteStopDelayMs"]').value = data.remoteStopDelayMs;
          showStatusMessage('Switched to Mode ' + modeNames[data.manualMode ? 3 : data.profile]);
        })
        .catch(error => { showStatusMessage('Error switching mode: ' + error, false); });
    }
    // On page load, sync mode box
    window.onload = updateModeBox;
  </script>
</body>
</html>)rawliteral";

  server.send(200, "text/html", html_content);
}



void handleSetDefault() {
  Serial.println("🔄 Saving values to profile...");
  
  // Save old values for debugging
  unsigned long oldStarterTime = starterRelayTime;
  int oldGasIdle = gasIdleAngle;
  
  // Parse values with signed conversion and strict bounds clamping so negative or zero
  // inputs cannot wrap unsigned durations or cause division by zero in StartupManager.
  if (server.hasArg("starterRelayTime")) {
    long val = server.arg("starterRelayTime").toInt();
    starterRelayTime = static_cast<unsigned long>(constrain(val, 100L, 10000L));
    Serial.printf("  Starter Relay Time: %lu (was %lu)\n", starterRelayTime, oldStarterTime);
  }
  
  if (server.hasArg("stage1Duration")) {
    long val = server.arg("stage1Duration").toInt();
    stage1Duration = static_cast<unsigned long>(constrain(val, 100L, 30000L));
  }
  
  if (server.hasArg("stage1Speed")) {
    long val = server.arg("stage1Speed").toInt();
    stage1SpeedPercentage = static_cast<int>(constrain(val, 5L, 100L));
  }
  
  if (server.hasArg("stage2Speed")) {
    long val = server.arg("stage2Speed").toInt();
    stage2SpeedPercentage = static_cast<int>(constrain(val, 5L, 100L));
  }
  
  if (server.hasArg("stage2Duration")) {
    long val = server.arg("stage2Duration").toInt();
    stage2Duration = static_cast<unsigned long>(constrain(val, 100L, 30000L));
  }
  
  if (server.hasArg("stage3Duration")) {
    long val = server.arg("stage3Duration").toInt();
    stage3Duration = static_cast<unsigned long>(constrain(val, 100L, 30000L));
  }
  
  if (server.hasArg("gasIdleAngle")) {
    long val = server.arg("gasIdleAngle").toInt();
    gasIdleAngle = static_cast<int>(constrain(val, 0L, 180L));
    Serial.printf("  Gas Idle Angle: %d (was %d)\n", gasIdleAngle, oldGasIdle);
  }
  
  if (server.hasArg("gasMaxAngle")) {
    long val = server.arg("gasMaxAngle").toInt();
    gasMaxAngle = static_cast<int>(constrain(val, 0L, 180L));
  }

  // Ensure max angle is never below idle angle
  if (gasMaxAngle < gasIdleAngle) {
    gasMaxAngle = gasIdleAngle;
  }
  
  if (server.hasArg("chokeAngle")) {
    long val = server.arg("chokeAngle").toInt();
    chokeAngle = static_cast<int>(constrain(val, 0L, 180L));
  }
  
  if (server.hasArg("brakeAngle")) {
    long val = server.arg("brakeAngle").toInt();
    brakeAngle = static_cast<int>(constrain(val, 0L, 180L));
  }
  
  if (server.hasArg("stopCooldownDuration")) {
    long val = server.arg("stopCooldownDuration").toInt();
    stopCooldownDuration = static_cast<unsigned long>(constrain(val, 500L, 30000L));
  }
  
  if (server.hasArg("remoteStopDelayMs")) {
    long val = server.arg("remoteStopDelayMs").toInt();
    remoteStopDelayMs = static_cast<unsigned long>(constrain(val, 0L, 30000L));
    Serial.printf("  Remote Stop Delay: %lu ms (synced in next MainStatusPacket)\n", remoteStopDelayMs);
  }
  
  // Explicitly save to the current profile using ProfileManager
  ProfileManager& profileMgr = getGlobalProfileManager();
  int currentProfileIndex = profileMgr.getCurrentProfile();
  Serial.printf("🔵 Now saving to profile %d...\n", currentProfileIndex + 1);
  saveSettingsForProfile(currentProfileIndex);
  
  // Also save global settings (like remoteStopDelayMs)
  saveGlobalSettings();
  
  // Verify the values were actually saved by reading them back
  unsigned long tempStarterTime = starterRelayTime;
  int tempGasIdle = gasIdleAngle;
  
  loadSettingsForProfile(currentProfileIndex);
  
  Serial.printf("✅ Verification - Starter: %lu (expected %lu), Gas Idle: %d (expected %d)\n", 
                starterRelayTime, tempStarterTime, gasIdleAngle, tempGasIdle);
  
  // Return a JSON response with success status for proper client handling
  server.send(200, "application/json", "{\"success\":true}");
}

void handleToggleManual() {
  if (server.hasArg("state")) {
    bool newManualMode = server.arg("state") == "1";
    ProfileManager& profileMgr = getGlobalProfileManager();
    profileMgr.setManualMode(newManualMode);
    
    // Reset state machine to prevent ramping
    getGlobalStateManager().setTargetPercentage(newManualMode ? 5 : 0);
  }
  server.send(200, "text/plain", "OK");
}

// Ensure the Web UI correctly reflects the current profile
void handleSwitchProfile() {
    ProfileManager& profileMgr = getGlobalProfileManager();
    profileMgr.cycleProfile(); // Use ProfileManager to cycle profiles

    // Prepare JSON response with all loaded settings
    String jsonResponse = "{";
    jsonResponse += "\"profile\":" + String(profileMgr.getCurrentProfile()) + ",";
    jsonResponse += "\"starterTime\":" + String(starterRelayTime) + ",";
    jsonResponse += "\"stage1Duration\":" + String(stage1Duration) + ",";
    jsonResponse += "\"stage1Speed\":" + String(stage1SpeedPercentage) + ",";
    jsonResponse += "\"stage2Duration\":" + String(stage2Duration) + ",";
    jsonResponse += "\"stage2Speed\":" + String(stage2SpeedPercentage) + ",";
    jsonResponse += "\"stage3Duration\":" + String(stage3Duration) + ",";
    jsonResponse += "\"gasIdleAngle\":" + String(gasIdleAngle) + ",";
    jsonResponse += "\"gasMaxAngle\":" + String(gasMaxAngle) + ",";
    jsonResponse += "\"chokeAngle\":" + String(chokeAngle) + ",";
    jsonResponse += "\"brakeAngle\":" + String(brakeAngle) + ",";
    jsonResponse += "\"stopCooldownDuration\":" + String(stopCooldownDuration) + ",";
    jsonResponse += "\"remoteStopDelayMs\":" + String(remoteStopDelayMs) + ",";
    jsonResponse += "\"manualMode\":" + String(profileMgr.isManualMode() ? "true" : "false");
    jsonResponse += "}";

    server.send(200, "application/json", jsonResponse);
}

void handleGetMode() {
  ProfileManager& profileMgr = getGlobalProfileManager();
  String jsonResponse = "{";
  jsonResponse += "\"profile\":" + String(profileMgr.getCurrentProfile()) + ",";
  jsonResponse += "\"manualMode\":" + String(profileMgr.isManualMode() ? "true" : "false");
  jsonResponse += "}";
  server.send(200, "application/json", jsonResponse);
}



void handleResetStats() {
  resetStats();
  server.send(200, "text/plain", "OK");
}

void handleStats() {
  unsigned long hours = totalRuntimeSeconds / 3600;
  unsigned long minutes = (totalRuntimeSeconds % 3600) / 60;
  unsigned long seconds = totalRuntimeSeconds % 60;

  String html_content = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <title>RiiWynch Statistics</title>
  <style>
    body { background-color: #111; color: #00ffff; font-family: sans-serif; text-align: center; padding: 36px; margin-top: 100px; }
    .navbar { background-color: #222; overflow: hidden; position: fixed; top: 0; width: 100%; left: 0; z-index: 1000; }
    .navbar a { float: left; display: block; color: #00ffff; text-align: center; padding: 14px 16px; text-decoration: none; font-size: 1.8em; }
    .navbar a:hover { background-color: #ddd; color: black; }
    .navbar a.active { background-color: #ff00ff; color: white; }
    h2 { font-size: 3.3em; margin-bottom: 35px; }
    .stat-item { font-size: 2em; margin: 20px; }
    .button { font-size: 2em; width: 260px; padding: 11px; border: 2.75px solid #ff00ff; color: #00ffff; background: transparent; font-family: sans-serif; border-radius: 13px; margin-top: 40px; cursor: pointer; text-decoration: none; display: inline-block; }
    .footer { font-size: 1.5em; color: #888; text-align: center; margin-top: 50px; }
  </style>
</head>
<body>
  <div class="navbar">
    <a href="/">Settings</a>
    <a href="/lora">LoRa</a>
    <a href="/stats" class="active">Stats</a>
  </div>
  <h2>Engine Statistics</h2>
  <div class="stat-item">Total Starts: <span id="totalStarts">)rawliteral";
  html_content += String(totalStarts);
  html_content += R"rawliteral(</span></div>
  <div class="stat-item">Total Runtime: <span id="totalRuntime">)rawliteral";
  html_content += String(hours) + "h " + String(minutes) + "m " + String(seconds) + "s";
  html_content += R"rawliteral(</span></div>
  <button type="button" class="button" onclick="resetStats()">Reset Stats</button>
  <div class="footer">Mit ❤ vom Silvan</div>
  <script>
    function resetStats() {
      if (confirm('Are you sure you want to reset all statistics? This cannot be undone.')) {
        fetch('/resetStats', { method: 'POST' })
        .then(response => {
          if (response.ok) {
            // Reload the page to show the reset values
            location.reload();
          } else {
            alert('Error resetting statistics.');
          }
        });
      }
    }
  </script>
</body>
</html>)rawliteral";
  server.send(200, "text/html", html_content);
}

static void startAccessPoint() {
  if (!WiFi.softAP(ssid, loadWifiPassword().c_str())) {
    Serial.println("[WebUI] Failed to start the Wi-Fi access point");
  }
}

void setupWebUI() {
  startAccessPoint();
  server.on("/", handleRoot);
  server.on("/stats", handleStats);
  server.on("/resetStats", HTTP_POST, handleResetStats);
  server.on("/save", HTTP_POST, handleSetDefault); // Change from "/set-default" to "/save"
  server.on("/toggleManual", handleToggleManual);
  server.on("/switchProfile", handleSwitchProfile);
  server.on("/getMode", handleGetMode);
  server.on("/loraStatus", handleLoraStatus);
  server.on("/lora", handleLoraPage);
  server.on("/pair", HTTP_POST, handlePair);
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
