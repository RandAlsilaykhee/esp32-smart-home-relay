# ESP32 Smart Home Relay Controller - MicroPython version
# Same behavior as firmware/SmartHome/SmartHome.ino:
#   Relay 1 - manual on/off
#   Relay 2 - manual on/off, or automatic on/off by a daily schedule
#
# The ESP32 runs as its own Wi-Fi access point. Connect to it and open
# http://192.168.4.1 in a browser.
#
# The relay module is active-LOW: pin value 0 turns the relay ON.

import json
import socket
import time

import network
from machine import Pin

# Access point settings - change the password before using this anywhere real
SSID = "ESP32_SmartHome"
PASSWORD = "smarthome2024"

SETTINGS_FILE = "settings.json"

relay1 = Pin(26, Pin.OUT, value=1)
relay2 = Pin(27, Pin.OUT, value=1)
led = Pin(2, Pin.OUT, value=0)   # on-board LED, mirrors Relay 1

state = {
    "relay1_on": False,
    "relay2_on": False,
    "relay2_manual": False,
    "on_h": 18, "on_m": 0,
    "off_h": 22, "off_m": 0,
}

# Software clock: set from the web page, then counted with ticks_ms()
clock = {"hour": 12, "minute": 0, "last_tick": time.ticks_ms()}
last_checked_minute = -1

event_log = []   # last 10 events


# ---------------------------------------------------------------------------
# Settings saved to flash

def load_settings():
    try:
        with open(SETTINGS_FILE) as f:
            saved = json.load(f)
        for key in ("on_h", "on_m", "off_h", "off_m", "relay2_manual"):
            if key in saved:
                state[key] = saved[key]
        print("Settings loaded from memory")
    except (OSError, ValueError):
        print("No saved settings, using defaults")


def save_settings():
    keys = ("on_h", "on_m", "off_h", "off_m", "relay2_manual")
    with open(SETTINGS_FILE, "w") as f:
        json.dump({k: state[k] for k in keys}, f)


# ---------------------------------------------------------------------------
# Relays, clock, schedule

def set_relay1(on):
    state["relay1_on"] = on
    relay1.value(0 if on else 1)
    led.value(1 if on else 0)


def set_relay2(on):
    state["relay2_on"] = on
    relay2.value(0 if on else 1)


def add_log(message):
    entry = "[{:02d}:{:02d}] {}".format(clock["hour"], clock["minute"], message)
    event_log.append(entry)
    if len(event_log) > 10:
        event_log.pop(0)
    print(entry)


def update_clock():
    now = time.ticks_ms()
    if time.ticks_diff(now, clock["last_tick"]) >= 60000:
        clock["last_tick"] = time.ticks_add(clock["last_tick"], 60000)
        clock["minute"] += 1
        if clock["minute"] >= 60:
            clock["minute"] = 0
            clock["hour"] = (clock["hour"] + 1) % 24


def check_schedule():
    # Only act once per minute, at the exact ON or OFF time
    global last_checked_minute
    if clock["minute"] == last_checked_minute:
        return
    last_checked_minute = clock["minute"]

    h, m = clock["hour"], clock["minute"]
    if h == state["on_h"] and m == state["on_m"] and not state["relay2_on"]:
        set_relay2(True)
        add_log("SCHEDULE: Relay 2 turned ON")
    if h == state["off_h"] and m == state["off_m"] and state["relay2_on"]:
        set_relay2(False)
        add_log("SCHEDULE: Relay 2 turned OFF")


def clamp(value, low, high):
    return max(low, min(high, value))


# ---------------------------------------------------------------------------
# Web page

