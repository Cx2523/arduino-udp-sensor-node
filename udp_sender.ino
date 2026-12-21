#include <SPI.h>
#include <EthernetENC.h>
#include <EthernetUdp.h>
#include <stdio.h>
#include <string.h>
#include <Wire.h>
#include <Adafruit_HTU21DF.h>
#include <hp_BH1750.h>
#include "Adafruit_SGP40.h"
#include <avr/pgmspace.h>
#include "NetworkConfig.h"
#include "Debug.h"

EthernetUDP Udp;

Adafruit_HTU21DF htu = Adafruit_HTU21DF();

hp_BH1750 BH1750;

Adafruit_SGP40 sgp;

unsigned long lastSent = 0;

const int tempSensorPin = A0;

unsigned long int humidityReadId = 1;
unsigned long int temperatureReadId = 1;
unsigned long int luxReadId = 1;
unsigned long int vocIndexReadId = 1;

const unsigned long SGP40_INTERVAL_MS = 1000;
const unsigned long SENSOR_INTERVAL_MS = 5000;

unsigned long lastSgpRead = 0;
unsigned long lastSensorRead = 0;

float temperatureC = 25.0;
float humidity = 50.0;
float lux = 0;

int32_t vocIndex = 0;

void setup() {

#if ENABLE_DEBUG
  Serial.begin(115200);
  while (!Serial) {
      ;
  }
#endif

  Wire.begin();

#if ENABLE_I2C_SCAN
  scanI2CBus();
#endif

  // Try to configure using DHCP (dynamic IP allocation)
  // if (Ethernet.begin(mac) == 0) {
  //   LOGLN("Failed to configure Ethernet using DHCP, falling back to static IP.");
  //   Ethernet.begin(mac, ip);
  // }

  LOGLN(F("Initializing Ethernet..."));
  Ethernet.init(10);
  Ethernet.begin(mac, ip, dnsServer, gateway, subnet);

  // Start the UDP socket
  Udp.begin(localPort);

  LOG(F("Arduino IP address: "));
  LOGLN(Ethernet.localIP());

  bool avail = BH1750.begin(BH1750_TO_GROUND);// init the sensor with address pin connetcted to ground
                                              // result (bool) wil be be "false" if no sensor found
  if (!avail) {
    LOGLN(F("BH1750 not found!"));                                
  }

  if (!sgp.begin()){
    LOGLN("SGP40 not found");
    while (1);
  }

  if (!htu.begin()) {
    LOGLN(F("HTU21D not found"));
    while (1);
  }
}

void loop() {
  // Service networking continuously
  Ethernet.maintain();

  unsigned long now = millis();

  if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = now;

    temperatureC = htu.readTemperature();
    humidity = htu.readHumidity();

    BH1750.start();
    lux = BH1750.getLux();
  }

  if (now - lastSgpRead >= SGP40_INTERVAL_MS) {
    lastSgpRead = now;

    vocIndex = sgp.measureVocIndex(
        temperatureC,
        humidity
    );
  }

  // Send UDP every five seconds
  if (now - lastSent >= 5000) {
    lastSent = now;  // Reset the five-second timer

    float temperatureF = convertCelsiusToFarenheit(temperatureC);

// send readings as udp message
    sendReading(
        temperatureReadId++,
        "HTU21D_READ", "temp_f", temperatureF
    );

    sendReading(
        humidityReadId++,
        "HTU21D_READ", "humidity", humidity
    );

    sendReading(
        luxReadId++,
        "BH1750_READ", "lux", lux
    );

    if (vocIndex > 0) {
      sendReading(
        vocIndexReadId++,
        "SGP40_READ", "voc_index", vocIndex
      );
    }
  }

  delay(5);
}

float convertCelsiusToFarenheit(float tempC) {
  return tempC * 9/5 + 32;
}

#if ENABLE_I2C_SCAN
void scanI2CBus() {
    LOGLN(F("Scanning I2C bus..."));

    for (byte address = 8; address < 120; address++) {
        Wire.beginTransmission(address);

        if (Wire.endTransmission() == 0) {
            LOG(F("Device found at 0x"));
            LOGLN(address, HEX);
        }
    }

    LOGLN(F("Scan complete."));
}
#endif

bool sendReading(
    unsigned long readId,
    const char* source,
    const char* metric,
    float value
) {
    char messageBuffer[64];

    snprintf_P(
        messageBuffer,
        sizeof(messageBuffer),
        PSTR("V1|node-%u|%lu|%s|%s|"),
        nodeIpLastOctet,
        readId,
        source,
        metric
    );

    dtostrf(value, 0, 2,
        messageBuffer + strlen(messageBuffer));

    LOGLN(messageBuffer);

    Udp.beginPacket(targetIP, targetPort);
    Udp.write(messageBuffer);

    return Udp.endPacket() == 1;
}