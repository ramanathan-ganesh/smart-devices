#include <Arduino.h>
#include <Stepper.h>
#include <M5Stack.h>
#include <WiFi.h>
#include "time.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
//#include <M5GFX.h>
//#include <M5Unified.h>

#define ERROR_SYNC -9999

//------------------ PINS -------------------
#define IN1 16
#define IN2 17
#define IN3 2
#define IN4 5
#define SYNC_PIN 26
//-------------------------------------------

//------------------ CONSTANTS AND PARAMETERS --------------
unsigned long HOUR = 60*60*1000;
unsigned long MINUTE = 60*1000;
unsigned long MAX_ULONG = 2^32 -1;
int STEPS_PER_TICK = 38;
int STEPS_PER_TICK_SLOW = 34;
int STEPS_PER_TICK_FAST = 38;

const char* ssid     = "JANGIRI";
const char* password = "desigowlan";
const char* ntpServer = "pool.ntp.org";

const long  gmtOffset_sec = 7200;
const int   daylightOffset_sec = 3600;

const char* serverUrl = "http://192.168.1.2/things/sensor/properties";
//const size_t json_buf_capacity = 256;

//-----------------------------------------------------------

//----------------------- GLOBAL VARIABLES ------------------
unsigned long lastSyncMillis = 0;
unsigned long lastTickMillis = 0;
unsigned long toSyncFast = 0;
unsigned long toSyncSlow = 0;

unsigned long sofar = 0;
unsigned int hour = 0;
unsigned int minute = 0;
bool hourSyncActive = false;
//-----------------------------------------------------------

//---------------------- FUNCTIONS --------------------------
void onEncoderHigh();
void onEncoderLow();
void tick(int steps, boolean deactivateMotor, boolean display);
void resetCounters();
int  getDeviationFromTimeServer();
void updateDisplay(String msg);
bool syncWithTimeServer();
bool syncWithLocalClock(unsigned long lastSync);
void adjustClock(int deviation);
//-----------------------------------------------------------

//---------------------- GLOBAL OBJECTS ---------------------
Stepper myStepper(32, IN1, IN3, IN2, IN4);
//-----------------------------------------------------------

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.fillScreen(BLACK);  
  M5.Lcd.setBrightness(128);
  M5.Lcd.setFreeFont(&FreeMono9pt7b); 
  M5.Lcd.setCursor( 10, 10);  
  M5.Lcd.setTextColor(WHITE);  
  //M5.Lcd.setTextSize(2);
  M5.Lcd.printf("FlipClock - Stenosis");
  Serial.begin(9600);
  myStepper.setSpeed(800);
  pinMode(SYNC_PIN, INPUT_PULLUP);
  attachInterrupt((SYNC_PIN), onEncoderHigh, RISING);
  //attachInterrupt((SYNC_PIN), onEncoderLow, FALLING);

  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected.");
  
  // Init and get the time
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
}

void IRAM_ATTR onEncoderHigh() {  
  //Serial.println("Encoder HIGH");
  hourSyncActive = true;
  hour++;
}

void IRAM_ATTR onEncoderLow() {  
  //Serial.println("Encoder HIGH");
  hourSyncActive = false;
}

void updateDisplay(String message, uint16_t color){
  M5.Lcd.clear();
  M5.Lcd.fillScreen(color);
  M5.Lcd.setCursor( 10, 30);
  M5.Lcd.printf("%s", message);
  M5.Lcd.setCursor(50, 200);
  M5.Lcd.printf("%s  %s  %s", "Step", "Reset", "1-Hour");
}

