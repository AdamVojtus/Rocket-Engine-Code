#include <Arduino.h>
#define TXD1 17
#define RXD1 16

int button_state = 0;
int button_state1 = 0;
unsigned long timePing = 0;
unsigned long lastAttempt = 0;
int incomingByte;
const uint32_t DEBOUNCE_MS = 20;

struct Button {
  uint8_t pin;
  bool stable = HIGH;      // prijatý (čistý) stav, INPUT_PULLUP: HIGH = nestlačené
  bool lastRaw = HIGH;     // posledné surové čítanie
  uint32_t changedAt = 0;  // kedy sa surové čítanie naposledy zmenilo

  explicit Button(uint8_t pin) : pin(pin) {}
};

Button btnStart{ 33 };   // pin 33
Button btnAbort{ 25 };   // pin 25

bool buttonPressed(Button &b, uint32_t now) {
  bool raw = digitalRead(b.pin);
  if (raw != b.lastRaw) {
    b.lastRaw = raw;
    b.changedAt = now;
  }
  if ((now - b.changedAt) >= DEBOUNCE_MS && raw != b.stable) {
    b.stable = raw;
    return b.stable == LOW;
  }
  return false;
}

enum CommunicationStatusControl {
    COMMUNICATION_LOST_CONTROL,
    COMMUNICATION_ESTABLISHED_CONTROL,
    COMMUNICATION_PENDING_CONTROL,
};

CommunicationStatusControl communicationChannelInitializationControl()
{
  if (Serial1.available()) 
  {
    incomingByte = Serial1.read();
    if (incomingByte == 1)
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
  Serial1.begin(115200, SERIAL_8N1, RXD1, TXD1);
  analogSetAttenuation(ADC_11db);
  pinMode(btnStart.pin, INPUT_PULLUP);
  pinMode(btnAbort.pin, INPUT_PULLUP);

  communicationChannelInitializationControl();
}

void loop()
{
  uint32_t now = millis();

  if (now - timePing >= 100)
  {
    timePing = now;
    Serial.println(1);
  }

  if (buttonPressed(btnStart, now)) 
  {
    Serial1.print(2);
  }
  if (buttonPressed(btnAbort, now)) 
  {
    Serial1.print(3);
  }
}