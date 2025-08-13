#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include <PubSubClient.h>

#include "credentials.h"
// #define WIFI_SSID           ""
// #define WIFI_PASSWORD       ""
// #define MQTT_SERVER         "mosquitto"
// #define MQTT_CLIENT_NAME    "decibel"
// #define MQTT_TOPIC_DB       "decibel/db"
// #define MQTT_TOPIC_IPADDR   "decibel/ipaddr"
// #define MQTT_TOPIC_MACADDR  "decibel/macaddr"

// SDA and SCL pins for the decibel meter module
#define I2C_SDA 4
#define I2C_SCL 5

// I2C address for the module
#define DBM_ADDR 0x48

// Device registers
#define DBM_REG_VERSION 0x00
#define DBM_REG_ID3 0x01
#define DBM_REG_ID2 0x02
#define DBM_REG_ID1 0x03
#define DBM_REG_ID0 0x04
#define DBM_REG_SCRATCH 0x05
#define DBM_REG_CONTROL 0x06
#define DBM_REG_TAVG_HIGH 0x07
#define DBM_REG_TAVG_LOW 0x08
#define DBM_REG_RESET 0x09
#define DBM_REG_DECIBEL 0x0A
#define DBM_REG_MIN 0x0B
#define DBM_REG_MAX 0x0C
#define DBM_REG_THR_MIN 0x0D
#define DBM_REG_THR_MAX 0x0E
#define DBM_REG_HISTORY_0 0x14
#define DBM_REG_HISTORY_99 0x77

#define DEBUG false    // debug to serial port
#define PUBLISH_RATE 4 // publishing rate in seconds

WiFiClient wifi;
PubSubClient mqtt(MQTT_SERVER, 1883, wifi);
TwoWire dbmeter = TwoWire();

// Function to read a register from decibel meter
uint8_t dbmeter_readreg(TwoWire *dev, uint8_t regaddr)
{
  dev->beginTransmission(DBM_ADDR);
  dev->write(regaddr);
  dev->endTransmission();
  dev->requestFrom(DBM_ADDR, 1);
  delay(10);
  return dev->read();
}

void setup()
{
  // Serial
  Serial.begin(115200);
  Serial.println("Setup");

  // WIFI
  WiFi.hostname(MQTT_CLIENT_NAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.waitForConnectResult() != WL_CONNECTED)
  {
    Serial.println("WifFi Connection Failed! Rebooting...");
    delay(5000);
    ESP.restart();
  }

  // mqtt ip/mac
  while (!mqtt.connected())
  {
    Serial.println("connecting MQTT...");
    if (!mqtt.connect(MQTT_CLIENT_NAME))
      delay(500);
  }
  Serial.println("MQTT connected");
  mqtt.publish(MQTT_TOPIC_IPADDR, WiFi.localIP().toString().c_str(), true);
  mqtt.publish(MQTT_TOPIC_MACADDR, WiFi.macAddress().c_str(), true);

  // Initialize I2C at 10kHz
  dbmeter.begin(I2C_SDA, I2C_SCL, DBM_ADDR);

  // Read version register
  uint8_t version = dbmeter_readreg(&dbmeter, DBM_REG_VERSION);
  Serial.printf("Version = 0x%02X\r\n", version);

  // Read ID registers
  uint8_t id[4];
  id[0] = dbmeter_readreg(&dbmeter, DBM_REG_ID3);
  id[1] = dbmeter_readreg(&dbmeter, DBM_REG_ID2);
  id[2] = dbmeter_readreg(&dbmeter, DBM_REG_ID1);
  id[3] = dbmeter_readreg(&dbmeter, DBM_REG_ID0);
  Serial.printf("Unique ID = %02X %02X %02X %02X\r\n", id[3], id[2], id[1], id[0]);

  Serial.println();
}

void loop()
{
  uint8_t db, dbmin, dbmax;
  String DBMjson;

  // Read decibel, min and max
  db = dbmeter_readreg(&dbmeter, DBM_REG_DECIBEL);
  if (db == 255)
    return;

  // dbmin = dbmeter_readreg(&dbmeter, DBM_REG_MIN);
  // dbmax = dbmeter_readreg(&dbmeter, DBM_REG_MAX);

  if (DEBUG)
  {
    // Serial.printf("dB reading = %03d \t [MIN: %03d \tMAX: %03d] \r\n", db, dbmin, dbmax);
    Serial.printf("dB reading = %03d\r\n", db);
  }

  // mqtt (re)connexion
  while (!mqtt.connected())
  {
    Serial.println("re-connecting MQTT");
    if (!mqtt.connect(MQTT_CLIENT_NAME))
      delay(500);
  }

  // publish to mqtt
  int result = mqtt.publish(MQTT_TOPIC_DB, String(db).c_str(), true);
  if (DEBUG)
  {
    Serial.print("mqtt publish result ");
    Serial.println(result);
  }

  // delay
  if (DEBUG)
  {
    Serial.print("waiting ");
    Serial.print(PUBLISH_RATE);
    Serial.println(" s");
  }
  delay(PUBLISH_RATE * 1e3);
}
