// Reaction-time game for the Arduino Uno.
// Button: D2 to GND (INPUT_PULLUP). LEDs: red D3, yellow D4, green D5.
// Seven-segment display segments A-G: D6-D12 through 1 kOhm resistors.
// Common-cathode digit selects: DIG1=D13, DIG2=A0, DIG3=A1, DIG4=A2.

const byte BUTTON_PIN = 2;
const byte RED_PIN = 3;
const byte YELLOW_PIN = 4;
const byte GREEN_PIN = 5;

const byte SEGMENT_PINS[7] = {6, 7, 8, 9, 10, 11, 12}; // A, B, C, D, E, F, G
const byte DIGIT_PINS[4] = {13, A0, A1, A2};

// Bit 0 is segment A, through bit 6 for segment G; 1 means illuminated.
const byte DIGIT_SEGMENTS[10] = {
  0b00111111, // 0
  0b00000110, // 1
  0b01011011, // 2
  0b01001111, // 3
  0b01100110, // 4
  0b01101101, // 5
  0b01111101, // 6
  0b00000111, // 7
  0b01111111, // 8
  0b01101111  // 9
};

enum GameState { READY, COUNTDOWN, REACTING, RESULT };
GameState state = READY;

unsigned long countdownStarted = 0;
unsigned long countdownDuration = 0;
unsigned long reactionStarted = 0;
unsigned long reactionTimeMs = 0;
unsigned long lastButtonSample = 0;
unsigned long buttonChangeAt = 0;
bool buttonStable = HIGH;
bool buttonCandidate = HIGH;
bool reactionArmed = false;

unsigned int displayValue = 0; // elapsed time in centiseconds (hundredths of a second)
byte displayDigit = 0;

/*
@brief Sets the red, yellow, and green indicator LEDs.
@param red true to turn on the red LED
@param yellow true to turn on the yellow LED
@param green true to turn on the green LED
*/
void setLeds(bool red, bool yellow, bool green) {
  digitalWrite(RED_PIN, red ? HIGH : LOW);
  digitalWrite(YELLOW_PIN, yellow ? HIGH : LOW);
  digitalWrite(GREEN_PIN, green ? HIGH : LOW);
}

/*
@brief Starts a new round with a random countdown.
*/
void beginRound() {
  // The first press starts the round; it must be released before it can stop it.
  reactionArmed = false;
  countdownDuration = (unsigned long)random(0, 10001); // inclusive 0 to 10 seconds
  countdownStarted = millis();
  displayValue = 0;
  state = COUNTDOWN;
  setLeds(true, true, false);
}

/*
@brief Stops the reaction timer and stores the result for display.
*/
void finishRound() {
  reactionTimeMs = millis() - reactionStarted;
  unsigned long centiseconds = reactionTimeMs / 10UL;
  if (centiseconds > 9999UL) centiseconds = 9999UL;
  displayValue = (unsigned int)centiseconds;
  state = RESULT;
  setLeds(true, false, false);
}

/*
@brief Samples and debounces the button, then updates the game state.
@param now the current time in milliseconds
*/
void updateButton(unsigned long now) {
  if (now - lastButtonSample < 2UL) return;
  lastButtonSample = now;

  bool reading = digitalRead(BUTTON_PIN);
  if (reading != buttonCandidate) {
    buttonCandidate = reading;
    buttonChangeAt = now;
  }

  if (buttonCandidate != buttonStable && now - buttonChangeAt >= 25UL) {
    buttonStable = buttonCandidate;
    if (buttonStable == LOW) { // debounced press
      if (state == READY || state == RESULT) {
        beginRound();
      } else if (state == REACTING && reactionArmed) {
        finishRound();
      }
    } else if (state == COUNTDOWN || state == REACTING) {
      // A held start button cannot count as a reaction; require release first.
      reactionArmed = true;
    }
  }
}

/*
@brief Refreshes one digit of the four-digit seven-segment display.
*/
void refreshDisplay() {
  // Turn every digit off before changing segment lines (common cathode: LOW selects).
  for (byte i = 0; i < 4; ++i) digitalWrite(DIGIT_PINS[i], HIGH);

  byte divisor = (displayDigit == 0) ? 1000 :
                 (displayDigit == 1) ? 100 :
                 (displayDigit == 2) ? 10 : 1;
  byte numeral = (displayValue / divisor) % 10;
  byte mask = DIGIT_SEGMENTS[numeral];
  for (byte segment = 0; segment < 7; ++segment) {
    digitalWrite(SEGMENT_PINS[segment], (mask & (1 << segment)) ? HIGH : LOW);
  }

  digitalWrite(DIGIT_PINS[displayDigit], LOW);
  displayDigit = (displayDigit + 1) & 0x03;
  delayMicroseconds(1000);
}

/*
@brief Configures pins, seeds the random generator, and initializes the game.
*/
void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(RED_PIN, OUTPUT);
  pinMode(YELLOW_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  for (byte i = 0; i < 7; ++i) pinMode(SEGMENT_PINS[i], OUTPUT);
  for (byte i = 0; i < 4; ++i) {
    pinMode(DIGIT_PINS[i], OUTPUT);
    digitalWrite(DIGIT_PINS[i], HIGH); // all digits off
  }

  // Seed from the unconnected analog input and startup timing for varied waits.
  randomSeed(analogRead(A3) ^ micros());
  setLeds(true, false, false);
}

/*
@brief Runs the game state machine and refreshes the display continuously.
*/
void loop() {
  unsigned long now = millis();
  updateButton(now);

  if (state == COUNTDOWN) {
    if (buttonStable == HIGH) reactionArmed = true;
    if (now - countdownStarted >= countdownDuration) {
      state = REACTING;
      reactionStarted = now;
      displayValue = 0;
      setLeds(false, false, true);
    }
  } else if (state == REACTING) {
    unsigned long elapsed = now - reactionStarted;
    unsigned long centiseconds = elapsed / 10UL;
    if (centiseconds > 9999UL) centiseconds = 9999UL;
    displayValue = (unsigned int)centiseconds;
  }

  refreshDisplay();
}
