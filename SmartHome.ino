// ESP32 Smart Home Relay Controller
// Two relay channels controlled from a web page served by the ESP32.
//   Relay 1 - manual on/off
//   Relay 2 - manual on/off, or automatic on/off by a daily schedule
//
// The ESP32 runs as its own Wi-Fi access point, so no router is needed.
// Connect a phone or laptop to the network below and open the IP address
// printed on the Serial Monitor (normally http://192.168.4.1).
//
// The relay module is active-LOW: writing LOW to the pin turns the relay ON.

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// Access point settings - change the password before using this anywhere real
const char* ssid     = "ESP32_SmartHome";
const char* password = "smarthome2024";

// GPIO pins
#define RELAY1_PIN 26
#define RELAY2_PIN 27
#define LED_PIN    2   // on-board LED, mirrors Relay 1

// Relay state (HIGH = off, LOW = on, because the module is active-LOW)
bool relay1State  = HIGH;
bool relay2State  = HIGH;
bool relay2Manual = false;   // true = manual override, false = follow schedule

// Default schedule for Relay 2: on at 18:00, off at 22:00
int scheduleOnHour    = 18;
int scheduleOnMinute  = 0;
int scheduleOffHour   = 22;
int scheduleOffMinute = 0;

// Software clock. In access point mode there is no internet, so NTP is not
// available. The time is set from the web page and then counted with millis().
int manualHour   = 12;
int manualMinute = 0;
unsigned long lastMinuteTick = 0;

// Activity log: the last 10 events, stored as a ring buffer
String eventLog[10];
int logIndex = 0;

WebServer server(80);
Preferences preferences;

// Forward declarations
void setupRoutes();
void updateManualTime();
void checkSchedule();
void addLog(const String& message);
void setRelay1(bool state);
void setRelay2(bool state);
void handleRoot();
void handleStatus();
void handleLogs();
void handleTimeSet();
void handleScheduleSet();

// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("================================");
  Serial.println("ESP32 Smart Home Control System");
  Serial.println("================================");

  // Load saved schedule and mode from flash
  preferences.begin("smarthome", false);
  scheduleOnHour    = preferences.getInt("onH", 18);
  scheduleOnMinute  = preferences.getInt("onM", 0);
  scheduleOffHour   = preferences.getInt("offH", 22);
  scheduleOffMinute = preferences.getInt("offM", 0);
  relay2Manual      = preferences.getBool("manual", false);
  Serial.println("Settings loaded from memory");

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH);
  digitalWrite(RELAY2_PIN, HIGH);
  digitalWrite(LED_PIN, LOW);

  WiFi.softAP(ssid, password);
  IPAddress ip = WiFi.softAPIP();
  Serial.println("Access point started");
  Serial.print("Connect to: ");
  Serial.println(ssid);
  Serial.print("Open browser: http://");
  Serial.println(ip);

  lastMinuteTick = millis();
  setupRoutes();
  server.begin();
  addLog("System started");
  Serial.println("System ready");
}

void loop() {
  server.handleClient();
  updateManualTime();
  if (!relay2Manual) {
    checkSchedule();
  }
  delay(50);
}

// ---------------------------------------------------------------------------
// Relay helpers

void setRelay1(bool state) {
  relay1State = state;
  digitalWrite(RELAY1_PIN, relay1State);
  digitalWrite(LED_PIN, relay1State == LOW ? HIGH : LOW);
}

void setRelay2(bool state) {
  relay2State = state;
  digitalWrite(RELAY2_PIN, relay2State);
}

// ---------------------------------------------------------------------------
// Web routes

