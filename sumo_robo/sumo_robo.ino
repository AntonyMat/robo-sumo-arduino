/*
 * ============================================================================
 *  ROBÔ SUMÔ AUTÔNOMO — Arduino Uno + L298N + 3x HC-SR04 + 2x IR de linha
 * ============================================================================
 *  Arena: círculo de 100 cm de diâmetro, borda de 20 mm.
 *
 *  Largada sem botões:
 *    - Robô liga em STANDBY (parado), lendo os 3 ultrassônicos.
 *    - Coloque a mão a < DIST_MAO_CM de UM sensor por ~0,2 s  -> estratégia escolhida.
 *    - Retire a mão                                           -> o robô parte.
 *        Mão na DIREITA  -> ESTRATEGIA_DIREITA  (circula em arco, sentido horário)
 *        Mão na ESQUERDA -> ESTRATEGIA_ESQUERDA (gira 180° e circula no sentido anti-horário)
 *        Mão na FRENTE   -> ESTRATEGIA_CENTRO   (gira 90°, vai ao centro e gira varrendo)
 *
 *  Hierarquia de decisão a cada ciclo do loop():
 *    1) Borda (IR)            -> ré + giro para dentro  (sempre vence)
 *    2) Inimigo na frente     -> ataque PWM 255
 *    3) Inimigo na lateral    -> gira para o lado até a frente enxergar
 *    4) Nada                  -> movimento de busca da estratégia
 *
 *  Nenhum delay() é usado depois da largada: todas as manobras são
 *  temporizadas com millis(), e os IR são lidos várias vezes por ciclo.
 * ============================================================================
 */

// ============================================================================
//  CONFIGURAÇÃO E CALIBRAÇÃO  (ajuste aqui — use o sketch sumo_calibracao)
// ============================================================================

// ---------- Pista ----------
// false = pista BRANCA com borda PRETA (padrão)
// true  = pista PRETA com borda BRANCA
const bool PISTA_PRETA_BORDA_BRANCA = false;

// ---------- Sensores IR (analogRead 0..1023) ----------
// Limiar entre branco e preto. Use o ponto médio entre as leituras no branco
// e no preto obtidas com o sketch de calibração.
const int  LIMIAR_IR_ESQ = 285;
const int  LIMIAR_IR_DIR = 335;
// A maioria dos módulos TCRT5000 dá valor ALTO no preto (pouca reflexão).
// Se no seu módulo o preto der valor BAIXO, mude para false.
const bool IR_VALOR_ALTO_NO_PRETO = true;

// ---------- Ultrassônicos ----------
// Distância máxima para considerar "inimigo" (cm). A arena tem 100 cm;
// valores entre 60 e 80 evitam enxergar juízes/objetos fora da pista.
const int  DIST_MAX_INIMIGO_CM = 35;
const int  DIST_MIN_VALIDA_CM  = 2;      // abaixo disso é ruído
// Seleção de estratégia pela mão
const int  DIST_MAO_CM           = 5;   // SELECIONA: mão a menos disso...
const unsigned long TEMPO_MAO_CONFIRMA_MS = 200;  // ...por esse tempo
// LARGA: a mão só conta como retirada quando o sensor selecionado lê MAIS que
// isso (ou nada) — entre DIST_MAO_CM e DIST_MAO_SOLTA_CM a mão ainda é "presente".
// Essa folga evita largar quando a mão treme ou recua 1–2 cm.
const int  DIST_MAO_SOLTA_CM     = 20;
const unsigned long TEMPO_MAO_SOLTA_MS    = 300;  // retirada contínua por esse tempo = largada
// Atraso extra após retirar a mão (muitas regras exigem 5000 ms). 0 = imediato.
const unsigned long ATRASO_LARGADA_MS = 0;
// Por quanto tempo uma detecção continua valendo (cada sensor é lido a cada ~3 ciclos)
const unsigned long VALIDADE_DETECCAO_MS = 60;
// Tempo máximo esperando o ECHO SUBIR depois do disparo (us). Clones de HC-SR04
// demoram 2–3 ms (alguns mais) para levantar o ECHO. Veja o "atraso" no sketch
// de calibração e deixe este valor uns 1500 us acima do maior atraso medido.
const unsigned long US_TIMEOUT_SUBIDA_US = 4000;

