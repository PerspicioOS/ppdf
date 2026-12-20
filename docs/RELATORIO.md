# PPDF 0.1.0 — Relatório técnico

## 1. Tecnologias

C++17, Qt 6 (Core, Gui, Qml, Quick, Widgets e PrintSupport), QML, CMake e Perspicio UI
0.1.x. Exige Qt 6.7 ou mais novo (o Debian 13 tem o 6.8.2).

**Motor de PDF: Qt PDF.** Avaliei três opções:

| | Qt PDF | PDFium direto | Poppler (Qt 6) |
|---|---|---|---|
| Debian 13 | `qt6-pdf-dev` / `libqt6pdf6` | não empacotado | `libpoppler-qt6-dev` |
| Licença | LGPLv3 / GPL (PDFium: BSD-3) | BSD-3 | GPL-2/3 |
| Integração | API Qt, mesmo ciclo de versões do Qt | API C, teria de vir junto | boa |
| JavaScript | não tem motor de JS | só se compilado com V8 | não executa |

O Qt PDF já é o PDFium embalado pelo próprio Qt, está no Debian e mantém o código MIT do PPDF
livre de exigências da GPL. A Poppler obrigaria o binário a seguir a GPL; o PDFium direto não
existe como pacote no Debian.

## 2. Dependências

| Componente | Uso | Licença |
|---|---|---|
| Qt 6 (qtbase, qtdeclarative) | aplicativo e interface | LGPLv3 |
| Qt PDF (`libqt6pdf6`) | leitura, renderização, texto, links, sumário | LGPLv3; PDFium BSD-3 |
| Qt PrintSupport / Widgets | diálogo de impressão do sistema | LGPLv3 |
| Perspicio UI (`qml6-module-perspicio-ui`) | toda a aparência | MIT |
| Breeze (recomendado) | ícones do painel lateral e das abas | LGPLv3 |

Nada é copiado para dentro do PPDF; as licenças ficam com os pacotes do sistema.

## 3. Arquitetura (resumo)

- **Vista de páginas própria** (`PageView`, scene graph): só as páginas visíveis viram nós;
  a disposição (`DocumentLayout`) acha a página de uma posição em O(log n).
- **Renderização em segundo plano** (`RenderService`): uma linha de trabalho; cada dono (vista,
  miniatura) envia o que precisa agora e o pedido novo substitui o antigo, então o que saiu
  da tela nunca é renderizado. Cache LRU por bytes: 64 MB para páginas, 16 MB para miniaturas.
  Cada página tem no máximo 12 MP.
- **Texto em segundo plano** (`TextService`): pesquisa página a página (começando pela atual),
  com o texto guardado depois da primeira vez (até 24 MB por documento); cópia da seleção.
- Fechar uma aba durante um trabalho é seguro: os trabalhadores conferem, sob um mutex, se o
  documento ainda existe.
- Janela única por usuário (soquete local em `$XDG_RUNTIME_DIR`), mesmo modelo do Textus.

### Perspicio UI

Usados da biblioteca, sem alteração: GlassWindow, TitleBar, ToolbarButton, PillButton,
SearchField, GlassTextField, GlassPanel, GlassMenu/Item/Separator, ConfirmDialog, AboutDialog,
Toast, ProgressCard, Sidebar, SidebarItem, SidebarSection, Separator, EmptyState, FocusRing,
Theme. Reaproveitados de outros apps: TabStrip e ScrollTrack (Textus), ZoomLabel (Iris).
Nenhum arquivo do Fine, Iris, Textus ou da Perspicio UI foi modificado.

**Para sua aprovação visual** (valores novos, sem equivalente nos apps anteriores):
cores de destaque sobre a página (seleção = cor de destaque a 35%; ocorrências = amarelo a
40%; ocorrência atual = laranja a 60%); páginas com borda fina `Theme.border`, 12 px entre
páginas e 16 px de margem (24 px na tela cheia); miniaturas em células de 172 px; recuo de
14 px por nível no sumário; campo de página na barra.

## 4. Testes

Automáticos (`ctest`, 9 conjuntos, todos passando):

| Teste | Cobre |
|---|---|
| tst_geometry | conversões de rotação, disposição de 5.000 páginas, ajuste à largura/página |
| tst_text | pesquisa sem acentos/maiúsculas, encaixe da seleção (linhas horizontais e verticais) |
| tst_history | recentes, última página, limite, permissão 0600, arquivo corrompido, limpar |
| tst_render | renderização em segundo plano, fundo opaco, rotação, descarte de pedidos velhos, limite do cache, fechar documento no meio |
| tst_document | abertura, sumário, links, senha errada/certa (senha não fica guardada), PDF com JavaScript, arquivos inválidos/vazios/inexistentes, zoom/rotação, abas e histórico, regras de links |
| tst_search | ocorrências, próxima/anterior, começar pela página atual, cancelamento, documento de 1.500 páginas |
| tst_pageview | ajustar à largura/página, página atual ao rolar, âncoras de zoom e rotação, posição salva, selecionar tudo + copiar, seleção arrastando, clique em links |
| tst_print | impressão para arquivo PDF (3 páginas, página deitada girada na folha), cancelamento |
| tst_cli | `--help`, `--version`, página inválida, opção desconhecida |

