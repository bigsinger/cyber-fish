#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "motion.h"
Adafruit_ST7789 tft(&SPI,15,7,6);
int mode=0,rotation=0;
uint32_t lastFrame, count, lastTime;
void setup() {
  Serial.begin(115200); pinMode(0,INPUT_PULLUP);
  delay(450);
  auto front=(uint16_t *)malloc(115200);
  auto bg=(uint16_t *)ps_malloc(115200);
  if(!front||!bg) {Serial.println("oom");delay(2000);ESP.restart();}
  sea::init(front,bg);
  SPI.begin(4,-1,5,15);
  tft.init(240,240,SPI_MODE0);
  tft.setSPISpeed(10000000);
  tft.setRotation(2);
  const uint16_t colors[]={0xffff,0xf800,0x7e0,0x1f,0xffe0,0x7ff};
  for(int i=0;i<6;++i) tft.fillRect(i*40,0,40,240,colors[i]);
  delay(2000);
}
void loop() {
  float t=esp_timer_get_time()*.000001;
  static bool down=false;
  if(digitalRead(0)==0) down=true;
  else if(down) {sea::feed(t);down=false;}
  while(Serial.available()) {
    char c=Serial.read();
    if(c=='r') tft.setRotation((++rotation+2)%4);
    if(c=='s') tft.setSPISpeed(4000000);
    if(c=='f') tft.setSPISpeed(32000000);
    if(c=='a') sea::feed(t);
  }
  sea::frame(t);
  tft.startWrite();
  tft.setAddrWindow(0,0,240,240);
  tft.writePixels(canvas,57600);
  tft.endWrite();
  count++;
  if(millis()-lastTime>2000){
    Serial.printf("Adafruit Reef-S3 frames=%u fps=%.1f\n",count,(count-lastFrame)*1000.f/(millis()-lastTime));
    lastTime=millis();lastFrame=count;
  }
  delay(2);
}