// ---------- Velocidades PWM (0..255) ----------
const int VEL_ATAQUE       = 255;  // avanço sobre o inimigo
const int VEL_BUSCA_RETO   = 170;  // avanço até o centro
const int VEL_ARCO_EXTERNA = 130;  // roda externa da curva em arco
const int VEL_ARCO_INTERNA = 180;  // roda interna da curva (ajusta o raio do arco)
const int VEL_RE           = 200;  // ré ao detectar borda
const int VEL_GIRO         = 200;  // giros no eixo (90°, 180°, fuga da borda)
const int VEL_GIRO_ALINHA  = 230;  // giro rápido para alinhar com inimigo lateral
const int VEL_GIRO_BUSCA   = 150;  // giro contínuo de varredura (estratégia centro)

// ---------- Tempos (ms) — calibrar na pista real ----------
const unsigned long TEMPO_GIRO_90_MS       = 310;  // giro de 90° com VEL_GIRO
const unsigned long TEMPO_GIRO_180_MS      = 620;  // giro de 180° com VEL_GIRO
const unsigned long TEMPO_AVANCO_CENTRO_MS = 600;  // percorrer ~50 cm com VEL_BUSCA_RETO
const unsigned long TEMPO_RECUO_BORDA_MS   = 250;  // ré ao ver a borda
const unsigned long TEMPO_GIRO_BORDA_MS    = 300;  // giro após a ré (um IR só); dois IR = 180°
const unsigned long TEMPO_MAX_ALINHAMENTO_MS = 450; // desiste de alinhar se a frente não achar
const unsigned long TEMPO_MEMORIA_ATAQUE_MS  = 150; // continua empurrando se perder o eco por instantes

// ---------- Sentidos ----------
// Estratégia CENTRO: para que lado girar 90° na largada (true = direita).
const bool CENTRO_GIRA_PARA_DIREITA = true;
// Estratégia CENTRO: sentido do giro contínuo de varredura (true = direita).
const bool CENTRO_BUSCA_GIRA_DIREITA = true;
// Se um motor girar ao contrário, inverta aqui (sem mexer nos fios).
const bool INVERTE_MOTOR_A = false;  // esquerdo
const bool INVERTE_MOTOR_B = false;  // direito
// Compensação de velocidade (%). Se um motor for mais rápido que o outro no
// mesmo PWM, REDUZA o do mais rápido (ex.: B = 85). 100 = sem compensação.
// Use o comando "k" do sumo_calibracao para achar os valores.
const int COMP_MOTOR_A = 100;  // esquerdo
const int COMP_MOTOR_B = 100;  // direito

// ---------- Ventoinha de sucção (ESC S-25A + brushless MT2204) ----------
// O sinal da ESC é gerado pelo Timer2 (NÃO use a biblioteca Servo: ela
// desligaria o PWM dos pinos 9/10 das rodas). Calibre com o sumo_teste_ventoinha.
const bool USAR_VENTOINHA = false;          // true = liga a ventoinha na largada
const uint8_t PIN_ESC = A2;                 // fio de sinal da ESC
const int  VENTOINHA_POTENCIA_PCT = 60;     // potência durante a luta (0..100)
const int  ESC_US_MIN = 1000;               // pulso com motor parado
const int  ESC_US_MAX = 2000;               // pulso com potência máxima
const unsigned long VENTOINHA_RAMPA_MS = 500;   // 0 -> 100% nesse tempo (evita pico de corrente)
const unsigned long ESC_TEMPO_ARMAR_MS = 3000;  // sinal mínimo após ligar, para a ESC armar

