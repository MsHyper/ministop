#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h> 
#include <Preferences.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <UrlEncode.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <WiFiClientSecure.h>
#define DEPARTURE_LENGTH 5

//Dispay Pins 128x160px
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

const String serverName = "https://infranode.dev/api/v1/live/frankfurt-am-main/departures";

Preferences prefs;
// default value
String station;
String directions; 
String directionArr[20];
int stringCount = 0;

const int apiRequestInterval = 30000;
long lastRequest = -30000;

struct DepartureEntry{
  int remainingTime;
  String line;
  String direction;
};

struct DepartureList{
  DepartureEntry departures[DEPARTURE_LENGTH]; 
};

DepartureList departures = DepartureList();


void setup() {
  // Screen setup
  tft.initR(INITR_GREENTAB);
  tft.setRotation(0);
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(30, 80);
  tft.println("Setup");
  tft.drawRect(10,70, 100, 40, ST77XX_ORANGE);

  // Start of serial communicatoin
  Serial.begin(115200);
  Serial.println("--- Starting ESP32 ---");

  // Loading saved values
  prefs.begin("ministop", false);
  station = prefs.getString("station", "");
  directions = prefs.getString("directions", "");
  prefs.end();


  // WiFiManger config
  WiFiManager wm;

  wm.setConfigPortalTimeout(300);
  wm.setDebugOutput(true);
  wm.setTitle("ministop");

  WiFiManagerParameter station_field("station", "Station", station.c_str(), 50);
  WiFiManagerParameter direction_field("directions", "Directions", directions.c_str(), 200);

  wm.addParameter(&station_field);
  wm.addParameter(&direction_field);

  Serial.println("Starting WiFiManager...");
  Serial.println("If no valid WiFi is saved, it will create an Access Point.");


  // Starting the AP

  bool res = wm.autoConnect("ESP32_Config_AP", "pizza4tre");

  //const String new_station = station_field.getValue();
  
  if(!res){
    Serial.println("Failed to connect or hit timeout.");
    Serial.println("Rebooting to try again...");
    delay(3000);
    ESP.restart();
  } else {
    const String new_station = station_field.getValue();
    const String new_directions = direction_field.getValue();
 
    // Check if the values from the portal are different from our saved globals
    if (new_station != station || new_directions != directions) {
      Serial.println("Parameters changed! Saving new values to NVS...");
        
      // Update global variables
      station = new_station;
      directions = new_directions;
 
      // Save to NVS
      prefs.begin("ministop", false);
      prefs.putString("station", station);
      prefs.putString("directions", directions);
      prefs.end();
    }
    Serial.println("");
    Serial.println("SUCCESS! Connected to WiFi.");
 
    Serial.println("--- Current Configuration ---");
    Serial.print("Assigned IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("Station: ");
    Serial.println(station);
    Serial.print("Directions: ");
    Serial.println(directions);
    Serial.println("-----------------------------");
  }

  // Turning the directions into an array
  while (directions.length() > 0)
  {
    int index = directions.indexOf(';');
    if (index == -1) // No ; found
    {
      directionArr[stringCount++] = directions;
      break;
    }
    else
    {
      directionArr[stringCount++] = directions.substring(0, index);
      directions = directions.substring(index+1);
    }
  }
  for(String direction: directionArr){
    Serial.print(direction);
  }

  pinMode(0, INPUT_PULLUP);   // BOOT button

  if (digitalRead(0) == LOW) {
    Serial.println("Opening setup portal...");
    wm.resetSettings();   // forgets the saved WiFi
    delay(1000);          // time to let go of the button
    ESP.restart();
}

}

void loop() {
  unsigned long currentTime = millis();
  if(currentTime >= apiRequestInterval + lastRequest){
    if(WiFi.status() == WL_CONNECTED){
      WiFiClientSecure client;
      client.setInsecure();
      HTTPClient http;
      String serverPath = serverName + "?station=" + urlEncode(station);

      http.begin(client, serverPath.c_str());

      int httpResponseCode = http.GET();

      // TODO probably not entirely correct 
      if (httpResponseCode>0) {
        Serial.print("HTTP Response code: ");
        Serial.println(httpResponseCode);
        String payload = http.getString();
        //not correct position
        lastRequest = millis();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);

        if (error) {
          Serial.print("deserializeJson() failed: ");
          Serial.println(error.c_str());
          //needs proper error handling
          return;
        }
        departures = DepartureList();
        int index = 0;
        for(JsonObject departureJson : doc["data"]["payload"]["departures"].as<JsonArray>()){
          if(index >= DEPARTURE_LENGTH) break;
          //needs cleanup 
          if(stringCount == 0){
            String directionJson = departureJson["direction"];
            Serial.print("I was here");
            DepartureEntry departureStruct = DepartureEntry();
            departureStruct.line = departureJson["line"].as<String>();
            departureStruct.remainingTime = departureJson["in_minutes"];
            departureStruct.direction = departureJson["direction"].as<String>();
            departures.departures[index++] = departureStruct;
          } else {
            for(int i = 0; i < stringCount; i++){
            String directionJson = departureJson["direction"];
            String direction = directionArr[i];
            if(directionJson && directionJson.indexOf(direction) != -1){
             Serial.print("I was here");
             DepartureEntry departureStruct = DepartureEntry();
             departureStruct.line = fixUmlauts(departureJson["line"].as<String>());
             departureStruct.remainingTime = departureJson["in_minutes"];
             departureStruct.direction = fixUmlauts(departureJson["direction"].as<String>());
             departures.departures[index++] = departureStruct;
             break;
            }
          }
          }
          
        }
        Serial.println(doc.as<String>());
        Serial.println("-------------------------");
        for(DepartureEntry dp : departures.departures){
          Serial.println("line: " + dp.line);
          Serial.println("remainingTime: " + String(dp.remainingTime));
          Serial.println("direction: " + dp.direction);
          Serial.println("-------------------------");
        }
      } else {
         Serial.printf("GET failed: %d %s\n", httpResponseCode,
         http.errorToString(httpResponseCode).c_str());
      }
      http.end();
      
    } else {
      Serial.println("WiFi not connected");
    } 
    //Display logic
    tft.fillScreen(ST77XX_BLACK);
    for(int i = 0; i < DEPARTURE_LENGTH; i++){
      if(departures.departures[i].line.isEmpty()) break;
      printStop(i, departures.departures[i]);
    }
    

  }


}