void updateDisplay(String message){
  M5.Lcd.clear();
  if(toSyncFast > 0){
    M5.Lcd.fillScreen(RED);
  }
  else if(toSyncSlow > 0){
    M5.Lcd.fillScreen(BLUE);
  }
  else{
    M5.Lcd.fillScreen(BLACK);
  }
  M5.Lcd.setCursor( 10, 10);
  M5.Lcd.printf("T:%lu H:%lu M:%lu F:%d S:%d ", sofar, hour, minute,  toSyncFast, toSyncSlow);
  M5.Lcd.setCursor( 10, 50);
  M5.Lcd.printf("%s", message);
  M5.Lcd.setCursor(50, 200);
  M5.Lcd.printf("%s  %s  %s", "Step", "Reset", "1-Hour");
}

int getDeviationTimeServer(){
  struct tm timeinfo;
  if(!getLocalTime(&timeinfo)){
    Serial.println("Failed to obtain time");
    updateDisplay("NTP Failed!!", RED);
    return ERROR_SYNC;
  }
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  Serial.println(timeinfo.tm_min);
  int deviation = 0;
  if(timeinfo.tm_min > 45){
    deviation = ((60 - timeinfo.tm_min) * 60) - timeinfo.tm_sec;
  }else if(timeinfo.tm_min < 15){
    deviation = -1*(((timeinfo.tm_min) * 60) + timeinfo.tm_sec);
  }
  return deviation;
}

void getUpdateFromHomePi(){
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    Serial.println("\nAttempting HTTP GET...");
    //M5.Lcd.setCursor(0, M5.Lcd.getCursorY() + 20); // Move cursor down for new message
    //M5.Lcd.println("Getting data...");
    http.begin(serverUrl);
    int httpCode = http.GET(); 
    if (httpCode > 0) {
      Serial.printf("[HTTP] GET... code: %d\n", httpCode);
      //M5.Lcd.printf("HTTP Code: %d\n", httpCode);
      if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
        String payload = http.getString(); // Get the response payload (the string)
        Serial.println("--- Received Payload ---");
        Serial.println(payload);
        Serial.println("------------------------");
        //DynamicJsonDocument doc(json_buf_capacity); //Obsoleted
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        if(!error){
          float temperature = doc["temperature"];
          float humidity = doc["humidity"];
          float pm25 = doc["pm25"];
          int co2 = doc["co2"];  
          int motion = doc["motion"]; 
          Serial.printf("Deserialized T=%f CO2=%d", temperature, co2);
          if(motion > 20)  {
            M5.Lcd.setBrightness(128);
            if(co2 > 1000){
              M5.Lcd.fillScreen(RED);
            }else if(humidity < 40){
              M5.Lcd.fillScreen(DARKCYAN);
            }else if(temperature < 22){
              M5.Lcd.fillScreen(BLUE);
            }else{
              M5.Lcd.fillScreen(0x001000);
            }
            M5.Lcd.setCursor(3,60);
            M5.Lcd.setTextSize(2);
            M5.Lcd.printf("%0.1fC %dppm", temperature, co2);
            M5.Lcd.setCursor(3,95);
            M5.Lcd.printf("%0.1f%% %0.1fmgc", humidity, pm25);
            M5.Lcd.setTextSize(1);
          }else{
            M5.Lcd.setBrightness(0);
          }
        }
        //M5.Lcd.println("Received:");
      }
    } else {
      Serial.printf("[HTTP] GET... failed, error: %s\n", http.errorToString(httpCode).c_str());
      M5.Lcd.println("GET Failed!");
      M5.Lcd.println(http.errorToString(httpCode));
    }
    http.end(); // Free the resources
  }  
}

void tick(int steps, boolean deactivateMotor, boolean display){
  myStepper.step(steps);
  if(deactivateMotor){
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
  }  
  sofar++;
  minute++;  
}

void adjustClock(int deviation_sec){
  if(deviation_sec > 600){ //Is this why the clock hangs?
    deviation_sec = 600;
    updateDisplay("Large dev=" + String(deviation_sec), RED);
  }
  if(deviation_sec > 0){
    Serial.printf("Delaying by %d seconds\n", deviation_sec);
    uint32_t delay_ms = (uint32_t)deviation_sec * 1000;
    delay(delay_ms);
    Serial.printf("Proceeding after %d seconds\n", deviation_sec);
  }else{
    int missingSteps = abs(deviation_sec) / 60;
    for(int i=0; i<missingSteps; i++){
      Serial.printf("Missing Tick %d ", i);
      tick(STEPS_PER_TICK, true, false);         
      delay(1000);
    }
  }
  minute = 0;
}