// ---------- Debug ----------
const bool DEBUG_SERIAL = true;         // true = imprime estado no Serial (115200)
const unsigned long DEBUG_INTERVALO_MS = 200;

// ============================================================================
//  PINAGEM (Arduino Uno)
// ============================================================================
const uint8_t PIN_ENA = 10;  // PWM motor A (esquerdo)
const uint8_t PIN_IN1 = 13;
const uint8_t PIN_IN2 = 12;
const uint8_t PIN_IN3 = 11;
const uint8_t PIN_IN4 = 8;
const uint8_t PIN_ENB = 9;   // PWM motor B (direito)

const uint8_t TRIG_FRENTE = 3, ECHO_FRENTE = 2;
const uint8_t TRIG_ESQ    = 7, ECHO_ESQ    = 6;
const uint8_t TRIG_DIR    = 5, ECHO_DIR    = 4;

const uint8_t PIN_IR_ESQ = A0;
const uint8_t PIN_IR_DIR = A1;

// ============================================================================
//  TIPOS E ESTADO GLOBAL
// ============================================================================
enum Sensor { US_FRENTE = 0, US_ESQ = 1, US_DIR = 2, US_NENHUM = 255 };

enum Estrategia { ESTRATEGIA_NENHUMA, ESTRATEGIA_DIREITA, ESTRATEGIA_ESQUERDA, ESTRATEGIA_CENTRO };

enum Estado {
  STANDBY,         // aguardando a mão
  AGUARDA_LARGADA, // mão retirada, contando ATRASO_LARGADA_MS
  ABERTURA,        // manobra inicial da estratégia (giro 180, giro 90, avanço)
  BUSCA,           // movimento de busca da estratégia
  ATAQUE,          // inimigo à frente
  ALINHANDO,       // girando para colocar o inimigo lateral na frente
  BORDA_RE,        // fuga da borda: ré
  BORDA_GIRO       // fuga da borda: giro para dentro
};

// Etapas da manobra de abertura
enum Abertura { AB_GIRO_180, AB_GIRO_90, AB_AVANCO_CENTRO };

const uint8_t TRIG_PINS[3] = { TRIG_FRENTE, TRIG_ESQ, TRIG_DIR };
const uint8_t ECHO_PINS[3] = { ECHO_FRENTE, ECHO_ESQ, ECHO_DIR };

// Duração máxima do pulso de ECHO que interessa: ida e volta até
// DIST_MAX_INIMIGO_CM (~58 us/cm) + pequena folga. Pulso mais longo = longe demais.
const unsigned long US_TIMEOUT_ECO_US = (unsigned long)DIST_MAX_INIMIGO_CM * 58UL + 300UL;

int           distCm[3]      = { 0, 0, 0 };   // 0 = nada / sem eco
unsigned long tLeitura[3]    = { 0, 0, 0 };
uint8_t       proximoUS      = 0;

Estado        estado         = STANDBY;
Estrategia    estrategia     = ESTRATEGIA_NENHUMA;
Abertura      etapaAbertura  = AB_GIRO_180;
bool          aberturaFeita  = false;

unsigned long tInicioEstado  = 0;
unsigned long tManobra       = 0;  // duração da manobra temporizada atual
int           sentidoGiroBorda = 1; // +1 direita, -1 esquerda
bool          bordaDupla     = false;
int           ladoAlinhamento = 1;  // +1 direita, -1 esquerda
unsigned long tUltimoInimigoFrente = 0;

// Seleção pela mão
Sensor        maoCandidato   = US_NENHUM;
unsigned long tMaoCandidato  = 0;
Sensor        maoSelecionada = US_NENHUM;
unsigned long tUltimaMao     = 0;

bool irEsqBorda = false, irDirBorda = false;

bool ventoinhaLigada = false;
int  escUsAtual = ESC_US_MIN;

