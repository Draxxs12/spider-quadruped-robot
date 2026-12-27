#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <VL53L0X.h>
#include <SoftwareSerial.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
VL53L0X sensor;
SoftwareSerial bluetooth(10, 11);

// Patas
#define FR 0   // delantera derecha
#define FL 1   // delantera izquierda
#define BR 2   // trasera derecha
#define BL 3   // trasera izquierda

// Canales del PCA9685 por pata: FR, FL, BR, BL
const uint8_t CADERA[4]  = {0, 1, 2, 3};
const uint8_t RODILLA[4] = {5, 4, 6, 7};

// Ángulos en grados REALES, contados desde la postura de reposo:
//   cadera  + = el pie va hacia adelante    rodilla + = el pie sube
//
// El reposo son 1221 us: es lo que medía el sketch anterior como "0°"
// (150 cuentas a 30 Hz). No es el tope del servo, así que cada articulación
// puede moverse hacia los dos lados. Un SG90 gira 1 grado cada 10.3 us.
#define REPOSO_US     1221
#define US_POR_GRADO  10.3
#define PULSO_MIN     600
#define PULSO_MAX     2300
#define SERVO_FREQ    50

// 1 o -1 por pata. La cadera FL está montada al revés respecto a las otras.
// Compruébalo con firmware/calibracion antes de la primera marcha.
const int8_t SENTIDO_CADERA[4]  = {1, -1, 1, 1};
const int8_t SENTIDO_RODILLA[4] = {1, 1, 1, 1};

// Corrección en us, de firmware/calibracion
const int AJUSTE_CADERA[4]  = {0, 0, 0, 0};
const int AJUSTE_RODILLA[4] = {0, 0, 0, 0};

#define AMPLITUD       18   // grados de cadera, a cada lado del reposo
#define ALTURA         25   // grados de rodilla al levantar la pata
#define SUBIR_MS       80
#define EMPUJE_MS     250   // más lento = menos corriente
#define TURN_STEPS      2

#define OBSTACLE_DIST  220
#define DIST_TIMEOUT  9999

#define MODE_AUTO    0
#define MODE_MANUAL  1

// Arranca en MANUAL para que el robot NO se mueva solo apenas se energiza.
// Así puedes acomodar las patas a mano antes de mandar el primer comando.
int  modoActual = MODE_MANUAL;
char cmdBT      = 0;
char pendiente  = 0;   // comando que llegó mientras caminaba

float cadera[4]  = {0, 0, 0, 0};   // dónde está cada articulación, en grados
float rodilla[4] = {0, 0, 0, 0};
bool  parar = false;

void escribir(uint8_t canal, float us) {
  us = constrain(us, PULSO_MIN, PULSO_MAX);
  pwm.setPWM(canal, 0, (uint16_t)(us * 4096.0 * SERVO_FREQ / 1000000.0 + 0.5));
}

void moverPata(uint8_t p, float c, float r) {
  cadera[p] = c;
  rodilla[p] = r;
  escribir(CADERA[p],  REPOSO_US + AJUSTE_CADERA[p]  + SENTIDO_CADERA[p]  * c * US_POR_GRADO);
  escribir(RODILLA[p], REPOSO_US + AJUSTE_RODILLA[p] + SENTIDO_RODILLA[p] * r * US_POR_GRADO);
}

// Como delay(), pero lee el Bluetooth mientras camina. La S para enseguida;
// el último de los otros comandos se guarda para cuando termine la marcha.
void esperar(unsigned int ms) {
  for (unsigned int t = 0; t < ms; t += 10) {
    while (bluetooth.available()) {
      char c = bluetooth.read();
      if (c == 'S' || c == 's') {
        parar = true;
        pendiente = 0;
        modoActual = MODE_MANUAL;   // en modo autónomo, si no, volvería a arrancar
      } else if (c > ' ') {         // los saltos de línea de la app no cuentan
        pendiente = c;
      }
    }
    delay(10);
  }
}

// Un paso de trote. Las patas a y b van por el aire a su nueva posición y, al
// mismo tiempo, c y d empujan el cuerpo desde el suelo.
// dir: 1 = esa pata camina hacia adelante, -1 = hacia atrás
void pasoTrote(uint8_t a, uint8_t b, uint8_t c, uint8_t d, const int8_t dir[4]) {
  const uint8_t pata[4] = {a, b, c, d};
  float desde[4], hasta[4];
  for (uint8_t i = 0; i < 4; i++) {
    desde[i] = cadera[pata[i]];
    hasta[i] = (i < 2 ? AMPLITUD : -AMPLITUD) * dir[pata[i]];
  }

  moverPata(a, cadera[a], ALTURA);
  moverPata(b, cadera[b], ALTURA);
  esperar(SUBIR_MS);

  const uint8_t n = EMPUJE_MS / 10;
  for (uint8_t k = 1; k <= n; k++) {
    for (uint8_t i = 0; i < 4; i++) {
      moverPata(pata[i], desde[i] + (hasta[i] - desde[i]) * k / n, i < 2 ? ALTURA : 0);
    }
    esperar(10);
  }

  moverPata(a, cadera[a], 0);
  moverPata(b, cadera[b], 0);
  esperar(SUBIR_MS);
}

