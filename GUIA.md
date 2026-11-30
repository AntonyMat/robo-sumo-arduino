# Guia prático: robô sumô (Arduino Uno)

## Arquivos

| Pasta / arquivo | O que é |
|---|---|
| `sumo_robo/sumo_robo.ino` | Código de competição |
| `sumo_calibracao/sumo_calibracao.ino` | Ferramenta de calibração pelo Serial Monitor |
| `sumo_teste_arco/sumo_teste_arco.ino` | Teste do arco na arena, sem cabo (lado e velocidades fixos no código) |
| `sumo_teste_ventoinha/sumo_teste_ventoinha.ino` | Teste da ventoinha de sucção (ESC + brushless) pelo Serial Monitor |
| `GUIA.md` | Este guia |

> A Arduino IDE exige que o `.ino` fique numa pasta com o **mesmo nome** do arquivo, por isso cada sketch tem a sua pasta.

---

## 1. Upload para o Arduino Uno

1. Instale a **Arduino IDE** (2.x ou 1.8.x) em arduino.cc.
2. Ligue o Uno ao PC pelo USB.
3. **Desconecte (ou desligue) a bateria dos motores** durante o upload. O pino 13 (IN1) pisca no boot do Uno e pode dar um "tranco" no motor esquerdo.
4. Na IDE: **Arquivo → Abrir** → escolha o `.ino` desejado.
5. **Ferramentas → Placa → Arduino AVR Boards → Arduino Uno**.
6. **Ferramentas → Porta** → a porta do Uno (`COMx` no Windows, `/dev/ttyACM0` ou `/dev/ttyUSB0` no Linux, `/dev/cu.usbmodem…` no macOS).
7. Clique em **✓ Verificar** e depois em **→ Carregar**.
8. Para o sketch de calibração: **Ferramentas → Monitor Serial**, ajuste para **115200 baud** e **"Nova linha"** (Newline).

**Linux:** se aparecer "permission denied" na porta, rode o comando abaixo e faça logout/login:

```bash
sudo usermod -aG dialout $USER
```

**Clones com CH340:** se a porta não aparecer, instale o driver CH340.

---

## 2. Antes de calibrar: checagem elétrica

- **GND comum**: o GND do L298N, o GND do Arduino e o negativo da bateria precisam estar ligados juntos.
- **Jumpers ENA/ENB do L298N**: **retire os jumpers** dos pinos ENA e ENB. Se ficarem, o PWM do Arduino não controla a velocidade.
- O L298N perde cerca de 2 V. Com bateria de 7,4 V, os motores recebem uns 5,5 V. Lembre disso ao escolher o PWM.
- Os HC-SR04 precisam de 5 V estáveis. Se as leituras oscilarem quando os motores ligam, alimente os sensores pelo 5 V do Arduino e ponha um capacitor (100–470 µF) perto dele.

---

## 3. Ordem ideal de calibração

Grave o **`sumo_calibracao`** e siga a ordem abaixo. Cada etapa depende da anterior.

### Etapa 1: sentido dos motores (robô suspenso, rodas no ar)

| Comando | Esperado |
|---|---|
| `1` | roda **esquerda** gira para **frente** |
| `2` | roda esquerda para trás |
| `3` | roda **direita** para **frente** |
| `4` | roda direita para trás |
| `f` / `t` | as duas para frente / para trás |
| `e` / `d` | gira no eixo para a esquerda / direita |

- Se o `1` mexer a roda **direita**, os motores estão trocados: inverta os fios dos motores entre as saídas OUT1/OUT2 e OUT3/OUT4 do L298N.
- Se a roda certa girar **ao contrário**, mude `INVERTE_MOTOR_A` (esquerdo) ou `INVERTE_MOTOR_B` (direito) para `true` **nos dois sketches**, grave de novo e repita.
- Só siga para a próxima etapa quando `f`, `t`, `e` e `d` estiverem todos certos.

### Etapa 1b: motores com a mesma velocidade (no chão)

Se um motor girar mais devagar que o outro no mesmo PWM, primeiro descarte as causas de hardware:
- **Jumper ENA/ENB:** se o motor rápido continua igual com `v 100` e com `v 255`, o jumper do pino EN dele ainda está no L298N.
- **Trocar os motores de saída no L298N:** se a lentidão **acompanha o motor**, a causa é o motor ou a caixa de redução (atrito, roda raspando, eixo torto). Se **fica no mesmo lado**, a causa é o canal do L298N ou o fio do EN.
- Mau contato em borne, fio fino ou emenda solta no motor lento.