// ============================================================================
//  ESC DA VENTOINHA via Timer2  (CTC, prescaler 128 -> 1 tick = 8 us; período 20 ms)
//  Funciona em segundo plano por interrupção: não é afetado pelas leituras
//  bloqueantes dos ultrassônicos. Pinos 3 e 11 continuam funcionando como
//  digitais (só perdem o analogWrite, que não usamos).
// ============================================================================
volatile uint8_t *escPorta;
uint8_t           escMascara;
volatile uint8_t  escTicksPulso     = ESC_US_MIN / 8;
volatile uint16_t escTicksRestantes = 0;
volatile uint8_t  escFase           = 0;
const uint16_t    ESC_TICKS_PERIODO = 2500;   // 20 ms / 8 us

void escIniciar(uint8_t pino) {
  pinMode(pino, OUTPUT);
  digitalWrite(pino, LOW);
  escPorta   = portOutputRegister(digitalPinToPort(pino));
  escMascara = digitalPinToBitMask(pino);
  noInterrupts();
  TCCR2A = _BV(WGM21);              // modo CTC, sem saída de hardware
  TCCR2B = _BV(CS22) | _BV(CS20);   // prescaler 128
  TCNT2  = 0;
  OCR2A  = 249;
  escFase = 0;
  TIMSK2 = _BV(OCIE2A);
  interrupts();
}

void escMicros(int us) {
  us = constrain(us, 800, 2040);   // 2040 us = 255 ticks (limite de 8 bits do Timer2)
  escTicksPulso = (uint8_t)(us / 8);   // 1 byte: escrita atômica
}

ISR(TIMER2_COMPA_vect) {
  if (escFase == 0) {                       // começa o pulso
    *escPorta |= escMascara;
    OCR2A = escTicksPulso - 1;
    escTicksRestantes = ESC_TICKS_PERIODO - escTicksPulso;
    escFase = 1;
    return;
  }
  if (escFase == 1) {                       // fim do pulso
    *escPorta &= ~escMascara;
    escFase = 2;
  }
  // Resto dos 20 ms em pedaços de 8 bits (nunca menores que ~50 ticks).
  if (escTicksRestantes > 300)      { OCR2A = 249; escTicksRestantes -= 250; }
  else if (escTicksRestantes > 255) { uint8_t m = escTicksRestantes / 2; OCR2A = m - 1; escTicksRestantes -= m; }
  else                              { OCR2A = escTicksRestantes - 1; escFase = 0; }
}

// Chamado em todo ciclo do loop(): aplica a rampa até a potência desejada.
// Só liga depois de ESC_TEMPO_ARMAR_MS desde o boot (ESC precisa armar).
void atualizarVentoinha() {
  if (!USAR_VENTOINHA) return;
  static unsigned long tRampa = 0;
  if (millis() - tRampa < 10) return;
  tRampa = millis();

  int alvo = ESC_US_MIN;
  if (ventoinhaLigada && millis() >= ESC_TEMPO_ARMAR_MS)
    alvo = ESC_US_MIN + (long)(ESC_US_MAX - ESC_US_MIN) * constrain(VENTOINHA_POTENCIA_PCT, 0, 100) / 100;

  int passo = (long)(ESC_US_MAX - ESC_US_MIN) * 10 / max(VENTOINHA_RAMPA_MS, 10UL);
  if (passo < 1) passo = 1;
  if (escUsAtual < alvo)      escUsAtual = min(escUsAtual + passo, alvo);
  else if (escUsAtual > alvo) escUsAtual = alvo;          // desligar é imediato
  escMicros(escUsAtual);
}

