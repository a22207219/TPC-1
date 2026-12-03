#!/usr/bin/env bash
# Arranca um simulador e uma aplicação por --scen; conserva os logs.
set -u
args=(); scens=(); pids=()
while (($#)); do
    case "$1" in
        --help|-h) echo 'Uso: ./run.sh [--vm FIFO|RANDOM|LRU|NRU|CLOCK] [--sched FIFO|RR] [--vpages N] [--pframes N] [--threshold N] --scen ficheiro.csv [--scen outro.csv]'; exit 0;;
        --scen) if (($# < 2)); then echo 'Falta ficheiro' >&2; exit 1; fi; scens+=("$2"); shift 2;;
        *) args+=("$1"); shift;;
    esac
done
((${#scens[@]})) || { echo 'Indique --scen ficheiro.csv' >&2; exit 1; }
for f in "${scens[@]}"; do [[ -f "$f" ]] || { echo "Ficheiro inexistente: $f" >&2; exit 1; }; done
if [[ -z ${BUILD_DIR:-} ]]; then
    for d in build cmake-build-debug; do [[ -x $d/ossim && -x $d/application ]] && { BUILD_DIR=$d; break; }; done
fi
[[ -n ${BUILD_DIR:-} && -x $BUILD_DIR/ossim && -x $BUILD_DIR/application ]] || { echo 'Compile ambos os executáveis primeiro.' >&2; exit 1; }
[[ ! -S /tmp/scheduler.sock ]] || { echo 'Socket já existe; termine o simulador anterior (ou remova socket obsoleto).' >&2; exit 1; }
logdir=${LOG_DIR:-logs/$(date +%Y%m%d-%H%M%S)-$$}; mkdir -p "$logdir"
"$BUILD_DIR/ossim" "${args[@]}" > "$logdir/ossim.log" 2>&1 & sim=$!
cleanup() { for p in "${pids[@]}"; do kill "$p" 2>/dev/null || :; done; kill -INT "$sim" 2>/dev/null || :; wait "$sim" 2>/dev/null || :; }
trap cleanup EXIT; trap 'exit 130' INT TERM
for ((i=0;i<100;i++)); do [[ -S /tmp/scheduler.sock ]] && break; kill -0 "$sim" 2>/dev/null || { cat "$logdir/ossim.log"; exit 1; }; sleep .05; done
[[ -S /tmp/scheduler.sock ]] || { echo 'Timeout do simulador' >&2; exit 1; }
for i in "${!scens[@]}"; do "$BUILD_DIR/application" "${scens[i]}" > "$logdir/app-$i.log" 2>&1 & pids+=("$!"); done
rc=0; for p in "${pids[@]}"; do wait "$p" || rc=1; done; pids=()
# Esperar que o simulador trate os EOFs e publique uma linha stats por aplicação.
for ((i=0;i<100;i++)); do [[ $(grep -c ' stats:' "$logdir/ossim.log") -ge ${#scens[@]} ]] && break; sleep .05; done
[[ $(grep -c ' stats:' "$logdir/ossim.log") -eq ${#scens[@]} ]] || rc=1
kill -INT "$sim" 2>/dev/null || rc=1; wait "$sim" || rc=1; trap - EXIT
printf 'Logs: %s\n' "$logdir"; grep ' stats:' "$logdir/ossim.log" || rc=1
exit "$rc"