void setupRoutes() {
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/logs", handleLogs);
  server.on("/time/set", handleTimeSet);
  server.on("/schedule/set", handleScheduleSet);

  // Relay 1
  server.on("/relay1/on", []() {
    setRelay1(LOW);
    addLog("Relay 1 turned ON");
    server.send(200, "text/plain", "OK");
  });
  server.on("/relay1/off", []() {
    setRelay1(HIGH);
    addLog("Relay 1 turned OFF");
    server.send(200, "text/plain", "OK");
  });
  server.on("/relay1/toggle", []() {
    setRelay1(!relay1State);
    addLog("Relay 1 toggled - " + String(relay1State == LOW ? "ON" : "OFF"));
    server.send(200, "text/plain", "OK");
  });

  // Relay 2 - any manual command switches it to manual mode
  server.on("/relay2/on", []() {
    relay2Manual = true;
    preferences.putBool("manual", true);
    setRelay2(LOW);
    addLog("Relay 2 turned ON (manual)");
    server.send(200, "text/plain", "OK");
  });
  server.on("/relay2/off", []() {
    relay2Manual = true;
    preferences.putBool("manual", true);
    setRelay2(HIGH);
    addLog("Relay 2 turned OFF (manual)");
    server.send(200, "text/plain", "OK");
  });
  server.on("/relay2/toggle", []() {
    relay2Manual = true;
    preferences.putBool("manual", true);
    setRelay2(!relay2State);
    addLog("Relay 2 toggled - " + String(relay2State == LOW ? "ON" : "OFF"));
    server.send(200, "text/plain", "OK");
  });
  server.on("/relay2/schedule", []() {
    relay2Manual = false;
    preferences.putBool("manual", false);
    addLog("Relay 2 switched to SCHEDULED mode");
    server.send(200, "text/plain", "OK");
  });
}

// ---------------------------------------------------------------------------
// Clock and schedule

void updateManualTime() {
  // Advance the software clock by one minute every 60 seconds
  if (millis() - lastMinuteTick >= 60000UL) {
    lastMinuteTick += 60000UL;
    manualMinute++;
    if (manualMinute >= 60) {
      manualMinute = 0;
      manualHour++;
      if (manualHour >= 24) {
        manualHour = 0;
      }
    }
  }
}

void checkSchedule() {
  // Only act once per minute, at the exact ON or OFF time
  static int lastMinute = -1;
  if (manualMinute == lastMinute) return;
  lastMinute = manualMinute;

  if (manualHour == scheduleOnHour && manualMinute == scheduleOnMinute &&
      relay2State == HIGH) {
    setRelay2(LOW);
    addLog("SCHEDULE: Relay 2 turned ON");
  }
  if (manualHour == scheduleOffHour && manualMinute == scheduleOffMinute &&
      relay2State == LOW) {
    setRelay2(HIGH);
    addLog("SCHEDULE: Relay 2 turned OFF");
  }
}

void addLog(const String& message) {
  char timeStr[10];
  snprintf(timeStr, sizeof(timeStr), "[%02d:%02d] ", manualHour, manualMinute);
  eventLog[logIndex] = String(timeStr) + message;
  logIndex = (logIndex + 1) % 10;
  Serial.println(String(timeStr) + message);
}

// ---------------------------------------------------------------------------
// Page and API handlers

