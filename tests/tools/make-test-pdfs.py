#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Perspicio OS
"""Gera os PDFs usados nos testes do PPDF (pasta indicada, padrão: ./testpdfs).

Requer: python3-reportlab, python3-pikepdf e python3-pil (Debian).
  sample.pdf     12 páginas, sumário aninhado, links internos/externos, página
                 em paisagem (8) e página com /Rotate 90 (9)
  big.pdf        2000 páginas de texto (documento extenso)
  scanned.pdf    40 páginas, cada uma uma imagem JPEG A4 a 300 dpi ("digitalizado")
  protected.pdf  sample.pdf protegido pela senha de abertura "perspicio"
  javascript.pdf PDF com JavaScript em OpenAction (o PPDF não deve executar)
"""
import io, os, random, sys
from reportlab.lib.pagesizes import A4, landscape
from reportlab.pdfgen import canvas

out = sys.argv[1] if len(sys.argv) > 1 else "testpdfs"
os.makedirs(out, exist_ok=True)
W, H = A4
LOREM = ("Lorem ipsum dolor sit amet consectetur adipiscing elit sed do eiusmod tempor "
         "incididunt ut labore et dolore magna aliqua Ut enim ad minim veniam").split()

def body(c, n, rnd, lines=40):
    c.setFont("Helvetica", 11)
    y = H - 110
    for i in range(lines):
        words = " ".join(rnd.choice(LOREM) for _ in range(12))
        c.drawString(60, y, words)
        y -= 16

# ---------- sample.pdf ----------
c = canvas.Canvas(os.path.join(out, "sample.pdf"), pagesize=A4)
c.setTitle("Documento de exemplo do PPDF")
c.setAuthor("Perspicio OS")
rnd = random.Random(1)
for p in range(12):
    size = landscape(A4) if p == 7 else A4
    c.setPageSize(size)
    c.bookmarkPage("p%d" % p)
    c.setFont("Helvetica-Bold", 22)
    c.drawString(60, size[1] - 70, "Capitulo %d" % (p + 1))
    c.setFont("Helvetica", 11)
    c.drawString(60, size[1] - 92, "Palavra unica: perspicio%02d" % (p + 1))
    if p == 0:
        c.drawString(60, size[1] - 130, "Ir para a pagina 5 (link interno)")
        c.linkAbsolute("", "p4", Rect=(55, size[1] - 135, 260, size[1] - 118))
        c.drawString(60, size[1] - 150, "Site externo: https://example.org")
        c.linkURL("https://example.org", (55, size[1] - 155, 260, size[1] - 138), relative=0)
    elif p != 7:
        body(c, p, rnd)
    if p == 2:
        c.drawString(60, 80, "A palavra agulha aparece aqui e agulha de novo.")
    if p == 10:
        c.drawString(60, 80, "Mais uma agulha no fim do documento.")
    c.addOutlineEntry("Capitulo %d" % (p + 1), "p%d" % p, level=0)
    if p in (1, 3):
        c.addOutlineEntry("Secao %d.1" % (p + 1), "p%d" % p, level=1)
    c.showPage()
c.showOutline()
c.save()

# ---------- big.pdf ----------
c = canvas.Canvas(os.path.join(out, "big.pdf"), pagesize=A4)
rnd = random.Random(2)
for p in range(2000):
    c.setFont("Helvetica-Bold", 18)
    c.drawString(60, H - 70, "Pagina %d" % (p + 1))
    body(c, p, rnd, 44)
    if p % 100 == 0:
        c.bookmarkPage("b%d" % p)
        c.addOutlineEntry("Parte %d" % (p // 100 + 1), "b%d" % p, level=0)
    if p == 1999:
        c.drawString(60, 60, "marcador-final")
    c.showPage()
c.save()

# ---------- scanned.pdf ----------
from PIL import Image, ImageDraw, ImageFont, ImageFilter
c = canvas.Canvas(os.path.join(out, "scanned.pdf"), pagesize=A4)
rnd = random.Random(3)
for p in range(40):
    img = Image.new("L", (2480, 3508), 236)
    d = ImageDraw.Draw(img)
    for i in range(70):
        y = 250 + i * 44
        x = 200
        while x < 2200:
            w = rnd.randint(60, 220)
            d.rectangle([x, y, x + w, y + 22], fill=rnd.randint(20, 70))
            x += w + rnd.randint(25, 45)
    d.text((200, 120), "PAGINA DIGITALIZADA %d" % (p + 1), fill=0)
    img = img.filter(ImageFilter.GaussianBlur(1.2))
    noise = Image.effect_noise(img.size, 18)
    img = Image.blend(img, noise, 0.12)
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=82)
    buf.seek(0)
    from reportlab.lib.utils import ImageReader
    c.drawImage(ImageReader(buf), 0, 0, W, H)
    c.showPage()
c.save()

# Página 9 com /Rotate 90 (página em pé, exibida deitada), como fazem muitos programas
import pikepdf
with pikepdf.open(os.path.join(out, "sample.pdf"), allow_overwriting_input=True) as pdf:
    pdf.pages[8].obj.Rotate = 90
    pdf.save(os.path.join(out, "sample.pdf"))

# ---------- protected.pdf / javascript.pdf ----------
with pikepdf.open(os.path.join(out, "sample.pdf")) as pdf:
    pdf.save(os.path.join(out, "protected.pdf"),
             encryption=pikepdf.Encryption(user="perspicio", owner="dono-perspicio", R=6))
with pikepdf.open(os.path.join(out, "sample.pdf")) as pdf:
    js = pikepdf.Dictionary(S=pikepdf.Name.JavaScript,
                            JS=pikepdf.String("app.alert('JavaScript executado!');"))
    pdf.Root.OpenAction = pdf.make_indirect(js)
    pdf.save(os.path.join(out, "javascript.pdf"))
print("PDFs gerados em", out)
