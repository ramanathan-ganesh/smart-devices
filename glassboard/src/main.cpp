#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Adafruit_SHT4x.h>
#include <Adafruit_SCD30.h>
#include <Adafruit_STHS34PF80.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Wire.h>

// --- Configuration ---
const char* ssid = "JANGIRI";
const char* password = "desigowlan";
#define MOTION_ONLY_LCD true // Set to true for motion-activated display

Adafruit_ST7789 display = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 canvas(240, 135);
Adafruit_SHT4x sht4 = Adafruit_SHT4x();
Adafruit_SCD30 scd30 = Adafruit_SCD30();
Adafruit_STHS34PF80 sths = Adafruit_STHS34PF80();
WebServer server(80);

struct SensorData {
  float temperature, humidity, co2;
  float objectTemp;
  float compObjectTemp;
  float tempShock;
  int16_t presence, motion;
} data;

void updateDisplay();

void setup() {
  Serial.begin(115200);
  Serial.println("Setup start");
  Wire.setClock(400000);
  delay(100);
  
  // Power up the display and I2C sensors
  pinMode(TFT_I2C_POWER, OUTPUT);
  pinMode(TFT_BACKLITE, OUTPUT);
  digitalWrite(TFT_I2C_POWER, HIGH);
  digitalWrite(TFT_BACKLITE, HIGH);
  delay(10);
  display.init(135, 240);           // Init ST7789 240x135
  display.setRotation(3);
  canvas.setFont(&FreeSans12pt7b);
  canvas.setTextColor(ST77XX_WHITE); 
  //Update display
  canvas.fillScreen(ST77XX_BLACK);
  canvas.setCursor(0, 25);
  canvas.setTextColor(ST77XX_YELLOW);
  canvas.println("Look Chonga!");
  canvas.setTextColor(ST77XX_BLUE);
  canvas.println("It is all in");
  canvas.setTextColor(ST77XX_GREEN); 
  canvas.print("Co");
  canvas.setTextColor(ST77XX_RED);
  canvas.print("lo");
  canvas.setTextColor(ST77XX_BLUE);
  canvas.print("ur");
  canvas.setTextColor(ST77XX_ORANGE);
  canvas.print("!!");
  display.drawRGBBitmap(0, 0, canvas.getBuffer(), 240, 135);
  delay(100);
  Serial.println("I2C power enabled");


  // Initialize Sensors
  if (!sht4.begin() || !scd30.begin() || !sths.begin()) {
    Serial.println("Sensor init failed!");
    while (1) delay(10);
  }

  // WiFi & Server
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print('.');
    delay(500);
  }
  Serial.println();
  Serial.println("WiFi connected");
  
  server.on("/data", HTTP_GET, []() {
    JsonDocument doc;
    doc["temperature"] = data.temperature;
    doc["humidity"] = data.humidity;
    doc["co2_ppm"] = data.co2;
    doc["presence"] = data.presence;
    doc["motion"] = data.motion;
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });
  server.begin();
}

void loop() {
  server.handleClient();

  // Read Sensors
  sensors_event_t humidity, temp;
  sht4.getEvent(&humidity, &temp);
  data.temperature = temp.temperature;
  data.humidity = humidity.relative_humidity;

  if (scd30.dataReady()) {
    scd30.read();
    data.co2 = scd30.CO2;
  }

  if (sths.isDataReady()) {
    data.presence = sths.isMotion()? sths.readPresence() : 0;
    data.motion = sths.isPresence()? sths.readMotion() : 0;
    data.compObjectTemp = sths.isTempShock()? sths.readCompensatedObjectTemperature() : 0;
    data.objectTemp = sths.isPresence() || sths.isMotion()? sths.readObjectTemperature() : 0;
    data.tempShock = sths.isTempShock()? sths.readTempShock() : 0;
  }

  // LCD Logic
  if (MOTION_ONLY_LCD) {
    digitalWrite(TFT_BACKLITE, data.motion ? HIGH : LOW);
  }

  updateDisplay();
  Serial.println("Sensor data updated and display refreshed");
  Serial.println("Temp: " + String(data.temperature) + " C, Humidity: " + String(data.humidity) + " %, CO2: " + String(data.co2) + " ppm, Presence: " + (data.presence ) + ", Motion: " + (data.motion ) + ", Object Temp: " + String(data.objectTemp) + " C, Comp Object Temp: " + String(data.compObjectTemp) + " C, Temp Shock: " + String(data.tempShock) + " C, Ambient:" + String(sths.readAmbientTemperature()) + " C");
  delay(1000);
}

void updateDisplay() {
    canvas.fillScreen(ST77XX_BLACK);
    canvas.setCursor(0, 25);
    canvas.setTextColor(ST77XX_YELLOW);
    canvas.print("Temp:");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.print(data.temperature, 1);
    canvas.print("°C ");
    canvas.setTextColor(ST77XX_CYAN);
    canvas.print("M:");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.println(data.motion, 0);
    canvas.setTextColor(ST77XX_BLUE);
    canvas.print("Humidity:");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.print(data.humidity, 1);
    canvas.println("%");
    canvas.setTextColor(ST77XX_GREEN); 
    canvas.print("CO2: ");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.print(data.co2, 1);
    canvas.setTextColor(ST77XX_RED);
    canvas.print(" Prs:");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.println(data.presence, 0);
    canvas.setTextColor(ST77XX_RED);
    canvas.print(" N:");
    canvas.setTextColor(ST77XX_WHITE);
    canvas.println(WiFi.localIP());
    display.drawRGBBitmap(0, 0, canvas.getBuffer(), 240, 135);
}