Manuais na interface (Xvfb, 1366×768, mouse e teclado simulados com xdotool, conferidos por
capturas de tela): abrir, abas pela linha de comando, painel lateral, miniaturas, sumário,
pesquisa com destaque, ir para a página 1500 de 2000, zoom até 400%, senha errada e certa,
link interno, confirmação de link externo, seleção e cópia (conferida na área de
transferência), menus, diálogo de impressão, tela cheia (posição preservada ao entrar e sair),
tela inicial com recentes.

## 5. Desempenho

Medido no ambiente de desenvolvimento (2 vCPU, sem GPU, Xvfb). Os números servem para
comparar, não como os do notebook: aqui o OpenGL é emulado pelo Mesa llvmpipe, que sozinho
carrega ~110 MB de bibliotecas (LLVM) no processo. Por isso há duas colunas: OpenGL
(llvmpipe) e o renderizador por software do Qt Quick, mais próximo do que sobra num
computador com GPU de verdade. Medianas de 7 execuções; `PPDF_BENCH_PROBE` (ver `main.cpp`).

| Início até o primeiro quadro | software | OpenGL (llvmpipe) |
|---|---|---|
| sem documento | 144 ms · 74 MB | 306 ms · 186 MB |
| sample.pdf (12 páginas), página desenhada | 188 ms · 90 MB | 394 ms · 215 MB |
| 2.000 páginas, 3,5 MB | 358 ms · 105 MB | 432 ms · 223 MB |
| digitalizado, 40 páginas A4 a 300 dpi, 38 MB | 323 ms · 126 MB | 404 ms · 250 MB |

Memória rolando (RSS): 2.000 páginas, 1.000× Page Down → 185 MB (software) / 303 MB
(llvmpipe), estável (cinco rodadas de 300× Page Down: 174, 183, 184, 186, 186 MB). Digitalizado, 100× Page Down
→ 193 / 318 MB.

Renderização: página de texto a 1100×1556 px em 6,9 ms; página digitalizada a 1300×1838 px
em 60 ms; miniatura digitalizada em 33 ms. Pesquisa em 1.500 páginas: abrir 110 ms; primeira
pesquisa 5,3 s (em segundo plano, resultados aparecendo; a primeira ocorrência a partir da
página atual aparece antes), seguintes 50 ms.

## 6. Limitações conhecidas

- **Zoom máximo de 400%** e cada página limitada a 12 MP: numa A4 em tela comum fica nítido
  até 400%; em telas HiDPI ou páginas muito grandes, o zoom alto perde um pouco de nitidez.
  O recorte em alta resolução do Qt PDF (`scaledClipRect`) foi testado e descartado: sai
  deslocado alguns pixels em relação à página inteira.
- A primeira pesquisa em documentos enormes leva alguns segundos (~3,5 ms por página no
  Qt PDF); não trava a janela. Não encontra palavras quebradas entre linhas.
- A seleção segue a ordem do texto do PDF (em colunas, pode pegar a outra coluna).
- Restrições do PDF (proibido copiar/imprimir) não são aplicadas: o Qt PDF não as informa.
- Formulários e anotações aparecem, mas não são editáveis (fora do escopo).
- O arquivo é aberto na linha principal (síncrono); arquivos em rede lenta podem atrasar a aba.
- Links também são detectados em endereços escritos no texto (sempre com confirmação).

## 7. Limitações do ambiente de desenvolvimento

- Sem acesso aos repositórios do Debian: compilei e testei com **Qt 6.10.2 (conda-forge)** num
  contêiner Ubuntu 24.04, não com o Qt 6.8.2 do Debian 13. O código evita APIs posteriores à
  6.8, mas a compilação no Debian não foi feita aqui.
- **O pacote .deb não foi gerado** (precisa das bibliotecas do Debian). Os arquivos `debian/`
  foram validados gerando o pacote-fonte (`dpkg-buildpackage -S`); `.desktop` e AppStream
  passaram no `desktop-file-validate` e no `appstreamcli validate`.
- Não testado aqui: KDE Plasma, Wayland, desfoque do KWin, GPU real, diálogos nativos do KDE
  (abrir arquivo e imprimir aparecem no estilo padrão do Qt), impressora real (CUPS),
  arrastar arquivos do Fine e "Abrir com" do Fine, tema escuro na tela.
