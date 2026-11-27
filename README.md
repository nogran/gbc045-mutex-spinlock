# GBC045 — Sistemas Operacionais — Projeto: Tema 1, Mutex e Spinlock

Universidade Federal de Uberlândia · GBC045 Sistemas Operacionais · 2026/2

| Integrante | Matrícula |
|---|---|
| Eugênio Henrique Marins | 11911BCC048 |
| Nycolas Cimão Cassi | 12511BCC003 |
| Pedro Lucas de Oliveira Souza | 12321BCC011 |
| Luiz Felipe da Silva Pereira | 12211BSI236 |
| Mateus Granjeia Nogueira | 12211BSI256 |

Uma camada de abstração de threads (`platform_thread`) com uma API única sobre a API nativa de cada SO: **pthreads** no Linux e no FreeBSD, **Win32** (`CreateThread`, `CRITICAL_SECTION`) no Windows, sem winpthreads. Sobre ela, um benchmark compara `pt_mutex_t` e `pt_spinlock_t` em Linux e Windows.

## Estrutura

```
README.md
video/          vídeo da apresentação
code/           camada platform_thread, spinlock, benchmark e testes
  platform_thread.h          API única (pt_*)
  platform_thread_posix.c    backend pthreads (Linux/FreeBSD)
  platform_thread_win32.c    backend Win32 nativo (Windows)
  pt_spinlock.c              spinlock TTAS (mesmo algoritmo nos dois SOs)
  bench_lock.c               experimento: matriz, varredura e execução única
  test_ops.c                 programa de usuário que testa cada operação
  Makefile / build_windows.bat
testes/         saída do test_ops em cada SO
dados/          CSVs brutos gerados pelo programa (nunca editados à mão) + info da máquina
experimentos/   scripts de execução e análise, tabelas-resumo e gráficos
```

## Roteiro de reprodução

Os dois sistemas devem rodar **na mesma máquina**, direto no hardware: o Linux pode estar instalado (dual boot) ou ser iniciado por **Live USB**. WSL2, máquina virtual e Cygwin não valem.

**Ambiente desta entrega:** AMD Ryzen 7 2700 (8 núcleos, 16 lógicos); Windows 11 Home instalado no disco; Ubuntu 24.04 (kernel 6.14) iniciado por Live USB. Os detalhes estão em `dados/sistema_linux.txt` e `dados/sistema_windows.txt`.

**Se usar Live USB:** o sistema de arquivos da sessão fica na memória e some ao desligar. Antes de desligar, copie `dados/` e `testes/` para um pendrive ou envie para o repositório.

Antes de começar: notebook na tomada, navegador e outros programas fechados, plano de energia em desempenho máximo.

### 1. Linux (instalado ou Live USB)

```bash
sudo apt install build-essential python3-pandas python3-matplotlib   # se precisar
bash experimentos/run_linux.sh
```

O script compila, roda o `test_ops`, salva as informações da máquina, calibra o trabalho da seção crítica e executa:
- a **matriz do enunciado**: threads {1, 2, 4, 8, 16} × seção {curta, média ~1 µs, longa ~100 µs} × {mutex, spinlock}, com 30 repetições cada, gravada em `dados/linux_matriz.csv`;
- a **varredura** de duração (0,1 a 100 µs; N = 2, 4, 8, 16), com 30 repetições, gravada em `dados/linux_varredura.csv`.

### 2. Windows (nativo)

Abra o **x64 Native Tools Command Prompt for VS** (ou tenha o gcc do MinGW-w64 no PATH), vá até a raiz do repositório e rode:

```
powershell -ExecutionPolicy Bypass -File experimentos\run_windows.ps1
```

Os dados saem em `dados\windows_matriz.csv`, `dados\windows_varredura.csv` e `dados\sistema_windows.txt`.

### 3. Análise

Com os CSVs dos dois sistemas em `dados/`:

```bash
python3 experimentos/analisar.py
```

O script gera em `experimentos/`:
- `fig1_vazao_vs_threads.png`: gráfico obrigatório 1, vazão × número de threads;
- `fig2_cruzamento_linux.png` e `fig2_cruzamento_windows.png`: gráfico obrigatório 2, ponto de cruzamento entre spinlock e mutex em cada plataforma;
- `fig3_razao_vs_duracao.png`: em que duração de seção crítica o spinlock deixa de compensar;
- `resumo_matriz.csv`, `resumo_varredura.csv` e `resumo.md`: média, desvio padrão, coeficiente de variação, cruzamentos e avisos (por exemplo, configuração com menos de 30 repetições ou contador errado).

### Execuções avulsas

```bash
make -C code
./code/test_ops
./code/bench_lock --single --prim spin  --threads 4 --cs media --reps 3
./code/bench_lock --single --prim mutex --threads 8 --cs 25    --reps 3   # seção de 25 µs
./code/bench_lock --single --prim ingenuo --threads 4 --cs curta --reps 1 # lock do slide: perde incrementos
```

No Windows, `--win-spincount K` inicializa a `CRITICAL_SECTION` com `InitializeCriticalSectionAndSpinCount(K)`. Sem essa opção o programa usa o padrão do sistema (`InitializeCriticalSection`). O valor usado fica registrado no CSV.

## Formato do CSV

| coluna | significado |
|---|---|
| `so`, `cpus_logicas` | plataforma e núcleos lógicos visíveis |
| `primitiva` | `mutex` ou `spin` |
| `threads` | N |
| `secao`, `secao_us_alvo` | rótulo e duração-alvo do trabalho na seção crítica |
| `iters_trabalho`, `ns_por_iter` | calibração usada |
| `aquisicoes` | total fixo de aquisições, dividido entre as N threads |
| `rep`, `ordem` | repetição (1..30) e posição na ordem embaralhada |
| `tempo_ns`, `vazao_aq_s` | tempo total (relógio monotônico) e aquisições por segundo |
| `cpu_ns`, `uso_cpu_pct` | tempo de CPU do processo e uso relativo (100% = 1 núcleo) |
| `contador_ok` | 1 se o contador final é igual ao total (corretude) |
| `win_spincount`, `seed` | spin count da CRITICAL_SECTION (-1 = padrão) e semente do embaralhamento |

## Decisões de projeto

- **O mesmo spinlock nos dois SOs** (test-and-test-and-set sobre XCHG, a TSL da aula, com PAUSE no laço de espera), para que a diferença medida venha do sistema operacional e não do lock.
- **O trabalho na seção crítica é um laço ativo calibrado**, não `sleep`, para não devolver a CPU ao escalonador.
- **Total de aquisições fixo** por duração de seção (curta 1.000.000; média 200.000; longa 10.000), igual para todo N e para as duas primitivas.
- **Largada simultânea:** o cronômetro só dispara quando todas as threads estão prontas.
- **Aquecimento descartado e ordem embaralhada:** uma execução de aquecimento por configuração fica fora do CSV, e as repetições medidas rodam em ordem aleatória (semente fixa).
