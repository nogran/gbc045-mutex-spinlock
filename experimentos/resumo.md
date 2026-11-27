# Resumo automático dos experimentos

Gerado por `experimentos/analisar.py` a partir dos CSVs em `dados/`. Não editar à mão: rode o script de novo.

## Máquina — Linux

- `Linux ubuntu 6.14.0-27-generic #27~24.04.1-Ubuntu SMP PREEMPT_DYNAMIC Tue Jul 22 17:38:49 UTC 2 x86_64 x86_64 x86_64 GNU/Linux`
- `Model name:                           AMD Ryzen 7 2700 Eight-Core Processor`
- `gcc: gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0`
- `governor: schedutil`
- `ns_por_iter: 1.9608`

## Máquina — Windows

- `Name                      : AMD Ryzen 7 2700 Eight-Core Processor`
- `NumberOfCores             : 8`
- `NumberOfLogicalProcessors : 16`
- `Caption     : Microsoft Windows 11 Home`
- `Version     : 10.0.26300`

## Tamanho da amostra

- 60 configurações; menor número de repetições numa configuração: **30**.
- Maior coeficiente de variação da vazão: **45.6%** ({'so': 'linux', 'primitiva': 'spin', 'secao': 'curta', 'threads': 1}).

## Duração efetiva da seção crítica (N = 1, mutex)

| SO | seção | alvo (µs) | medido por aquisição (µs) |
|---|---|---|---|
| Linux | curta | 0 | 0.020 |
| Linux | media | 1 | 1.008 |
| Linux | longa | 100 | 100.992 |
| Windows | curta | 0 | 0.019 |
| Windows | media | 1 | 0.983 |
| Windows | longa | 100 | 100.351 |

## Vazão (média ± desvio padrão)

### Linux

| seção | N | mutex | spinlock | spin/mutex | CPU mutex | CPU spin |
|---|---|---|---|---|---|---|
| curta | 1 | 54.73 M aq/s ± 30% | 95.19 M aq/s ± 46% | 1.74× | 100% | 100% |
| curta | 2 | 18.71 M aq/s ± 40% | 25.09 M aq/s ± 24% | 1.34× | 191% | 194% |
| curta | 4 | 18.90 M aq/s ± 8% | 7.99 M aq/s ± 18% | 0.42× | 301% | 353% |
| curta | 8 | 11.66 M aq/s ± 7% | 5.49 M aq/s ± 3% | 0.47× | 618% | 619% |
| curta | 16 | 13.68 M aq/s ± 2% | 4.21 M aq/s ± 7% | 0.31× | 1340% | 1286% |
| media | 1 | 992.9 mil aq/s ± 3% | 1.01 M aq/s ± 3% | 1.02× | 100% | 100% |
| media | 2 | 638.5 mil aq/s ± 7% | 936.0 mil aq/s ± 5% | 1.47× | 146% | 153% |
| media | 4 | 514.6 mil aq/s ± 6% | 875.9 mil aq/s ± 3% | 1.70× | 253% | 264% |
| media | 8 | 258.7 mil aq/s ± 3% | 808.1 mil aq/s ± 2% | 3.12× | 338% | 474% |
| media | 16 | 260.4 mil aq/s ± 3% | 786.8 mil aq/s ± 2% | 3.02× | 405% | 895% |
| longa | 1 | 9.9 mil aq/s ± 1% | 9.9 mil aq/s ± 1% | 1.00× | 100% | 100% |
| longa | 2 | 9.6 mil aq/s ± 1% | 9.8 mil aq/s ± 1% | 1.02× | 105% | 151% |
| longa | 4 | 9.0 mil aq/s ± 2% | 9.4 mil aq/s ± 1% | 1.04× | 108% | 255% |
| longa | 8 | 8.1 mil aq/s ± 2% | 8.8 mil aq/s ± 1% | 1.08× | 109% | 461% |
| longa | 16 | 7.0 mil aq/s ± 3% | 8.5 mil aq/s ± 1% | 1.22× | 109% | 880% |

Cruzamento das curvas (gráfico 2):

- seção curta: spinlock e mutex se cruzam em N ≈ 2.6.
  - de N=1 para N=16: mutex 0.25×, spinlock 0.04× a vazão inicial.
