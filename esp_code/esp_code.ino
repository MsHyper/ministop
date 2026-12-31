#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h> 
#include <Preferences.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <UrlEncode.h>

#define DEPARTURE_LENGTH 10

const String serverName = "https://infranode.dev/api/v1/live/frankfurt-am-main/departures";

Preferences prefs;
// default value
String station = "Frankfurt am Main Hauptbahnhof";
String directions = ""; 
String directionArr[20];
int stringCount = 0;

const int apiRequestInterval = 30000;
unsigned long lastRequest = 0;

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
  // Start of serial communicatoin
  Serial.begin(115200);
  Serial.println("--- Starting ESP32 ---");

  // Loading saved values
  prefs.begin("ministop", false);
  String saved_station = prefs.getString("station", "");
  String saved_directions = prefs.getString("directions", "");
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
  bool res;
  res = wm.autoConnect("ESP32_Config_AP", "pizza4tre");
  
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
      prefs.begin("my-app", false);
      prefs.putString("web", station);
      prefs.putString("token", directions);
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

}

void loop() {
  unsigned long currentTime = millis();
  if(currentTime >= apiRequestInterval + lastRequest){
    if(WiFi.status() == WL_CONNECTED){
      HTTPClient http;
      String serverPath = serverName + "?station=" + urlEncode(station);

      http.begin(serverPath.c_str());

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
            departureStruct.remainingTime = departureJson["remainingTime"];
            departureStruct.direction = departureJson["direction"].as<String>();
            departures.departures[index++] = departureStruct;
          } else {
            for(int i = 0; i < stringCount; i++){
            String directionJson = departureJson["direction"];
            String direction = directionArr[i];
            if(directionJson && directionJson.indexOf(direction) != -1){
             Serial.print("I was here");
             DepartureEntry departureStruct = DepartureEntry();
             departureStruct.line = departureJson["line"].as<String>();
             departureStruct.remainingTime = departureJson["remainingTime"];
             departureStruct.direction = departureJson["direction"].as<String>();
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
        // Here error Handling
      }
      http.end();
      
    } else {
      // display fail on screen
    }
    //Display logic

  }

}