PAGE = """<!DOCTYPE html><html><head>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>ESP32 Smart Home</title>
<style>
body{font-family:Arial;margin:0;padding:20px;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);}
.container{max-width:700px;margin:0 auto;background:white;padding:30px;border-radius:15px;box-shadow:0 10px 40px rgba(0,0,0,0.2);}
h1{color:#333;text-align:center;margin-bottom:10px;}
.time-display{text-align:center;font-size:32px;font-weight:bold;color:#2196F3;margin:20px 0;padding:15px;background:#e3f2fd;border-radius:10px;}
.relay-section{background:#f8f9fa;padding:20px;border-radius:10px;margin:20px 0;}
.status{text-align:center;font-size:24px;font-weight:bold;padding:15px;border-radius:8px;margin:15px 0;}
.status.on{background:#4CAF50;color:white;}
.status.off{background:#f44336;color:white;}
button{width:100%;padding:15px;margin:8px 0;font-size:18px;font-weight:bold;cursor:pointer;border:none;border-radius:8px;}
.btn-toggle{background:#2196F3;color:white;}
.btn-schedule{background:#FF9800;color:white;}
input{padding:12px;margin:5px;font-size:16px;border:2px solid #ddd;border-radius:5px;width:70px;text-align:center;}
.schedule-form{background:#fff3cd;padding:15px;border-radius:8px;margin-top:15px;}
.log-section{background:#f1f8e9;padding:15px;border-radius:8px;margin:20px 0;max-height:200px;overflow-y:auto;}
.log-entry{padding:5px;margin:3px 0;background:white;border-left:3px solid #8BC34A;font-size:14px;}
.time-set{background:#e8eaf6;padding:15px;border-radius:8px;margin:20px 0;}
</style>
<script>
function sendCommand(url){fetch(url).then(r=>r.text()).then(()=>updateStatus());}
function updateStatus(){fetch('/status').then(r=>r.json()).then(d=>{
 document.getElementById('currentTime').innerText=d.time;
 document.getElementById('r1s').className='status '+(d.r1?'on':'off');
 document.getElementById('r1s').innerText=d.r1?'ON':'OFF';
 document.getElementById('r2s').className='status '+(d.r2?'on':'off');
 document.getElementById('r2s').innerText=d.r2?'ON':'OFF';
 document.getElementById('mode').innerText=d.mode;
 document.getElementById('schedDisplay').innerText='ON at '+d.onH+':'+d.onM+' | OFF at '+d.offH+':'+d.offM;
 updateLogs();});}
function updateLogs(){fetch('/logs').then(r=>r.json()).then(d=>{
 let h='';d.logs.forEach(log=>{h+='<div class="log-entry">'+log+'</div>';});
 document.getElementById('logContainer').innerHTML=h;});}
function updateSchedule(){
 let q=['onH','onM','offH','offM'].map(id=>id+'='+document.getElementById(id).value).join('&');
 fetch('/schedule/set?'+q).then(r=>r.text()).then(()=>{updateStatus();alert('Schedule updated');});
 return false;}
function setTime(){
 let h=document.getElementById('setH').value, m=document.getElementById('setM').value;
 fetch('/time/set?h='+h+'&m='+m).then(r=>r.text()).then(()=>{updateStatus();alert('Time set');});
 return false;}
setInterval(updateStatus,5000);
window.onload=updateStatus;
</script></head><body><div class='container'>
<h1>ESP32 Smart Home</h1>
<div class='time-display' id='currentTime'>--:--</div>
<div class='time-set'><h3>Set Current Time</h3>
<form onsubmit='return setTime();'>
Hour: <input type='number' id='setH' min='0' max='23' value='12'>
Minute: <input type='number' id='setM' min='0' max='59' value='0'>
<button type='submit' class='btn-toggle' style='width:auto;padding:10px 20px;'>Set Time</button>
</form></div>
<div class='relay-section'><h2>Relay 1 - Light Switch</h2>
<div id='r1s' class='status off'>OFF</div>
<button class='btn-toggle' onclick="sendCommand('/relay1/toggle')">TOGGLE</button></div>
<div class='relay-section'><h2>Relay 2 - Scheduled Control</h2>
<p><strong>Mode:</strong> <span id='mode'></span></p>
<div id='r2s' class='status off'>OFF</div>
<button class='btn-toggle' onclick="sendCommand('/relay2/toggle')">TOGGLE</button>
<button class='btn-schedule' onclick="sendCommand('/relay2/schedule')">Enable Auto Schedule</button>
<div class='schedule-form'><h3>Schedule Settings</h3>
<div id='schedDisplay'></div>
<form onsubmit='return updateSchedule();'>
ON: <input type='number' id='onH' min='0' max='23' value='18'> : <input type='number' id='onM' min='0' max='59' value='0'><br>
OFF: <input type='number' id='offH' min='0' max='23' value='22'> : <input type='number' id='offM' min='0' max='59' value='0'><br>
<button type='submit' class='btn-schedule'>Save Schedule</button></form>
</div></div>
<div class='log-section'><h3>Activity Log</h3><div id='logContainer'></div></div>
</div></body></html>"""


def status_json():
    return json.dumps({
        "r1": state["relay1_on"],
        "r2": state["relay2_on"],
        "mode": "MANUAL" if state["relay2_manual"] else "SCHEDULED",
        "time": "{:02d}:{:02d}".format(clock["hour"], clock["minute"]),
        "onH": "{:02d}".format(state["on_h"]),
        "onM": "{:02d}".format(state["on_m"]),
        "offH": "{:02d}".format(state["off_h"]),
        "offM": "{:02d}".format(state["off_m"]),
    })


# ---------------------------------------------------------------------------
# Request handling