Depois, compense no software:
1. `v 200`, depois `f`: o robô deve andar reto por 1 s. Se ele puxar para um lado, o motor desse lado é o mais **lento**.
2. Reduza o motor **mais rápido** com `k <A%> <B%>`. Exemplo: se o B (direito) é mais rápido, use `k 100 85` e repita o `f`.
3. Ajuste até andar reto e copie os valores para `COMP_MOTOR_A` e `COMP_MOTOR_B` no `sumo_robo.ino` e no `sumo_teste_arco.ino`.

> A compensação **reduz** a potência máxima do motor rápido: com `B = 85`, o ataque fica com 255 no A e ~217 no B. Se precisar de mais de 20–25% de compensação, resolva a causa de hardware.

### Etapa 2: sensores IR (na arena real, com a iluminação do local)

1. Digite `i`. Depois `r` para zerar mínimo e máximo.
2. Passe o robô devagar (com a mão) do **branco** da pista para a **borda preta**, várias vezes, com os dois sensores.
3. Anote os valores no branco e no preto de cada sensor. O sketch já mostra `limiar~` (média entre mínimo e máximo).
4. No `sumo_robo.ino`:
   - `LIMIAR_IR_ESQ` e `LIMIAR_IR_DIR` = valor médio sugerido.
   - Se o **preto** deu valor **menor** que o branco, mude `IR_VALOR_ALTO_NO_PRETO = false`.
   - Pista preta com borda branca: `PISTA_PRETA_BORDA_BRANCA = true` (os limiares continuam os mesmos).
5. **Altura do sensor:** os TCRT5000 funcionam melhor a 3–8 mm do chão. A diferença branco/preto deve ser de pelo menos ~200 pontos. Se for menor, aproxime o sensor do chão.
6. A borda tem só 20 mm. Os sensores precisam ficar **o mais à frente possível** do robô, para ver a borda antes das rodas chegarem nela.

### Etapa 3: ultrassônicos

1. Digite `u`.
2. Coloque um objeto (ou o robô adversário) a 10, 30, 50 e 70 cm de cada sensor e confira se a leitura bate (±2 cm).
3. Confira a **mão a ~5 cm** de cada sensor (precisa dar menos que `DIST_MAO_CM = 10`).
4. Com o robô no centro da arena, veja se algum sensor "enxerga" coisas **fora** da arena (pessoas, mesa, parede). Se enxergar, reduza `DIST_MAX_INIMIGO_CM` (padrão 70).
5. `---` significa sem eco (nada no alcance), o que é normal.
6. Adversário baixo ou com rampa muito inclinada pode não refletir o ultrassom. Teste com um robô parecido com os da competição.

### Etapa 4: giros de 90° e 180° (no chão da arena, bateria carregada)

Os tempos dependem do PWM, da bateria e do atrito. Calibre **com o mesmo PWM do código** (`VEL_GIRO = 200`):

1. `v 200`
2. Marque a direção da frente do robô com uma fita.
3. `g 280` → gira para a direita por 280 ms. Ajuste o número até dar **exatamente 90°**.
4. `g 560` → ajuste até dar **180°** (normalmente é um pouco menos que o dobro do tempo de 90°, por causa da aceleração).
5. Confira também para a esquerda com `G <ms>`.
6. Grave os valores em `TEMPO_GIRO_90_MS` e `TEMPO_GIRO_180_MS`.

> Recalibre sempre com a bateria carregada. Bateria fraca = giro menor.

### Etapa 5: avanço até o centro

1. `v 170` (igual a `VEL_BUSCA_RETO`).
2. Ponha o robô encostado na borda, virado para o centro.
3. `c 600` → ajuste até a **frente do robô** parar no centro (~50 cm menos o comprimento do robô).
4. Grave em `TEMPO_AVANCO_CENTRO_MS`.

### Etapa 6: recuo de borda

1. `v 200` (igual a `VEL_RE`).
2. `b 250` → o robô deve recuar uns 8–12 cm (o suficiente para os IR saírem da borda com folga).
3. Grave em `TEMPO_RECUO_BORDA_MS`. `TEMPO_GIRO_BORDA_MS` (padrão 300) deve dar uns 100–120°.

### Etapa 7: raio do arco (estratégias direita/esquerda)

1. `o 180 130 4000` → roda esquerda a 180, direita a 130, por 4 s.
2. O robô deve descrever um círculo de **~70–80 cm de diâmetro**, por dentro da borda.
   - Círculo **grande demais** (sai da arena): diminua a roda interna (ex.: `o 180 110 4000`).
   - Círculo **pequeno demais**: aumente a roda interna.
