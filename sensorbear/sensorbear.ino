#include <NTPClient.h>
#include <Wire.h>
#include "SparkFun_SCD30_Arduino_Library.h" 
#include <Adafruit_GFX.h>
#include <Adafruit_SH1106.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include "Thing.h"
#include "WebThingAdapter.h"
#include "Adafruit_SGP30.h"
#include "Adafruit_SHT31.h"
#include <Adafruit_BME280.h>
#include <Adafruit_TSL2561_U.h>
#include "time.h"
#include "secrets.h"
// Hardcode following wifi credentials in a separate file called arduino_secrets.h (and keep it private)
//const char *ssid = "...";
//const char *password = "...";

#define PIN_REDLED 27
#define PIN_YELLOWLED 26
#define PIN_GREENLED 25
#define PIN_BLUELED 33
#define PIN_SOUND 35
#define PIN_DUSTSENSOR 32
#define PIN_DISPLAYSWITCH 34
#define PIN_INTERNALLED 2
#define PIN_PIR 19

Adafruit_SH1106 display(21, 22);
Adafruit_SGP30 gasSensor;
SCD30 airSensor;
Adafruit_SHT31 trhSensor = Adafruit_SHT31();
Adafruit_BME280 pressureSensor;
Adafruit_TSL2561_Unified  lightSensor = Adafruit_TSL2561_Unified (TSL2561_ADDR_FLOAT, 12345);

unsigned long lastDustRead = 0;
unsigned long dustSensorSwitchedOnAt = 0;
bool dustSensorSwitchedOn = false;
unsigned long dustPeriod = 600000;
unsigned long lastCO2Read = 0;
unsigned long co2Period = 60000;
float lastCO2 = 0;
float lastTemperature = 0;
float lastHumidity = 0;
float lastPm25 = 0;
float lastPm10 = 0;
float lastPressure = 0;
float lastVoc = 0;
float lastH2 = 0;
float lastSound = 0;
float lastLightLevel = 0;
float pm25, pm10;
int counter = 0;
float soundTotal = 0;
float motionTotal = 0;
float lastMotion = 0;

char displayLine1[30];
char displayLine2[25];
char displayLine3[25];
char displayLine4[25];

WebThingAdapter *adapter;
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP);

const char *thingTypes[] = {"Sensor", nullptr};
ThingDevice sensorThing("sensor", "AirQuality", thingTypes);
ThingProperty co2Property("co2", "", NUMBER, "co2Property");
ThingProperty tempProperty("temperature", "", NUMBER, "tempProperty");
ThingProperty humProperty("humidity", "", NUMBER, "humProperty");
ThingProperty presProperty("pressure", "", NUMBER, "presProperty");
ThingProperty soundProperty("sound", "", NUMBER, "soundProperty");
ThingProperty motionProperty("motion", "", NUMBER, "motionProperty");
ThingProperty lightProperty("light", "", NUMBER, "lightProperty");
ThingProperty vocProperty("voc", "", NUMBER, "vocProperty");
ThingProperty h2Property("h2", "", NUMBER, "h2Property");
ThingProperty pm25Property("pm25", "", NUMBER, "pm25Property");
ThingProperty pm10Property("pm10", "", NUMBER, "pm10Property");
ThingProperty timeProperty("timestamp", "", NUMBER, "timeProperty");
ThingProperty timeoffsetProperty("timeoffset", "", NUMBER, "timeoffsetProperty");

void configureLightSensor(void)
{
  /* You can also manually set the gain or enable auto-gain support */
  // tsl.setGain(TSL2561_GAIN_1X);      /* No gain ... use in bright light to avoid sensor saturation */
  // tsl.setGain(TSL2561_GAIN_16X);     /* 16x gain ... use in low light to boost sensitivity */
  lightSensor.enableAutoRange(true);            /* Auto-gain ... switches automatically between 1x and 16x */
  /* Changing the integration time gives you better sensor resolution (402ms = 16-bit data) */
  lightSensor.setIntegrationTime(TSL2561_INTEGRATIONTIME_13MS);      /* fast but low resolution */
  // tsl.setIntegrationTime(TSL2561_INTEGRATIONTIME_101MS);  /* medium resolution and speed   */
  // tsl.setIntegrationTime(TSL2561_INTEGRATIONTIME_402MS);  /* 16-bit data but slowest conversions */
}