def parse_request(raw):
    # Returns (path, params) from the first line, e.g. "GET /time/set?h=7&m=30 HTTP/1.1"
    try:
        line = raw.split(b"\r\n", 1)[0].decode()
        target = line.split(" ")[1]
    except (IndexError, UnicodeError):
        return None, {}
    path, _, query = target.partition("?")
    params = {}
    for pair in query.split("&"):
        if "=" in pair:
            key, value = pair.split("=", 1)
            params[key] = value
    return path, params


def to_int(params, key, low, high):
    try:
        return clamp(int(params[key]), low, high)
    except (KeyError, ValueError):
        return None


def relay2_manual_mode():
    state["relay2_manual"] = True
    save_settings()


def handle(path, params):
    """Returns (status code, content type, body)."""
    text = "text/plain"

    if path == "/":
        return 200, "text/html", PAGE
    if path == "/status":
        return 200, "application/json", status_json()
    if path == "/logs":
        return 200, "application/json", json.dumps({"logs": event_log})

    if path == "/relay1/on":
        set_relay1(True)
        add_log("Relay 1 turned ON")
        return 200, text, "OK"
    if path == "/relay1/off":
        set_relay1(False)
        add_log("Relay 1 turned OFF")
        return 200, text, "OK"
    if path == "/relay1/toggle":
        set_relay1(not state["relay1_on"])
        add_log("Relay 1 toggled - " + ("ON" if state["relay1_on"] else "OFF"))
        return 200, text, "OK"

    if path == "/relay2/on":
        relay2_manual_mode()
        set_relay2(True)
        add_log("Relay 2 turned ON (manual)")
        return 200, text, "OK"
    if path == "/relay2/off":
        relay2_manual_mode()
        set_relay2(False)
        add_log("Relay 2 turned OFF (manual)")
        return 200, text, "OK"
    if path == "/relay2/toggle":
        relay2_manual_mode()
        set_relay2(not state["relay2_on"])
        add_log("Relay 2 toggled - " + ("ON" if state["relay2_on"] else "OFF"))
        return 200, text, "OK"
    if path == "/relay2/schedule":
        state["relay2_manual"] = False
        save_settings()
        add_log("Relay 2 switched to SCHEDULED mode")
        return 200, text, "OK"

    if path == "/time/set":
        h = to_int(params, "h", 0, 23)
        m = to_int(params, "m", 0, 59)
        if h is None or m is None:
            return 400, text, "Missing parameters"
        clock["hour"], clock["minute"] = h, m
        clock["last_tick"] = time.ticks_ms()
        add_log("Time set to {}:{:02d}".format(h, m))
        return 200, text, "OK"

    if path == "/schedule/set":
        values = [to_int(params, "onH", 0, 23), to_int(params, "onM", 0, 59),
                  to_int(params, "offH", 0, 23), to_int(params, "offM", 0, 59)]
        if None in values:
            return 400, text, "Missing parameters"
        state["on_h"], state["on_m"], state["off_h"], state["off_m"] = values
        save_settings()
        add_log("Schedule updated")
        return 200, text, "OK"

    return 404, text, "Not found"


def send_response(conn, code, content_type, body):
    reason = {200: "OK", 400: "Bad Request", 404: "Not Found"}.get(code, "OK")
    data = body.encode()
    header = ("HTTP/1.1 {} {}\r\nContent-Type: {}\r\nContent-Length: {}\r\n"
              "Connection: close\r\n\r\n").format(code, reason, content_type, len(data))
    conn.send(header.encode())
    # Send the page in chunks; large single sends can fail on the ESP32
    for i in range(0, len(data), 1024):
        conn.send(data[i:i + 1024])


# ---------------------------------------------------------------------------
# Main

def start_access_point():
    ap = network.WLAN(network.AP_IF)
    ap.active(True)
    ap.config(essid=SSID, password=PASSWORD, authmode=network.AUTH_WPA2_PSK)
    while not ap.active():
        time.sleep_ms(100)
    ip = ap.ifconfig()[0]
    print("Access point started")
    print("Connect to:", SSID)
    print("Open browser: http://" + ip)


def main():
    print("ESP32 Smart Home Control System")
    load_settings()
    start_access_point()

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("0.0.0.0", 80))
    server.listen(2)
    server.settimeout(0.05)   # short timeout so the clock and schedule keep running

    add_log("System started")
    print("System ready")

    while True:
        try:
            conn, _ = server.accept()
        except OSError:
            conn = None

        if conn:
            try:
                conn.settimeout(2)
                raw = conn.recv(1024)
                path, params = parse_request(raw)
                if path:
                    send_response(conn, *handle(path, params))
            except OSError:
                pass
            finally:
                conn.close()

        update_clock()
        if not state["relay2_manual"]:
            check_schedule()


main()
