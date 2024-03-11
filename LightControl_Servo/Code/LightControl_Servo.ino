#include <Servo.h>
#include <RCSwitch.h>
#include <EEPROM.h>
#include "esp32/ulp.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/rtc_io_reg.h"
#include "driver/rtc_io.h"
#include "soc/soc_ulp.h"

RCSwitch mySwitch = RCSwitch();
Servo servo;

#define SERVO_PIN 4
#define POWER_PIN 17
#define DATA_PIN 27
#define LED_PIN 33
#define RF_VALUE 639208

uint32_t time_gotoSleep;
uint32_t last_RXValue;
uint32_t time_clearRXValue;
uint32_t time_blinkLed;
bool button_status;

void ulp_wake_up(){
  gpio_num_t gpio_data = GPIO_NUM_27;
  
  rtc_gpio_init(gpio_data);
  rtc_gpio_set_direction(gpio_data, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(gpio_data);
  rtc_gpio_pullup_en(gpio_data);
  rtc_gpio_hold_en(gpio_data);
  rtc_gpio_isolate(gpio_data);

  const ulp_insn_t program[] = {
    I_DELAY(320000),          // Wait until ESP32 goes to deep sleep
    I_MOVI(R2, 0),            // R2 = 0
    I_MOVI(R3, 0),            // R3 = 0
    I_MOVI(R1, 0),            // R1 = 0
    M_LABEL(1),               // LABEL 1
      I_RD_REG(RTC_GPIO_IN_REG, 31, 32),  // R0 = digitalRead(GPIO27)
      M_BL(3, 1),             // if R0 < 1, go to label 3
      I_ADDI(R1, R1, 1),      // R1 += 1
      M_BX(1),                // go to label 1
    M_LABEL(3),               // LABEL 3
      I_MOVR(R0, R1),         // R0 = R1
      M_BGE(4, 24000),        // if R0(R1) >= 24000, go to label 4
      M_BL(5, 1),             // if R0(R1) < 1 (R0 == 0?), go to label 5
      I_MOVR(R0, R2),         // R0 = R2
      M_BGE(6, 50),           // if R0(R2) >= 50, go to label 6
      I_MOVI(R2, 0),          // R2 = 0
      I_MOVI(R3, 0),          // R3 = 0
      I_MOVI(R1, 0),          // R1 = 0
      M_BX(1),                // go to label 1
    M_LABEL(5),               // LABEL 5
      I_ADDI(R2, R2, 1),      // R2 += 1
      I_MOVI(R1, 0),          // R1 = 0
      M_BX(1),                // go to label 1
    M_LABEL(6),               // LABEL 6
      I_ADDI(R3, R3, 1),      // R3 += 1
      I_MOVR(R0, R3),         // R0 = R3
      M_BGE(4, 200),          // if R0(R3) >= 300, go to label 4
      I_MOVI(R2, 0),          // R1 = 0
      I_MOVI(R1, 0),          // R1 = 0
      M_BX(1),                // go to label 1
    M_LABEL(4),               // LABEL 4      
      I_WAKE(),               // Wake up ESP32
      I_END(),                // Stop ULP program timer
      I_HALT()                // Halt the coprocessor
  };
  
  size_t size = sizeof(program)/sizeof(ulp_insn_t);
  ulp_process_macros_and_load(0, program, &size);
  ulp_run(0);
  esp_sleep_enable_ulp_wakeup();
  esp_deep_sleep_start();
}
void setup() {
  // put your setup code here, to run once:
  //Serial.begin(115200);
  EEPROM.begin(20);
  if(EEPROM.read(0) > 1){
    EEPROM.write(0,0);
    EEPROM.commit();
  }
  pinMode(POWER_PIN,OUTPUT);
  pinMode(LED_PIN,OUTPUT);
  digitalWrite(POWER_PIN,HIGH);
  mySwitch.enableReceive(DATA_PIN);
  servo.attach(SERVO_PIN);
  
  time_gotoSleep = millis() + 2000;
  last_RXValue = 0;
  time_clearRXValue = -1;
  time_blinkLed = millis();
}

void loop() {
  // put your main code here, to run repeatedly:
  if (mySwitch.available()) {
    uint32_t value = mySwitch.getReceivedValue();
    if(last_RXValue != value){
      //Serial.println("Received " + String(value));
      last_RXValue = value;
      if(last_RXValue == RF_VALUE){
        bool last_state = EEPROM.read(0);
        servo.write(last_state*160);
        EEPROM.write(0,!last_state);
        EEPROM.commit();
        time_blinkLed = -1;
        digitalWrite(LED_PIN,1);
      }
    }
    mySwitch.resetAvailable();
    time_gotoSleep = millis() + 1000;
    time_clearRXValue = millis() + 1000;
  }
  if(millis() >= time_clearRXValue){
    last_RXValue = 0;
    time_clearRXValue = -1;
  }
  if(millis() >= time_blinkLed){
    digitalWrite(LED_PIN,!digitalRead(LED_PIN));
    time_blinkLed = millis()+100;
  }
  if(millis() >= time_gotoSleep){
    digitalWrite(LED_PIN,LOW);
    servo.write(80);
    delay(500);
    ulp_wake_up();
  }
}