// ============================================================================
//  MOTORES
// ============================================================================
// vel: -255 (ré) .. +255 (frente)
void motorA(int vel) {
  if (INVERTE_MOTOR_A) vel = -vel;
  vel = (long)vel * COMP_MOTOR_A / 100;
  vel = constrain(vel, -255, 255);
  digitalWrite(PIN_IN1, vel > 0 ? HIGH : LOW);
  digitalWrite(PIN_IN2, vel < 0 ? HIGH : LOW);
  analogWrite(PIN_ENA, abs(vel));
}

void motorB(int vel) {
  if (INVERTE_MOTOR_B) vel = -vel;
  vel = (long)vel * COMP_MOTOR_B / 100;
  vel = constrain(vel, -255, 255);
  digitalWrite(PIN_IN3, vel > 0 ? HIGH : LOW);
  digitalWrite(PIN_IN4, vel < 0 ? HIGH : LOW);
  analogWrite(PIN_ENB, abs(vel));
}

void motores(int esq, int dir) { motorA(esq); motorB(dir); }
void parar()                   { motores(0, 0); }
// lado: +1 gira para a direita (horário), -1 para a esquerda
void girar(int lado, int vel)  { motores(lado * vel, -lado * vel); }

// ============================================================================
//  SENSORES IR
// ============================================================================
bool ehBorda(int leitura, int limiar) {
  bool preto = IR_VALOR_ALTO_NO_PRETO ? (leitura > limiar) : (leitura < limiar);
  return PISTA_PRETA_BORDA_BRANCA ? !preto : preto;
}

// Retorna true se algum IR vê a borda. Rápido (~0,25 ms): chamado várias vezes por ciclo.
bool lerIR() {
  irEsqBorda = ehBorda(analogRead(PIN_IR_ESQ), LIMIAR_IR_ESQ);
  irDirBorda = ehBorda(analogRead(PIN_IR_DIR), LIMIAR_IR_DIR);
  return irEsqBorda || irDirBorda;
}

// ============================================================================
//  ULTRASSÔNICOS  (um sensor por chamada, em rodízio, com timeout curto)
// ============================================================================
int medirCm(uint8_t i) {
  // HC-SR04 sem eco mantém o ECHO em HIGH por até ~38 ms (ou mais em clones).
  // Se ainda estiver ocupado, não dispara de novo: considera "nada".
  if (digitalRead(ECHO_PINS[i]) == HIGH) return 0;

  digitalWrite(TRIG_PINS[i], LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PINS[i], HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PINS[i], LOW);

  // Medição em duas fases (em vez de pulseIn, cujo timeout único inclui a espera
  // pela subida do ECHO e cortava os clones lentos, devolvendo sempre 0):
  // 1) espera o ECHO subir (até US_TIMEOUT_SUBIDA_US)
  const uint8_t pino = ECHO_PINS[i];
  unsigned long t0 = micros();
  while (digitalRead(pino) == LOW) {
    if (micros() - t0 > US_TIMEOUT_SUBIDA_US) return 0;   // sensor não respondeu
  }
  // 2) mede quanto tempo o ECHO fica alto (até o alcance máximo de interesse)
  unsigned long tSubida = micros();
  while (digitalRead(pino) == HIGH) {
    if (micros() - tSubida > US_TIMEOUT_ECO_US) return 0; // além do alcance: "nada"
  }
  return (int)((micros() - tSubida) / 58UL);
}

void atualizarProximoUltrassom() {
  uint8_t i = proximoUS;
  proximoUS = (proximoUS + 1) % 3;
  distCm[i]   = medirCm(i);
  tLeitura[i] = millis();
}

bool inimigo(uint8_t i) {
  if (millis() - tLeitura[i] > VALIDADE_DETECCAO_MS) return false;
  return distCm[i] >= DIST_MIN_VALIDA_CM && distCm[i] <= DIST_MAX_INIMIGO_CM;
}

// Mão perto o suficiente para SELECIONAR o sensor.
bool maoPerto(uint8_t i) {
  return distCm[i] >= DIST_MIN_VALIDA_CM && distCm[i] < DIST_MAO_CM;
}

