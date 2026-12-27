// Calibración de los 8 servos, con el robot en el aire.
// Monitor serie a 9600 baudios, con "Nueva línea". Escribe:
//
//   3        elige el canal 3 (0 a 7) y lo lleva al reposo
//   +20 -20  lo mueve 20 grados reales desde el reposo
//   a15      corrige el reposo de ese canal 15 us (a-15 hacia el otro lado)
//   i        invierte el sentido de ese canal
//   x        deja libres todos los servos
//   t        imprime las tablas para robot_araña.ino
//
// Con +20: el pie de una cadera debe ir hacia ADELANTE, el de una rodilla hacia
// ARRIBA. Si va al revés, escribe i.

#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);

#define REPOSO_US     1221
#define US_POR_GRADO  10.3
#define SERVO_FREQ    50

// Los mismos canales que en robot_araña.ino: FR, FL, BR, BL
const uint8_t CADERA[4]  = {0, 1, 2, 3};
const uint8_t RODILLA[4] = {5, 4, 6, 7};

int8_t sentido[8] = {1, -1, 1, 1, 1, 1, 1, 1};   // por canal, FL_HIP (1) al revés
int    ajuste[8]  = {0, 0, 0, 0, 0, 0, 0, 0};
int    canal = 0;
float  grados = 0;

void mover() {
  float us = REPOSO_US + ajuste[canal] + sentido[canal] * grados * US_POR_GRADO;
  us = constrain(us, 600, 2300);
  pwm.setPWM(canal, 0, (uint16_t)(us * 4096.0 * SERVO_FREQ / 1000000.0 + 0.5));
  Serial.print(F("canal "));    Serial.print(canal);
  Serial.print(F("  grados ")); Serial.print(grados);
  Serial.print(F("  us "));     Serial.println((int)us);
}

void fila(const __FlashStringHelper *nombre, const uint8_t canales[4], bool esSentido) {
  Serial.print(nombre);
  for (uint8_t i = 0; i < 4; i++) {
    Serial.print(esSentido ? (int)sentido[canales[i]] : ajuste[canales[i]]);
    if (i < 3) Serial.print(F(", "));
  }
  Serial.println(F("};"));
}

void tablas() {
  fila(F("const int8_t SENTIDO_CADERA[4]  = {"), CADERA, true);
  fila(F("const int8_t SENTIDO_RODILLA[4] = {"), RODILLA, true);
  fila(F("const int AJUSTE_CADERA[4]  = {"), CADERA, false);
  fila(F("const int AJUSTE_RODILLA[4] = {"), RODILLA, false);
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  Serial.println(F("Escribe un canal, 0 a 7"));
}

void loop() {
  if (!Serial.available()) return;
  String linea = Serial.readStringUntil('\n');
  linea.trim();
  if (linea.length() == 0) return;
  char c = linea.charAt(0);

  if (c >= '0' && c <= '7' && linea.length() == 1) {
    canal = c - '0';
    grados = 0;
    mover();
  } else if (c == '+' || c == '-') {
    grados = constrain(linea.toInt(), -45, 45);
    mover();
  } else if (c == 'a') {
    ajuste[canal] = linea.substring(1).toInt();
    mover();
  } else if (c == 'i') {
    sentido[canal] = -sentido[canal];
    mover();
  } else if (c == 'x') {
    for (uint8_t i = 0; i < 8; i++) pwm.setPWM(i, 0, 4096);
    Serial.println(F("libres"));
  } else if (c == 't') {
    tablas();
  } else {
    Serial.println(F("canal 0 a 7, +20, -20, a15, i, x, t"));
  }
}
