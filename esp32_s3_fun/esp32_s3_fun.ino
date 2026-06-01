#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

// Your board is ESP32-S3-N16R8 class:
// ESP32-S3, 16 MB flash, 8 MB PSRAM, USB-Serial/JTAG.
// The red LED in the photo is the power/status LED. The controllable RGB LED is
// the white square marked RGB. Different clone boards wire it to different GPIOs.
static constexpr uint8_t BOOT_BUTTON_PIN = 0;
static uint8_t activeRgbPin = 48;

static const char *AP_NAME = "ESP32-S3-FUN";
static const char *AP_PASS = "12345678";

WebServer server(80);

enum Mode {
  MODE_OFF,
  MODE_STATIC,
  MODE_RAINBOW,
  MODE_BREATHE,
  MODE_POLICE,
};

Mode mode = MODE_RAINBOW;
uint8_t redValue = 0;
uint8_t greenValue = 120;
uint8_t blueValue = 255;
uint8_t brightness = 140;
uint32_t lastFrameMs = 0;
uint32_t buttonChangedMs = 0;
uint32_t buttonPressedMs = 0;
uint16_t hue = 0;
bool lastButtonReading = HIGH;
bool buttonStableState = HIGH;

static uint8_t scale8(uint8_t value, uint8_t scale) {
  return (uint16_t)value * scale / 255;
}

static void rawLed(uint8_t pin, uint8_t r, uint8_t g, uint8_t b) {
  rgbLedWriteOrdered(pin, LED_COLOR_ORDER_GRB, r, g, b);
}

static void setLed(uint8_t r, uint8_t g, uint8_t b) {
  rawLed(activeRgbPin, scale8(r, brightness), scale8(g, brightness), scale8(b, brightness));
}

