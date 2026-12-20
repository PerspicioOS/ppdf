# PPDF — Perspicio PDF

Visualizador de documentos PDF nativo, leve e minimalista do **Perspicio OS** (versão 0.1.0).
C++17, Qt 6, QML, Qt PDF e Perspicio UI. Licença MIT.

![PPDF](docs/images/ppdf-principal.png)

## O que faz

Abas, miniaturas e sumário (painel lateral retrátil, F9), pesquisa no documento todo (sem
diferenciar maiúsculas e acentos), seleção e cópia de texto, ir direto para uma página, zoom
(25% a 400%), ajustar à largura ou à página, rolagem contínua, rotação, tela cheia, impressão,
documentos protegidos por senha, retomada da última página lida e documentos recentes (com
"Limpar histórico"). Arrastar um PDF para a janela abre numa aba.

Sem telemetria, sem anúncios, funciona sem internet. JavaScript de documentos nunca é
executado; links externos só abrem depois de confirmação (e só http, https e mailto).

## Instalar no Perspicio OS (Debian 13)

O PPDF depende do Perspicio UI (`qml6-module-perspicio-ui`). Se ainda não estiver instalado,
gere e instale primeiro, na pasta do `perspicio-ui`:

```sh
./build-deb.sh && sudo apt install ../qml6-module-perspicio-ui_*.deb
```

Depois, na pasta do PPDF:

```sh
./build-deb.sh                          # instala as dependências de compilação e gera o .deb
sudo apt install ../ppdf_0.1.0_amd64.deb
```

Instalar o PPDF **não** muda o aplicativo padrão para PDF e **não** remove o Okular. Para
usar o PPDF: botão direito num PDF › Abrir com › PPDF, ou Configurações do sistema ›
Aplicativos padrão.

Só compilar e testar, sem instalar: `./build.sh` (abre com `./build.sh --run`). Precisa das
mesmas dependências de compilação que o `build-deb.sh` instala.

## Linha de comando

```
ppdf documento.pdf             abre (com o PPDF já aberto, vira uma aba nova)
ppdf --page 12 manual.pdf      abre na página 12
ppdf --new-window a.pdf        janela separada
ppdf --help | --version
```

## Atalhos

| | |
|---|---|
| Ctrl+O / Ctrl+W / Ctrl+Q | abrir / fechar aba / sair |
| Ctrl+P | imprimir |
| Ctrl+F, F3, Shift+F3 | localizar, próxima, anterior |
| Ctrl+G | ir para a página |
| Ctrl++ / Ctrl+− / Ctrl+roda | zoom |
| Ctrl+0 / Ctrl+1 / Ctrl+2 | ajustar à página / tamanho real / ajustar à largura |
| Ctrl+← / Ctrl+→ | girar |
| F9 / F11 | painel lateral / tela cheia |
| Ctrl+A / Ctrl+C | selecionar tudo / copiar |
| Page Up/Down, Espaço, ↑ ↓ ← →, Home, End | navegar |
| Ctrl+Tab / Ctrl+Shift+Tab | trocar de aba |

## Onde ficam os dados

- Preferências: `~/.config/Perspicio/PPDF.conf`
- Recentes e última página lida: `~/.local/state/ppdf/history.json` (só neste computador)

## Estrutura

```
src/core   núcleo sem interface: disposição das páginas, renderização em segundo plano com
           cache, pesquisa e extração de texto, histórico, impressão
src/app    documentos, abas, sumário, pesquisa, preferências, serviços para o QML
src/ui     vista de páginas (scene graph), miniaturas, ícones do tema
qml        interface (Perspicio UI)
tests      testes automáticos (ctest) e o gerador dos PDFs de teste
```

Relatório técnico (tecnologias, testes, desempenho e limitações): [docs/RELATORIO.md](docs/RELATORIO.md).