void setup() {
  pinMode(PIN_INTERNALLED, OUTPUT);
  pinMode(PIN_REDLED, OUTPUT);
  pinMode(PIN_YELLOWLED, OUTPUT);
  pinMode(PIN_GREENLED, OUTPUT);
  pinMode(PIN_BLUELED, OUTPUT);
  pinMode(PIN_SOUND, INPUT);
  pinMode(PIN_DUSTSENSOR, OUTPUT);
  pinMode(PIN_DISPLAYSWITCH, INPUT);
  pinMode(PIN_PIR, INPUT);
  
  digitalWrite(PIN_YELLOWLED, HIGH);
  digitalWrite(PIN_REDLED, HIGH);
  digitalWrite(PIN_GREENLED, HIGH);
  digitalWrite(PIN_BLUELED, HIGH);
  
  Serial.begin(115200);
  Serial2.begin(9600);
  
  display.begin(SH1106_SWITCHCAPVCC, 0x3C);  // initialize with the I2C addr 0x3D (for the 128x64)
  display.display();
  delay(2000);
  display.clearDisplay();
  //display.setFont(&FreeSans24pt7b);
  display.setTextColor(WHITE);
  display.setCursor(0,0);
  display.println("SensorBear");
  display.display();  

  delay(1000);
  bool bm = airSensor.begin();
  Serial.print("SCD30 begin state=");Serial.println(bm);

  bm = airSensor.beginMeasuring();
  Serial.print("SCD30 begin state=");Serial.println(bm);
  airSensor.setMeasurementInterval(2); //2 seconds between measurements
  airSensor.setAutoSelfCalibration(false);
  /*
  if(digitalRead(PIN_DISPLAYSWITCH)){
    Serial.println("Setting CO2 sensor to setAutoSelfCalibration");
    airSensor.setAutoSelfCalibration(true);
  }
  else{    
    airSensor.setAutoSelfCalibration(false);
  }
  */
  //airSensor.setMeasurementInterval(2); //Change number of seconds between measurements: 2 to 1800 (30 minutes)
  

  //airSensor.setAltitudeCompensation(768); //Set altitude of the sensor in m
  //airSensor.setAmbientPressure(944); //Current ambient pressure in mBar: 700 to 1200
  //airSensor.setTemperatureOffset(0);
  //delay(1000);
  

  //------------- gas sensor ----------------------
  if (!gasSensor.begin()){
    Serial.println("Sensor not found :(");
    while (1);
  }
  gasSensor.IAQinit();
  Serial.print("Found SGP30 serial #");
  Serial.print(gasSensor.serialnumber[0], HEX);
  Serial.print(gasSensor.serialnumber[1], HEX);
  Serial.println(gasSensor.serialnumber[2], HEX);  

  //------------ SHT31 sensor -------------------
  trhSensor.begin(0x44);

  //------------ BME280 sensor ------------------
  if (!pressureSensor.begin(0x76)) {
    Serial.println(F("Could not find a valid BMP280 sensor, check wiring!"));
    while (1);
  }

  /* Default settings from datasheet. */
  pressureSensor.setSampling(Adafruit_BME280::MODE_FORCED,
                    Adafruit_BME280::SAMPLING_X1, // temperature
                    Adafruit_BME280::SAMPLING_X1, // pressure
                    Adafruit_BME280::SAMPLING_X1, // humidity
                    Adafruit_BME280::FILTER_OFF   );

  //------------------------ Light Sensor ------------------
  if(lightSensor.begin()){
    configureLightSensor();
  }
  //------------------------ WiFi --------------------------
  Serial.println("");
  Serial.print("Connecting to \"");   
  Serial.print(ssid);
  Serial.println("\"");  
#if defined(ESP8266) || defined(ESP32)
  WiFi.mode(WIFI_STA);
#endif
  WiFi.disconnect(); // probalbly not needed
  WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE); // probalbly not needed
  WiFi.setHostname("SensorBear");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  delay(150);
  WiFi.setHostname("SensorBear");
  Serial.println("Connecting...");
  bool blink = true;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    digitalWrite(PIN_INTERNALLED, blink ? LOW : HIGH); // active low led
    blink = !blink;
  }
  digitalWrite(PIN_INTERNALLED, LOW);

  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  //-------------------- NTPClient -----------------------
  timeClient.begin();  
  timeClient.setTimeOffset(7200);
  timeClient.update();
  Serial.println(timeClient.getFormattedTime());
  //--------------------- WebThing -----------------------
  adapter = new WebThingAdapter("w25", WiFi.localIP());

  sensorThing.addProperty(&co2Property);
  sensorThing.addProperty(&tempProperty);
  sensorThing.addProperty(&humProperty);
  sensorThing.addProperty(&presProperty);
  sensorThing.addProperty(&soundProperty);
  sensorThing.addProperty(&motionProperty);
  sensorThing.addProperty(&lightProperty);
  sensorThing.addProperty(&vocProperty);
  sensorThing.addProperty(&h2Property);
  sensorThing.addProperty(&pm25Property);
  sensorThing.addProperty(&pm10Property);
  sensorThing.addProperty(&timeProperty);
  timeoffsetProperty.readOnly = false;
  timeoffsetProperty.minimum = 0;
  timeoffsetProperty.maximum = 7200;
  timeoffsetProperty.unit = "sec";
  timeoffsetProperty.title = "Time zone offset";
  sensorThing.addProperty(&timeoffsetProperty);
  adapter->addDevice(&sensorThing);
  adapter->begin();
  //--------- default property values --------------------
  ThingPropertyValue initialTimeOffset = {.number = 7200};
  timeoffsetProperty.setValue(initialTimeOffset);
  (void)timeoffsetProperty.changedValueOrNull(); 
  // ------------------ Done -----------------------------
  Serial.println("HTTP server started");
  Serial.print("http://");
  Serial.print(WiFi.localIP());
  Serial.print("/things/");
  Serial.println(sensorThing.id);
}

