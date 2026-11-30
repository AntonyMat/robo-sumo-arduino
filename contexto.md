# Contexto do projeto (para continuar em outra conversa com o Claude)

> Este arquivo resume tudo o que já foi decidido e corrigido no projeto, para que uma nova conversa com o Claude (em outro computador) continue de onde parou.
> **Claude:** leia este arquivo inteiro antes de mexer no código. Responda sempre em **português (Brasil)**. Mantenha este arquivo atualizado quando algo importante mudar.

Última atualização: 29/11/2026.

---

## 1. O projeto

Robô **sumô autônomo** com Arduino Uno.
- Arena: círculo de **100 cm** de diâmetro com **borda de 20 mm**. Padrão: pista branca, borda preta (há flag para inverter).
- Vence quem empurrar o adversário para fora.
- Repositório: `git@github.com:AntonyMat/robo-sumo-arduino.git` (privado, branch `main`).

## 2. Hardware e pinagem (Arduino Uno)

| Item | Pinos |
|---|---|
| L298N motor A (**esquerdo**) | ENA = 10 (PWM), IN1 = 13, IN2 = 12 |
| L298N motor B (**direito**) | ENB = 9 (PWM), IN3 = 11, IN4 = 8 |
| HC-SR04 frente | TRIG 3, ECHO 2 |
| HC-SR04 esquerda | TRIG 7, ECHO 6 |
| HC-SR04 direita | TRIG 5, ECHO 4 |
| IR de linha (analógico) | esquerdo A0, direito A1 |
| ESC da ventoinha (opcional) | sinal em A2 (Timer2) |

- Ventoinha de sucção: ESC S-25A + brushless Readytosky MT2204 2300KV.
- **Não usar a biblioteca Servo**: ela usa o Timer1 e desliga o PWM dos pinos 9/10 (rodas). A ESC é gerada por código próprio no **Timer2**, por isso os pinos 3 e 11 não podem usar `analogWrite` (só digital, o que já é o caso).
- Pino 13 (IN1) pisca no boot do Uno, então o motor esquerdo dá um tranco ao ligar ou reiniciar.

## 3. Arquivos

| Arquivo | Função |
|---|---|
| `sumo_robo/sumo_robo.ino` | Código de competição |
| `sumo_calibracao/sumo_calibracao.ino` | Calibração por Serial Monitor (115200, "Nova linha"): `i` IR, `u` ultrassom (mostra atraso do ECHO), `1-4` motores, `f/t/e/d`, `g/G <ms>` giros, `c <ms>`, `b <ms>`, `o ext int ms` arco, `v <pwm>`, `k <A%> <B%>` compensação |
| `sumo_teste_arco/sumo_teste_arco.ino` | Teste do arco **sem cabo**: lado e velocidades fixos no código, com a mesma fuga de borda do principal. `TEMPO_ARCO_MS = 0` = sem limite; `USAR_FUGA_BORDA` para diagnóstico |
| `sumo_teste_ventoinha/sumo_teste_ventoinha.ino` | Teste da ESC/ventoinha pelo Serial |
| `GUIA.md` | Upload, ordem de calibração (etapas 1, 1b, 2–8), ventoinha, problemas comuns |
| `README.md` | Resumo do repositório |

Compilação (neste PC havia Arduino IDE 1.8.19):
```bash
arduino --verify --board arduino:avr:uno sumo_robo/sumo_robo.ino
```

## 4. Como o código principal funciona

- **Largada sem botões (STANDBY):** a mão a menos de `DIST_MAO_CM` de um sensor por 200 ms **seleciona** a estratégia, sem largar. O robô só parte quando o sensor selecionado lê mais de `DIST_MAO_SOLTA_CM` (20 cm), ou nada, por `TEMPO_MAO_SOLTA_MS` (300 ms). Essa histerese foi pedida porque o robô largava com a mão ainda no sensor.
  - Direita: arco horário. Esquerda: gira 180° e faz arco anti-horário. Frente: gira 90°, avança ao centro e gira varrendo.
