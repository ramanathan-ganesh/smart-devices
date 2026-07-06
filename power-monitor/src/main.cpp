#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <M5Stack.h>

Adafruit_INA219 ina219_A;
Adafruit_INA219 ina219_B(0x41);

unsigned long start = millis();
unsigned int sample_count = 0;

struct MeasurementAggregate
{
  float last_current_mA = 0;
  float current_running_total = 0.0f;
  float current_average = 0.0f;
  float current_min = 1000.0f;
  float current_max = 0.0f;
  float last_loadvoltage = 0.0f;
  void reset(){
    last_current_mA = 0;
    current_running_total = 0.0f;
    current_average = 0.0f;
    current_min = 1000.0f;
    current_max = 0.0f;
    last_loadvoltage = 0.0f;
  }
};

MeasurementAggregate a_aggregate;
MeasurementAggregate b_aggregate;

void sample(Adafruit_INA219& sensor, MeasurementAggregate& aggregate);

void setup(void) 
{
  M5.begin();
  M5.Power.begin();
  M5.Lcd.fillScreen(BLACK);  
  //M5.Lcd.setBrightness(255);
  M5.Lcd.setCursor( 10, 10);  
  M5.Lcd.setTextColor(WHITE);  
  M5.Lcd.setTextSize(3);
  M5.Lcd.printf("Power Monitor");
  Serial.begin(115200);
  Wire.setClock(400000);
  if (!ina219_A.begin()) {
    Serial.println("Failed to find INA219 A board");
    while (1) { delay(10); }
  }

  if (!ina219_B.begin()) {
    Serial.println("Failed to find INA219 B board");
    while (1) { delay(10); }
  }

  Wire.setClock(400000);
  ina219_A.setCalibration_16V_400mA();
  ina219_B.setCalibration_16V_400mA();
}

void sample(Adafruit_INA219& sensor, MeasurementAggregate& aggregate){
  float shuntvoltage = 0;
  float busvoltage = 0;
  float current_mA = 0;
  float loadvoltage = 0;
  
  shuntvoltage = sensor.getShuntVoltage_mV();
  busvoltage = sensor.getBusVoltage_V();
  loadvoltage = busvoltage + (shuntvoltage / 1000);
  current_mA = sensor.getCurrent_mA();
  aggregate.last_current_mA = current_mA;
  aggregate.current_running_total += current_mA;
  aggregate.last_loadvoltage = loadvoltage;

  if(current_mA > aggregate.current_max){
    aggregate.current_max = current_mA;
  }

  if(current_mA < aggregate.current_min){
    aggregate.current_min = current_mA;
  }
}

void loop(void) {
  
  sample(ina219_A, a_aggregate);
  sample(ina219_B, b_aggregate);
  sample_count++;
  unsigned long now = millis() - start;

  if(sample_count > 100){
    float a_avg_current = a_aggregate.current_running_total / sample_count;
    a_aggregate.current_average = a_avg_current;
    a_aggregate.current_running_total = 0.0f;
    float b_avg_current = b_aggregate.current_running_total / sample_count;
    b_aggregate.current_average = b_avg_current;
    b_aggregate.current_running_total = 0.0f;
    sample_count = 0;

    Serial.printf("%d;%f;%f;%f;%f;%f;",now, a_aggregate.last_current_mA, a_aggregate.current_average, a_aggregate.current_min, a_aggregate.current_max, a_aggregate.last_loadvoltage);
    Serial.printf("%f;%f;%f;%f;%f\n",       b_aggregate.last_current_mA, b_aggregate.current_average, b_aggregate.current_min, b_aggregate.current_max, b_aggregate.last_loadvoltage);
    

    M5.Lcd.clear();
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setTextColor(RED);
    M5.Lcd.setCursor( 10, 30);
    M5.Lcd.printf("Ia:%f mA", a_aggregate.last_current_mA);
    M5.Lcd.setCursor( 10, 70);
    M5.Lcd.printf("Va:%f V", a_aggregate.last_loadvoltage);
    M5.Lcd.setTextColor(WHITE);
    M5.Lcd.setCursor( 10, 110);
    M5.Lcd.printf("%s","--------------");
    M5.Lcd.setTextColor(GREEN);
    M5.Lcd.setCursor( 10, 130);
    M5.Lcd.printf("Ib:%f mA", b_aggregate.last_current_mA);
    M5.Lcd.setCursor( 10, 170);
    M5.Lcd.printf("Vb:%f V", b_aggregate.last_loadvoltage);

    a_aggregate.reset();
    b_aggregate.reset();
  }
  delay(10);
}