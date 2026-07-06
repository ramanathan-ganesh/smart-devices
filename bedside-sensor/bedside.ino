#include <SPI.h>
#include <Wire.h>  
#include <BH1750.h>
#include "Thing.h"
#include "WebThingAdapter.h"
#include "SparkFun_SCD30_Arduino_Library.h" 
#include "secrets.h"
//#include <NTPClient.h>

#define SCK     5    // GPIO5  -- SX1278's SCK
#define MISO    19   // GPIO19 -- SX1278's MISO
#define MOSI    27   // GPIO27 -- SX1278's MOSI
#define SS      18   // GPIO18 -- SX1278's CS
#define RST     14   // GPIO14 -- SX1278's RESET
#define DI0     26   // GPIO26 -- SX1278's IRQ(Interrupt Request)
#define LED 12
#define SWITCH 27
#define DHTPIN 4
#define PIRPIN 14
#define DHTTYPE DHT11
#define INTERNAL_LED 2
#define CO2PIN 34
#define VENTPIN 35
 
int brightness = 0;    // how bright the LED is
int fadeAmount = 5;    // how many points to fade the LED by
 
// setting PWM properties
const int freq = 5000;
const int ledChannel = 0;
const int resolution = 10; //Resolution 8, 10, 12, 15

unsigned int counter = 0;
int light_output = 0;
unsigned long nightMovementCount = 0;
unsigned long movementInLastMinute = 0;
unsigned long movementTempStart = 0;
unsigned long movementTempCount = 0;
unsigned long deepSleep = 0;
bool swLastState = false;
float lastCO2 = 0;
float lastTemp = 0;
float lastHum = 0;

BH1750 lightMeter;
WebThingAdapter *adapter;
SCD30 airSensor;
WiFiUDP ntpUDP;
// NTPClient timeClient(ntpUDP);

const char *thingTypes[] = {"Sensor", nullptr};
ThingDevice sensorThing("sensor", "Monitor", thingTypes);
ThingProperty lightProperty("light", "", NUMBER, "lightProperty");
ThingProperty nmProperty("deepSleep", "", NUMBER, "deepSleepProperty");
ThingProperty lmProperty("lastMovement", "", NUMBER, "lastMovementProperty");
ThingProperty swProperty("lightSwitch", "", BOOLEAN, "lightSwitchProperty");
ThingProperty co2Property("CO2", "CO2 measurement in ppm", NUMBER, "CO2Level");
ThingProperty tempProperty("temperature", "Temperature in deg-C", NUMBER, "tempProperty");
ThingProperty humProperty("humidity", "Humidity in %Rh", NUMBER, "humProperty");
ThingProperty ventProperty("ventilationDemand", "Ventilation demand in %", NUMBER, "VentilationDemand");

ThingPropertyValue nmValue;
ThingPropertyValue lmValue;
ThingPropertyValue swValue;
ThingPropertyValue co2Value;
ThingPropertyValue tempValue;
ThingPropertyValue humValue;
ThingPropertyValue lightValue;

void setup() {
  pinMode(LED,OUTPUT);
  pinMode(INTERNAL_LED, OUTPUT);
  pinMode(SWITCH, INPUT_PULLUP);
  pinMode(PIRPIN, INPUT);

  Serial.begin(115200);  
  Wire.begin();
  lightMeter.begin();
  
  // configure LED PWM functionalitites
  ledcSetup(ledChannel, freq, resolution);
  ledcAttachPin(LED, ledChannel);

  Serial.println("Connecting to \"");
  Serial.print(ssid);
  Serial.println("\"");
#if defined(ESP8266) || defined(ESP32)
  WiFi.mode(WIFI_STA);
#endif
  WiFi.disconnect(); // probalbly not needed
  WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE); // probalbly not needed
  WiFi.setHostname("BedSide");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  delay(150);
  WiFi.setHostname("BedSide");
  Serial.println("Connecting...");

  // Wait for connection
  bool blink = true;
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    digitalWrite(INTERNAL_LED, blink ? LOW : HIGH); // active low led
    blink = !blink;
  }
  
  digitalWrite(INTERNAL_LED, LOW); // active low led

  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  adapter = new WebThingAdapter("w25", WiFi.localIP());
  sensorThing.addProperty(&lightProperty);
  sensorThing.addProperty(&nmProperty);
  sensorThing.addProperty(&lmProperty);
  sensorThing.addProperty(&swProperty);
  co2Property.readOnly = true;
  co2Property.minimum = 0;
  co2Property.maximum = 2000;
  co2Property.unit = "ppm";
  co2Property.title = "Room CO2";
  sensorThing.addProperty(&co2Property);
  sensorThing.addProperty(&tempProperty);
  sensorThing.addProperty(&humProperty);
  ventProperty.readOnly = true;
  ventProperty.minimum = 0;
  ventProperty.maximum = 100;
  ventProperty.unit = "%";
  sensorThing.addProperty(&ventProperty);
  adapter->addDevice(&sensorThing);
  adapter->begin();
  
  Serial.println("HTTP server started");
  Serial.print("http://");
  Serial.print(WiFi.localIP());
  Serial.print("/things/");
  Serial.println(sensorThing.id);
  /*
  timeClient.begin();
  timeClient.setTimeOffset(3600);
  timeClient.update();
  */
  swLastState = digitalRead(SWITCH);
  digitalWrite(INTERNAL_LED, HIGH); // active low led
  delay(1500);
  movementTempStart = millis();

  bool bm = airSensor.begin();
  Serial.print("SCD30 begin state=");Serial.println(bm);

  bm = airSensor.beginMeasuring();
  Serial.print("SCD30 begin state=");Serial.println(bm);
  airSensor.setMeasurementInterval(2); //2 seconds between measurements
  airSensor.setAutoSelfCalibration(false);
}