// Mão ainda PRESENTE (limite mais largo, com histerese): enquanto isso for
// verdade no sensor selecionado, o robô não larga.
bool maoPresente(uint8_t i) {
  return distCm[i] >= DIST_MIN_VALIDA_CM && distCm[i] < DIST_MAO_SOLTA_CM;
}

// ============================================================================
//  MÁQUINA DE ESTADOS
// ============================================================================
void mudarEstado(Estado novo, unsigned long duracao = 0) {
  estado        = novo;
  tInicioEstado = millis();
  tManobra      = duracao;
}

bool manobraTerminou() { return millis() - tInicioEstado >= tManobra; }

// ---------- STANDBY: seleção de estratégia pela mão ----------
void executarStandby() {
  parar();
  atualizarProximoUltrassom();
  unsigned long agora = millis();

  // ---- 1) SELEÇÃO: mão perto (< DIST_MAO_CM) de um sensor por TEMPO_MAO_CONFIRMA_MS.
  // Só salva o sensor; não larga aqui.
  Sensor visto = US_NENHUM;
  for (uint8_t i = 0; i < 3; i++) {
    if (maoPerto(i)) { visto = (Sensor)i; break; }
  }
  if (visto == US_NENHUM) {
    maoCandidato = US_NENHUM;
  } else if (visto != maoCandidato) {    // mão chegou (ou mudou de sensor): começa a contar
    maoCandidato  = visto;
    tMaoCandidato = agora;
  } else if (agora - tMaoCandidato >= TEMPO_MAO_CONFIRMA_MS && maoSelecionada != visto) {
    maoSelecionada = visto;              // salva (ou troca) a estratégia escolhida
    tUltimaMao     = agora;
    if (DEBUG_SERIAL) { Serial.print(F("Selecionado sensor ")); Serial.println(visto); }
  }

  if (maoSelecionada == US_NENHUM) return;  // nada escolhido ainda

  // ---- 2) LARGADA: só quando a mão SAI do sensor selecionado.
  // Enquanto ele ler algo < DIST_MAO_SOLTA_CM (ou outro sensor ainda estiver com a
  // mão perto), a mão está presente e o relógio da retirada é zerado.
  if (maoPresente(maoSelecionada) || visto != US_NENHUM) {
    tUltimaMao = agora;
    return;
  }

  // Mão retirada continuamente por TEMPO_MAO_SOLTA_MS: larga.
  if (agora - tUltimaMao >= TEMPO_MAO_SOLTA_MS) {
    switch (maoSelecionada) {
      case US_DIR:    estrategia = ESTRATEGIA_DIREITA;  break;
      case US_ESQ:    estrategia = ESTRATEGIA_ESQUERDA; break;
      default:        estrategia = ESTRATEGIA_CENTRO;   break;
    }
    mudarEstado(AGUARDA_LARGADA, ATRASO_LARGADA_MS);
  }
}

// ---------- Início da abertura conforme estratégia ----------
void iniciarAbertura() {
  ventoinhaLigada = true;                // liga a sucção junto com a largada (com rampa)
  aberturaFeita = false;
  switch (estrategia) {
    case ESTRATEGIA_DIREITA:
      aberturaFeita = true;              // nada a fazer: já sai em arco
      mudarEstado(BUSCA);
      break;
    case ESTRATEGIA_ESQUERDA:
      etapaAbertura = AB_GIRO_180;
      mudarEstado(ABERTURA, TEMPO_GIRO_180_MS);
      break;
    case ESTRATEGIA_CENTRO:
    default:
      etapaAbertura = AB_GIRO_90;
      mudarEstado(ABERTURA, TEMPO_GIRO_90_MS);
      break;
  }
}

