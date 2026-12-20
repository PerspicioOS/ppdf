#!/bin/sh
# Compila o PPDF e roda os testes automáticos (sem instalar nada).
#   ./build.sh            compila em build/ e roda os testes
#   ./build.sh --run      compila e abre o PPDF
#   ./build.sh --install  compila e instala em /usr/local (sudo)
# Para o pacote .deb use ./build-deb.sh.
set -e
cd "$(dirname "$0")"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPPDF_BUILD_TESTS=ON
cmake --build build

case "$1" in
    --run)
        exec ./build/ppdf --new-window ;;
    --install)
        sudo cmake --install build --prefix /usr/local
        echo "Instalado em /usr/local/bin/ppdf" ;;
    *)
        (cd build && QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software ctest --output-on-failure)
        echo
        echo "Compilado: build/ppdf   (abrir: ./build/ppdf arquivo.pdf)" ;;
esac