void printStop(int row, const DepartureEntry &dep){
  tft.setTextColor(ST77XX_ORANGE);
  tft.fillRect(0,5+29*row,48, 29, ST77XX_BLACK);
  tft.setCursor(5, 5+29*row);
  tft.setTextSize(2);
  tft.print(dep.line);

  int16_t x1, y1;
  uint16_t w, h;
  
  tft.fillRect(48,5+29*row,128, 29, ST77XX_BLACK);
  String remainingTime = "now";
  if(dep.remainingTime != 0){
    remainingTime = String(dep.remainingTime) +"min";
  }
  tft.getTextBounds(remainingTime, 0, 5, &x1, &y1, &w, &h);
  tft.setCursor(128-(w+5), 5+29*row);
  tft.println(remainingTime);
  tft.setTextSize(1);
  tft.setCursor(5, 5+16+29*row);
  tft.print(dep.direction);
  tft.fillRect(0,8+5+16+29*row, 128, 8, ST77XX_BLACK);
  tft.drawLine(0, 5+25 +29* (row), 128, 5+25 + 29*(row), ST77XX_ORANGE);
} 
String fixUmlauts(String s) {
  s.replace("ä", "\x84");
  s.replace("ö", "\x94");
  s.replace("ü", "\x81");
  s.replace("Ä", "\x8E");
  s.replace("Ö", "\x99");
  s.replace("Ü", "\x9A");
  s.replace("ß", "\xE1");
  return s;
}