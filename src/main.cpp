#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ArduinoJson.h>

// ================= OLED =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3D

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ================= WiFi =================
const char* ssid = "ESP32_Draw";
const char* password = "12345678";

// ================= Server =================
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// ================= HTML PAGE =================
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 Draw</title>
<style>
  body { text-align: center; background: #111; color: #fff; }
  canvas { border: 1px solid #fff; touch-action: none; }
</style>
</head>
<body>
<h2>ESP32 Draw Pad</h2>
<canvas id="pad" width="320" height="240"></canvas>
<br>
<button onclick="clearPad()">Clear</button>

<script>
const canvas = document.getElementById("pad");
const ctx = canvas.getContext("2d");
ctx.fillStyle = "white";

const ws = new WebSocket("ws://" + location.host + "/ws");
let drawing = false;

canvas.addEventListener("pointerdown", e => drawing = true);
canvas.addEventListener("pointerup", e => drawing = false);
canvas.addEventListener("pointerleave", e => drawing = false);

canvas.addEventListener("pointermove", e => {
  if (!drawing) return;

  const r = canvas.getBoundingClientRect();
  const x = Math.floor(e.clientX - r.left);
  const y = Math.floor(e.clientY - r.top);

  ctx.fillRect(x, y, 2, 2);

  ws.send(JSON.stringify({x:x, y:y}));
});

function clearPad() {
  ctx.clearRect(0,0,canvas.width,canvas.height);
  ws.send("clear");
}
</script>
</body>
</html>
)rawliteral";

// ================= WebSocket =================
unsigned long lastDisplayUpdate = 0;

void onWsEvent(AsyncWebSocket *server,
               AsyncWebSocketClient *client,
               AwsEventType type,
               void *arg,
               uint8_t *data,
               size_t len) {

  if (type != WS_EVT_DATA) return;

  String msg;
  for (size_t i = 0; i < len; i++) {
    msg += (char)data[i];
  }

  if (msg == "clear") {
    display.clearDisplay();
    display.display();
    return;
  }

  StaticJsonDocument<64> doc;
  DeserializationError err = deserializeJson(doc, msg);
  if (err) return;

  int x = doc["x"];
  int y = doc["y"];

  // Scale browser (320x240) → OLED (128x64)
  int ox = map(x, 0, 319, 0, 127);
  int oy = map(y, 0, 239, 0, 63);

  display.drawPixel(ox, oy, SSD1306_WHITE);

  // Throttle OLED refresh (IMPORTANT)
  if (millis() - lastDisplayUpdate > 30) {
    display.display();
    lastDisplayUpdate = millis();
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  // OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED failed");
    while (true);
  }
  display.clearDisplay();
  display.display();

  // WiFi AP
  WiFi.softAP(ssid, password);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  // WebSocket
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  // Web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });

  server.begin();
}

// ================= LOOP =================
void loop() {
  ws.cleanupClients();
}
