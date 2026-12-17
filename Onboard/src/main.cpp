#include <Arduino.h>
#include <HX711.h>
TaskHandle_t CriticalTask;
HX711 scale;

constexpr int TC_CLK_PIN = 5;
constexpr int TC_CS_PIN = 4;
constexpr int TC_DO_PIN = 2;
const int minThreshold = 5;    // gnd
const int maxThreshold = 1018; // vcc
const float V_MIN = 0.33f;          // Voltage at minimum pressure (V)
const float V_MAX = 2.97f;          // Voltage at maximum pressure (V)
const float P_MIN_PA = 0.0f;        // Minimum pressure in Pascals
const float P_MAX_PA = 1000000.0f;  // Maximum pressure in Pascals (10 bar = 1,00
const int countOfStampsForConfirmation = 2;
unsigned long lastAttempt = 0;
unsigned long lastHeartbeatMs = 0;
unsigned long timePast = 0;
unsigned long timePastCombustion = 0;
unsigned long timeSinceIngnition = 0;
int incomingByte;
int buttonStandpoint;
bool abortActivated = false;
bool thrustIsActive = true;
bool pressureGrowth = false;
bool combustionPressureGrwoth = false;
bool pressureCombOk = false;
bool pressureOk = false;
bool forceOk = false;
bool commOk = false;
bool batteryOk = false;

#define TXD1 16
#define RXD1 17
#define DOUT 21
#define CLK  22
#define PIN_BATTERY 35
#define VALVE1 25
#define VALVE2 26
#define IGNITER 13

enum FlightState {
    STATE_IDLE,
    STATE_ARMED,
    STATE_IGNITION,
    STATE_BURN,
    STATE_ABORT
};

enum PressureCombustionSensorStatus {
    SENSOR_OK_COMBUSTION_BAROMETER,
    SENSOR_DISCONNECTED_COMBUSTION_BAROMETER,
    SENSOR_OVERFLOW_COMBUSTION_BAROMETER,
};

enum ForceSensorStatus {
    SENSOR_OK_NEWTONMETER,
    SENSOR_UNFUNCTIONAL_NEWTONMETER,
};

enum PressureSensorStatus {
    SENSOR_OK_BAROMETER,
    SENSOR_DISCONNECTED_BAROMETER,
    SENSOR_OVERFLOW_BAROMETER,
};

enum CommunicationStatus {
    COMMUNICATION_LOST,
    COMMUNICATION_ESTABLISHED,
    COMMUNICATION_PENDING,
};

enum BatteryStatus {
    BATTERY_OK,
    BATTERY_LOW,
};

struct telemetryData 
  {
    float pressureRaw;
    float pressureVoltage;
    float pressure;
    float thrust;
    float combustionPressureRaw;
    float combustionPressureVoltage;
    float combustionPressure;
    float batteryVoltage;
    uint32_t rawVoltage;
    float batteryPercentage;
  };

telemetryData currentData;

FlightState currentState = STATE_IDLE;
CommunicationStatus currentStatus = COMMUNICATION_PENDING;

telemetryData sendTelemetry()
{
  currentData.pressureRaw = analogRead(36);
  currentData.pressureVoltage = (currentData.pressureRaw / 4095.0f) * 3.3f;
  currentData.pressure = ((currentData.pressureVoltage - V_MIN) / (V_MAX - V_MIN)) * (P_MAX_PA - P_MIN_PA) + P_MIN_PA;
  if (thrustIsActive != false) currentData.thrust = scale.get_units(4);
  currentData.combustionPressureRaw = analogRead(34);
  currentData.combustionPressureVoltage = (currentData.combustionPressureRaw / 4095.0f) * 3.3f;
  currentData.combustionPressure = ((currentData.combustionPressureVoltage - V_MIN) / (V_MAX - V_MIN)) * (P_MAX_PA - P_MIN_PA) + P_MIN_PA;
  currentData.rawVoltage = analogReadMilliVolts(PIN_BATTERY);
  currentData.batteryVoltage = (currentData.rawVoltage / 1000.0) * 1.27;
  currentData.batteryPercentage  = (currentData.batteryVoltage - 3.0) / (4.2 - 3.0) * 100.0;
  currentData.batteryPercentage = constrain(currentData.batteryPercentage, 0, 100);

  return currentData;
}

PressureCombustionSensorStatus combustionPressureSensorInitialization()
{
  if (currentData.combustionPressureRaw < 200 ) return SENSOR_DISCONNECTED_COMBUSTION_BAROMETER;
  if (currentData.combustionPressureRaw > 4090) return SENSOR_OVERFLOW_COMBUSTION_BAROMETER;
  else 
  {
    pressureCombOk = true;
    return SENSOR_OK_COMBUSTION_BAROMETER;
  }
}

PressureSensorStatus pressureSensorInitialization()
{
  if (currentData.pressureRaw < 200) return SENSOR_DISCONNECTED_BAROMETER;
  if (currentData.pressureRaw > 4090) return SENSOR_OVERFLOW_BAROMETER;
  else 
  {
    pressureOk = true;
    return SENSOR_OK_BAROMETER;
  }
}

