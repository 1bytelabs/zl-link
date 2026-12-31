<div align="center">

<picture><source media="(max-width: 600px)" srcset="assets/readme/banner-m.svg"><img src="assets/readme/banner.svg" width="100%" alt="ZL LINK — 1Byte Labs" /></picture>

Envie áudio e imagem entre computadores pela rede local: do Reaper (ou outro programa com VST3) para o OBS, de um OBS para outro, ou entre dois Reapers.

Gratuito e de código aberto.

<a href="https://github.com/1bytelabs/zl-link/releases/latest"><img src="assets/readme/baixar.svg" width="200" alt="Baixar o instalador" /></a>
<a href="https://livepix.gg/1bytelabs"><img src="assets/readme/apoiar.svg" width="200" alt="Apoiar o projeto" /></a>
<a href="https://www.youtube.com/@1bytelabs"><img src="assets/readme/youtube.svg" width="200" alt="YouTube da 1Byte Labs" /></a>

<picture><source media="(max-width: 600px)" srcset="assets/readme/t-recursos-m.svg"><img src="assets/readme/t-recursos.svg" width="100%" alt="O que faz" /></picture>

<p><img src="assets/readme/r1.svg" width="300" alt="Plugin VST3 que envia ou recebe áudio, com medidor de sinal e volume próprio" />
<img src="assets/readme/r2.svg" width="300" alt="No OBS, Ferramentas → ZL Link envia a tela ao vivo e o áudio mixado, em sincronia" /></p>

<p><img src="assets/readme/r3.svg" width="300" alt="No OBS, a fonte ZL Link recebe imagem e áudio, e o filtro ZL Link envia uma única fonte" />
<img src="assets/readme/r4.svg" width="300" alt="Até 16 canais, com reconexão automática" /></p>

<p><img src="assets/readme/r5.svg" width="300" alt="Instalador único, que também libera o firewall em redes particulares" /></p>

<picture><source media="(max-width: 600px)" srcset="assets/readme/t-telas-m.svg"><img src="assets/readme/t-telas.svg" width="100%" alt="Telas" /></picture>

<img src="assets/plugins.png" width="100%" alt="O envio no OBS e o plugin VST3 no Reaper." />

<sub>O envio no OBS e o plugin VST3 no Reaper.</sub>

<img src="assets/obs.png" width="100%" alt="No OBS: a fonte que recebe e o filtro que envia uma única fonte." />

<sub>No OBS: a fonte que recebe e o filtro que envia uma única fonte.</sub>

<picture><source media="(max-width: 600px)" srcset="assets/readme/t-mais-m.svg"><img src="assets/readme/t-mais.svg" width="100%" alt="Mais informações" /></picture>

</div>

## Requisitos
- Windows 10 ou 11, 64 bits
- OBS Studio 32 ou mais novo (para o plugin do OBS)
- Os computadores precisam estar na mesma rede local. O recomendado é usar cabo de rede; no Wi-Fi, o recomendado é a rede de 5 GHz.

O instalador ainda não tem assinatura digital: o Windows pode mostrar o aviso "O Windows protegeu o computador". Baixe somente pela página de versões deste repositório.

No Reaper, ao receber em uma faixa sem som próprio, arme a faixa: assim o Reaper não fecha o áudio quando fica em segundo plano.

## Compilar
Precisa do Visual Studio 2022 (C++), do CMake e, para o instalador, do Inno Setup 6.

O runtime do NDI não fica no repositório. Coloque `Processing.NDI.Lib.x64.dll`, do [NDI SDK](https://ndi.video), em `src/third_party/ndi/runtime/`.

```powershell
cmake -S src/plugins/vst3 -B src/build-vst3 -A x64
```
```powershell
cmake --build src/build-vst3 --config Release
```

O plugin do OBS precisa de `libobs`, `obs-frontend-api` e do Qt 6 do [obs-deps](https://github.com/obsproject/obs-deps), informados em `CMAKE_PREFIX_PATH`:

```powershell
cmake -S src/plugins/obs -B src/build-obs -A x64 "-DCMAKE_PREFIX_PATH=<pastas do kit do OBS>"
```
```powershell
cmake --build src/build-obs --config Release
```

O script `src/packaging/build.ps1` gera o instalador; o desenho da lateral usa o kit de marca da 1Byte Labs, que não faz parte deste repositório.

## Licença
[GNU AGPL v3](LICENSE). O plugin do OBS é distribuído sob a [GPL v2 ou mais nova](src/plugins/obs/LICENSE). O NDI é um componente proprietário à parte, com termos próprios. Veja [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

NDI® é marca registrada da Vizrt NDI AB. Este projeto não é afiliado, patrocinado nem certificado pela Vizrt. [ndi.video](https://ndi.video)

## Nome e logo
O nome "ZL Link", a logo ZL e a marca 1Byte Labs pertencem à 1Byte Labs e **não fazem parte das licenças do código (GNU AGPL v3 e, no plugin do OBS, GPL v2 ou mais nova)**. O código pode ser usado, modificado e distribuído conforme essas licenças, mas uma versão modificada precisa usar outro nome e outra logo, sem dar a entender que é oficial. Compartilhar o instalador oficial, sem alterações, é permitido.

Os componentes de terceiros, como o NDI, o JUCE, o OBS Studio e o Qt, mantêm as próprias licenças e marcas. Veja [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
