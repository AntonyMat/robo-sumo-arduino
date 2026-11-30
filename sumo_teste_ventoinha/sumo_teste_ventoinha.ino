/*
 * ============================================================================
 *  SUMÔ — TESTE DA VENTOINHA DE SUCÇÃO (ESC S-25A + Readytosky MT2204 2300KV)
 * ============================================================================
 *  O sinal da ESC é gerado pelo Timer2 (código próprio, sem bibliotecas).
 *  NÃO use a biblioteca Servo: ela usa o Timer1 e desliga o PWM dos pinos
 *  9 e 10 (ENB/ENA das rodas).
 *
 *  LIGAÇÃO
 *    ESC fio de sinal (branco/amarelo/laranja) -> pino A2 do Arduino
 *    ESC fio preto/marrom (GND do sinal)       -> GND do Arduino
 *    ESC fio vermelho (BEC 5 V)                -> NÃO LIGAR (isole com fita),
 *                                                 a não ser que o Arduino seja
 *                                                 alimentado SÓ por ele
 *    ESC fios grossos vermelho/preto           -> bateria (2S ou 3S)
 *    ESC 3 fios do motor                       -> 3 fios do MT2204 (qualquer ordem;
 *                                                 trocar 2 deles inverte o sentido)
 *
 *  !!! PRIMEIROS TESTES SEM A HÉLICE !!!
 *
 *  Serial Monitor: 115200 baud, "Nova linha". Comandos:
 *    h            menu
 *    p <0-100>    potência em %, com rampa suave.  Ex: p 30
 *    u <us>       pulso direto em microssegundos (1000..2000)
 *    t <pct> <ms> liga na potência por um tempo e desliga. Ex: t 50 3000
 *    s  (ou 0)    PARA na hora (1000 us)
 *    c            calibração da faixa da ESC (siga as instruções na tela)
 * ============================================================================
 */

// ---------------- AJUSTE AQUI ----------------
const uint8_t PIN_ESC = A2;
const int  ESC_US_MIN = 1000;           // motor parado
const int  ESC_US_MAX = 2000;           // potência máxima
const int  POTENCIA_MAX_PCT = 100;      // limite de segurança nos testes (ex.: 60)
const unsigned long RAMPA_MS = 500;     // tempo para ir de 0 a 100% (evita pico de corrente)

// Pinos de ENA/ENB das rodas: ficam em LOW (rodas paradas) durante o teste.
const uint8_t PIN_ENA = 10, PIN_ENB = 9;

// ============================================================================
//  ESC via Timer2  (CTC, prescaler 128 -> 1 tick = 8 us; período de 20 ms)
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
  TCCR2A = _BV(WGM21);              // modo CTC, sem saída de hardware nos pinos 3/11
  TCCR2B = _BV(CS22) | _BV(CS20);   // prescaler 128
  TCNT2  = 0;
  OCR2A  = 249;
  escFase = 0;
  TIMSK2 = _BV(OCIE2A);
  interrupts();
}

// Define a largura do pulso (resolução de 8 us).
void escMicros(int us) {
  us = constrain(us, 800, 2040);   // 2040 us = 255 ticks (limite de 8 bits do Timer2)
  escTicksPulso = (uint8_t)(us / 8);   // escrita de 1 byte: atômica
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
  // Resto dos 20 ms em pedaços que cabem em 8 bits (nunca menores que ~50 ticks).
  if (escTicksRestantes > 300)      { OCR2A = 249; escTicksRestantes -= 250; }
  else if (escTicksRestantes > 255) { uint8_t m = escTicksRestantes / 2; OCR2A = m - 1; escTicksRestantes -= m; }
  else                              { OCR2A = escTicksRestantes - 1; escFase = 0; }
}

// ============================================================================
//  Controle com rampa
// ============================================================================
int usAtual = ESC_US_MIN;
int usAlvo  = ESC_US_MIN;
bool semRampa = false;                  // usado na calibração
unsigned long tFimTeste = 0;
bool testeTemporizado = false;
uint8_t etapaCalib = 0;

int pctParaUs(int pct) {
  pct = constrain(pct, 0, POTENCIA_MAX_PCT);
  return ESC_US_MIN + (long)(ESC_US_MAX - ESC_US_MIN) * pct / 100;
}