void executarAbertura() {
  switch (etapaAbertura) {
    case AB_GIRO_180:
      girar(+1, VEL_GIRO);
      if (manobraTerminou()) { aberturaFeita = true; mudarEstado(BUSCA); }
      break;
    case AB_GIRO_90:
      girar(CENTRO_GIRA_PARA_DIREITA ? +1 : -1, VEL_GIRO);
      if (manobraTerminou()) {
        etapaAbertura = AB_AVANCO_CENTRO;
        mudarEstado(ABERTURA, TEMPO_AVANCO_CENTRO_MS);
      }
      break;
    case AB_AVANCO_CENTRO:
      motores(VEL_BUSCA_RETO, VEL_BUSCA_RETO);
      if (manobraTerminou()) { aberturaFeita = true; mudarEstado(BUSCA); }
      break;
  }
}

// ---------- Busca (prioridade 4) ----------
void executarBusca() {
  switch (estrategia) {
    case ESTRATEGIA_DIREITA:   // arco para a direita (horário)
      motores(VEL_ARCO_EXTERNA, VEL_ARCO_INTERNA);
      break;
    case ESTRATEGIA_ESQUERDA:  // arco para a esquerda (anti-horário)
      motores(VEL_ARCO_INTERNA, VEL_ARCO_EXTERNA);
      break;
    case ESTRATEGIA_CENTRO:
    default:
      girar(CENTRO_BUSCA_GIRA_DIREITA ? +1 : -1, VEL_GIRO_BUSCA);
      break;
  }
}

// ---------- Borda (prioridade 1) ----------
void iniciarFugaBorda() {
  bordaDupla = irEsqBorda && irDirBorda;
  // Borda à esquerda -> foge girando para a direita, e vice-versa.
  if (!bordaDupla) sentidoGiroBorda = irEsqBorda ? +1 : -1;
  motores(-VEL_RE, -VEL_RE);              // reage na hora, antes de qualquer outra coisa
  mudarEstado(BORDA_RE, TEMPO_RECUO_BORDA_MS);
  // Interrompeu a abertura: a partir daqui segue direto para a busca.
  aberturaFeita = true;
}

void executarFugaBorda() {
  if (estado == BORDA_RE) {
    motores(-VEL_RE, -VEL_RE);
    if (manobraTerminou()) {
      mudarEstado(BORDA_GIRO, bordaDupla ? TEMPO_GIRO_180_MS : TEMPO_GIRO_BORDA_MS);
    }
  } else { // BORDA_GIRO
    girar(sentidoGiroBorda, VEL_GIRO);
    if (manobraTerminou()) mudarEstado(BUSCA);
  }
}

// ---------- Debug ----------
void debug() {
  static unsigned long tDbg = 0;
  if (!DEBUG_SERIAL || millis() - tDbg < DEBUG_INTERVALO_MS) return;
  tDbg = millis();
  static const char* nomes[] = { "STANDBY", "AGUARDA", "ABERTURA", "BUSCA",
                                 "ATAQUE", "ALINHANDO", "BORDA_RE", "BORDA_GIRO" };
  Serial.print(nomes[estado]);
  Serial.print(F(" | estr="));  Serial.print(estrategia);
  Serial.print(F(" | F="));     Serial.print(distCm[US_FRENTE]);
  Serial.print(F(" E="));       Serial.print(distCm[US_ESQ]);
  Serial.print(F(" D="));       Serial.print(distCm[US_DIR]);
  Serial.print(F(" | IR="));    Serial.print(analogRead(PIN_IR_ESQ));
  Serial.print('/');            Serial.print(analogRead(PIN_IR_DIR));
  Serial.print(irEsqBorda ? F(" [BE]") : F(""));
  Serial.print(irDirBorda ? F(" [BD]") : F(""));
  if (USAR_VENTOINHA) { Serial.print(F(" | ESC=")); Serial.print(escUsAtual); }
  Serial.println();
}

