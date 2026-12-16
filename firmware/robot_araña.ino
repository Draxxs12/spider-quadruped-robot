#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <VL53L0X.h>
#include <SoftwareSerial.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
VL53L0X sensor;
SoftwareSerial bluetooth(10, 11);

#define FR_HIP    0
#define FL_HIP    1
#define BR_HIP    2
#define BL_HIP    3
#define FL_KNEE   4
#define FR_KNEE   5
#define BR_KNEE   6
#define BL_KNEE   7

#define SERVOMIN     150
#define SERVOMAX     600
#define SERVO_FREQ    30

// Ángulos recalibrados según medición real con el sketch medidor:
// Los 8 servos midieron 0° en la postura de reposo de la foto.
// Máximo de movimiento seguro confirmado: 45° desde el reposo.
// El servo físico solo acepta 0-180 (nunca negativos), así que el recorrido
// útil queda entre 0° (reposo) y 45° (extendido), no simétrico como antes.
//
// IMPORTANTE: el diagnóstico confirmó que FL_HIP (cadera delantera izquierda)
// está montada al revés respecto a las otras 3 caderas: el mismo ángulo la
// mueve en sentido contrario. Por eso NO se usa moverServo() directo para
// las caderas en el resto del código, sino moverCadera(canal, haciaAdelante),
// que ya se encarga de invertir el ángulo solo para FL_HIP.
#define HIP_CENTER   0
#define HIP_FWD     30
#define HIP_BCK      0
#define KNEE_DOWN    0
#define KNEE_UP     30

#define STEP_DELAY   180
#define TURN_STEPS     2

// Pequeño retardo entre pares de servos para que NUNCA se muevan
// más de 2 servos exactamente al mismo tiempo (evita picos de corriente).
#define PAIR_STAGGER  100

#define OBSTACLE_DIST  220
#define DIST_TIMEOUT  9999

#define MODE_AUTO    0
#define MODE_MANUAL  1

// Arranca en MANUAL para que el robot NO se mueva solo apenas se energiza.
// Así puedes acomodar las patas a mano antes de mandar el primer comando.
int  modoActual = MODE_MANUAL;
char cmdBT      = 0;

int anguloAPulso(int angulo) {
  return map(angulo, 0, 180, SERVOMIN, SERVOMAX);
}

void moverServo(uint8_t canal, int angulo) {
  angulo = constrain(angulo, 0, 180);
  pwm.setPWM(canal, 0, anguloAPulso(angulo));
}

// FL_HIP está montada al revés respecto al resto (espejada físicamente),
// así que un mismo ángulo la mueve en sentido contrario a las demás caderas.
// Esta función traduce "hacia adelante / hacia atrás del robot" (que es lo
// que en realidad nos importa) al ángulo correcto según el canal, sin tener
// que acordarse de invertir a mano cada vez que se usa FL_HIP.
void moverCadera(uint8_t canal, bool haciaAdelante) {
  bool usarFwd = haciaAdelante;
  if (canal == FL_HIP) usarFwd = !haciaAdelante;   // <-- inversión de FL_HIP
  moverServo(canal, usarFwd ? HIP_FWD : HIP_BCK);
}

void posicionInicial() {
  // Máximo 2 servos a la vez para no exigir demasiada corriente de golpe.
  moverServo(FR_HIP,  HIP_CENTER);  moverServo(FL_HIP, HIP_CENTER);
  delay(PAIR_STAGGER);
  moverServo(BR_HIP,  HIP_CENTER);  moverServo(BL_HIP, HIP_CENTER);
  delay(PAIR_STAGGER);
  moverServo(FR_KNEE, KNEE_DOWN);   moverServo(FL_KNEE, KNEE_DOWN);
  delay(PAIR_STAGGER);
  moverServo(BR_KNEE, KNEE_DOWN);   moverServo(BL_KNEE, KNEE_DOWN);
  delay(PAIR_STAGGER);
}

void pasarParA() {

  moverServo(FR_KNEE, KNEE_UP);
  moverServo(BL_KNEE, KNEE_UP);
  delay(STEP_DELAY);

  moverCadera(FR_HIP, true);   moverCadera(BL_HIP, true);
  delay(PAIR_STAGGER);
  moverCadera(FL_HIP, false);  moverCadera(BR_HIP, false);
  delay(STEP_DELAY);

  moverServo(FR_KNEE, KNEE_DOWN);
  moverServo(BL_KNEE, KNEE_DOWN);
  delay(STEP_DELAY);
}

void pasarParB() {
  moverServo(FL_KNEE, KNEE_UP);
  moverServo(BR_KNEE, KNEE_UP);
  delay(STEP_DELAY);

  moverCadera(FL_HIP, true);   moverCadera(BR_HIP, true);
  delay(PAIR_STAGGER);
  moverCadera(FR_HIP, false);  moverCadera(BL_HIP, false);
  delay(STEP_DELAY);

  moverServo(FL_KNEE, KNEE_DOWN);
  moverServo(BR_KNEE, KNEE_DOWN);
  delay(STEP_DELAY);
}

void avanzar(int pasos) {
  for (int i = 0; i < pasos; i++) {
    pasarParA();
    pasarParB();
  }
  posicionInicial();
}

void girarIzquierda(int pasos) {
  for (int i = 0; i < pasos; i++) {
    moverServo(FR_KNEE, KNEE_UP);  moverServo(BL_KNEE, KNEE_UP);
    delay(STEP_DELAY);
    moverCadera(FR_HIP, false);  moverCadera(BL_HIP, true);
    delay(STEP_DELAY);
    moverServo(FR_KNEE, KNEE_DOWN); moverServo(BL_KNEE, KNEE_DOWN);
    delay(STEP_DELAY);

    moverServo(FL_KNEE, KNEE_UP);  moverServo(BR_KNEE, KNEE_UP);
    delay(STEP_DELAY);
    moverCadera(FL_HIP, false);  moverCadera(BR_HIP, true);
    delay(STEP_DELAY);
    moverServo(FL_KNEE, KNEE_DOWN); moverServo(BR_KNEE, KNEE_DOWN);
    delay(STEP_DELAY);
  }
  posicionInicial();
}

void girarDerecha(int pasos) {
  for (int i = 0; i < pasos; i++) {
    moverServo(FR_KNEE, KNEE_UP);  moverServo(BL_KNEE, KNEE_UP);
    delay(STEP_DELAY);
    moverCadera(FR_HIP, true);   moverCadera(BL_HIP, false);
    delay(STEP_DELAY);
    moverServo(FR_KNEE, KNEE_DOWN); moverServo(BL_KNEE, KNEE_DOWN);
    delay(STEP_DELAY);

    moverServo(FL_KNEE, KNEE_UP);  moverServo(BR_KNEE, KNEE_UP);
    delay(STEP_DELAY);
    moverCadera(FL_HIP, true);   moverCadera(BR_HIP, false);
    delay(STEP_DELAY);
    moverServo(FL_KNEE, KNEE_DOWN); moverServo(BR_KNEE, KNEE_DOWN);
    delay(STEP_DELAY);
  }
  posicionInicial();
}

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
  if (!bluetooth.available()) return;

  cmdBT = bluetooth.read();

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

  procesarBluetooth();

  if (modoActual == MODE_AUTO) {
    modoAutonomo();
  }
}
