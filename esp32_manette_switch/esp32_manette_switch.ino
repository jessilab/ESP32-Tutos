#include <Bluepad32.h>
#include <ESP32Servo.h>

Servo servo;
const int servoPin = 18;

GamepadPtr gamepad = nullptr;

void onConnect(GamepadPtr switchController) {
  gamepad = switchController;
  Serial.println("connected");
}

void onDisconnect(GamepadPtr switchController) {
  gamepad = nullptr;
  Serial.println("disconnected");
}

void setup() {
  Serial.begin(115200);

  BP32.setup(&onConnect, &onDisconnect);
  BP32.forgetBluetoothKeys();

  servo.attach(servoPin);
  servo.write(90);
}

void loop() {
  BP32.update();

  if (gamepad && gamepad->isConnected()) {
    int joystickX = gamepad->axisX();
    int angle = map(joystickX, -512, 512, 0, 180);
    angle = constrain(angle, 0, 180);
    servo.write(angle);
  }

  delay(10);
}