bool readLightSensor(){
  //Serial.println("------------- TSL2561 measurement -----------------");
  sensors_event_t event;
  lightSensor.getEvent(&event);
 
  if (event.light)
  {
      //Serial.print("Lux: "); Serial.println(event.light);
      lastLightLevel = event.light;
      return true;
  }
  else
  {
    Serial.println("Light Sensor overload");
    return false;
  } 
}

bool readDustSensor(){   
  if (Serial2.available() >= 10){
    //Serial.println("------------- PMNova measurement -----------------");
    byte b1 = Serial2.read();
    byte b2 = Serial2.read();
    if(b1 == 0xaa && b2 == 0xc0){
      byte b3 = Serial2.read();
      byte b4 = Serial2.read();
      byte b5 = Serial2.read();
      byte b6 = Serial2.read();  
      pm25 = (float)(b3 | (b4 << 8))/10.0;
      pm10 = (float)(b5 | (b6 << 8))/10.0;
      lastDustRead = millis() + 1; 
      //Serial.print("PM2.5=");Serial.print(pm25);
      //Serial.print(" PM10=");Serial.println(pm10);       
    }
    while(Serial2.available()){
      byte b = Serial2.read();
    }
    return true;
  }
  return false;
}

uint32_t getAbsoluteHumidity(float temperature, float humidity) {
    // approximation formula from Sensirion SGP30 Driver Integration chapter 3.15
    const float absoluteHumidity = 216.7f * ((humidity / 100.0f) * 6.112f * exp((17.62f * temperature) / (243.12f + temperature)) / (273.15f + temperature)); // [g/m^3]
    const uint32_t absoluteHumidityScaled = static_cast<uint32_t>(1000.0f * absoluteHumidity); // [mg/m^3]
    return absoluteHumidityScaled;
}

bool readTrhSensor(){
  float t = trhSensor.readTemperature();
  float h = trhSensor.readHumidity();

  //Serial.println("------------- SHT31 measurement -----------------");
  if (! isnan(t)) {  // check if 'is not a number'
    //Serial.print("Temp *C = "); Serial.println(t);
  } else { 
    Serial.println("Failed to read temperature");
    return false;
  }
  
  if (! isnan(h)) {  // check if 'is not a number'
    uint32_t absHum = getAbsoluteHumidity(lastTemperature, lastHumidity);
    //Serial.print("Hum. % = "); Serial.println(h);
    //Serial.print("Abs. Hum. gm/m3 = "); Serial.println(absHum);
    gasSensor.setHumidity(absHum);
  } else { 
    Serial.println("Failed to read humidity");
    return false;
  }
  //Serial.println(); 
  lastTemperature = t;
  lastHumidity = h;
  return true;
}

bool readPressureSensor(){

    //Serial.println("------------- BME280 measurement -----------------");
    //Serial.print(F("Temperature = "));
    //Serial.print(pressureSensor.readTemperature());
    //Serial.println(" *C");

    //Serial.print("Humidity = ");
    //Serial.print(pressureSensor.readHumidity());
    //Serial.println(" %");    
/*
    Serial.print(F("Pressure = "));
    Serial.print(pressureSensor.readPressure());
    Serial.println(" Pa");

    Serial.print(F("Approx altitude = "));
    Serial.print(pressureSensor.readAltitude(1013.25)); // Adjusted to local forecast!
    
    Serial.println(" m");

    Serial.println();
*/
    lastPressure = pressureSensor.readPressure();
    //lastTemperature = pressureSensor.readTemperature();
    //lastHumidity = pressureSensor.readHumidity();
    return true;  
}


