#include <Arduino.h>
#include <ShiftRegister74HC595.h>
#include <WiFi.h>
#include <WiFiManager.h> 
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <Preferences.h>

#define BTN1  12
#define BTN2  14
#define DAT   25
#define CLK   26
#define STR   27

#define GMT   3 // GMT+3
#define UPDATE_INTERVAL 10 // min

Preferences preferences; // for saving custom NTP server
// https://randomnerdtutorials.com/esp32-save-data-permanently-preferences/

WiFiManager wm;
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP);

ShiftRegister74HC595<2> sr(DAT, CLK, STR); // two 74HC595 serial
 
void set_indicators(uint8_t p1, uint8_t p2, uint8_t p3, uint8_t p4) {
  uint8_t data[2];
  const uint8_t lut[] = {3, 8, 0, 12, 4, 9, 1, 2, 10, 11}; // by HW design

  data[0] = (lut[p1] << 4) | (lut[p2] & 0x0f);
  data[1] = (lut[p3] << 4) | (lut[p4] & 0x0f);

  sr.setAll(data); 
}

void rolling_digits() { // visual effect
  for (uint8_t i = 0; i < 10; i++) {
    set_indicators((i%2) + 1,i,i,i);
    delay(10);
  }
}

void display_time(int hours, int mins) {
  static int _hours = 0;
  static int _mins = 0;
  bool update_flag = false;

  if (hours != _hours){
    _hours = hours;
    update_flag = true;
  }

  if (mins != _mins) {
    _mins = mins;
    update_flag = true;
  }

  if (update_flag) {
    rolling_digits();
    set_indicators(hours / 10, hours % 10, mins / 10, mins % 10);
  }
}

void setup(){
  Serial.begin(9600);
  WiFi.mode(WIFI_STA);

  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);

  preferences.begin("server_name", false);

  if(!digitalRead(BTN1) || !digitalRead(BTN2)){
    Serial.println("Button hold, reset settings...");
    display_time(1, 11);
    preferences.remove("server");
    wm.resetSettings();
  }

  char s[64] = {0};
  WiFiManagerParameter param_str("str", "NTP server", s, 64);
  wm.addParameter(&param_str);
  bool res = wm.autoConnect("IN12_clock_WIFI_config");

  if(!res) {
      Serial.println("Failed to connect WIFI");
      // ESP.restart();
  } else { 
      Serial.println("WIFI connected");
  }
  delay(100); // delay between wm.autoConnect() and timeClient.begin()
  
  strncpy(s, param_str.getValue(), 64);
  if(s[0] != 0) {
    preferences.putString("server", s); 
    Serial.print("New NTP server set: ");
    Serial.println(s);
    timeClient.setPoolServerName(s);
  } else {
    String server_name_from_preferences = preferences.getString("server");
    if (server_name_from_preferences == "") {
      Serial.println("NTP server is not set. Default server will be used");
    } else {
      timeClient.setPoolServerName(server_name_from_preferences.c_str());
      Serial.print("NTP server restored from settings: ");
      Serial.println(server_name_from_preferences.c_str());
    }
  }
  preferences.end();

  timeClient.begin();
  timeClient.setTimeOffset(GMT * 60 * 60);
  timeClient.setUpdateInterval(UPDATE_INTERVAL * 60000); // ms
  timeClient.update();
}

void loop() {
  timeClient.update();
  display_time(timeClient.getHours(), timeClient.getMinutes());
  Serial.println(timeClient.getFormattedTime());
  delay(1000);
}
