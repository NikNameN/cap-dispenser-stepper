// Диспенсер крышек с шаговым мотором
// STM32 (ядро STM32duino, Arduino IDE)
//
// Кратко: при включении мотор едет к концевику (PB6), затем отъезжает от него,
// пока не нажмут кнопку (PB8) — это исходное положение. Дальше каждое нажатие
// кнопки отъезжает ещё на MOVE_REV (3.8) оборота. Подробности — в README.md.

// --- Пины STM32 ---
const uint8_t PUL_PIN    = PB3;
const uint8_t DIR_PIN    = PB4;
const uint8_t ENA_PIN    = PB5;
const uint8_t LIMIT_PIN  = PB6;
const uint8_t BUTTON_PIN = PB8;


// ENA драйвера: LOW = мотор включён (удерживает момент), HIGH = мотор отпущен
const uint8_t ENA_ACTIVE_LEVEL = LOW;
const uint8_t ENA_OFF_LEVEL = HIGH;


// --- Параметры движения ---
const uint32_t STEPS_PER_REV = 1600;
const uint32_t HOME_SPEED_RPM = 450;
const uint32_t MOVE_SPEED_RPM = 300;


// Шаг выдачи: сколько оборотов отъезжать от исходного положения по одному нажатию кнопки
const float MOVE_REV = 3.8;
const uint32_t MAX_HOME_REV = 250;
const uint32_t MAX_TRAVEL_REV = 200;


// Уровни DIR: к концевику (исходное положение) и от концевика (в сторону выдачи)
const uint8_t DIR_TO_HOME = HIGH;
const uint8_t DIR_AWAY = LOW;


// --- Состояние ---
uint32_t positionSteps = 0;
bool homed = false;
bool waitForButtonRelease = false;

// Концевик и кнопка: INPUT_PULLUP, нажато = LOW (контакт замыкает пин на GND)
bool limitPressed() {
  return digitalRead(LIMIT_PIN) == LOW;
}

bool buttonPressed() {
  return digitalRead(BUTTON_PIN) == LOW;
}

// Включить драйвер (пауза 100 мкс — дать входам драйвера установиться)
void motorOn() {
  digitalWrite(ENA_PIN, ENA_ACTIVE_LEVEL);
  delayMicroseconds(100);
}

// Выключить драйвер (снять ток с обмоток)
void motorOff() {
  digitalWrite(ENA_PIN, ENA_OFF_LEVEL);
}

// Один шаг: импульс PUL 10 мкс HIGH, затем пауза до конца периода, заданного скоростью в об/мин
// Период шага, мкс = 60 000 000 / (шагов на оборот * об/мин)
void pulseStep(uint32_t rpm) {
  const uint32_t periodUs = 60000000UL / (STEPS_PER_REV * rpm);

  digitalWrite(PUL_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(PUL_PIN, LOW);

  if (periodUs > 10) {
    delayMicroseconds(periodUs - 10);
  }
}

// После нахождения концевика: ехать ОТ концевика, пока не нажмут кнопку
// (или пока не пройдено MAX_TRAVEL_REV оборотов). Так задаётся исходное положение выдачи.
void moveUntilButton() {
  motorOff();
  delay(10);

  digitalWrite(DIR_PIN, DIR_AWAY);
  delay(10);
  motorOn();

  const uint32_t maxSteps = MAX_TRAVEL_REV * STEPS_PER_REV;

  for (uint32_t i = 0; i < maxSteps; i++) {
    if (buttonPressed()) {
      motorOff();
      waitForButtonRelease = true;
      return;
    }

    pulseStep(MOVE_SPEED_RPM);
    positionSteps++;
  }

  motorOff();
}

// Поиск исходного положения: ехать К концевику, пока он не сработает
// (или пока не пройдено MAX_HOME_REV оборотов — тогда homing считается неудачным).
void homeMotor() {
  digitalWrite(DIR_PIN, DIR_TO_HOME);
  motorOn();
  delayMicroseconds(20);

  const uint32_t maxSteps = MAX_HOME_REV * STEPS_PER_REV;

  for (uint32_t i = 0; i < maxSteps; i++) {
    if (limitPressed()) {
      positionSteps = 0;
      homed = true;
      moveUntilButton();
      return;
    }

    pulseStep(HOME_SPEED_RPM);
  }

  homed = false;
  motorOff();
}

// Выдача: отъехать на MOVE_REV оборотов от концевика, но не дальше MAX_TRAVEL_REV
void moveAway() {
  if (!homed) return;

  const uint32_t maxSteps = MAX_TRAVEL_REV * STEPS_PER_REV;
  if (positionSteps >= maxSteps) return;

  uint32_t stepsToMove =
      uint32_t(MOVE_REV * STEPS_PER_REV + 0.5f);

  const uint32_t stepsRemaining = maxSteps - positionSteps;
  if (stepsToMove > stepsRemaining) {
    stepsToMove = stepsRemaining;
  }

  digitalWrite(DIR_PIN, DIR_AWAY);
  motorOn();
  delayMicroseconds(20);

  for (uint32_t i = 0; i < stepsToMove; i++) {
    pulseStep(MOVE_SPEED_RPM);
    positionSteps++;
  }

  motorOff();
}

// При старте: настроить пины, выключить мотор, пауза 300 мс, затем поиск исходного положения
void setup() {
  pinMode(PUL_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(ENA_PIN, OUTPUT);

  pinMode(LIMIT_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  digitalWrite(PUL_PIN, LOW);
  motorOff();

  delay(300);
  homeMotor();
}

// Основной цикл: одно нажатие кнопки = один шаг выдачи (MOVE_REV оборотов)
void loop() {
  static bool wasPressed = false;
  const bool pressed = buttonPressed();

  if (waitForButtonRelease) {
    if (!pressed) {
      delay(25);
      if (!buttonPressed()) {
        waitForButtonRelease = false;
      }
    }

    wasPressed = pressed;
    return;
  }

  if (pressed && !wasPressed && homed) {
    delay(25);
    if (buttonPressed()) {
      moveAway();
    }
  }

  wasPressed = buttonPressed();
}