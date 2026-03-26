#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ArduinoJson.h>
#include <esp_sleep.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

const char* mqtt_server = "vf67a773.ala.cn-hangzhou.emqxsl.cn";
const int mqtt_port   = 8883;
const char* mqtt_user = "greenhouse";
const char* mqtt_pass = "ZPnzinSibMDx9XT";

char node_id[20] = "Node1"; 
Preferences preferences;

#define USE_DEEP_SLEEP 1
const long interval = 30000;

#define ONE_WIRE_BUS 17
#define SOIL_MOISTURE_PIN 4
#define LCD_SDA 8
#define LCD_SCL 9

const int DRY_VALUE = 4095;
const int WET_VALUE = 900;

WiFiClientSecure espClient;
PubSubClient client(espClient);
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 28800, 3600000);
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
WiFiManager wifiManager;

unsigned long bootTime = 0;
float g_temp = 0;
float g_hum  = 0;

void reconnect() {
  int retries = 0;
  while (!client.connected()) {
    if (retries >= 5) {
      lcd.clear();
      lcd.setCursor(0, 0); lcd.print("MQTT fail");
      lcd.setCursor(0, 1); lcd.print("Restart");
      delay(1000);
      ESP.restart();
    }
    String clientId = String(node_id) + "-" + String(random(0xFFFF), HEX);
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      lcd.setCursor(0, 1); lcd.print("MQTT OK   ");
      break;
    }
    retries++;
    delay(1500);
  }
}

String getFormattedTime() {
  if (timeClient.update()) {
    time_t rawtime = timeClient.getEpochTime();
    struct tm* ti = localtime(&rawtime);
    if (ti) {
      char buf[32];
      snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
               ti->tm_year + 1900, ti->tm_mon + 1, ti->tm_mday,
               ti->tm_hour, ti->tm_min, ti->tm_sec);
      return String(buf);
    }
  }
  return String("Time sync failed");
}

float readSoilMoisture() {
  const int samples = 10;
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogRead(SOIL_MOISTURE_PIN);
    delay(25);
  }
  int raw = sum / samples;
  if (raw < 200 || raw > 4095) {
    return -1.0f;
  }
  float hum = (DRY_VALUE - raw) * 100.0 / (DRY_VALUE - WET_VALUE);
  hum = constrain(hum, 0.0f, 100.0f);
  return hum;
}

void updateLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  if (isnan(g_temp) || g_temp < -90) {
    lcd.print("--.-C");
  } else {
    lcd.print(g_temp, 1); lcd.print("C");
  }
  lcd.print(" ");
  lcd.print("H:");
  if (g_hum < 0 || g_hum > 100) {
    lcd.print("--.-%");
  } else {
    lcd.print(g_hum, 1); lcd.print("%");
  }

  lcd.setCursor(0, 1);
  lcd.print(node_id);
  int len = strlen(node_id);
  for (int i = 0; i < max(0, 6 - len); i++) lcd.print(" ");
  lcd.print(WiFi.status() == WL_CONNECTED ? " WiFiOK" : " NoWiFi");
}

void saveConfigToFlash() {
  preferences.begin("gh_config", false);
  preferences.putString("node_id", node_id);
  preferences.end();
  Serial.printf("✅ Config saved: NodeID=%s\n", node_id);
}

