/*
 * ============================================================================
 *  SUMÔ — SKETCH DE CALIBRAÇÃO E DIAGNÓSTICO
 * ============================================================================
 *  Abra o Serial Monitor em 115200 baud, com "Nova linha" (Newline) ativado.
 *  Digite um comando e pressione Enter. Digite "h" para ver o menu.
 *
 *  !!! Nos testes de motor, deixe o robô SUSPENSO (rodas sem tocar a mesa)
 *      até confirmar os sentidos. Só depois teste no chão / na arena. !!!
 *
 *  Comandos:
 *    h            menu
 *    i            leitura contínua dos IR (mín/máx + limiar sugerido)
 *    u            leitura contínua dos 3 ultrassônicos (cm)
 *    a            IR + ultrassônicos juntos
 *    r            zera mín/máx dos IR
 *    x            para leitura contínua / para motores
 *    v <pwm>      define PWM dos testes (padrão 200). Ex: v 255
 *    k <A> <B>    compensação de velocidade em % de cada motor. Ex: k 100 85
 *                 (reduz o motor mais rápido; depois copie para COMP_MOTOR_A/B)
 *    1 / 2        motor A (esquerdo) frente / ré por 1 s
 *    3 / 4        motor B (direito)  frente / ré por 1 s
 *    f / t        os dois para frente / para trás por 1 s
 *    e / d        gira no eixo para esquerda / direita por 1 s
 *    g <ms>       gira para a DIREITA por <ms>  (calibrar 90° e 180°). Ex: g 280
 *    G <ms>       gira para a ESQUERDA por <ms>
 *    c <ms>       anda reto para frente por <ms> (calibrar avanço ao centro)
 *    b <ms>       ré por <ms> (calibrar recuo de borda)
 *    o <ext> <int> <ms>  arco à direita: roda esq=<ext>, dir=<int>. Ex: o 180 130 4000
 * ============================================================================
 */

// ---- Copie aqui os mesmos valores do sketch principal ----
const bool INVERTE_MOTOR_A = false;  // esquerdo
const bool INVERTE_MOTOR_B = false;  // direito
// Compensação de velocidade (%). Se um motor for mais rápido que o outro no
// mesmo PWM, REDUZA o do mais rápido (ex.: B = 85). 100 = sem compensação.
// Use o comando "k" do sumo_calibracao para achar os valores.
int COMP_MOTOR_A = 100;        // esquerdo
int COMP_MOTOR_B = 100;        // direito

// ---- Pinagem (igual ao sketch principal) ----
const uint8_t PIN_ENA = 10, PIN_IN1 = 13, PIN_IN2 = 12;
const uint8_t PIN_IN3 = 11, PIN_IN4 = 8,  PIN_ENB = 9;
const uint8_t TRIG_PINS[3] = { 3, 7, 5 };   // frente, esquerda, direita
const uint8_t ECHO_PINS[3] = { 2, 6, 4 };
const char*   NOMES_US[3]  = { "Frente", "Esq", "Dir" };
const uint8_t PIN_IR_ESQ = A0, PIN_IR_DIR = A1;

const unsigned long US_TIMEOUT_CAL = 30000UL;  // ~5 m: aqui pode ser longo (só diagnóstico)

int pwmTeste = 200;
enum Modo { MODO_NADA, MODO_IR, MODO_US, MODO_TUDO };
Modo modo = MODO_NADA;
int irMin[2] = { 1023, 1023 }, irMax[2] = { 0, 0 };

unsigned long tFimMotor = 0;
bool motorLigado = false;

// ---------------------------------------------------------------------------
void motorA(int v) {
  if (INVERTE_MOTOR_A) v = -v;
  v = (long)v * COMP_MOTOR_A / 100;
  v = constrain(v, -255, 255);
  digitalWrite(PIN_IN1, v > 0); digitalWrite(PIN_IN2, v < 0);
  analogWrite(PIN_ENA, abs(v));
}
void motorB(int v) {
  if (INVERTE_MOTOR_B) v = -v;
  v = (long)v * COMP_MOTOR_B / 100;
  v = constrain(v, -255, 255);
  digitalWrite(PIN_IN3, v > 0); digitalWrite(PIN_IN4, v < 0);
  analogWrite(PIN_ENB, abs(v));
}
void motores(int e, int d) { motorA(e); motorB(d); }
void parar() { motores(0, 0); motorLigado = false; }

