/*
 * ============================================================================
 *  SUMÔ — TESTE DO ARCO (simples, sem cabo, sem ultrassônicos)
 * ============================================================================
 *  1. Ajuste o lado e as velocidades abaixo.
 *  2. Grave, desconecte o USB, ponha o robô na arena e ligue a bateria.
 *  3. Após ESPERA_INICIAL_MS o robô faz o arco. Se um IR vir a borda, faz a
 *     MESMA fuga do sumo_robo.ino (ré + giro para dentro) e volta ao arco.
 *  4. Com TEMPO_ARCO_MS = 0 roda sem parar; senão para após esse tempo
 *     (aperte RESET para repetir).
 * ============================================================================
 */

// ---------------- AJUSTE AQUI ----------------
const bool ARCO_PARA_DIREITA = true;     // true = direita (horário), false = esquerda

const int VEL_ARCO_EXTERNA = 200;        // roda de FORA da curva (a mais rápida)
const int VEL_ARCO_INTERNA = 200;        // roda de DENTRO da curva (a mais lenta)

const unsigned long ESPERA_INICIAL_MS = 1000;  // tempo para você soltar o robô
const unsigned long TEMPO_ARCO_MS     = 0;     // 0 = sem limite (roda até desligar)

// false = ignora os IR (só para diagnóstico: o robô PODE cair da arena!)
const bool USAR_FUGA_BORDA = false;

// ---------------- Copie do sumo_robo.ino ----------------
const bool PISTA_PRETA_BORDA_BRANCA = false;
const int  LIMIAR_IR_ESQ = 285;
const int  LIMIAR_IR_DIR = 335;
const bool IR_VALOR_ALTO_NO_PRETO = true;
const bool INVERTE_MOTOR_A = true;  // esquerdo
const bool INVERTE_MOTOR_B = false;  // direito
// Compensação de velocidade (%). Se um motor for mais rápido que o outro no
// mesmo PWM, REDUZA o do mais rápido (ex.: B = 85). 100 = sem compensação.
// Use o comando "k" do sumo_calibracao para achar os valores.
const int COMP_MOTOR_A = 100;  // esquerdo
const int COMP_MOTOR_B = 100;  // direito
// Fuga da borda (mesmos valores do principal)
const int VEL_RE   = 200;
const int VEL_GIRO = 200;
const unsigned long TEMPO_RECUO_BORDA_MS = 250;  // ré ao ver a borda
const unsigned long TEMPO_GIRO_BORDA_MS  = 300;  // giro após a ré (um IR só)
const unsigned long TEMPO_GIRO_180_MS    = 620;  // giro quando os dois IR veem a borda

// ---------------- Pinagem ----------------
const uint8_t PIN_ENA = 10, PIN_IN1 = 13, PIN_IN2 = 12;
const uint8_t PIN_IN3 = 11, PIN_IN4 = 8,  PIN_ENB = 9;
const uint8_t PIN_IR_ESQ = A0, PIN_IR_DIR = A1;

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
// lado: +1 gira para a direita, -1 para a esquerda
void girar(int lado, int vel) { motores(lado * vel, -lado * vel); }

bool irEsqBorda = false, irDirBorda = false;

bool ehBorda(int leitura, int limiar) {
  bool preto = IR_VALOR_ALTO_NO_PRETO ? (leitura > limiar) : (leitura < limiar);
  return PISTA_PRETA_BORDA_BRANCA ? !preto : preto;
}
bool lerIR() {
  irEsqBorda = ehBorda(analogRead(PIN_IR_ESQ), LIMIAR_IR_ESQ);
  irDirBorda = ehBorda(analogRead(PIN_IR_DIR), LIMIAR_IR_DIR);
  return irEsqBorda || irDirBorda;
}

// ---------------- Estados (iguais ao principal, só arco + fuga) ----------------
enum Estado { ARCO, BORDA_RE, BORDA_GIRO, FIM };
Estado estado = ARCO;
unsigned long tInicioEstado = 0, tManobra = 0, tInicioTeste = 0;
int  sentidoGiroBorda = 1;
bool bordaDupla = false;

void mudarEstado(Estado novo, unsigned long duracao = 0) {
  estado = novo; tInicioEstado = millis(); tManobra = duracao;
}
bool manobraTerminou() { return millis() - tInicioEstado >= tManobra; }

void iniciarFugaBorda() {
  bordaDupla = irEsqBorda && irDirBorda;
  // Borda à esquerda -> foge girando para a direita, e vice-versa.
  if (!bordaDupla) sentidoGiroBorda = irEsqBorda ? +1 : -1;
  motores(-VEL_RE, -VEL_RE);
  mudarEstado(BORDA_RE, TEMPO_RECUO_BORDA_MS);
}

void setup() {
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_ENB, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  motores(0, 0);
  delay(ESPERA_INICIAL_MS);
  tInicioTeste = millis();
  mudarEstado(ARCO);
}

void loop() {
  if (estado == FIM) { motores(0, 0); return; }
  if (TEMPO_ARCO_MS > 0 && millis() - tInicioTeste >= TEMPO_ARCO_MS) {
    mudarEstado(FIM);
    return;
  }

  // Prioridade: borda. Na ré é normal ainda ver a borda; no giro, se
  // reaparecer, recomeça a fuga.
  bool borda = USAR_FUGA_BORDA && lerIR();
  if (borda && estado != BORDA_RE) { iniciarFugaBorda(); return; }

  switch (estado) {
    case BORDA_RE:
      motores(-VEL_RE, -VEL_RE);
      if (manobraTerminou())
        mudarEstado(BORDA_GIRO, bordaDupla ? TEMPO_GIRO_180_MS : TEMPO_GIRO_BORDA_MS);
      break;
    case BORDA_GIRO:
      girar(sentidoGiroBorda, VEL_GIRO);
      if (manobraTerminou()) mudarEstado(ARCO);
      break;
    case ARCO:
    default:
      if (ARCO_PARA_DIREITA) motores(VEL_ARCO_EXTERNA, VEL_ARCO_INTERNA);  // esquerda por fora
      else                   motores(VEL_ARCO_INTERNA, VEL_ARCO_EXTERNA);  // direita por fora
      break;
  }
}
