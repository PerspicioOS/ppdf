#!/bin/sh
# Gera o pacote .deb do PPDF (rodar dentro da pasta do projeto, no Debian 13).
set -e
cd "$(dirname "$0")"

# Evita erro de "relógio" quando o zip veio de outro computador
find . -type f -exec touch {} +

# O PPDF usa o Perspicio UI: o pacote qml6-module-perspicio-ui precisa estar instalado
if ! dpkg -s qml6-module-perspicio-ui >/dev/null 2>&1; then
    echo "Falta o Perspicio UI. Gere e instale primeiro (na pasta do perspicio-ui):"
    echo "    ./build-deb.sh && sudo apt install ../qml6-module-perspicio-ui_*.deb"
    exit 1
fi

sudo apt install -y build-essential debhelper dpkg-dev fakeroot cmake ninja-build \
    qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-pdf-dev \
    qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
    qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
    qml6-module-qtquick-dialogs qt6-svg-plugins

dpkg-buildpackage -us -uc -b

VERSION=$(dpkg-parsechangelog -S Version)
ARCH=$(dpkg --print-architecture)
echo
echo "Pronto! O pacote está na pasta acima:"
ls -1 "../ppdf_${VERSION}_${ARCH}.deb"
echo "Instalar:  sudo apt install ../ppdf_${VERSION}_${ARCH}.deb"
echo "Instalar o PPDF não muda o aplicativo padrão para PDF nem remove o Okular. Para usar o PPDF:"
echo "    clique com o botão direito num PDF > Abrir com > PPDF"
echo "    ou: Configurações do sistema > Aplicativos padrão"
