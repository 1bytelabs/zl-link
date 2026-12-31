"""Gera a lateral e o ícone do instalador a partir da logo do projeto.
Usa o desenho do padrão ZL, sem alterar nada em Marca_ZL. Precisa do Pillow e do Edge."""
import os, subprocess, sys, tempfile, pathlib
from PIL import Image

AQUI = pathlib.Path(__file__).resolve().parent
RAIZ = AQUI.parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(RAIZ.parent.parent.parent / "Marca_ZL" / "Padrao_Instalador" / "modelo"))
from gerar import lateral_bmp, cores_da_logo

saida = AQUI / "build"
saida.mkdir(exist_ok=True)
svg = RAIZ / "marca" / "ZL-Link-ZL.svg"
png = saida / "logo.png"
edge = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
with tempfile.TemporaryDirectory() as perfil:
    subprocess.run([edge, "--headless", f"--user-data-dir={perfil}", "--default-background-color=00000000",
                    "--window-size=1024,1024", f"--screenshot={png}", svg.as_uri()], check=True, timeout=60)
Image.open(png).save(saida / "icon.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
lateral_bmp("ZL Link", png, ("Áudio e imagem pela", "sua rede local."), sys.argv[1],
            cores_da_logo(svg.read_text(encoding="utf-8")), saida / "side_pt.bmp")
