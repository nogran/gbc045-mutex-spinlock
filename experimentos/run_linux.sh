#!/usr/bin/env bash
# Roda todo o experimento no Linux (ou FreeBSD) nativo.
# Uso (na raiz do repositório):  bash experimentos/run_linux.sh
# Variáveis opcionais: REPS=30 (repetições), SEM_VARREDURA=1 (pula a varredura)
set -euo pipefail
cd "$(dirname "$0")/.."

REPS="${REPS:-30}"
SO="$(uname -s | tr '[:upper:]' '[:lower:]')"

# WSL não vale: o Linux precisa rodar direto no hardware (instalado ou Live USB).
if grep -qiE "microsoft|wsl" /proc/version 2>/dev/null; then
    echo "ERRO: isto e WSL. Rode em Linux direto no hardware (instalado ou Live USB)." >&2
    exit 1
fi

echo "== compilando =="
make -C code clean all

mkdir -p dados testes

echo "== testes de cada operacao =="
./code/test_ops | tee "testes/test_ops_${SO}.txt"

echo "== informacoes da maquina =="
{
    echo "data: $(date -Iseconds)"
    uname -a
    command -v lscpu >/dev/null && lscpu | grep -E "Model name|^CPU\(s\)|Thread\(s\) per core|Core\(s\) per socket|MHz"
    [ "$SO" = "freebsd" ] && sysctl hw.model hw.ncpu
    echo "gcc: $(gcc --version | head -1)"
    echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo 'n/d')"
} > "dados/sistema_${SO}.txt"
cat "dados/sistema_${SO}.txt"

GOV="$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo '')"
if [ -n "$GOV" ] && [ "$GOV" != "performance" ]; then
    echo "DICA: governor = $GOV. Para menos ruido: sudo cpupower frequency-set -g performance"
fi
echo "Feche navegador e outros programas e deixe o notebook na tomada."

NS="$(./code/bench_lock --calibrate)"
echo "ns_por_iter: $NS" >> "dados/sistema_${SO}.txt"
echo "calibracao: $NS ns por iteracao"

echo "== matriz do enunciado ($REPS repeticoes) =="
./code/bench_lock --matrix --reps "$REPS" --ns-per-iter "$NS" \
    --out "dados/${SO}_matriz.csv" 2> >(tee "dados/${SO}_matriz.log" >&2)

if [ "${SEM_VARREDURA:-0}" != "1" ]; then
    echo "== varredura de duracao da secao critica ($REPS repeticoes) =="
    ./code/bench_lock --sweep --reps "$REPS" --ns-per-iter "$NS" \
        --out "dados/${SO}_varredura.csv" 2> >(tee "dados/${SO}_varredura.log" >&2)
fi

echo "Pronto. Dados brutos em dados/. Em Live USB, copie dados/ e testes/ antes de desligar."
echo "Depois de rodar no Windows tambem:"
echo "  python3 experimentos/analisar.py"
