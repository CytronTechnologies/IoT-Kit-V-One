/*
  ESP32 publish telemetry data to VOne Cloud (Mailbox Notifications)
*/

#include <WiFi.h>
#include "VOneMqttClient.h"

//define device id
const char* InfraredSensor = "39bb64d2-610f-4ba1-90e1-3e711d1ac588";

//Used Pins
const int buttonPin = 4;      //Reset button
const int InfraredPin = 14;   //Right side Maker Port
const int ledPin = 2;         //Onboard LED

//Settings
const int DETECTED_STATE = LOW;            //sensor output when it sees an object
const unsigned long HOLD_TIME = 2000;      //ms object must stay to count as mail
const unsigned long REMOVE_TIME = 1000;    //ms mailbox must be clear to be empty
const unsigned long SEND_INTERVAL = 5000;  //ms between regular updates
const int MAIL_VALUE = 1;                 //same as THRESHOLD in Python

VOneMqttClient voneClient;

volatile bool resetRequested = false;
bool mailPresent = false;
bool waitForRemoval = false;   //true until old mail is removed after reset
bool lastDetected = false;
unsigned long changeTime = 0;
unsigned long lastSendTime = 0;
unsigned long lastResetTime = 0;

void IRAM_ATTR onButtonPress() {
  resetRequested = true;
}

void setup_wifi() {
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
}

void sendValue(int value) {
  voneClient.publishTelemetryData(InfraredSensor, "Obstacle", value);
  lastSendTime = millis();
}

void setup() {
  Serial.begin(115200);
  pinMode(InfraredPin, INPUT_PULLUP);
  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(ledPin, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(buttonPin), onButtonPress, FALLING);
  setup_wifi();
  voneClient.setup();
  lastSendTime = millis();
}

void loop() {
  if (!voneClient.connected()) {
    voneClient.reconnect();
    voneClient.publishDeviceStatusEvent(InfraredSensor, true);
  }
  voneClient.loop();

  unsigned long now = millis();
  bool detected = (digitalRead(InfraredPin) == DETECTED_STATE);

  if (detected != lastDetected) {
    lastDetected = detected;
    changeTime = now;
  }

  //Reset button
  if (resetRequested) {
    resetRequested = false;
    if (now - lastResetTime > 1000) {
      lastResetTime = now;
      waitForRemoval = mailPresent || detected;
      mailPresent = false;
      digitalWrite(ledPin, LOW);
      sendValue(-1);
      Serial.println("SYSTEM RESET");
    }
  }

  //Mail received
  if (detected && !mailPresent && !waitForRemoval && now - changeTime >= HOLD_TIME) {
    mailPresent = true;
    digitalWrite(ledPin, HIGH);
    sendValue(MAIL_VALUE);
    Serial.println("MAIL RECEIVED");
  }

  //Mail removed
  if (!detected && (mailPresent || waitForRemoval) && now - changeTime >= REMOVE_TIME) {
    mailPresent = false;
    waitForRemoval = false;
    digitalWrite(ledPin, LOW);
    sendValue(0);
    Serial.println("MAILBOX EMPTY");
  }

  //Regular update
  if (millis() - lastSendTime >= SEND_INTERVAL) {
    sendValue(mailPresent ? MAIL_VALUE : 0);
  }
}