void rodarPor(int e, int d, unsigned long ms) {
  motores(e, d);
  tFimMotor = millis() + ms;
  motorLigado = true;
  Serial.print(F("Motores E=")); Serial.print(e);
  Serial.print(F(" D="));        Serial.print(d);
  Serial.print(F(" por "));      Serial.print(ms); Serial.println(F(" ms"));
}

unsigned long atrasoSubida[3] = { 0, 0, 0 };  // us entre o disparo e a subida do ECHO

// Mesma medição em duas fases do sketch principal, mas com limites longos,
// e registrando o atraso de subida do ECHO (para ajustar US_TIMEOUT_SUBIDA_US).
int medirCm(uint8_t i) {
  const uint8_t pino = ECHO_PINS[i];
  atrasoSubida[i] = 0;
  if (digitalRead(pino) == HIGH) return -2;   // sensor ainda ocupado
  digitalWrite(TRIG_PINS[i], LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PINS[i], HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PINS[i], LOW);
  unsigned long t0 = micros();
  while (digitalRead(pino) == LOW) {
    if (micros() - t0 > US_TIMEOUT_CAL) return -1;  // nunca subiu
  }
  unsigned long tSubida = micros();
  atrasoSubida[i] = tSubida - t0;
  while (digitalRead(pino) == HIGH) {
    if (micros() - tSubida > US_TIMEOUT_CAL) return -1;  // sem eco
  }
  return (int)((micros() - tSubida) / 58UL);
}

void imprimirIR() {
  int v[2] = { analogRead(PIN_IR_ESQ), analogRead(PIN_IR_DIR) };
  Serial.print(F("IR  "));
  for (uint8_t k = 0; k < 2; k++) {
    irMin[k] = min(irMin[k], v[k]);
    irMax[k] = max(irMax[k], v[k]);
    Serial.print(k == 0 ? F("Esq=") : F(" | Dir="));
    Serial.print(v[k]);
    Serial.print(F(" (min ")); Serial.print(irMin[k]);
    Serial.print(F(" max "));  Serial.print(irMax[k]);
    Serial.print(F(" limiar~")); Serial.print((irMin[k] + irMax[k]) / 2);
    Serial.print(')');
  }
  Serial.println();
}

void imprimirUS() {
  Serial.print(F("US  "));
  for (uint8_t i = 0; i < 3; i++) {
    int d = medirCm(i);
    Serial.print(NOMES_US[i]); Serial.print('=');
    if (d == -2)    Serial.print(F("ocupado"));
    else if (d < 0) Serial.print(F("---"));
    else { Serial.print(d); Serial.print(F("cm")); }
    if (atrasoSubida[i] > 0) {
      Serial.print(F(" (atraso ")); Serial.print(atrasoSubida[i]); Serial.print(F("us)"));
    }
    Serial.print(F("   "));
    delay(30);  // evita que o eco de um sensor seja lido pelo próximo
  }
  Serial.println();
}

void menu() {
  Serial.println(F("\n===== CALIBRACAO SUMO ====="));
  Serial.println(F("i=IR  u=ultrassom  a=tudo  r=zera min/max  x=parar"));
  Serial.println(F("v <pwm>  1/2=motorA frente/re  3/4=motorB frente/re"));
  Serial.println(F("f/t=frente/tras  e/d=gira esq/dir (1 s)"));
  Serial.println(F("g <ms>=gira dir  G <ms>=gira esq  c <ms>=frente  b <ms>=re"));
  Serial.println(F("o <ext> <int> <ms>=arco a direita"));
  Serial.println(F("k <A%> <B%>=compensacao dos motores (ex: k 100 85)"));
  Serial.print(F("PWM de teste atual: ")); Serial.println(pwmTeste);
  Serial.print(F("Compensacao A=")); Serial.print(COMP_MOTOR_A);
  Serial.print(F("% B=")); Serial.print(COMP_MOTOR_B); Serial.println('%');
}