- **Prioridades no `loop()`:** 1) borda (IR): ré + giro para o lado oposto (os dois IR: 180°); 2) inimigo na frente: PWM 255; 3) inimigo na lateral: gira até a frente ver (memória de 450 ms); 4) busca da estratégia.
- **Sem `delay()` após a largada:** todas as manobras são estados com `millis()`.
- **Ultrassom:** um sensor por ciclo (rodízio), com IR lido antes e depois. **Não usa `pulseIn`**: a medição é manual em duas fases. Primeiro espera o ECHO subir (até `US_TIMEOUT_SUBIDA_US` = 4000 µs); depois mede o pulso até `DIST_MAX_INIMIGO_CM`. Se o ECHO ainda estiver alto (sensor ocupado), pula a leitura.
- **Compensação de motor:** `COMP_MOTOR_A/B` em % (100 = sem compensação).
- **Ventoinha:** `USAR_VENTOINHA = false` por padrão. Quando ativa, liga na largada com rampa.

## 5. Valores calibrados atuais (`sumo_robo.ino`)

- IR: `LIMIAR_IR_ESQ = 285`, `LIMIAR_IR_DIR = 335`, `IR_VALOR_ALTO_NO_PRETO = true`.
- `DIST_MAX_INIMIGO_CM = 35`, `DIST_MAO_CM = 5`, `DIST_MAO_SOLTA_CM = 20`.
- `TEMPO_GIRO_90_MS = 310`, `TEMPO_GIRO_180_MS = 620`, `TEMPO_AVANCO_CENTRO_MS = 600`, `TEMPO_RECUO_BORDA_MS = 250`, `TEMPO_GIRO_BORDA_MS = 300`.
- `VEL_ARCO_EXTERNA = 130` e `VEL_ARCO_INTERNA = 180`. **Atenção: estão invertidos** (a externa deve ser a maior). Já foi avisado ao usuário, que ainda não confirmou se é de propósito.
- `INVERTE_MOTOR_A/B = false` no principal. No `sumo_teste_arco` o usuário pôs `INVERTE_MOTOR_A = true`; os sketches devem ficar iguais.
- `DEBUG_SERIAL = true` (pôr `false` na competição).

## 6. Histórico de problemas e soluções

1. **Ré do motor esquerdo não funcionava** (`G`/`2`): era hardware, no fio do pino 12 → IN2.
2. **Ultrassônicos da frente/direita travados em 0 no código principal:** clones do HC-SR04 demoram ~2,2 ms para subir o ECHO (medido: frente 2240 µs, esquerda 2248 µs, direita 432 µs). O timeout único do `pulseIn` (~3 ms com 35 cm) cortava a leitura. Solução: medição em duas fases (seção 4).
3. **Robô largava com a mão ainda no sensor:** corrigido com histerese de seleção/largada.
4. **Teste do arco:** o usuário quis um sketch simples, sem interação, e depois com a mesma fuga de borda do principal. `10000000000` não cabe em `unsigned long`; virou `0 = sem limite`.
5. **Robô dando ré sem parar no teste do arco:** suspeitas: IR vendo "borda" o tempo todo (limiar/iluminação) ou a inversão de motor diferente entre sketches.
6. **Motor A muito mais lento que o B:** era **mau contato nos cabos** entre o Arduino e o L298N (resolvido pelo usuário). A compensação `k` ficou disponível, mas deve ficar em 100%.

## 7. Pendências / em aberto

- **Robô "para no nada" durante o código principal.** O código não tem `parar()` após a largada. Hipótese principal: **reset do Arduino por queda de tensão (brownout)** nos picos de corrente (largada, ataque 255, inversão frente→ré na borda). Hipótese secundária: PWM baixo demais para vencer o atrito (`VEL_GIRO_BUSCA = 150`, `VEL_ARCO_EXTERNA = 130`).
  - Perguntas feitas ao usuário, **ainda sem resposta**: depois de parar, volta sozinho ou só com a mão? Para num momento específico? O Arduino é alimentado pela mesma bateria dos motores?
  - Soluções propostas: bateria separada para o Arduino (GND comum), capacitor de 470–1000 µF no L298N, bateria carregada.
- Confirmar `VEL_ARCO_EXTERNA` > `VEL_ARCO_INTERNA`.
- Ventoinha: integrada mas não testada com ESC/motor reais.

## 8. Preferências do usuário

- Fala português, de forma bem direta; prefere soluções simples e práticas.
- Testa tudo no robô real e reporta o resultado; às vezes edita o código diretamente (respeitar as edições dele).
- Não gosta de interações complexas quando pede algo simples: por exemplo, pediu um teste do arco sem controle pela mão.