bool readGasSensor(){
  //Serial.println("------------- SGP measurement -----------------");  
  if (! gasSensor.IAQmeasure()) {
    Serial.println("Measurement failed");
    return false;
  }
  //Serial.print("TVOC "); Serial.print(gasSensor.TVOC); Serial.print(" ppb\t");
  //Serial.print("eCO2 "); Serial.print(gasSensor.eCO2); Serial.println(" ppm");
  lastVoc =  gasSensor.TVOC;
  lastH2 = gasSensor.eCO2; 
  return true;
}

bool readCO2Sensor(){
  /*
  if(lastCO2Read != 0 && (millis() - lastCO2Read) < co2Period){
    return;
  }
*/
  //Serial.println("------------- SCD30 measurement -----------------");
  if (airSensor.dataAvailable())
  {
    /*
    Serial.print("co2(ppm):");
    Serial.print(airSensor.getCO2());
    Serial.print(" temp(C):");
    Serial.print(airSensor.getTemperature(), 1);
    Serial.print(" humidity(%):");
    Serial.print(airSensor.getHumidity(), 1);
    Serial.println();
    */
    lastCO2Read = millis() + 1;
    lastCO2 = airSensor.getCO2();
    return true;
  }
  else{
    //Serial.println("Waiting for measurement..");
    return false;
  }
}

void updateThingProperties(){
    ThingPropertyValue co2Value;
    co2Value.number = lastCO2;
    co2Property.setValue(co2Value);
    ThingPropertyValue tempValue;
    tempValue.number = lastTemperature;
    tempProperty.setValue(tempValue);
    ThingPropertyValue humValue;
    humValue.number = lastHumidity;
    humProperty.setValue(humValue);
    ThingPropertyValue presValue;
    presValue.number = lastPressure;
    presProperty.setValue(presValue);
    ThingPropertyValue soundValue;
    soundValue.number = lastSound;
    soundProperty.setValue(soundValue);
    ThingPropertyValue motionValue;
    motionValue.number = lastMotion;
    motionProperty.setValue(motionValue);    
    ThingPropertyValue lightValue;
    lightValue.number = lastLightLevel;
    lightProperty.setValue(lightValue);
    ThingPropertyValue pm25Value;
    pm25Value.number = lastPm25;
    pm25Property.setValue(pm25Value);
    ThingPropertyValue pm10Value;
    pm10Value.number = lastPm10;
    pm10Property.setValue(pm10Value);
    ThingPropertyValue vocValue;
    vocValue.number = lastVoc;
    vocProperty.setValue(vocValue); 
    ThingPropertyValue h2Value;
    h2Value.number = lastH2;
    h2Property.setValue(h2Value);
    ThingPropertyValue timeValue;
    timeClient.update();
    timeValue.number = timeClient.getEpochTime(); 
    timeProperty.setValue(timeValue);  
    adapter->update();
    int offset = timeoffsetProperty.getValue().number;
    timeClient.setTimeOffset(offset);
}

unsigned long displayStarted = millis();
bool displayOn = true;

