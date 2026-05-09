// Required Libraries
#include &lt;PS4Controller.h&gt;
#include &lt;esp32-hal-ledc.h&gt;  // For LEDC PWM

// Pin Definitions
#define TRACTION_PWM_PIN 12      // PWM for traction motor speed
#define TRACTION_DIR_PIN1 13     // Direction pin 1 for traction
#define TRACTION_DIR_PIN2 14     // Direction pin 2 for traction
#define STEERING_PWM_PIN 25      // PWM for steering motor
#define STEERING_BRAKE_PIN 26    // Brake pin for steering
#define LEFT_TURN_PIN 27         // Left turn signal
#define RIGHT_TURN_PIN 32        // Right turn signal
#define BRAKE_LIGHT_PIN 33       // Brake light
#define HEADLIGHT_PIN 18         // Headlights
#define HIGH_BEAM_PIN 19         // High beam
#define MANUAL_INPUT_PIN 21      // External input for manual mode (e.g., PWM or digital)

// LEDC Configuration
#define LEDC_FREQ 5000           // PWM frequency
#define LEDC_RESOLUTION 8        // 8-bit resolution (0-255)
#define TRACTION_CHANNEL 0       // LEDC channel for traction
#define STEERING_CHANNEL 1       // LEDC channel for steering
#define HEADLIGHT_CHANNEL 2      // LEDC channel for headlights

// Constants
#define DEADZONE 10              // Joystick deadzone
#define MAX_SPEED 255            // Max PWM value
#define MANUAL_SPEED_FACTOR 0.5  // 50% speed in manual mode
#define TURN_BLINK_INTERVAL 500  // Turn signal blink interval in ms

// Global Variables
bool manualMode = false;
bool headlightsOn = false;
bool highBeamOn = false;
bool leftTurnOn = false;
bool rightTurnOn = false;
unsigned long lastTurnBlink = 0;
bool turnBlinkState = false;

// Function Prototypes
void readController();
void controlTraction();
void controlSteering();
void updateLights();
void handleManualMode();
void updateTurnSignals();

void setup() {
  Serial.begin(115200);

  // Configure LEDC channels
  ledcSetup(TRACTION_CHANNEL, LEDC_FREQ, LEDC_RESOLUTION);
  ledcAttachPin(TRACTION_PWM_PIN, TRACTION_CHANNEL);
  ledcSetup(STEERING_CHANNEL, LEDC_FREQ, LEDC_RESOLUTION);
  ledcAttachPin(STEERING_PWM_PIN, STEERING_CHANNEL);
  ledcSetup(HEADLIGHT_CHANNEL, LEDC_FREQ, LEDC_RESOLUTION);
  ledcAttachPin(HEADLIGHT_PIN, HEADLIGHT_CHANNEL);

  // Set pin modes
  pinMode(TRACTION_DIR_PIN1, OUTPUT);
  pinMode(TRACTION_DIR_PIN2, OUTPUT);
  pinMode(STEERING_BRAKE_PIN, OUTPUT);
  pinMode(LEFT_TURN_PIN, OUTPUT);
  pinMode(RIGHT_TURN_PIN, OUTPUT);
  pinMode(BRAKE_LIGHT_PIN, OUTPUT);
  pinMode(HIGH_BEAM_PIN, OUTPUT);
  pinMode(MANUAL_INPUT_PIN, INPUT);

  // Initialize PS4 controller
  PS4.begin("ESP32_Car_Controller");  // Replace with your MAC address if needed
  Serial.println("PS4 Controller initialized");

  // Set initial LED color
  PS4.setLed(0, 0, 255);  // Blue for normal mode
}

void loop() {
  if (PS4.isConnected()) {
    readController();
    handleManualMode();
    controlTraction();
    controlSteering();
    updateLights();
    updateTurnSignals();
  } else {
    // Safety fallback: Stop all motors if controller disconnects
    ledcWrite(TRACTION_CHANNEL, 0);
    digitalWrite(TRACTION_DIR_PIN1, LOW);
    digitalWrite(TRACTION_DIR_PIN2, LOW);
    ledcWrite(STEERING_CHANNEL, 0);
    digitalWrite(STEERING_BRAKE_PIN, HIGH);  // Activate brake
    Serial.println("Controller disconnected, stopping motors");
  }
  delay(10);  // Small delay for stability
}