void processar(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;
  char c = cmd.charAt(0);
  String resto = cmd.substring(1); resto.trim();
  long n = resto.toInt();
  int p = pwmTeste;

  switch (c) {
    case 'h': menu(); break;
    case 'i': modo = MODO_IR;   break;
    case 'u': modo = MODO_US;   break;
    case 'a': modo = MODO_TUDO; break;
    case 'r': irMin[0] = irMin[1] = 1023; irMax[0] = irMax[1] = 0; Serial.println(F("min/max zerados")); break;
    case 'x': modo = MODO_NADA; parar(); Serial.println(F("Parado.")); break;
    case 'v': pwmTeste = constrain((int)n, 0, 255); Serial.print(F("PWM=")); Serial.println(pwmTeste); break;
    case '1': Serial.println(F("Motor A (ESQ) deve ir para FRENTE")); rodarPor(p, 0, 1000);  break;
    case '2': Serial.println(F("Motor A (ESQ) deve ir para TRAS"));   rodarPor(-p, 0, 1000); break;
    case '3': Serial.println(F("Motor B (DIR) deve ir para FRENTE")); rodarPor(0, p, 1000);  break;
    case '4': Serial.println(F("Motor B (DIR) deve ir para TRAS"));   rodarPor(0, -p, 1000); break;
    case 'f': Serial.println(F("Robo deve ir para FRENTE"));          rodarPor(p, p, 1000);   break;
    case 't': Serial.println(F("Robo deve ir para TRAS"));            rodarPor(-p, -p, 1000); break;
    case 'e': Serial.println(F("Robo deve girar para a ESQUERDA"));   rodarPor(-p, p, 1000);  break;
    case 'd': Serial.println(F("Robo deve girar para a DIREITA"));    rodarPor(p, -p, 1000);  break;
    case 'g': rodarPor(p, -p, n > 0 ? n : 280); break;
    case 'G': rodarPor(-p, p, n > 0 ? n : 280); break;
    case 'c': rodarPor(p, p, n > 0 ? n : 600);  break;
    case 'b': rodarPor(-p, -p, n > 0 ? n : 250); break;
    case 'k': {
      // k <A> <B>  (percentuais 0..100)
      int s1 = resto.indexOf(' ');
      if (s1 > 0) {
        COMP_MOTOR_A = constrain((int)resto.substring(0, s1).toInt(), 0, 100);
        String r2 = resto.substring(s1 + 1); r2.trim();
        COMP_MOTOR_B = constrain((int)r2.toInt(), 0, 100);
      }
      Serial.print(F("Compensacao A=")); Serial.print(COMP_MOTOR_A);
      Serial.print(F("% B=")); Serial.print(COMP_MOTOR_B); Serial.println('%');
      break;
    }
    case 'o': {
      // o <ext> <int> <ms>
      int a = 180, b = 130; long ms = 4000;
      int s1 = resto.indexOf(' ');
      if (s1 > 0) {
        a = resto.substring(0, s1).toInt();
        String r2 = resto.substring(s1 + 1); r2.trim();
        int s2 = r2.indexOf(' ');
        if (s2 > 0) { b = r2.substring(0, s2).toInt(); ms = r2.substring(s2 + 1).toInt(); }
        else b = r2.toInt();
      }
      rodarPor(a, b, ms);
      break;
    }
    default: Serial.println(F("Comando desconhecido. 'h' = menu")); break;
  }
}

// ---------------------------------------------------------------------------
void setup() {
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_ENB, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  parar();
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(TRIG_PINS[i], OUTPUT); digitalWrite(TRIG_PINS[i], LOW);
    pinMode(ECHO_PINS[i], INPUT);
  }
  Serial.begin(115200);
  menu();
}

void loop() {
  if (motorLigado && (long)(millis() - tFimMotor) >= 0) {
    parar();
    Serial.println(F("Motores parados."));
  }

  if (Serial.available()) processar(Serial.readStringUntil('\n'));

  static unsigned long tPrint = 0;
  // Não imprime durante testes de motor: a leitura dos ultrassônicos atrasaria
  // o desligamento e estragaria a calibração dos tempos de giro.
  if (modo != MODO_NADA && !motorLigado && millis() - tPrint >= 150) {
    tPrint = millis();
    if (modo == MODO_IR  || modo == MODO_TUDO) imprimirIR();
    if (modo == MODO_US  || modo == MODO_TUDO) imprimirUS();
  }
}
