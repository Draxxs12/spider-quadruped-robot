# 🕷️ Robot cuadrúpedo tipo araña (8 DOF)

Robot cuadrúpedo de 8 servomotores controlado con Arduino. Camina con una marcha de **trote diagonal** y tiene dos modos de operación: control manual por Bluetooth y modo autónomo con evasión de obstáculos.

## ✨ Características
- 🦿 8 grados de libertad con servos SG90
- 🚶 Marcha de trote diagonal
- 📱 Modo manual por Bluetooth (HC-05)
- 🧭 Modo autónomo con evasión de obstáculos (VL53L0X)
- 🔋 Alimentación independiente para servos y lógica
- 🔧 Sketch de calibración incluido

## 🔩 Hardware
| Componente | Función |
|---|---|
| Arduino UNO Rev3 | Controlador principal |
| PCA9685 (I²C, 0x40) | Driver de servos de 16 canales |
| 8 × SG90 | Actuadores |
| VL53L0X (I²C, 0x29) | Sensor de distancia láser |
| HC-05 | Módulo Bluetooth |
| 2 × 18650 + LM2596 | Alimentación, regulada a 5 V |

## 🔌 Conexiones
![Diagrama de conexiones](docs/diagrama-conexiones.png)

| Módulo | Pin | Conexión |
|---|---|---|
| PCA9685 | SDA / SCL | A4 / A5 |
| VL53L0X | SDA / SCL | A4 / A5 |
| HC-05 | TXD → D10, RXD ← D11 | SoftwareSerial |
| Servos | Señal | Canales 0–7 del PCA9685 |
| Alimentación | 2×18650 → LM2596 → 5 V | GND común |

> El HC-05 trabaja a 3.3 V en su pin RX: usa un divisor de tensión entre D11 y RXD.

## 💻 Software
### Librerías
- `Wire`
- `Adafruit PWM Servo Driver` (PCA9685)
- `VL53L0X` de Pololu
- `SoftwareSerial`

### Carga del firmware
1. Abre `firmware/robot_araña.ino` en el Arduino IDE (acepta crear la carpeta del mismo nombre).
2. Instala las librerías desde el *Library Manager*.
3. Selecciona **Arduino UNO** y tu puerto.
4. Carga primero el sketch de **calibración** (`firmware/calibracion/calibracion.ino`) con el robot en el aire.
5. Carga el firmware principal.

### Calibración
Los ángulos son grados reales desde la posición de reposo (1221 µs), hacia los dos lados: 18° la cadera al caminar y 25° la rodilla al levantar la pata. Calibra los 8 canales antes de la primera marcha:

1. Carga `calibracion.ino` y abre el monitor serie a 9600 baudios con "Nueva línea".
2. Escribe el canal, por ejemplo `3`, y luego `+20`. El pie de una cadera (canales 0 a 3) debe ir hacia adelante y el de una rodilla (4 a 7) hacia arriba. Si va al revés, escribe `i`.
3. Prueba también `-20` en las cuatro caderas: al caminar van 18° hacia los dos lados del reposo y no deben chocar con nada.
4. Vuelve con `+0` y corrige el reposo con `a15` o `a-15` hasta que la pata quede como las otras.
5. Escribe `t` y copia las cuatro tablas en `robot_araña.ino`.

## 🎮 Modos de operación
| Modo | Descripción |
|---|---|
| **Manual** | Se controla por Bluetooth con comandos de texto desde una app serial |
| **Autónomo** | Camina y esquiva obstáculos usando el sensor VL53L0X |

<!-- Tabla de comandos reales -->
| Comando | Acción |
|---|---|
| `W` | Avanzar |
| `A` / `D` | Girar a la izquierda / a la derecha |
| `S` | Parar, también en mitad de la marcha, y volver al reposo. En modo autónomo pasa a manual |
| `M` | Cambiar entre modo manual y autónomo |

## ✅ Estado del proyecto
<!-- Marca solo lo que ya probaste y funciona -->
- [ ] Marcha de trote diagonal
- [ ] Calibración de los 8 servos
- [ ] Control manual por Bluetooth
- [ ] Detección de distancia con VL53L0X
- [ ] Modo autónomo con evasión de obstáculos

## 📚 Documentación académica
Proyecto desarrollado en la **Universidad Privada del Norte (UPN)**. Incluye informe de investigación en formato APA 7 y análisis de arquitectura, energía y costos: [`docs/`](docs/).

## 👤 Autor
**Dany Alessandro Baca Llanos** · [GitHub](https://github.com/Draxxs12) · [LinkedIn](www.linkedin.com/in/dany-baca-llanos-6a9b47298)
