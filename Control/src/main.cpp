#include <Arduino.h>
#define TXD1 19
#define RXD1 21

#define START_PIN  32
#define STOP_PIN  33

int button_state = 0;
int button_state1 = 0;
unsigned long timePing = 0;
unsigned long lastAttempt = 0;
char incomingByte;

enum CommunicationStatusControl {
    COMMUNICATION_LOST_CONTROL,
    COMMUNICATION_ESTABLISHED_CONTROL,
    COMMUNICATION_PENDING_CONTROL,
};

CommunicationStatusControl communicationChannelInitializationControl()
{
  if (Serial1.available()) 
  {
    incomingByte = Serial.read();
    if (incomingByte == 'O')
    {
      return COMMUNICATION_ESTABLISHED_CONTROL;
    }
    else
    {
      if (millis() - lastAttempt >= 500) 
      {
        lastAttempt = millis();
        return COMMUNICATION_LOST_CONTROL;
      }
    }
  }
  else
  {
    if (millis() - lastAttempt >= 500) 
    {
      lastAttempt = millis();
      return COMMUNICATION_LOST_CONTROL;
    }
  }

  return COMMUNICATION_PENDING_CONTROL;
}

void setup()
{
  Serial.begin(115200);
  Serial1.begin(9600, SERIAL_8N1, RXD1, TXD1);
  analogSetAttenuation(ADC_11db);
  pinMode(START_PIN, INPUT_PULLUP);
  pinMode(STOP_PIN, INPUT_PULLUP);
}

void loop()
{
  if (millis() - timePing == 100)
  {
    Serial.println('O');
  }
  timePing = millis();
}