void refreshDisplay(){
  
  if(digitalRead(PIN_PIR)){
    if(!displayOn){
      display.begin(SH1106_SWITCHCAPVCC, 0x3C);  // initialize with the I2C addr 0x3D (for the 128x64)
      display.sh1106_command(SH1106_DISPLAYON);
      display.display();
      delay(2000);
      display.clearDisplay();
      displayOn = true;
      //Serial.println("Display on");
    }
    displayStarted = millis();
  } else if(millis()-displayStarted > 60000){
    display.sh1106_command(SH1106_DISPLAYOFF);
    displayOn = false;
    //Serial.println("Display off");
    return;
  }
  if(false /*digitalRead(PIN_DISPLAYSWITCH)*/){
    display.clearDisplay();
    timeClient.update();
    display.setCursor(10,30);
    display.setFont(&FreeSans24pt7b);
    sprintf (displayLine1, "%02d:%02d", timeClient.getHours(), timeClient.getMinutes());
    display.println(displayLine1);
    display.display();
  }
  else{
    display.clearDisplay();
    display.setCursor(0,0);
    display.setTextSize(1);
    char str_co2[6];
    dtostrf(lastCO2, 4, 0, str_co2);
    char str_temp[6];
    dtostrf(lastTemperature, 2, 0, str_temp);
    char str_hum[6];
    dtostrf(lastHumidity, 3, 0, str_hum);   
    sprintf (displayLine1, "%sC %s%% %sppm", str_temp, str_hum, str_co2);    
    char str_voc[6];
    dtostrf(lastVoc, 4, 0, str_voc);    
    char str_lgt[4];
    dtostrf(lastLightLevel, 4, 0, str_lgt);    
    char str_prs[6];
    dtostrf(lastPressure, 6, 0, str_prs);
    sprintf (displayLine2, "%sppb %sPa", str_voc, str_prs);

    char str_pm25[6];
    dtostrf(lastPm25, 3, 1, str_pm25);
    char str_pm10[6];
    dtostrf(lastPm10, 3, 1, str_pm10);
    sprintf (displayLine3, "PM25:%s  PM10:%s",str_pm25, str_pm10);  

    display.setCursor(0,0);
    display.println(displayLine1);  
    display.setCursor(0,15);
    display.println(displayLine2);
    display.setCursor(0,30);
    display.println(displayLine3);
    display.setCursor(0,45);
    timeClient.update();
    display.setTextSize(2);
    display.println(timeClient.getFormattedTime());
    display.display();
  }
  //Update LEDs
  digitalWrite(PIN_YELLOWLED, LOW);
  digitalWrite(PIN_REDLED, LOW);
  digitalWrite(PIN_GREENLED, LOW);
  digitalWrite(PIN_BLUELED, LOW);
  //digitalWrite(PIN_INTERNALLED, LOW);
  
  if(lastCO2 <= 1000){
    digitalWrite(PIN_GREENLED, HIGH);
  }
  if(lastCO2 > 1000 && lastCO2 < 1500){
    digitalWrite(PIN_YELLOWLED, HIGH);
  }
  else if (lastCO2 > 1500){
    digitalWrite(PIN_REDLED, HIGH);
  }

  if(lastTemperature < 20)
  {
    digitalWrite(PIN_BLUELED, HIGH);
  }
  if(lastHumidity < 40)
  {
    digitalWrite(PIN_BLUELED, HIGH);
    delay(500);    //digitalWrite(PIN_INTERNALLED, HIGH);
    digitalWrite(PIN_BLUELED, LOW);
    delay(500);    //digitalWrite(PIN_INTERNALLED, HIGH);
    digitalWrite(PIN_BLUELED, HIGH);        
  }
}

void checkAndActivateSensors(){
  //if(!dustSensorSwitchedOn)
  {
    counter++;
    if(digitalRead(PIN_SOUND))
      soundTotal++;
    if(digitalRead(PIN_PIR))
      motionTotal++;
    digitalWrite(PIN_INTERNALLED, digitalRead(PIN_PIR) ? HIGH : LOW);
    /*
    Serial.print(counter);
    Serial.print(": Sound detected ");
    Serial.print(soundTotal);
    Serial.print(" Motion detected ");
    Serial.println(motionTotal);
    */
  }

  if(dustSensorSwitchedOn || (lastDustRead != 0 && (millis() - lastDustRead) < dustPeriod)){
    return;
  }
  digitalWrite(PIN_DUSTSENSOR, HIGH);
  dustSensorSwitchedOn = true;
  dustSensorSwitchedOnAt = millis();
  //airSensor.setAmbientPressure(lastPressure / 100); //Set pressure in mBar
  //airSensor.beginMeasuring();
  //Serial.print("Sound detected ");Serial.println("Activated sensors");
}

bool readSoundSensor(){
    if(counter >= 600){
      lastSound = soundTotal;
      lastMotion = motionTotal;
      Serial.println("------------- Sound and motion measurement -----------------");
      Serial.print(" Sound=");Serial.print(lastSound); Serial.print(" Motion="); Serial.println(lastMotion);
      soundTotal = 0;
      motionTotal = 0;
      counter = 0;
      return true;
    }
    return false;
}

void loop() {
  delay(100);  
  checkAndActivateSensors();
  bool gotCo2   = readCO2Sensor();
  bool gotGas   = readGasSensor();
  bool gotTrh   = readTrhSensor();
  bool gotPres  = readPressureSensor();
  bool gotLight = readLightSensor();
  bool gotSound = readSoundSensor();

  if(dustSensorSwitchedOn)
  { 
    bool gotDust  = readDustSensor();   
    if(gotDust && (millis() - dustSensorSwitchedOnAt) > 10000){
      lastPm25 = pm25;
      lastPm10 = pm10;
      digitalWrite(PIN_DUSTSENSOR, LOW);
      dustSensorSwitchedOn = false;
      //Serial.println("Deactivated dust sensor");
    }
  }
  refreshDisplay();
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    delay(5000);
    return;
  }
  updateThingProperties();
}