// ============================================================================
//  SETUP / LOOP
// ============================================================================
void setup() {
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_ENB, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  parar();

  for (uint8_t i = 0; i < 3; i++) {
    pinMode(TRIG_PINS[i], OUTPUT);
    digitalWrite(TRIG_PINS[i], LOW);
    pinMode(ECHO_PINS[i], INPUT);
  }

  // ESC: sinal mínimo desde o boot para ela armar (bipes) enquanto o robô está em STANDBY.
  if (USAR_VENTOINHA) { escIniciar(PIN_ESC); escMicros(ESC_US_MIN); }

  if (DEBUG_SERIAL) {
    Serial.begin(115200);
    Serial.println(F("Sumo pronto. STANDBY: aproxime a mao de um sensor."));
  }
  mudarEstado(STANDBY);
}

void loop() {
  debug();
  atualizarVentoinha();

  // ---- Antes da largada ----
  if (estado == STANDBY) { executarStandby(); return; }
  if (estado == AGUARDA_LARGADA) {
    parar();
    if (manobraTerminou()) iniciarAbertura();
    return;
  }

  // ===== PRIORIDADE 1: BORDA =====
  // Na ré é esperado que os IR ainda vejam a borda: não reinicia a fuga.
  // No giro, se a borda reaparecer, reinicia a fuga (ré de novo).
  bool borda = lerIR();
  if (borda && estado != BORDA_RE) { iniciarFugaBorda(); return; }
  if (estado == BORDA_RE || estado == BORDA_GIRO) { executarFugaBorda(); return; }

  // Lê UM ultrassônico (bloqueia no máx. ~US_TIMEOUT_SUBIDA_US + US_TIMEOUT_ECO_US)
  // e confere a borda de novo logo depois.
  atualizarProximoUltrassom();
  if (lerIR()) { iniciarFugaBorda(); return; }

  unsigned long agora = millis();

  // ===== PRIORIDADE 2: ATAQUE FRONTAL =====
  if (inimigo(US_FRENTE)) {
    tUltimoInimigoFrente = agora;
    if (estado != ATAQUE) mudarEstado(ATAQUE);
    motores(VEL_ATAQUE, VEL_ATAQUE);
    return;
  }
  // Perdeu o eco por instantes durante o empurrão: continua empurrando.
  if (estado == ATAQUE && agora - tUltimoInimigoFrente < TEMPO_MEMORIA_ATAQUE_MS) {
    motores(VEL_ATAQUE, VEL_ATAQUE);
    return;
  }

  // ===== PRIORIDADE 3: ALINHAMENTO LATERAL =====
  bool vEsq = inimigo(US_ESQ), vDir = inimigo(US_DIR);
  if (vEsq || vDir) {
    // Se os dois veem, vai para o mais próximo.
    if (vEsq && vDir) ladoAlinhamento = (distCm[US_ESQ] <= distCm[US_DIR]) ? -1 : +1;
    else              ladoAlinhamento = vEsq ? -1 : +1;
    if (estado != ALINHANDO) mudarEstado(ALINHANDO, TEMPO_MAX_ALINHAMENTO_MS);
    else                     tInicioEstado = agora; // ainda vendo: renova o tempo limite
    girar(ladoAlinhamento, VEL_GIRO_ALINHA);
    return;
  }
  // O lateral perdeu o inimigo, mas a frente ainda não achou: continua girando
  // para o mesmo lado até a frente enxergar ou estourar o tempo limite.
  if (estado == ALINHANDO && !manobraTerminou()) {
    girar(ladoAlinhamento, VEL_GIRO_ALINHA);
    return;
  }

  // ===== PRIORIDADE 4: ESTRATÉGIA =====
  if (!aberturaFeita) {
    if (estado != ABERTURA) {
      // Abertura interrompida por ataque/alinhamento: abandona e vai para a busca.
      aberturaFeita = true;
      mudarEstado(BUSCA);
    } else {
      executarAbertura();
      return;
    }
  }
  if (estado != BUSCA) mudarEstado(BUSCA);
  executarBusca();
}
