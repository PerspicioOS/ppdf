# Changelog

## 0.1.1 — 2026-12-23

- Automated Debian builds and cryptographically verified build provenance.

## 0.1.0 — 20/12/2026

Primeira versão.

- Leitura e renderização com o Qt PDF (PDFium): só as páginas visíveis e as vizinhas, em
  segundo plano, com cache limitado (64 MB de páginas, 16 MB de miniaturas).
- Rolagem contínua; zoom de 25% a 400%; ajustar à largura e à página; rotação.
- Abas (arrastar para reordenar, botão do meio fecha); janela única pela linha de comando.
- Painel lateral retrátil com miniaturas e sumário (recolhível).
- Pesquisa no documento todo em segundo plano, sem diferenciar maiúsculas e acentos, com
  destaque das ocorrências.
- Seleção de texto com o mouse (inclusive entre páginas), Selecionar tudo, Copiar.
- Ir para a página; continuar da última página lida; recentes e "Limpar histórico".
- Documentos protegidos por senha (a senha não é guardada).
- Impressão pelo diálogo do sistema (todas, atual ou intervalo), com progresso e cancelamento.
- Tela cheia com barra flutuante que some sozinha.
- Links internos; links externos só com confirmação (http, https, mailto).
- Integração: .desktop, application/pdf, AppStream, ícone, manual (`man ppdf`).