bool syncWithTimeServer(){
  int dev_sec = getDeviationTimeServer();
  if(dev_sec == ERROR_SYNC){
    return false;
  }
  updateDisplay("Dev:" + String(dev_sec),BLUE);
  adjustClock(dev_sec);
  return true;
}

bool syncWithLocalClock(unsigned long msSincelastSync){
  int dev_ms = HOUR - msSincelastSync;
  adjustClock(dev_ms/1000);
  return true;
}

unsigned long getElapsedMillis(unsigned long lastMillis){
  unsigned long now = millis();
  if(now >= lastMillis){
    return now - lastMillis;
  }else{
    return MAX_ULONG - lastMillis + now;
  }
}

void resetCounters(){
    sofar = 0;
    hourSyncActive = false;
    lastTickMillis = millis();
    lastSyncMillis = 0;
    toSyncFast = 0;
    toSyncSlow = 0;
    updateDisplay("Resetting", RED);
    delay(1000);
    updateDisplay("...", BLACK);
    //STEPS_PER_TICK = STEPS_PER_TICK_SLOW;
}

boolean bounced = false;

void loop() {
  M5.update(); 
  // step one revolution in one direction:
  if(M5.BtnA.isPressed() ){
    tick(STEPS_PER_TICK, true, true);
    delay(250);
    return;
  }

  if(M5.BtnB.isPressed()){   //suspect
    updateDisplay("Reseting", RED);
    resetCounters();
    return;
  }

  if(M5.BtnC.isPressed() ){
    myStepper.setSpeed(800);
    while(!hourSyncActive){
      tick(STEPS_PER_TICK, true, true);
      delay(250);
    }
    tick(STEPS_PER_TICK, true, true);
    resetCounters();
    delay(1000);
    return;
  }

  
  unsigned long timeSinceLastSync = getElapsedMillis(lastSyncMillis);

  if(hourSyncActive){
    hourSyncActive = false;
        //Debouncing encoder
    //bounced = false;
    //if(lastSyncMillis != 0 && timeSinceLastSync  < (55 * MINUTE)){
    //  Serial.println("Possible bounce");
    //  bounced = true;
      //return;
    //}
    bounced = (lastSyncMillis != 0 && timeSinceLastSync  < (55 * MINUTE));
    if(!bounced){
      updateDisplay("Syncing", BLUE); 
      lastSyncMillis = millis();
      //bounced = false;
      bool result = syncWithTimeServer();
      if(!result){
        updateDisplay("No NTP", RED);
        syncWithLocalClock(timeSinceLastSync);
      }
      lastTickMillis = millis();
    }
  }

  unsigned long timeSinceLastTick = getElapsedMillis(lastTickMillis);
  if(timeSinceLastTick >= (MINUTE + 2000) ){ //TODO: Move to params (adjustment value)
    updateDisplay("Ticking", GREEN);
    //Serial.printf("Ticking at %lu after %lu. Last sync %lu ms ago.\n", millis(), timeSinceLastTick, timeSinceLastSync);
    lastTickMillis = millis();
    tick(STEPS_PER_TICK, true, false);
    if(timeSinceLastSync > HOUR){
      updateDisplay("Min:" + String(minute) + " LS:" + String((int)(timeSinceLastSync/60000)), BLACK);
    } else if(bounced){
      updateDisplay("Min:" + String(minute) + " LS:" + String((int)(timeSinceLastSync/60000)), ORANGE);
    }
    else{
      updateDisplay("Min:" + String(minute) + " LS:" + String((int)(timeSinceLastSync/60000)), RED);
    }
    getUpdateFromHomePi();
  } 

  delay(10);
}