- seção media: sem cruzamento; spinlock tem vazão maior em todo N.
  - de N=1 para N=16: mutex 0.26×, spinlock 0.78× a vazão inicial.
- seção longa: spinlock e mutex se cruzam em N ≈ 1.0.
  - de N=1 para N=16: mutex 0.70×, spinlock 0.86× a vazão inicial.

### Windows

| seção | N | mutex | spinlock | spin/mutex | CPU mutex | CPU spin |
|---|---|---|---|---|---|---|
| curta | 1 | 52.47 M aq/s ± 7% | 125.26 M aq/s ± 17% | 2.39× | 98% | 95% |
| curta | 2 | 35.86 M aq/s ± 12% | 26.47 M aq/s ± 30% | 0.74× | 169% | 192% |
| curta | 4 | 19.04 M aq/s ± 6% | 8.09 M aq/s ± 25% | 0.42× | 350% | 366% |
| curta | 8 | 12.96 M aq/s ± 2% | 5.25 M aq/s ± 10% | 0.41× | 618% | 666% |
| curta | 16 | 9.61 M aq/s ± 1% | 3.26 M aq/s ± 5% | 0.34× | 1048% | 1283% |
| media | 1 | 1.02 M aq/s ± 2% | 1.03 M aq/s ± 2% | 1.01× | 99% | 99% |
| media | 2 | 807.5 mil aq/s ± 2% | 978.2 mil aq/s ± 3% | 1.21× | 148% | 170% |
| media | 4 | 556.9 mil aq/s ± 3% | 911.2 mil aq/s ± 4% | 1.64× | 262% | 275% |
| media | 8 | 562.1 mil aq/s ± 1% | 880.2 mil aq/s ± 3% | 1.57× | 523% | 494% |
| media | 16 | 527.2 mil aq/s ± 0% | 804.1 mil aq/s ± 2% | 1.53× | 922% | 919% |
| longa | 1 | 10.0 mil aq/s ± 1% | 10.0 mil aq/s ± 1% | 1.00× | 99% | 99% |
| longa | 2 | 9.5 mil aq/s ± 1% | 10.0 mil aq/s ± 1% | 1.05× | 110% | 159% |
| longa | 4 | 9.4 mil aq/s ± 1% | 9.9 mil aq/s ± 0% | 1.05× | 113% | 263% |
| longa | 8 | 9.3 mil aq/s ± 0% | 9.9 mil aq/s ± 0% | 1.06× | 116% | 454% |
| longa | 16 | 9.3 mil aq/s ± 0% | 9.8 mil aq/s ± 1% | 1.05× | 118% | 873% |

Cruzamento das curvas (gráfico 2):

- seção curta: spinlock e mutex se cruzam em N ≈ 1.8.
  - de N=1 para N=16: mutex 0.18×, spinlock 0.03× a vazão inicial.
- seção media: sem cruzamento; spinlock tem vazão maior em todo N.
  - de N=1 para N=16: mutex 0.52×, spinlock 0.78× a vazão inicial.
- seção longa: sem cruzamento; spinlock tem vazão maior em todo N.
  - de N=1 para N=16: mutex 0.93×, spinlock 0.98× a vazão inicial.

## Varredura: em que duração o spinlock deixa de compensar (gráfico 3)

- Linux, N=2: sem cruzamento (spinlock melhor em toda a faixa; razão de 1.11× a 1.83×).
- Linux, N=4: razão spin/mutex cruza 1 em 0.12 µs (de 0.83× em 0.1 µs para 1.52× em 100 µs).
- Linux, N=8: sem cruzamento (spinlock melhor em toda a faixa; razão de 1.31× a 2.79×).
- Linux, N=16: sem cruzamento (spinlock melhor em toda a faixa; razão de 1.28× a 2.53×).
- Windows, N=2: sem cruzamento (spinlock melhor em toda a faixa; razão de 1.02× a 1.26×).
- Windows, N=4: razão spin/mutex cruza 1 em 0.14 µs (de 0.69× em 0.1 µs para 1.06× em 100 µs).
- Windows, N=8: razão spin/mutex cruza 1 em 0.16 µs (de 0.71× em 0.1 µs para 1.06× em 100 µs).
- Windows, N=16: razão spin/mutex cruza 1 em 0.19 µs (de 0.66× em 0.1 µs para 1.05× em 100 µs).
