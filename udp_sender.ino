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
unsigned long int vocRawReadId = 1;

void setup() {
  Wire.begin();

#if ENABLE_DEBUG
  Serial.begin(115200);
  while (!Serial) {
      ;
  }
#endif

  LOGLN(F("Initializing Ethernet..."));

  scanI2CBus();

  // Try to configure using DHCP (dynamic IP allocation)
  // if (Ethernet.begin(mac) == 0) {
  //   LOGLN("Failed to configure Ethernet using DHCP, falling back to static IP.");
  //   Ethernet.begin(mac, ip);
  // }

  bool avail = BH1750.begin(BH1750_TO_GROUND);// init the sensor with address pin connetcted to ground
                                              // result (bool) wil be be "false" if no sensor found
  if (!avail) {
    LOGLN(F("No BH1750 sensor found!"));                                
  }

  if (! sgp.begin()){
    LOGLN("Sensor not found :(");
    while (1);
  }

  Ethernet.init(10);
  Ethernet.begin(mac, ip, dnsServer, gateway, subnet);

  // Start the UDP socket
  Udp.begin(localPort);

  LOG(F("Arduino IP address: "));
  LOGLN(Ethernet.localIP());

  if (!htu.begin()) {
    LOGLN(F("HTU21D not found!"));
    while (1);
  }

  LOGLN(F("HTU21D initialized."));
}

void loop() {
  // Service networking continuously
  Ethernet.maintain();

  // Send UDP every five seconds
  if (millis() - lastSent >= 5000) {
    lastSent = millis();  // Reset the five-second timer

    char messageBuffer[50];

    float cTemp_HTU21D = htu.readTemperature();
    float humidity_HTU21D = htu.readHumidity();

    BH1750.start();   //starts a measurement
    float lux_BH1750 = BH1750.getLux();  //  waits until a conversion finished
  
    float voc_SGP40 = sgp.measureRaw();

    float fTemp_HTU21D = convertCelsiusToFarenheit(cTemp_HTU21D);

// Log readings
    LOGLN(F("HTU21D Humidity:"));
    LOGLN(humidity_HTU21D);

    LOGLN(F("HTU21D Temp F:"));
    LOGLN(fTemp_HTU21D);

    LOGLN("BH1750 Lux:");
    LOGLN(lux_BH1750);

    LOG("SGP40 VOC: ");
    LOGLN(voc_SGP40);

    sendReading(
        temperatureReadId++,
        "HTU21D_READ", "temp_f", fTemp_HTU21D
    );

    sendReading(
        humidityReadId++,
        "HTU21D_READ", "humidity", humidity_HTU21D
    );

    sendReading(
        luxReadId++,
        "BH1750_READ", "lux", lux_BH1750
    );

    sendReading(
        vocRawReadId++,
        "SGP40_READ", "voc_raw", voc_SGP40
    );
  }

  delay(5);
}

float convertCelsiusToFarenheit(float tempC) {
  return tempC * 9/5 + 32;
}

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

    Udp.beginPacket(targetIP, targetPort);
    Udp.write(messageBuffer);

    return Udp.endPacket() == 1;
}