void loadConfigFromFlash() {
  preferences.begin("gh_config", false);
  String savedId = preferences.getString("node_id", "Node1");
  strncpy(node_id, savedId.c_str(), sizeof(node_id)-1);
  node_id[sizeof(node_id)-1] = '\0';
  preferences.end();
  Serial.printf("✅ Loaded from Flash: NodeID=%s\n", node_id);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n========== System Start ==========");

  Wire.begin(LCD_SDA, LCD_SCL);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Booting...");
  lcd.setCursor(0, 1); lcd.print("Greenhouse Node");
  delay(1000);

  loadConfigFromFlash();

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("ID:");
  lcd.print(node_id);
  lcd.setCursor(0, 1); lcd.print("WiFi config...");
  delay(1000);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  sensors.begin();
  if (sensors.getDeviceCount() == 0) {
    Serial.println("DS18B20 not found");
    lcd.clear();
    lcd.setCursor(0, 0); lcd.print("DS18B20 err");
    delay(1000);
  }

  WiFiManagerParameter custom_node_id("node_id", "Device Node ID (e.g. Node1)", node_id, sizeof(node_id));
  wifiManager.addParameter(&custom_node_id);
  wifiManager.setConfigPortalTimeout(180);
  wifiManager.setBreakAfterConfig(true);

  const char* ap_ssid = "GreenHouse_Config";
  const char* ap_pass = "12345678";

  if (!wifiManager.autoConnect(ap_ssid, ap_pass)) {
    Serial.println("WiFiManager autoConnect failed, reboot");
    ESP.restart();
  }

  String new_id = custom_node_id.getValue();
  if (new_id.length() > 0 && strcmp(node_id, new_id.c_str()) != 0) {
    new_id.toCharArray(node_id, sizeof(node_id));
    saveConfigToFlash();
  }

  Serial.printf("WiFi connected IP: %s\n", WiFi.localIP().toString().c_str());
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("IP:");
  lcd.print(WiFi.localIP());
  lcd.setCursor(0, 1); lcd.print("Node:");
  lcd.print(node_id);
  delay(1500);

  espClient.setInsecure();
  espClient.setTimeout(15);

  timeClient.begin();
  int retry = 0;
  while (!timeClient.update() && retry < 10) {
    timeClient.forceUpdate();
    delay(500);
    retry++;
  }
  if (retry >= 10) {
    Serial.println("NTP sync failed");
  } else {
    Serial.println("NTP OK");
  }

  client.setServer(mqtt_server, mqtt_port);

  sensors.requestTemperatures();
  g_temp = sensors.getTempCByIndex(0);
  if (g_temp == -127.0 || isnan(g_temp)) g_temp = 0;
  g_hum = readSoilMoisture();
  if (g_hum < 0) g_hum = 0;
  updateLCD();
  bootTime = millis();
  Serial.println("========== System Ready ==========");
}

void loop() {
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.equalsIgnoreCase("r")) {
      wifiManager.resetSettings();
      delay(500);
      ESP.restart();
    } else if (cmd.equalsIgnoreCase("factory")) {
      wifiManager.resetSettings();
      preferences.begin("gh_config", false);
      preferences.clear();
      preferences.end();
      delay(500);
      ESP.restart();
    } else if (cmd.startsWith("SETID:")) {
      String nid = cmd.substring(6);
      nid.trim();
      if (nid.length() > 0 && nid.length() < sizeof(node_id)) {
        nid.toCharArray(node_id, sizeof(node_id));
        saveConfigToFlash();
        delay(500);
        ESP.restart();
      }
    }
  }

  if (!client.connected()) reconnect();
  client.loop();

  g_hum = readSoilMoisture();
  sensors.requestTemperatures();
  g_temp = sensors.getTempCByIndex(0);
  if (g_temp == -127.0 || isnan(g_temp)) g_temp = 0;

  updateLCD();

  StaticJsonDocument<256> doc;
  doc["node_id"] = node_id;
  doc["temp"] = roundf(g_temp * 10) / 10.0;
  doc["hum"]  = roundf(g_hum * 10) / 10.0;
  doc["time"] = getFormattedTime();
  char out[256];
  serializeJson(doc, out);
  client.publish("greenhouse/soil/data", out);

  Serial.println("---------- Upload Data ----------");
  Serial.println(out);

  if (USE_DEEP_SLEEP) {
    uint64_t elapsed = millis() - bootTime;
    uint64_t sleep_ms = (interval > elapsed ? interval - elapsed : 1);
    sleep_ms = sleep_ms * 1000ULL;
    lcd.noBacklight();
    delay(50);
    esp_sleep_enable_timer_wakeup(sleep_ms);
    esp_deep_sleep_start();
  } else {
    delay(interval);
  }
}