ForceSensorStatus forceSensorStatusInitialization()
{
  currentData = sendTelemetry();

  if (scale.is_ready())
  {
    forceOk = true;
    return SENSOR_OK_NEWTONMETER;
  }
  else 
  {
    return SENSOR_UNFUNCTIONAL_NEWTONMETER;
  }
}

CommunicationStatus communicationChannelInitialization()
{
  Serial1.println(1);

  if (Serial1.available()) 
  {
    incomingByte = Serial1.read();
    if (incomingByte == 1)
    {
      commOk = true;
      return COMMUNICATION_ESTABLISHED;
    }
    else
    {
      if (millis() - lastAttempt >= 500) 
      {
        lastAttempt = millis();
        return COMMUNICATION_LOST;
      }

      lastAttempt = 0;
    }
  }
  else
  {
    if (millis() - lastAttempt >= 500) 
    {
      lastAttempt = millis();
      return COMMUNICATION_LOST;
    }

    lastAttempt = 0;
  }

  return COMMUNICATION_PENDING;
}

BatteryStatus batteryStatusInitialization()
{
  if (currentData.batteryPercentage >= 80)
  {
    batteryOk = true;
    return BATTERY_OK;
  }
  else return BATTERY_LOW;
}

FlightState checkInitialization()
{
  if (pressureCombOk == true && pressureOk == true && forceOk == true && commOk == true && batteryOk == true)
  {
    currentState = STATE_ARMED;
    return STATE_ARMED;
  }

  return STATE_IDLE;
}

void openValve()
{
  digitalWrite(VALVE1, HIGH);
  digitalWrite(VALVE2, HIGH);
}

void closeValve()
{
  digitalWrite(VALVE1, LOW);
  digitalWrite(VALVE2, LOW);
}

void ignite()
{
  if (currentState == STATE_ARMED)
  {
    currentState = STATE_IGNITION;
    openValve();
    digitalWrite(IGNITER, HIGH);
    timeSinceIngnition = millis();
    if (millis() - timeSinceIngnition >= 1000)
    {
      currentState = STATE_BURN;
    }
  }
}

void stop()
{
  closeValve();
  digitalWrite(IGNITER, LOW);
  lastAttempt = 0;
  abortActivated = true;
}

void loopCritical(void * pvParameters) {
  for (;;) {
    buttonStandpoint = Serial.read();
    if (buttonStandpoint == 2)
    {
      ignite();
    }
    else if (buttonStandpoint == 3)
    {
      stop();
    }

    currentData = sendTelemetry();

    if (currentData.combustionPressure >= 1100000)
    {
      if (!combustionPressureGrwoth)
      {
        timePastCombustion = millis();
        combustionPressureGrwoth = true;
      }

      if (millis() - timePastCombustion >= 30 && currentData.combustionPressure >= 1220000)
      { 
        stop();
        combustionPressureGrwoth = false;
      }
    }
    else combustionPressureGrwoth = false;

    if (currentData.pressure >= 240000)
    {
      if (!pressureGrowth)
      {
        timePast = millis();
        pressureGrowth = true;
      }

      if (millis() - timePast >= 30 && currentData.pressure >= 2.4)
      {
        stop();
        pressureGrowth = false;
      }
    }

    incomingByte = Serial1.read();
    if (incomingByte == 1)
    {
      lastHeartbeatMs = millis();

      if (millis() - lastHeartbeatMs >= 500)
      {
        stop();
      }
    }

    if (millis() - timeSinceIngnition >= 30000)
    {
      stop();
    }

    if (abortActivated == true)
    {
      currentState = STATE_ABORT;
    }

    if (incomingByte == 1)
    {
      lastHeartbeatMs = millis();

      if (millis() - lastHeartbeatMs >= 500)
      {
        currentStatus = COMMUNICATION_LOST;
      }
    }
    else currentStatus = COMMUNICATION_ESTABLISHED;

    vTaskDelay(5 / portTICK_PERIOD_MS); 
  }
}


void setup() {
  Serial.begin(115200);
  Serial1.begin(9600, SERIAL_8N1, RXD1, TXD1);
  analogSetAttenuation(ADC_11db);
  scale.begin(DOUT, CLK);
  scale.set_scale(2280.f);
  scale.tare();
  pinMode(VALVE1, OUTPUT);
  pinMode(VALVE2, OUTPUT);
  pinMode(IGNITER, OUTPUT);
  digitalWrite(VALVE1, LOW);
  digitalWrite(VALVE2, LOW);
  digitalWrite(IGNITER, LOW);

  xTaskCreatePinnedToCore(
        loopCritical,
        "CommsTask",
        10000,
        NULL,
        1,
        &CriticalTask,
        0
  );
}

void loop() {
  //vTaskDelay(10 / portTICK_PERIOD_MS);
}