static void hsvToRgb(uint16_t h, uint8_t &r, uint8_t &g, uint8_t &b) {
  h %= 1536;
  uint8_t region = h / 256;
  uint8_t x = h % 256;

  switch (region) {
    case 0: r = 255; g = x; b = 0; break;
    case 1: r = 255 - x; g = 255; b = 0; break;
    case 2: r = 0; g = 255; b = x; break;
    case 3: r = 0; g = 255 - x; b = 255; break;
    case 4: r = x; g = 0; b = 255; break;
    default: r = 255; g = 0; b = 255 - x; break;
  }
}

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32-S3 FUN</title>
  <style>
    :root { color-scheme: dark; font-family: system-ui, -apple-system, Segoe UI, sans-serif; }
    body { margin: 0; background: #101418; color: #f5f7fa; }
    main { max-width: 760px; margin: 0 auto; padding: 24px 16px 42px; }
    h1 { font-size: 30px; margin: 0 0 8px; letter-spacing: 0; }
    .sub, .hint { color: #aab4bf; line-height: 1.45; }
    .panel { background: #171d23; border: 1px solid #2b343d; border-radius: 8px; padding: 16px; margin: 14px 0; }
    .row { display: grid; grid-template-columns: repeat(auto-fit, minmax(108px, 1fr)); gap: 10px; }
    button, input[type="color"] { width: 100%; min-height: 48px; border: 0; border-radius: 6px; font-size: 16px; font-weight: 650; }
    button { background: #26313b; color: #f5f7fa; cursor: pointer; }
    button:active { transform: translateY(1px); }
    .red { background: #c63a35; }
    .green { background: #238a5b; }
    .blue { background: #2768b6; }
    .white { background: #e9edf2; color: #101418; }
    .off { background: #30343a; }
    .rainbow { background: linear-gradient(90deg, #d93b3b, #d49a26, #2f9a59, #2d71c8, #7f4fc7); }
    input[type="range"] { width: 100%; }
    label { display: block; color: #c9d1d9; margin-bottom: 8px; }
    #status { color: #9fd2ff; font-weight: 650; }
  </style>
</head>
<body>
  <main>
    <h1>ESP32-S3 FUN</h1>
    <div class="sub">ESP32-S3-N16R8 / 16MB Flash / PSRAM / Wi-Fi AP</div>

    <section class="panel">
      <div class="hint">
        Red small LED = power/status, cannot show rainbow.<br>
        White square marked RGB = controllable WS2812 RGB LED.<br>
        Current RGB GPIO: <span id="pin">48</span>
      </div>
    </section>

    <section class="panel">
      <label>RGB GPIO test: press each one and watch the white square</label>
      <div class="row">
        <button onclick="pin(48)">GPIO48</button>
        <button onclick="pin(38)">GPIO38</button>
        <button onclick="pin(21)">GPIO21</button>
        <button onclick="pin(8)">GPIO8</button>
        <button onclick="pin(2)">GPIO2</button>
      </div>
      <p class="hint" id="status">If it lights, keep that GPIO and press Rainbow.</p>
    </section>

    <section class="panel">
      <div class="row">
        <button class="rainbow" onclick="mode('rainbow')">Rainbow</button>
        <button onclick="mode('breathe')">Breathe</button>
        <button onclick="mode('police')">Flash</button>
        <button class="off" onclick="mode('off')">Off</button>
      </div>
    </section>

    <section class="panel">
      <div class="row">
        <button class="red" onclick="rgb(255,0,0)">Red</button>
        <button class="green" onclick="rgb(0,255,0)">Green</button>
        <button class="blue" onclick="rgb(0,0,255)">Blue</button>
        <button class="white" onclick="rgb(255,255,255)">White</button>
      </div>
    </section>

    <section class="panel">
      <label for="color">Color picker</label>
      <input id="color" type="color" value="#0078ff" oninput="pick(this.value)">
    </section>

    <section class="panel">
      <label for="bright">Brightness</label>
      <input id="bright" type="range" min="5" max="255" value="140" oninput="bright(this.value)">
    </section>
  </main>

  <script>
    function setStatus(text) { document.getElementById('status').textContent = text; }
    async function get(path) {
      try {
        const r = await fetch(path);
        return await r.text();
      } catch (e) {
        setStatus('Request failed. Reconnect to ESP32-S3-FUN Wi-Fi.');
        return '';
      }
    }
    async function pin(gpio) {
      document.getElementById('pin').textContent = gpio;
      await get('/pin?p=' + gpio);
      setStatus('Testing GPIO' + gpio + ': white RGB square should light blue.');
    }
    function mode(name) { get('/mode?name=' + encodeURIComponent(name)); }
    function rgb(r,g,b) { get(`/rgb?r=${r}&g=${g}&b=${b}`); }
    function bright(v) { get('/bright?v=' + v); }
    function pick(hex) {
      const n = parseInt(hex.slice(1), 16);
      rgb((n >> 16) & 255, (n >> 8) & 255, n & 255);
    }
  </script>
</body>
</html>
)HTML";

static void sendOk() {
  server.send(200, "text/plain", "ok");
}

static void handleMode() {
  String name = server.arg("name");
  if (name == "off") {
    mode = MODE_OFF;
    setLed(0, 0, 0);
  } else if (name == "rainbow") {
    mode = MODE_RAINBOW;
  } else if (name == "breathe") {
    mode = MODE_BREATHE;
  } else if (name == "police") {
    mode = MODE_POLICE;
  }
  sendOk();
}

static void handlePin() {
  uint8_t pin = constrain(server.arg("p").toInt(), 0, 48);
  setLed(0, 0, 0);
  activeRgbPin = pin;
  mode = MODE_STATIC;
  redValue = 0;
  greenValue = 60;
  blueValue = 255;
  setLed(redValue, greenValue, blueValue);
  Serial.print("RGB GPIO set to ");
  Serial.println(activeRgbPin);
  sendOk();
}

static void handleRgb() {
  redValue = constrain(server.arg("r").toInt(), 0, 255);
  greenValue = constrain(server.arg("g").toInt(), 0, 255);
  blueValue = constrain(server.arg("b").toInt(), 0, 255);
  mode = MODE_STATIC;
  setLed(redValue, greenValue, blueValue);
  sendOk();
}

static void handleBright() {
  brightness = constrain(server.arg("v").toInt(), 5, 255);
  if (mode == MODE_STATIC) {
    setLed(redValue, greenValue, blueValue);
  }
  sendOk();
}

static void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

static void tickLed() {
  uint32_t now = millis();
  if (now - lastFrameMs < 25) {
    return;
  }
  lastFrameMs = now;

  if (mode == MODE_OFF) {
    return;
  }

  if (mode == MODE_RAINBOW) {
    uint8_t r, g, b;
    hsvToRgb(hue, r, g, b);
    setLed(r, g, b);
    hue = (hue + 8) % 1536;
    return;
  }

  if (mode == MODE_BREATHE) {
    uint8_t wave = (sin(now / 480.0f) + 1.0f) * 110 + 20;
    setLed(scale8(redValue, wave), scale8(greenValue, wave), scale8(blueValue, wave));
    return;
  }

  if (mode == MODE_POLICE) {
    if ((now / 180) % 2 == 0) {
      setLed(255, 0, 0);
    } else {
      setLed(0, 60, 255);
    }
  }
}

static void nextButtonMode() {
  switch (mode) {
    case MODE_RAINBOW:
      mode = MODE_BREATHE;
      redValue = 0; greenValue = 120; blueValue = 255;
      break;
    case MODE_BREATHE:
      mode = MODE_POLICE;
      break;
    case MODE_POLICE:
      redValue = 255; greenValue = 0; blueValue = 0;
      mode = MODE_STATIC;
      setLed(redValue, greenValue, blueValue);
      break;
    case MODE_STATIC:
      if (redValue == 255) {
        redValue = 0; greenValue = 255; blueValue = 0;
      } else if (greenValue == 255) {
        redValue = 0; greenValue = 0; blueValue = 255;
      } else {
        mode = MODE_OFF;
        setLed(0, 0, 0);
        return;
      }
      setLed(redValue, greenValue, blueValue);
      break;
    default:
      mode = MODE_RAINBOW;
      break;
  }
}

static void tickButton() {
  bool reading = digitalRead(BOOT_BUTTON_PIN);
  uint32_t now = millis();

  if (reading != lastButtonReading) {
    buttonChangedMs = now;
    lastButtonReading = reading;
  }

  if (now - buttonChangedMs < 35 || reading == buttonStableState) {
    return;
  }

  buttonStableState = reading;
  if (buttonStableState == LOW) {
    buttonPressedMs = now;
    return;
  }

  if (now - buttonPressedMs > 900) {
    mode = MODE_OFF;
    setLed(0, 0, 0);
  } else {
    nextButtonMode();
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("ESP32-S3 FUN starting...");
  Serial.println("Board: ESP32-S3-N16R8 style, 16MB flash, PSRAM, USB-Serial/JTAG");

  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  setLed(0, 0, 0);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_NAME, AP_PASS);

  server.on("/", handleRoot);
  server.on("/mode", handleMode);
  server.on("/pin", handlePin);
  server.on("/rgb", handleRgb);
  server.on("/bright", handleBright);
  server.begin();

  Serial.print("Wi-Fi: ");
  Serial.println(AP_NAME);
  Serial.print("Password: ");
  Serial.println(AP_PASS);
  Serial.print("Open: http://");
  Serial.println(WiFi.softAPIP());
  Serial.print("Default RGB GPIO: ");
  Serial.println(activeRgbPin);
}

void loop() {
  server.handleClient();
  tickButton();
  tickLed();
}
