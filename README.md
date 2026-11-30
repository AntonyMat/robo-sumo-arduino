# Robô Sumô Autônomo (Arduino Uno)

Código para um robô de sumô autônomo: arena de 100 cm, borda de 20 mm, Arduino Uno, ponte H L298N, 3 HC-SR04 e 2 sensores IR de linha.

| Sketch | Para que serve |
|---|---|
| `sumo_robo/` | Código de competição: largada pela mão, fuga de borda, ataque, alinhamento e 3 estratégias |
| `sumo_calibracao/` | Calibração pelo Serial Monitor: IR, ultrassônicos, sentido e compensação dos motores, tempos de giro |
| `sumo_teste_arco/` | Teste do arco de busca na arena, sem cabo |
| `sumo_teste_ventoinha/` | Teste da ventoinha de sucção (ESC + brushless) |

O passo a passo de upload e calibração está no [GUIA.md](GUIA.md).