3. Grave em `VEL_ARCO_EXTERNA` e `VEL_ARCO_INTERNA`.

**Sem cabo (recomendado):** use o `sumo_teste_arco`.
1. No topo do arquivo, defina `ARCO_PARA_DIREITA`, `VEL_ARCO_EXTERNA` e `VEL_ARCO_INTERNA`.
2. Grave, desconecte o USB e ligue o robô na arena.
3. Depois de 1 s, ele faz o arco. Se um IR vir a borda, faz a mesma fuga do código principal (ré + giro para dentro) e volta ao arco.
4. Com `TEMPO_ARCO_MS = 0` roda até desligar. Para testar outras velocidades, edite e grave de novo.

Referência: raio ≈ (bitola/2) × (ext + int) / (ext − int). Com bitola de 12 cm, 180/130 dá raio de ~37 cm.

### Etapa 8: teste completo com o código de competição

1. Copie todos os valores calibrados para o bloco **CONFIGURAÇÃO E CALIBRAÇÃO** do `sumo_robo.ino`.
2. Para acompanhar pelo cabo USB, use `DEBUG_SERIAL = true`. **Volte para `false` na competição.**
3. Grave e teste, nesta ordem:
   1. **Borda:** largue o robô sem adversário com cada estratégia e deixe rodar 1 minuto. Ele **nunca** pode cair. Se passar da borda, aumente a distância dos IR à frente do robô, reduza as velocidades de busca ou aumente `TEMPO_RECUO_BORDA_MS`.
   2. **Ataque frontal:** coloque uma caixa à frente. O robô deve acelerar a 255 e empurrá-la até a borda, depois recuar.
   3. **Alinhamento:** coloque a caixa ao lado. O robô deve girar até ela ficar na frente e então atacar. Se passar do ponto ou não chegar, ajuste `VEL_GIRO_ALINHA` e `TEMPO_MAX_ALINHAMENTO_MS`.
   4. **Seleção pela mão:** confira as 3 estratégias.

---

## 4. Como largar na competição

1. Ligue o robô na posição de largada. Ele fica parado em **STANDBY**.
2. Aproxime a mão a **< 10 cm** do sensor da estratégia escolhida e segure por **~0,3 s**:
   - **Direita** → circula em arco no sentido horário.
   - **Esquerda** → gira 180° e circula no sentido anti-horário.
   - **Frente** → gira 90° (para a direita, configurável em `CENTRO_GIRA_PARA_DIREITA`), vai ao centro e gira varrendo.
3. Enquanto a mão estiver a menos de 20 cm (`DIST_MAO_SOLTA_CM`) do sensor, o robô **só guarda a escolha e continua parado**.
4. **Retire a mão** (para longe, mais de 20 cm, ou para o lado): o robô parte ~0,3 s depois (`TEMPO_MAO_SOLTA_MS`).
5. Se mudar de ideia antes de retirar a mão, segure a mão no outro sensor por 0,2 s: vale o último selecionado.

> Muitas regras de sumô exigem **5 s** entre o sinal de largada e o movimento. Se for o seu caso, use `ATRASO_LARGADA_MS = 5000`.

**Cuidado:** em STANDBY, qualquer coisa a menos de 10 cm de um sensor seleciona uma estratégia. Não deixe o robô encostado em nada.

---

## 5. Como o código decide (resumo técnico)

- **Rodízio dos ultrassônicos:** a cada ciclo do `loop()` só **um** HC-SR04 é lido, com `pulseIn` com timeout de ~5 ms (calculado a partir de `DIST_MAX_INIMIGO_CM`). Os IR são lidos **antes e depois** dessa leitura. Assim, o pior intervalo entre duas leituras de IR fica em ~5–6 ms. A 1 m/s, isso equivale a ~6 mm, bem menos que os 20 mm da borda.
- **Sensor "ocupado":** sem eco, o HC-SR04 mantém o ECHO em nível alto por até ~38 ms. O código não dispara o sensor de novo enquanto isso acontece, para não travar.
- **Manobras com `millis()`:** giros, ré e avanço ao centro são estados temporizados. Nenhum `delay()` trava o robô, e a borda é checada em todo ciclo, inclusive durante a abertura.
- **Fuga da borda:** a ré é imediata. Se só o IR esquerdo viu a borda, o robô gira para a direita (e vice-versa). Se os dois viram, gira 180°. Se a borda reaparecer durante o giro, a fuga recomeça.
- **Memória curta:** o ataque continua por 150 ms se o eco falhar durante o empurrão. O alinhamento continua girando para o mesmo lado até a frente achar o adversário, por no máximo 450 ms.