bool readCO2Sensor(){
  //Serial.println("------------- SCD30 measurement -----------------");
  if (airSensor.dataAvailable())
  {
    Serial.print("co2(ppm):");
    Serial.print(airSensor.getCO2());
    Serial.print(" temp(C):");
    Serial.print(airSensor.getTemperature(), 1);
    Serial.print(" humidity(%):");
    Serial.print(airSensor.getHumidity(), 1);
    Serial.println();
    lastCO2 = airSensor.getCO2();
    lastTemp = airSensor.getTemperature();
    lastHum = airSensor.getHumidity();
    return true;
  }
  else{
    //Serial.println("Waiting for measurement..");
    return false;
  }
}
void evaluateMotion(){
  bool lightSwitch = digitalRead(SWITCH);

  //Switch off event
  if(!lightSwitch && swLastState){
    nightMovementCount = 0;
    deepSleep = 0;
  }
  if(digitalRead(PIRPIN)){
    if(!lightSwitch){
      nightMovementCount++;
    }
    movementTempCount++;
    Serial.print("Movement ");
    Serial.println(movementTempCount);
  }

  //Sum up values every minute
  if(millis() - movementTempStart > 60000){
    movementInLastMinute = movementTempCount;
    movementTempCount = 0;
    movementTempStart = millis();
    //Low movement in last one minute and light switch off => deep sleep
    if(movementInLastMinute < 15 && !lightSwitch){
      deepSleep++;
    }
  }    
  swLastState = lightSwitch;
}

void lightControl(){
  float light = lightMeter.readLightLevel();
  bool sw = digitalRead(SWITCH);
  //Serial.print("Light: ");
  //Serial.println(light);
  if((sw && light <= 20) && light_output < 1024)
  {    
    ++light_output;
    float v = pow(2,((float)light_output/32.0f));    
    ledcWrite(ledChannel, light_output);
    //Serial.print("Light up: ");
    //Serial.println(light_output == 255 ? 255 : v);
    
  }
  if((!sw || light > 20) && light_output > 0)
  {
    --light_output;
    float v = pow(2,((float)light_output/32.0f));
    ledcWrite(ledChannel, light_output);
    //Serial.print("Light down");
    //Serial.println(light_output == 0 ? 0 : v);
  }
}


void updateThing(){
  
  nmValue.number = deepSleep;
  nmProperty.setValue(nmValue);
  
  lmValue.number = movementInLastMinute;
  lmProperty.setValue(lmValue);
  
  float light = lightMeter.readLightLevel();
  lightValue.number = light;
  lightProperty.setValue(lightValue);  
  
  swValue.boolean = digitalRead(SWITCH);
  swProperty.setValue(swValue);  
  
  co2Value.number = lastCO2;
  co2Property.setValue(co2Value);
  
  tempValue.number = lastTemp;
  tempProperty.setValue(tempValue);
  
  humValue.number = lastHum;
  humProperty.setValue(humValue); 

  adapter->update();
}

void checkAndReconnectWiFi(){
  if (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    WiFi.reconnect();
    delay(5000);
    return;
  }  
}

void loop() {
  checkAndReconnectWiFi();
  lightControl();
  evaluateMotion();
  readCO2Sensor();
  updateThing();
  delay(200);
}