// Read PS4 controller inputs
void readController() {
  // Toggle manual mode with Triangle button
  if (PS4.Triangle()) {
    manualMode = !manualMode;
    if (manualMode) {
      PS4.setLed(255, 255, 0);  // Yellow for manual mode
    } else {
      PS4.setLed(0, 0, 255);    // Blue for normal mode
    }
    delay(200);  // Debounce
  }

  // Toggle headlights with Square button
  if (PS4.Square()) {
    headlightsOn = !headlightsOn;
    delay(200);
  }

  // Toggle high beam with Circle button (only if headlights on)
  if (PS4.Circle() && headlightsOn) {
    highBeamOn = !highBeamOn;
    delay(200);
  }

  // Turn signals with L1/R1
  leftTurnOn = PS4.L1();
  rightTurnOn = PS4.R1();
}

// Control traction motor based on left stick Y-axis
void controlTraction() {
  int yValue = PS4.LStickY();  // -128 to 127
  int speed = 0;
  bool forward = true;

  if (abs(yValue) > DEADZONE) {
    speed = map(abs(yValue), DEADZONE, 127, 0, MAX_SPEED);
    if (manualMode) {
      speed *= MANUAL_SPEED_FACTOR;
    }
    speed = constrain(speed, 0, MAX_SPEED);
    forward = (yValue < 0);  // Negative for forward (adjust based on stick orientation)
  }

  // Set direction
  if (forward) {
    digitalWrite(TRACTION_DIR_PIN1, HIGH);
    digitalWrite(TRACTION_DIR_PIN2, LOW);
  } else {
    digitalWrite(TRACTION_DIR_PIN1, LOW);
    digitalWrite(TRACTION_DIR_PIN2, HIGH);
  }

  // Set PWM
  ledcWrite(TRACTION_CHANNEL, speed);

  // Debug
  Serial.printf("Traction: Y=%d, Speed=%d, Forward=%d\n", yValue, speed, forward);
}

// Control steering motor based on left stick X-axis
void controlSteering() {
  int xValue = PS4.LStickX();  // -128 to 127
  int steerPWM = 0;
  bool left = false;

  if (abs(xValue) > DEADZONE) {
    steerPWM = map(abs(xValue), DEADZONE, 127, 0, MAX_SPEED);
    left = (xValue < 0);  // Negative for left
    digitalWrite(STEERING_BRAKE_PIN, LOW);  // Release brake
  } else {
    digitalWrite(STEERING_BRAKE_PIN, HIGH);  // Activate brake when neutral
  }

  // For simplicity, assume PWM controls direction (adjust motor driver logic)
  ledcWrite(STEERING_CHANNEL, steerPWM);

  // Debug
  Serial.printf("Steering: X=%d, PWM=%d, Left=%d\n", xValue, steerPWM, left);
}

// Update lights: headlights, high beam, brake
void updateLights() {
  // Headlights
  if (headlightsOn) {
    ledcWrite(HEADLIGHT_CHANNEL, 255);  // Full brightness
  } else {
    ledcWrite(HEADLIGHT_CHANNEL, 0);
  }

  // High beam
  digitalWrite(HIGH_BEAM_PIN, highBeamOn && headlightsOn ? HIGH : LOW);

  // Brake light: On when traction is braking or steering brake active
  bool braking = (PS4.LStickY() > DEADZONE) || digitalRead(STEERING_BRAKE_PIN) == HIGH;  // Assuming positive Y for brake
  digitalWrite(BRAKE_LIGHT_PIN, braking ? HIGH : LOW);
}

// Handle manual mode: Reduce speed and accept external input
void handleManualMode() {
  if (manualMode) {
    // External input could override, but PS4 remains master
    // For example, read analog input and adjust speed further
    int extInput = analogRead(MANUAL_INPUT_PIN);  // If analog
    // Logic to integrate external input, e.g., further reduce speed
    // Placeholder: No specific logic provided, so keep as is
  }
}

// Update turn signals with non-blocking blink
void updateTurnSignals() {
  unsigned long currentMillis = millis();
  if (currentMillis - lastTurnBlink >= TURN_BLINK_INTERVAL) {
    turnBlinkState = !turnBlinkState;
    lastTurnBlink = currentMillis;
  }

  if (leftTurnOn && turnBlinkState) {
    digitalWrite(LEFT_TURN_PIN, HIGH);
  } else {
    digitalWrite(LEFT_TURN_PIN, LOW);
  }

  if (rightTurnOn && turnBlinkState) {
    digitalWrite(RIGHT_TURN_PIN, HIGH);
  } else {
    digitalWrite(RIGHT_TURN_PIN, LOW);
  }
}