---

## 6. Problemas comuns

| Sintoma | Causa provável / solução |
|---|---|
| Robô dá um tranco ao ligar ou gravar | Pino 13 (IN1) pisca no boot. É normal; segure o robô ou grave com os motores desligados. |
| Motores não variam velocidade | Jumpers ENA/ENB ainda no L298N. |
| Ultrassônicos dão leituras malucas com motores ligados | Ruído na alimentação: capacitor no 5 V, fios curtos, GND comum. |
| Robô cai na borda | IR muito atrás ou altos demais, limiar errado, velocidade de busca alta. |
| Robô fica "tremendo" na borda | `TEMPO_RECUO_BORDA_MS` curto demais: os IR ainda veem a borda quando o giro começa. |
| Seleciona estratégia sozinho | Algo a < 10 cm de um sensor (fios, rampa, mesa). Reduza `DIST_MAO_CM` ou reposicione. |
| Gira sem parar procurando | Normal na estratégia Centro sem adversário. Nas outras, pode ser um sensor lateral vendo algo fixo. |

---

## 7. Ventoinha de sucção (ESC S-25A + Readytosky MT2204 2300KV)

> **Antes de tudo, confira o regulamento.** Muitas competições de sumô proíbem dispositivos de sucção.

### Ligação

| ESC | Liga em |
|---|---|
| Fio de sinal (branco/amarelo/laranja) | pino **A2** do Arduino |
| Fio preto/marrom do conector de sinal | **GND** do Arduino |
| Fio vermelho do conector de sinal (BEC 5 V) | **não ligar** (isole com fita), a menos que o Arduino seja alimentado só por ele |
| Fios grossos vermelho/preto | bateria LiPo 2S ou 3S |
| 3 fios do motor | 3 fios do MT2204, em qualquer ordem. Trocar 2 deles inverte o sentido. |

- **Por que A2 e não a biblioteca Servo:** a `Servo` usa o Timer1, que gera o PWM dos pinos 9 e 10 (ENB/ENA). As rodas perderiam o controle de velocidade. O código gera o sinal da ESC no Timer2, por interrupção, em segundo plano.
- **Corrente:** o MT2204 pode puxar 10–15 A. Se a mesma bateria alimentar tudo, use uma LiPo com C suficiente e um capacitor grande (470–1000 µF) perto do Arduino/L298N. Se o Arduino reiniciar quando a ventoinha acelera, alimente o Arduino por uma fonte separada (ou pelo BEC da ESC, e só por ele).

### Teste (com `sumo_teste_ventoinha`)

1. **Tire a hélice.** Grave o sketch com o cabo USB e abra o Serial Monitor (115200, "Nova linha").
2. Conecte a bateria da ESC. Ela recebe sinal mínimo e deve bipar indicando que **armou**.
3. **Calibração da faixa** (uma vez, recomendado): digite `c` e siga as instruções. O sketch manda o sinal máximo, você liga a bateria e espera os bipes, depois o sinal mínimo, e espera os bipes de confirmação.
4. `p 10`, `p 20`, `p 30`… O motor deve girar suave e aumentar a velocidade. `s` para na hora.
5. **Com a hélice**, robô preso e longe de dedos e fios: o ar precisa ser jogado **para cima**, saindo da câmara embaixo do robô. Teste com um papel embaixo. Se o ar for para baixo, troque 2 fios do motor (ou vire a hélice, se ela for do sentido errado).
6. Ache a potência que segura o robô no chão sem derrubar a bateria. Use `t 60 3000` para ligar a 60% por 3 s.

**Para a sucção funcionar** não basta uma hélice solta: é preciso uma **câmara fechada** embaixo do robô, com uma **saia** (borracha fina, escova ou tecido) quase encostando no chão. A ventoinha puxa o ar dessa câmara para cima, e é a baixa pressão ali dentro que prende o robô.

### No robô (`sumo_robo.ino`)

1. No bloco de configuração: `USAR_VENTOINHA = true` e `VENTOINHA_POTENCIA_PCT` = a potência achada no teste.
2. Ao ligar o robô, a ESC recebe sinal mínimo e arma durante o STANDBY. Espere os bipes antes de selecionar a estratégia.
3. A ventoinha liga **junto com a largada**, subindo em `VENTOINHA_RAMPA_MS` (500 ms) para não dar pico de corrente.
4. Com `DEBUG_SERIAL = true`, o Serial mostra `ESC=<us>` para você acompanhar.