// Vuelve al reposo levantando las patas de dos en dos, sin arrastrarlas
void posicionInicial() {
  const uint8_t par[2][2] = {{FR, BL}, {FL, BR}};
  for (uint8_t i = 0; i < 2; i++) {
    uint8_t a = par[i][0], b = par[i][1];
    if (cadera[a] != 0 || cadera[b] != 0) {
      moverPata(a, cadera[a], ALTURA);  moverPata(b, cadera[b], ALTURA);
      delay(SUBIR_MS);
      moverPata(a, 0, ALTURA);          moverPata(b, 0, ALTURA);
      delay(120);
    }
    moverPata(a, 0, 0);                 moverPata(b, 0, 0);
    delay(SUBIR_MS);
  }
}

void caminar(int pasos, const int8_t dir[4]) {
  for (int i = 0; i < pasos && !parar; i++) {
    pasoTrote(FR, BL, FL, BR, dir);
    if (!parar) pasoTrote(FL, BR, FR, BL, dir);
  }
  posicionInicial();
}

//                          FR  FL  BR  BL
const int8_t ADELANTE[4]  = { 1,  1,  1,  1};
const int8_t IZQUIERDA[4] = { 1, -1,  1, -1};   // derechas adelante, izquierdas atrás
const int8_t DERECHA[4]   = {-1,  1, -1,  1};

void avanzar(int pasos)        { caminar(pasos, ADELANTE); }
void girarIzquierda(int pasos) { caminar(pasos, IZQUIERDA); }
void girarDerecha(int pasos)   { caminar(pasos, DERECHA); }

uint16_t obtenerDistancia() {
  uint16_t d = sensor.readRangeSingleMillimeters();
  if (sensor.timeoutOccurred()) return DIST_TIMEOUT;
  return d;
}

int escanearMejorCamino() {
  uint16_t dFrente = obtenerDistancia();

  if (dFrente > OBSTACLE_DIST) return 2;
  girarIzquierda(1);
  delay(250);
  uint16_t dIzq = obtenerDistancia();
  girarDerecha(1);
  delay(250);
  girarDerecha(1);
  delay(250);
  uint16_t dDer = obtenerDistancia();
  girarIzquierda(1);
  delay(250);

  if (dIzq < OBSTACLE_DIST && dDer < OBSTACLE_DIST) return 0;
  if (dIzq >= dDer) return -1;
  return 1;
}

void modoAutonomo() {
  int camino = escanearMejorCamino();

  switch (camino) {
    case 2:   avanzar(2);          break;
    case -1:  girarIzquierda(2);
              avanzar(1);          break;
    case  1:  girarDerecha(2);
              avanzar(1);          break;
    case  0:  girarDerecha(4);     break;
  }
}

void procesarBluetooth() {
  if (pendiente) {
    cmdBT = pendiente;
    pendiente = 0;
  } else if (bluetooth.available()) {
    cmdBT = bluetooth.read();
  } else {
    return;
  }

  switch (cmdBT) {
    case 'W': case 'w':
      avanzar(2);
      break;

    case 'A': case 'a':
      girarIzquierda(TURN_STEPS);
      break;

    case 'D': case 'd':
      girarDerecha(TURN_STEPS);
      break;

    case 'S': case 's':
      modoActual = MODE_MANUAL;
      posicionInicial();
      break;

    case 'M': case 'm':
      modoActual = (modoActual == MODE_AUTO) ? MODE_MANUAL : MODE_AUTO;
      bluetooth.println(modoActual == MODE_AUTO
                        ? ">> Modo: AUTONOMO"
                        : ">> Modo: MANUAL");
      break;

    default:
      break;
  }
}

void setup() {
  Serial.begin(9600);
  bluetooth.begin(9600);
  Wire.begin();

  // PCA9685
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);

  // VL53L0X
  sensor.init();
  sensor.setTimeout(500);
  sensor.startContinuous();

  // IMPORTANTE: NO se llama a posicionInicial() aquí.
  // Los canales del PCA9685 quedan sin pulso -> los servos quedan libres
  // (sin torque) y puedes acomodar las patas a mano en la postura que quieras
  // justo al energizar el robot.

  bluetooth.println("==============================");
  bluetooth.println(" ROBOT ARANA listo!");
  bluetooth.println(" Acomoda las patas a mano ahora.");
  bluetooth.println(" W=adelante  S=stop");
  bluetooth.println(" A=izquierda D=derecha");
  bluetooth.println(" M=cambiar AUTO/MANUAL");
  bluetooth.println("==============================");
  bluetooth.println(" Modo inicial: MANUAL");
}

void loop() {
  parar = false;

  procesarBluetooth();

  if (modoActual == MODE_AUTO) {
    modoAutonomo();
  }
}