void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<title>ESP32 Smart Home</title>";

  html += "<style>";
  html += "body{font-family:Arial;margin:0;padding:20px;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);}";
  html += ".container{max-width:700px;margin:0 auto;background:white;padding:30px;border-radius:15px;box-shadow:0 10px 40px rgba(0,0,0,0.2);}";
  html += "h1{color:#333;text-align:center;margin-bottom:10px;}";
  html += ".time-display{text-align:center;font-size:32px;font-weight:bold;color:#2196F3;margin:20px 0;padding:15px;background:#e3f2fd;border-radius:10px;}";
  html += ".relay-section{background:#f8f9fa;padding:20px;border-radius:10px;margin:20px 0;}";
  html += ".status{text-align:center;font-size:24px;font-weight:bold;padding:15px;border-radius:8px;margin:15px 0;}";
  html += ".status.on{background:#4CAF50;color:white;}";
  html += ".status.off{background:#f44336;color:white;}";
  html += "button{width:100%;padding:15px;margin:8px 0;font-size:18px;font-weight:bold;cursor:pointer;border:none;border-radius:8px;transition:all 0.3s;}";
  html += ".btn-toggle{background:#2196F3;color:white;}.btn-toggle:hover{background:#0b7dda;}";
  html += ".btn-schedule{background:#FF9800;color:white;}.btn-schedule:hover{background:#e68900;}";
  html += "input{padding:12px;margin:5px;font-size:16px;border:2px solid #ddd;border-radius:5px;width:70px;text-align:center;}";
  html += ".schedule-form{background:#fff3cd;padding:15px;border-radius:8px;margin-top:15px;}";
  html += ".log-section{background:#f1f8e9;padding:15px;border-radius:8px;margin:20px 0;max-height:200px;overflow-y:auto;}";
  html += ".log-entry{padding:5px;margin:3px 0;background:white;border-left:3px solid #8BC34A;font-size:14px;}";
  html += ".time-set{background:#e8eaf6;padding:15px;border-radius:8px;margin:20px 0;}";
  html += "</style>";

  html += "<script>";
  html += "function sendCommand(url){fetch(url).then(r=>r.text()).then(()=>updateStatus());}";
  html += "function updateStatus(){fetch('/status').then(r=>r.json()).then(d=>{";
  html += "document.getElementById('currentTime').innerText=d.time;";
  html += "document.getElementById('r1s').className='status '+(d.r1?'on':'off');";
  html += "document.getElementById('r1s').innerText=d.r1?'ON':'OFF';";
  html += "document.getElementById('r2s').className='status '+(d.r2?'on':'off');";
  html += "document.getElementById('r2s').innerText=d.r2?'ON':'OFF';";
  html += "document.getElementById('mode').innerText=d.mode;";
  html += "document.getElementById('schedDisplay').innerHTML='ON at '+d.onH+':'+d.onM+' | OFF at '+d.offH+':'+d.offM;";
  html += "updateLogs();});}";
  html += "function updateLogs(){fetch('/logs').then(r=>r.json()).then(d=>{";
  html += "let h='';d.logs.forEach(log=>{if(log)h+='<div class=\"log-entry\">'+log+'</div>';});";
  html += "document.getElementById('logContainer').innerHTML=h;});}";
  html += "function updateSchedule(){";
  html += "let onH=document.getElementById('onH').value;";
  html += "let onM=document.getElementById('onM').value;";
  html += "let offH=document.getElementById('offH').value;";
  html += "let offM=document.getElementById('offM').value;";
  html += "fetch('/schedule/set?onH='+onH+'&onM='+onM+'&offH='+offH+'&offM='+offM)";
  html += ".then(r=>r.text()).then(()=>{updateStatus();alert('Schedule updated');});";
  html += "return false;}";
  html += "function setTime(){";
  html += "let h=document.getElementById('setH').value;";
  html += "let m=document.getElementById('setM').value;";
  html += "fetch('/time/set?h='+h+'&m='+m).then(r=>r.text()).then(()=>{updateStatus();alert('Time set');});";
  html += "return false;}";
  html += "setInterval(updateStatus,5000);";
  html += "</script>";
  html += "</head><body><div class='container'>";
  html += "<h1>ESP32 Smart Home</h1>";

  char timeStr[10];
  snprintf(timeStr, sizeof(timeStr), "%02d:%02d", manualHour, manualMinute);
  html += "<div class='time-display' id='currentTime'>" + String(timeStr) + "</div>";

  // Set clock
  html += "<div class='time-set'><h3>Set Current Time</h3>";
  html += "<form onsubmit='return setTime();'>";
  html += "Hour: <input type='number' id='setH' min='0' max='23' value='" + String(manualHour) + "'> ";
  html += "Minute: <input type='number' id='setM' min='0' max='59' value='" + String(manualMinute) + "'> ";
  html += "<button type='submit' class='btn-toggle' style='width:auto;padding:10px 20px;'>Set Time</button>";
  html += "</form></div>";

  // Relay 1
  html += "<div class='relay-section'><h2>Relay 1 - Light Switch</h2>";
  html += "<div id='r1s' class='status " + String(relay1State == LOW ? "on" : "off") + "'>";
  html += String(relay1State == LOW ? "ON" : "OFF");
  html += "</div>";
  html += "<button class='btn-toggle' onclick=\"sendCommand('/relay1/toggle')\">TOGGLE</button>";
  html += "</div>";

  // Relay 2
  html += "<div class='relay-section'><h2>Relay 2 - Scheduled Control</h2>";
  html += "<p><strong>Mode:</strong> <span id='mode'>" + String(relay2Manual ? "MANUAL" : "SCHEDULED") + "</span></p>";
  html += "<div id='r2s' class='status " + String(relay2State == LOW ? "on" : "off") + "'>";
  html += String(relay2State == LOW ? "ON" : "OFF");
  html += "</div>";
  html += "<button class='btn-toggle' onclick=\"sendCommand('/relay2/toggle')\">TOGGLE</button>";
  html += "<button class='btn-schedule' onclick=\"sendCommand('/relay2/schedule')\">Enable Auto Schedule</button>";

  // Schedule form
  char schedStr[50];
  snprintf(schedStr, sizeof(schedStr), "ON at %02d:%02d | OFF at %02d:%02d",
           scheduleOnHour, scheduleOnMinute, scheduleOffHour, scheduleOffMinute);
  html += "<div class='schedule-form'><h3>Schedule Settings</h3>";
  html += "<div id='schedDisplay'>" + String(schedStr) + "</div>";
  html += "<form onsubmit='return updateSchedule();'>";
  html += "ON: <input type='number' id='onH' min='0' max='23' value='" + String(scheduleOnHour) + "'>";
  html += " : <input type='number' id='onM' min='0' max='59' value='" + String(scheduleOnMinute) + "'><br>";
  html += "OFF: <input type='number' id='offH' min='0' max='23' value='" + String(scheduleOffHour) + "'>";
  html += " : <input type='number' id='offM' min='0' max='59' value='" + String(scheduleOffMinute) + "'><br>";
  html += "<button type='submit' class='btn-schedule'>Save Schedule</button></form>";
  html += "</div></div>";

  // Activity log, oldest first
  html += "<div class='log-section'><h3>Activity Log</h3><div id='logContainer'>";
  for (int i = 0; i < 10; i++) {
    int idx = (logIndex + i) % 10;
    if (eventLog[idx].length() > 0) {
      html += "<div class='log-entry'>" + eventLog[idx] + "</div>";
    }
  }
  html += "</div></div>";

  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