void parar() {
  usAlvo = usAtual = ESC_US_MIN;
  escMicros(ESC_US_MIN);
  testeTemporizado = false;
}

void atualizarRampa() {
  static unsigned long tRampa = 0;
  if (millis() - tRampa < 10) return;
  tRampa = millis();
  int passo = (long)(ESC_US_MAX - ESC_US_MIN) * 10 / RAMPA_MS;
  if (passo < 1) passo = 1;
  if (semRampa) usAtual = usAlvo;
  else if (usAtual < usAlvo) usAtual = min(usAtual + passo, usAlvo);
  else if (usAtual > usAlvo) usAtual = max(usAtual - passo, usAlvo);
  escMicros(usAtual);
}

void mostrar() {
  Serial.print(F("Pulso alvo=")); Serial.print(usAlvo);
  Serial.print(F(" us (")); Serial.print((long)(usAlvo - ESC_US_MIN) * 100 / (ESC_US_MAX - ESC_US_MIN));
  Serial.println(F("%)"));
}

void menu() {
  Serial.println(F("\n===== TESTE VENTOINHA ====="));
  Serial.println(F("p <0-100>   potencia %        u <us>  pulso direto"));
  Serial.println(F("t <pct> <ms> liga por um tempo  s/0     PARA"));
  Serial.println(F("c           calibracao da faixa da ESC"));
  Serial.println(F("PRIMEIRO TESTE SEM HELICE!"));
}

void processar(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;
  char c = cmd.charAt(0);
  String resto = cmd.substring(1); resto.trim();

  if (c == 's' || c == '0') { parar(); Serial.println(F("PARADO.")); return; }

  switch (c) {
    case 'h': menu(); break;
    case 'p': semRampa = false; testeTemporizado = false; usAlvo = pctParaUs(resto.toInt()); mostrar(); break;
    case 'u': semRampa = false; testeTemporizado = false; usAlvo = constrain(resto.toInt(), ESC_US_MIN, pctParaUs(POTENCIA_MAX_PCT)); mostrar(); break;
    case 't': {
      int sp = resto.indexOf(' ');
      int pct = (sp > 0) ? resto.substring(0, sp).toInt() : resto.toInt();
      long ms = (sp > 0) ? resto.substring(sp + 1).toInt() : 2000;
      semRampa = false;
      usAlvo = pctParaUs(pct);
      tFimTeste = millis() + ms;
      testeTemporizado = true;
      mostrar();
      Serial.print(F("por ")); Serial.print(ms); Serial.println(F(" ms"));
      break;
    }
    case 'c':
      if (etapaCalib == 0) {
        Serial.println(F("CALIBRACAO: 1) DESCONECTE a bateria da ESC e TIRE a helice."));
        Serial.println(F("            2) Digite 'c' de novo."));
        etapaCalib = 1;
      } else if (etapaCalib == 1) {
        semRampa = true; usAlvo = ESC_US_MAX;
        Serial.println(F("Sinal no MAXIMO. Agora CONECTE a bateria da ESC."));
        Serial.println(F("Espere os bipes de 'maximo' (geralmente 2 bipes) e digite 'c'."));
        etapaCalib = 2;
      } else {
        semRampa = true; usAlvo = ESC_US_MIN;
        Serial.println(F("Sinal no MINIMO. Espere os bipes de confirmacao. Calibrado!"));
        etapaCalib = 0;
      }
      break;
    default: Serial.println(F("Comando desconhecido. 'h' = menu")); break;
  }
}

void setup() {
  pinMode(PIN_ENA, OUTPUT); digitalWrite(PIN_ENA, LOW);
  pinMode(PIN_ENB, OUTPUT); digitalWrite(PIN_ENB, LOW);

  escIniciar(PIN_ESC);
  escMicros(ESC_US_MIN);          // sinal mínimo = ESC arma
  Serial.begin(115200);
  menu();
  Serial.println(F("Sinal no minimo. Conecte a bateria da ESC e espere os bipes de armado."));
}

void loop() {
  if (Serial.available()) processar(Serial.readStringUntil('\n'));
  if (testeTemporizado && (long)(millis() - tFimTeste) >= 0) {
    usAlvo = ESC_US_MIN;
    testeTemporizado = false;
    Serial.println(F("Fim do teste temporizado."));
  }
  atualizarRampa();
}
