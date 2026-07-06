//#include <Arduino.h>
#include <M5Stack.h>
//#include "arduino_secrets.h"
#include <PubSubClient.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Multichannel_Gas_GMXXX.h>
#include "SparkFun_SCD30_Arduino_Library.h" 
#include "secrets.h"

WiFiClient espClient;
PubSubClient client(espClient);

#include <OneWire.h>
#include <DallasTemperature.h>
#define ONE_WIRE_BUS 33
// Setup a oneWire instance to communicate with any OneWire devices (not just Maxim/Dallas temperature ICs)
OneWire oneWire(ONE_WIRE_BUS);
// Pass our oneWire reference to Dallas Temperature. 
DallasTemperature sensors(&oneWire);

#define FANEX_PWM_PIN 2
#define FANSU_PWM_PIN 5
#define PIR_PIN 16

GAS_GMXXX<TwoWire> gas;
SCD30 airSensor;

bool lastOn = false;
// setting PWM properties
const int freqEx = 3000;
const int pwmChannelEx = 0;
const int freqSu = 26000;
const int pwmChannelSu = 1;
const int resolution = 8;

const int readTimeout = 10000;
int lastRead = 0;
int no2 = 0, eth = 0, voc = 0, co = 0, co2 = 0, temperature = 0, humidity = 0, movement = 0, lastMovement = 0;
int fanSu = 50, fanEx = 50;

void getSensor() {  
  StaticJsonDocument<200> sensorData;
  sensorData["no2"] = no2;
  sensorData["ethanol"] = eth;
  sensorData["voc"] = voc;
  sensorData["co"] = co;
  sensorData["co2"] = co2;
  sensorData["movement"] = lastMovement;
  String output;
  serializeJson(sensorData, output);
  //server.send(200, "application/json", output);
}

void getFanSpeed() {  
  StaticJsonDocument<200> sensorData;
  sensorData["fanSu"] = fanSu;
  sensorData["fanEx"] = fanEx;
  String output;
  serializeJson(sensorData, output);
  //server.send(200, "application/json", output);
}
/*
void putFanSpeed() {  
  StaticJsonDocument<200> fanData;
  if (server.hasArg("plain") == false) {
    server.send(500, "application/text", "invalid payload");
    return;
  }

  String body = server.arg("plain");
  deserializeJson(fanData, body);
  if(fanData.containsKey("fanSu"))
    fanSu = fanData["fanSu"];
  if(fanData.containsKey("fanEx"))
    fanEx = fanData["fanEx"];
  String output;
  serializeJson(fanData, output);
  //server.send(200, "application/json", output);
}

void handleNotFound() {
  String message = "Resource not found\n\n";
  server.send(404, "text/plain", message);
}
*/
void setup(void){
  M5.begin(); //Init M5Core.  初始化 M5Core
  M5.Power.begin(); //Init Power module.  初始化电源模块
  M5.Lcd.fillScreen(WHITE); // Set the screen background.  设置屏幕底色为白色
  delay(500); //Delay 500ms.  延迟500ms
  M5.Lcd.fillScreen(RED);
  pinMode(FANEX_PWM_PIN, OUTPUT);  
  ledcSetup(pwmChannelEx, freqEx, resolution);  
  ledcAttachPin(FANEX_PWM_PIN, pwmChannelEx);
  pinMode(FANSU_PWM_PIN, OUTPUT);  
  ledcSetup(pwmChannelSu, freqSu, resolution);  
  ledcAttachPin(FANSU_PWM_PIN, pwmChannelSu);
  gas.begin(Wire, 0x08); // use the hardware I2C
  airSensor.begin();
  pinMode(PIR_PIN, INPUT);
  
  Serial.begin(115200);
  
  Serial.println("");
  Serial.print("Connecting to \"");
  Serial.print(ssid);
  Serial.println("\"");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.println("");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  M5.Lcd.setCursor(10, 10); 
  M5.Lcd.setTextColor(WHITE);
  M5.Lcd.setTextSize(2);
  M5.Lcd.println(WiFi.localIP());
  //server.on("/sensor", getSensor);
  //server.on("/fan", HTTP_PUT, putFanSpeed);
  //server.on("/fan", HTTP_GET, getFanSpeed);
  //server.on("/inline", []() {
  //  server.send(200, "text/plain", "this works as well");
 //});

  //server.onNotFound(handleNotFound);

  //server.begin();
}

bool toggle = false;
int buzzCount = 0;

bool checkWiFi(){
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    delay(5000);
    return false;
    //system_reboot();
  }
  return true;
}

void displayData(){
  M5.Lcd.clear();
  M5.Lcd.setCursor(10,30);
  M5.Lcd.printf("NO2:%d", no2);
  M5.Lcd.setCursor(10,60);
  M5.Lcd.printf("ETH:%d", eth);
  M5.Lcd.setCursor(10,90);
  M5.Lcd.printf("VOC:%d", voc);
  M5.Lcd.setCursor(10,120);
  M5.Lcd.printf("CO :%d", co);
  M5.Lcd.setCursor(10,150);
  M5.Lcd.printf("CO2:%d", co2);
  M5.Lcd.setCursor(10,180);
  M5.Lcd.printf("Mov:%d", lastMovement);  
}
void loop(void){
  if(!checkWiFi()){
    delay(100);
    return;
  }

  //server.handleClient();
  
  if(millis() - lastRead > readTimeout){
    no2 = gas.getGM102B();
    eth = gas.getGM302B();
    voc = gas.getGM502B();
    co  = gas.getGM702B();
    if (airSensor.dataAvailable()){
      co2 = airSensor.getCO2();
      temperature = airSensor.getTemperature();
      humidity = airSensor.getHumidity();
    }
    Serial.printf("no2:%d eth:%d voc:%d co:%d co2:%d t:%d h:%d m:%d\n", no2, eth, voc, co, co2, temperature, humidity, movement);  
    lastRead = millis();
    lastMovement = movement;
    movement = 0;
    int spdPercent = 100;//fanExSpeed.getValue().number;
    int dutyCycle = map(spdPercent, 0, 100, 255, 0);
    ledcWrite(pwmChannelEx, dutyCycle);
    //Serial.printf("Extract Fan speed at %d (duty cylce %d) \n", spdPercent, dutyCycle);
    
    spdPercent = 100;//fanSuSpeed.getValue().number;
    dutyCycle = map(spdPercent, 0, 100, 0, 255);
    ledcWrite(pwmChannelSu, dutyCycle);
    //Serial.printf("Supply Fan speed at %d (duty cylce %d) \n", spdPercent, dutyCycle);  
    displayData();  
  }
    
  if(digitalRead(PIR_PIN)){
    movement++;
  }

  delay(10);
}
