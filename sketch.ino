/*
  NEKI HUB - SIMULACION EDUCATIVA DEL CIRCUITO ESP32 EN WOKWI
  Adaptada a partir de la distribucion de pines del firmware real.
  ATENCION: NO es el firmware original ni simula fisicamente el motor L298N.
  LED MOTOR ENA / ABRIR / CERRAR representan sus tres senales de control.
  En el monitor serie, escribir ABRIR representa una orden externa.
  No incorpora reconocimiento de voz ni comunicacion WiFi real.
*/
#include <LiquidCrystal.h>

const int PULSADOR = 34;
const int ENA = 27, IN1 = 25, IN2 = 26;
const int FIN_ABIERTO = 33, FIN_CERRADO = 32;
const int TRIG = 5, ECHO = 18;
const int LED_ROJO = 17, LED_VERDE = 16;
const int BUZZER = 23;
LiquidCrystal lcd(21, 22, 19, 13, 14, 4);

enum Estado { REPOSO, ABRIENDO, ABIERTA, CERRANDO };
Estado estado = REPOSO;
unsigned long inicioEstado = 0, ultimaMedicion = 0, ultimaAlarma = 0, ultimaPantalla = 0;
unsigned long aperturas = 0, alarmas = 0;
float distancia = -1;
int deteccionesConsecutivas = 0;
bool anteriorBoton = HIGH;
bool anteriorFinAbierto = HIGH;
bool anteriorFinCerrado = HIGH;
String serialCommand = "";

void motorDetenido() {
  digitalWrite(ENA, LOW);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
}
void motorAbriendo() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(ENA, HIGH);
}
void motorCerrando() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(ENA, HIGH);
}
void ledsEstado() {
  digitalWrite(LED_ROJO, estado == REPOSO || estado == CERRANDO ? HIGH : LOW);
  digitalWrite(LED_VERDE, estado == ABRIENDO || estado == ABIERTA ? HIGH : LOW);
}
void sonido(int ms, int frecuencia = 1700) {
  tone(BUZZER, frecuencia, ms);
}
void iniciarApertura(const char* origen) {
  if (estado != REPOSO) {
    Serial.println("NEKI: orden ignorada; puerta en movimiento.");
    return;
  }
  estado = ABRIENDO;
  inicioEstado = millis();
  aperturas++;
  motorAbriendo();
  sonido(130);
  Serial.print("NEKI: ABRIENDO por ");
  Serial.print(origen);
  Serial.print(". Aperturas = ");
  Serial.println(aperturas);
}
float medirCm() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  unsigned long duracion = pulseIn(ECHO, HIGH, 25000UL);
  if (!duracion) return -1;
  return duracion * 0.0343f / 2.0f;
}
void mostrarLCD() {
  if (millis() - ultimaPantalla < 300) return;
  ultimaPantalla = millis();
  lcd.setCursor(0, 0);
  switch (estado) {
    case REPOSO:   lcd.print("NEKI: EN ESPERA "); break;
    case ABRIENDO: lcd.print("NEKI: ABRIENDO  "); break;
    case ABIERTA:  lcd.print("NEKI: ABIERTA   "); break;
    case CERRANDO: lcd.print("NEKI: CERRANDO  "); break;
  }
  lcd.setCursor(0, 1);
  lcd.print("A:");
  lcd.print(aperturas);
  lcd.print(" AL:");
  lcd.print(alarmas);
  lcd.print("      ");
}
void setup() {
  Serial.begin(115200);
  pinMode(PULSADOR, INPUT);        // GPIO34: requiere resistencia externa de 10k a 3.3V
  pinMode(FIN_ABIERTO, INPUT_PULLUP);
  pinMode(FIN_CERRADO, INPUT_PULLUP);
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  motorDetenido();
  ledsEstado();
  lcd.begin(16, 2);
  lcd.clear();
  Serial.println("=== NEKI HUB - SIMULACION WOKWI ===");
  Serial.println("1. Boton MANUAL: empieza apertura.");
  Serial.println("2. Pulsa FIN ABIERTO cuando la apertura haya terminado.");
  Serial.println("3. Espera 3 segundos; el motor empezara a cerrar.");
  Serial.println("4. Pulsa FIN CERRADO para terminar el ciclo.");
  Serial.println("5. Acerca el HC-SR04 a 15 cm o menos: alarma.");
  Serial.println("6. Puedes enviar ABRIR desde el monitor serie (simula orden externa).");
}
void loop() {
  unsigned long ahora = millis();

  // Pulsador manual, activa solo con un nuevo toque.
  bool boton = digitalRead(PULSADOR);
  if (anteriorBoton == HIGH && boton == LOW) iniciarApertura("PULSADOR");
  anteriorBoton = boton;

  // Orden externa SIMULADA por el monitor serie (NO reconoce voz).
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      serialCommand.trim();
      if (serialCommand.equalsIgnoreCase("ABRIR")) iniciarApertura("ORDEN EXTERNA SIMULADA");
      serialCommand = "";
    } else if (serialCommand.length() < 30) {
      serialCommand += c;
    }
  }

  // HC-SR04: solo alarma de proximidad en reposo, NO abre la puerta.
  if (ahora - ultimaMedicion >= 200) {
    ultimaMedicion = ahora;
    distancia = medirCm();
    if (estado == REPOSO && distancia > 0.5 && distancia <= 15) {
      deteccionesConsecutivas++;
      if (deteccionesConsecutivas >= 3 && ahora - ultimaAlarma >= 2000) {
        ultimaAlarma = ahora;
        alarmas++;
        deteccionesConsecutivas = 0;
        sonido(250, 1100);
        Serial.print("ALARMA: proximidad a ");
        Serial.print(distancia, 1);
        Serial.println(" cm");
      }
    } else deteccionesConsecutivas = 0;
  }

  bool finAbierto = digitalRead(FIN_ABIERTO);
  bool finCerrado = digitalRead(FIN_CERRADO);
  if (estado == ABRIENDO) {
    if (anteriorFinAbierto == HIGH && finAbierto == LOW) {
      motorDetenido();
      estado = ABIERTA;
      inicioEstado = ahora;
      Serial.println("FIN ABIERTO: puerta abierta; espera 3 segundos.");
    } else if (ahora - inicioEstado > 15000) {
      motorDetenido();
      estado = REPOSO;
      Serial.println("SEGURIDAD: tiempo maximo de apertura excedido.");
      sonido(350, 700);
    }
  } else if (estado == ABIERTA && ahora - inicioEstado >= 3000) {
    estado = CERRANDO;
    inicioEstado = ahora;
    motorCerrando();
    Serial.println("NEKI: cierre automatico iniciado.");
  } else if (estado == CERRANDO) {
    if (anteriorFinCerrado == HIGH && finCerrado == LOW) {
      motorDetenido();
      estado = REPOSO;
      Serial.println("FIN CERRADO: puerta en reposo.");
    } else if (ahora - inicioEstado > 15000) {
      motorDetenido();
      estado = REPOSO;
      Serial.println("SEGURIDAD: tiempo maximo de cierre excedido.");
      sonido(350, 700);
    }
  }
  anteriorFinAbierto = finAbierto;
  anteriorFinCerrado = finCerrado;

  ledsEstado();
  mostrarLCD();
  delay(10);
}