void handleStatus() {
  char json[300];
  snprintf(json, sizeof(json),
           "{\"r1\":%s,\"r2\":%s,\"mode\":\"%s\",\"time\":\"%02d:%02d\","
           "\"onH\":\"%02d\",\"onM\":\"%02d\",\"offH\":\"%02d\",\"offM\":\"%02d\"}",
           relay1State == LOW ? "true" : "false",
           relay2State == LOW ? "true" : "false",
           relay2Manual ? "MANUAL" : "SCHEDULED",
           manualHour, manualMinute,
           scheduleOnHour, scheduleOnMinute, scheduleOffHour, scheduleOffMinute);
  server.send(200, "application/json", json);
}

void handleLogs() {
  String json = "{\"logs\":[";
  bool first = true;
  for (int i = 0; i < 10; i++) {
    int idx = (logIndex + i) % 10;
    if (eventLog[idx].length() > 0) {
      if (!first) json += ",";
      json += "\"" + eventLog[idx] + "\"";
      first = false;
    }
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleTimeSet() {
  if (server.hasArg("h") && server.hasArg("m")) {
    manualHour     = constrain(server.arg("h").toInt(), 0, 23);
    manualMinute   = constrain(server.arg("m").toInt(), 0, 59);
    lastMinuteTick = millis();
    addLog("Time set to " + String(manualHour) + ":" + String(manualMinute));
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Missing parameters");
  }
}

void handleScheduleSet() {
  if (server.hasArg("onH") && server.hasArg("onM") &&
      server.hasArg("offH") && server.hasArg("offM")) {
    scheduleOnHour    = constrain(server.arg("onH").toInt(), 0, 23);
    scheduleOnMinute  = constrain(server.arg("onM").toInt(), 0, 59);
    scheduleOffHour   = constrain(server.arg("offH").toInt(), 0, 23);
    scheduleOffMinute = constrain(server.arg("offM").toInt(), 0, 59);
    preferences.putInt("onH", scheduleOnHour);
    preferences.putInt("onM", scheduleOnMinute);
    preferences.putInt("offH", scheduleOffHour);
    preferences.putInt("offM", scheduleOffMinute);
    addLog("Schedule updated");
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Missing parameters");
  }
}
